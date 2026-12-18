#include "FluxMovement.h"
#include "FluxCombat.h"
#include "Slayer.h"
#include "SignalAudio.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"

// Bits 4..6 select one action, bit 7 holds sprint. A pulse borrows one aim sample.
class FFluxSavedMove final : public FSavedMove_Character
{
    uint8 Input = 0;
    FFluxMotion Before;
    bool bAimed = false;
public:
    virtual void SetMoveFor(ACharacter* C, float Dt, const FVector& Accel,
        FNetworkPredictionData_Client_Character& Data) override
    {
        FSavedMove_Character::SetMoveFor(C, Dt, Accel, Data);
        const auto* M = CastChecked<UFluxMovement>(C->GetCharacterMovement());
        Before = M->Motion;
        bAimed = M->bZoom;
        const uint8 Code = M->Pending != UFluxMovement::Idle ? M->Pending :
            (bAimed ? UFluxMovement::Aim : UFluxMovement::Idle);
        Input = (Code << 4) | (M->bSprint ? FLAG_Custom_3 : 0);
        if (Code > UFluxMovement::Aim || Before.Burst > 0 || Before.SlideTime > 0 ||
            Before.ChargeTime > 0 || Before.bDiving || Before.HoverTime > 0 ||
            Before.ReachTime > 0 || Before.Windup > 0 || M->MovementMode == MOVE_Custom)
            bForceNoCombine = true;
    }
    virtual bool IsImportantMove(const FSavedMovePtr& LastAckedMove) const override
    {
        return ((Input >> 4) & 7) == UFluxMovement::Commit ||
            FSavedMove_Character::IsImportantMove(LastAckedMove);
    }
    virtual uint8 GetCompressedFlags() const override
    {
        return FSavedMove_Character::GetCompressedFlags() | Input;
    }
    virtual bool CanCombineWith(const FSavedMovePtr& Next, ACharacter* C, float Dt) const override
    {
        return Input == static_cast<const FFluxSavedMove*>(Next.Get())->Input &&
            FSavedMove_Character::CanCombineWith(Next, C, Dt);
    }
    virtual void CombineWith(const FSavedMove_Character* Older, ACharacter* C,
        APlayerController* PC, const FVector& Start) override
    {
        FSavedMove_Character::CombineWith(Older, C, PC, Start);
        // The merged simulation consumes both deltas. Rewind cooldowns with the capsule.
        Before = static_cast<const FFluxSavedMove*>(Older)->Before;
        CastChecked<UFluxMovement>(C->GetCharacterMovement())->Motion = Before;
    }
    virtual void PrepMoveFor(ACharacter* C) override
    {
        FSavedMove_Character::PrepMoveFor(C);
        auto* M = CastChecked<UFluxMovement>(C->GetCharacterMovement());
        M->Motion = Before;
        M->bZoom = bAimed;
    }
};

class FFluxPrediction final : public FNetworkPredictionData_Client_Character
{
public:
    explicit FFluxPrediction(const UFluxMovement& M) : FNetworkPredictionData_Client_Character(M) {}
    virtual FSavedMovePtr AllocateNewMove() override { return FSavedMovePtr(new FFluxSavedMove()); }
};

FNetworkPredictionData_Client* UFluxMovement::GetPredictionData_Client() const
{
    if (!ClientPredictionData)
        const_cast<UFluxMovement*>(this)->ClientPredictionData = new FFluxPrediction(*this);
    return ClientPredictionData;
}

void UFluxMovement::UpdateFromCompressedFlags(uint8 Flags)
{
    Super::UpdateFromCompressedFlags(Flags);
    if ((Flags & FSavedMove_Character::FLAG_JumpPressed) && !bWantsToCrouch && IsCrouching())
        UnCrouch(false);
    bSprint = (Flags & FSavedMove_Character::FLAG_Custom_3) != 0;
    const auto Code = static_cast<EInput>((Flags >> 4) & 7);
    if (Code <= Aim) bZoom = Code == Aim;
    Pending = Code > Aim && Code <= Commit ? Code : Idle;
}

bool UFluxMovement::ClientUpdatePositionAfterServerUpdate()
{
    // New button edges may already have arrived before the correction is replayed.
    TGuardValue<EInput> KeepInput(Pending, Pending);
    TGuardValue<bool> KeepZoom(bZoom, bZoom);
    TGuardValue<bool> KeepSprint(bSprint, bSprint);
    return Super::ClientUpdatePositionAfterServerUpdate();
}

UFluxMovement::UFluxMovement()
{
    SetIsReplicatedByDefault(true);
    GetNavAgentPropertiesRef().bCanCrouch = true;
    SetCrouchedHalfHeight(53);
    SetWalkableFloorAngle(49);
    MaxStepHeight = 45;
    BrakingDecelerationFalling = 280;
}

void UFluxMovement::InitializeComponent()
{
    Super::InitializeComponent();
    MaxWalkSpeed = RunSpeed;
    MaxWalkSpeedCrouched = DuckSpeed;
    JumpZVelocity = JumpSpeed;
    MaxAcceleration = GroundAccel;
    BrakingDecelerationWalking = GroundBrake;
    GroundFriction = Grip;
    AirControl = AirSteering;
    GravityScale = Weight;
}

bool UFluxMovement::IsSprinting() const
{
    return bSprint && !bZoom && !IsCrouching() && CharacterOwner && IsMovingOnGround() &&
        FVector::DotProduct(Velocity, CharacterOwner->GetActorForwardVector()) >= SprintSpeed * .88f;
}

bool UFluxMovement::CanPound() const
{
    return bAllowPound && IsFalling() && !Motion.bPoundUsed && !Motion.bDiving &&
        Motion.AttackLock <= 0 && Motion.ChargeTime <= 0 && Motion.Burst <= 0 &&
        Motion.Windup < PoundHoldLimit;
}

bool UFluxMovement::GetPoundTarget(FVector& Point) const
{
    Point = FVector::ZeroVector;
    if (!CharacterOwner || !UpdatedComponent || !CanPound()) return false;
    // Both peers derive the same destination from view rotation. No position is supplied by a client.
    const FVector Start = UpdatedComponent->GetComponentLocation();
    const FVector Eye = CharacterOwner->GetPawnViewLocation();
    const FVector Dir = CharacterOwner->GetBaseAimRotation().Vector();
    if (Dir.Z >= -.02 || Dir.ContainsNaN()) return false;
    const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
    const float R = Capsule->GetScaledCapsuleRadius();
    const float H = Capsule->GetScaledCapsuleHalfHeight();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FluxPound),false,CharacterOwner);
    // Target the surface beneath players. The actual dive still collides with them.
    for (TActorIterator<ACharacter> It(GetWorld()); It; ++It) Query.AddIgnoredActor(*It);
    FHitResult Floor;
    if (!GetWorld()->LineTraceSingleByChannel(Floor,Eye,Eye+Dir*(PoundRange+H*2),ECC_Pawn,Query)
        || !IsWalkable(Floor) || Floor.bStartPenetrating) return false;
    const FVector End = Floor.ImpactPoint + FVector::UpVector*H;
    if (End.Z > Start.Z-18 || (End-Start).SizeSquared() > FMath::Square(PoundRange)) return false;
    // A legal eye ray is insufficient when the capsule would clip a parapet.
    FHitResult Obstacle;
    if (GetWorld()->SweepSingleByChannel(Obstacle,Start,End,FQuat::Identity,ECC_Pawn,
        FCollisionShape::MakeCapsule(R-1,H-1),Query) &&
        (!IsWalkable(Obstacle) || FVector::Dist2D(Obstacle.Location,End) > R)) return false;
    Point = Floor.ImpactPoint;
    return true;
}

float UFluxMovement::GetMaxSpeed() const
{
    if (IsMovingOnGround() || IsFalling())
    {
        if (Motion.Burst > 0) return BoostSpeed;
        if (Motion.ChargeTime > 0) return ChargeSpeed;
        if (IsSliding()) return SlideSpeed;
        if (bSprint && !bZoom && !IsCrouching() && CharacterOwner &&
            FVector::DotProduct(Acceleration.GetSafeNormal2D(), CharacterOwner->GetActorForwardVector()) > .58)
            return SprintSpeed;
    }
    return Super::GetMaxSpeed();
}

void UFluxMovement::CalcVelocity(float Dt, float Friction, bool bFluid, float Brake)
{
    if (Motion.Burst > 0 || Motion.ChargeTime > 0 || Motion.bDiving) return;
    if (IsSliding() && IsMovingOnGround())
    {
        Velocity *= FMath::Exp(-1.37f * Dt);
        return;
    }
    Super::CalcVelocity(Dt, Friction, bFluid, Brake);
}

void UFluxMovement::UpdateCharacterStateBeforeMovement(float Dt)
{
    const bool bFast = IsSprinting();
    Super::UpdateCharacterStateBeforeMovement(Dt);
    if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy) return;
    const EInput Cmd = Pending;
    Pending = Idle;
    if (!IsMovingOnGround() && !IsFalling()) return;
    if (!IsMovingOnGround() || !IsCrouching()) Motion.SlideTime = 0;
    if (IsMovingOnGround())
    {
        Motion.bHoverUsed = Motion.bPoundUsed = false;
        Motion.Windup = 0;
    }
    if (!bZoom || !IsFalling()) Motion.HoverTime = 0;

    if (Cmd == Dive && CanPound())
    {
        Motion.Windup += Dt;
        Motion.HoverTime = Motion.ReachTime = 0;
        Motion.bHoverUsed = true;
        if (Motion.Windup < PoundHoldLimit)
        {
            GravityScale = 0;
            return;
        }
    }
    if (Motion.Windup > 0)
    {
        FVector Point;
        if (Cmd == Commit && PoundAlpha() >= 1 && GetPoundTarget(Point))
        {
            Motion.bDiving = true;
            Motion.Destination = Point + FVector::UpVector*CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            Motion.AttackLock = AttackCooldown;
            Velocity = (Motion.Destination-UpdatedComponent->GetComponentLocation()).GetSafeNormal()*PoundSpeed;
        }
        // Cancellation and timeout also consume the hover for this jump.
        Motion.Windup = 0;
        Motion.bPoundUsed = true;
    }

    const FVector Forward = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
    if (!Motion.bDiving && Motion.ChargeTime <= 0)
    {
        if (Cmd == Thrust && Motion.BoostLock <= 0)
        {
            FVector Dir = Acceleration.GetSafeNormal2D();
            if (Dir.IsNearlyZero()) Dir = Forward;
            Velocity = Dir * BoostSpeed + FVector::UpVector * FMath::Max(0., Velocity.Z);
            Motion.Burst = BoostDuration;
            Motion.BoostLock = BoostCooldown;
            Motion.SlideTime = Motion.HoverTime = Motion.ReachTime = 0;
        }
        else if (Cmd == Skid && bFast && IsCrouching() && Motion.SlideLock <= 0)
        {
            Motion.Burst = 0;
            Velocity = Velocity.GetSafeNormal2D() * SlideSpeed;
            Motion.SlideTime = SlideDuration;
            Motion.SlideLock = SlideCooldown;
        }
        else if (Cmd == Rush && bFast && bAllowCharge && Motion.AttackLock <= 0)
        {
            Motion.Burst = 0;
            Velocity = Forward * ChargeSpeed;
            Motion.ChargeTime = ChargeDuration;
            Motion.AttackLock = AttackCooldown;
        }
        else if (Cmd == Reach) Motion.ReachTime = ReachBuffer;

        if (Motion.ReachTime > 0 && !IsCrouching()) TryMantle();
        if (bZoom && IsFalling() && !Motion.bHoverUsed && !Motion.bDiving && Motion.Burst <= 0)
        {
            Motion.HoverTime = HoverDuration;
            Motion.bHoverUsed = true;
        }
    }
    if (Motion.HoverTime > 0) Velocity.Z = 0;
    GravityScale = Motion.HoverTime > 0 ? 0.f : Weight;
}

void UFluxMovement::UpdateCharacterStateAfterMovement(float Dt)
{
    Super::UpdateCharacterStateAfterMovement(Dt);
    if (Motion.ChargeTime > 0) CheckCharge();
    for (float* Timer : { &Motion.BoostLock, &Motion.Burst, &Motion.SlideTime, &Motion.SlideLock,
        &Motion.AttackLock, &Motion.ChargeTime, &Motion.HoverTime, &Motion.ReachTime })
        *Timer = FMath::Max(0.f, *Timer - Dt);
    if (Motion.bDiving && !IsFalling()) Motion.bDiving = false;
}

void UFluxMovement::TryMantle()
{
    const FVector Start = UpdatedComponent->GetComponentLocation();
    const auto* Cap = CharacterOwner->GetCapsuleComponent();
    const float H = Cap->GetScaledCapsuleHalfHeight();
    const float R = Cap->GetScaledCapsuleRadius();
    const FVector Up = FVector::UpVector;
    const FVector Feet = Start - H * Up;
    const FVector Probe = Feet + CharacterOwner->GetActorForwardVector().GetSafeNormal2D() * (R * 2 + 32);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FluxReach), false, CharacterOwner);
    FHitResult FloorHit;
    if (!GetWorld()->LineTraceSingleByChannel(FloorHit, Probe + Up * MaxLedge, Probe + Up * MaxStepHeight,
        ECC_Pawn, Query) || FloorHit.bStartPenetrating || !IsWalkable(FloorHit) ||
        Cast<APawn>(FloorHit.GetActor())) return;
    const FVector Target = FloorHit.ImpactPoint + Up * (H + 4);
    const FVector Apex(Start.X, Start.Y, Target.Z);
    const auto Shape = FCollisionShape::MakeCapsule(R - 1, H - 1);
    if (GetWorld()->SweepTestByChannel(Start, Apex, FQuat::Identity, ECC_Pawn, Shape, Query) ||
        GetWorld()->SweepTestByChannel(Apex, Target, FQuat::Identity, ECC_Pawn, Shape, Query)) return;
    Motion.Ledge = Target;
    Motion.ReachTime = Motion.Burst = Motion.HoverTime = 0;
    SetMovementMode(MOVE_Custom, 1);
}

void UFluxMovement::PhysCustom(float Dt, int32 Iterations)
{
    if (CustomMovementMode != 1) { Super::PhysCustom(Dt, Iterations); return; }
    if (CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy) return;
    FVector Offset = Motion.Ledge - UpdatedComponent->GetComponentLocation();
    if (Offset.Z > .5) Offset.X = Offset.Y = 0;
    Velocity = Offset.GetSafeNormal() * MantleSpeed;
    FHitResult Hit;
    SafeMoveUpdatedComponent(Offset.GetClampedToMaxSize(MantleSpeed * Dt),
        UpdatedComponent->GetComponentQuat(), true, Hit);
    if (Hit.bBlockingHit || Motion.Ledge.Equals(UpdatedComponent->GetComponentLocation(), 1))
    {
        Velocity = Hit.bBlockingHit ? FVector::ZeroVector : Velocity.GetSafeNormal2D() * RunSpeed;
        SetMovementMode(MOVE_Falling);
    }
}

void UFluxMovement::CheckCharge()
{
    const FVector P = UpdatedComponent->GetComponentLocation();
    FHitResult Hit;
    if (!GetWorld()->SweepSingleByChannel(Hit, P, P + CharacterOwner->GetActorForwardVector() * 100,
        FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(34),
        FCollisionQueryParams(SCENE_QUERY_STAT(FluxCharge), false, CharacterOwner))) return;
    Motion.ChargeTime = 0;
    Velocity *= .24;
    if (CharacterOwner->HasAuthority() && Cast<ACharacter>(Hit.GetActor()))
        UGameplayStatics::ApplyDamage(Hit.GetActor(), ChargeDamage, CharacterOwner->GetController(),
            CharacterOwner, UDamageType::StaticClass());
}

void UFluxMovement::PhysFalling(float Dt, int32 Iterations)
{
    if (!Motion.bDiving && !IsAimingPound())
    {
        Super::PhysFalling(Dt,Iterations);
        return;
    }
    if (Dt < MIN_TICK_TIME) return;
    FHitResult Hit;
    const FQuat Rotation = UpdatedComponent->GetComponentQuat();
    if (IsAimingPound())
    {
        // Integrate exponential braking analytically for consistent glide at different frame rates.
        const float Decay = FMath::Exp(-14.f*Dt);
        const FVector Delta = Velocity*((1-Decay)/14.f);
        Velocity *= Decay;
        SafeMoveUpdatedComponent(Delta,Rotation,true,Hit);
        if (Hit.IsValidBlockingHit())
        {
            if (IsWalkable(Hit) && Delta.Z<=0)
                ProcessLanded(Hit,Dt*(1-Hit.Time),Iterations+1);
            else Velocity=FVector::VectorPlaneProject(Velocity,Hit.Normal);
        }
        return;
    }
    const FVector Travel = Motion.Destination-UpdatedComponent->GetComponentLocation();
    const float Step = FMath::Max(100.f,PoundSpeed)*Dt;
    Velocity = Travel.GetSafeNormal()*PoundSpeed;
    SafeMoveUpdatedComponent(Travel.GetClampedToMaxSize(Step),Rotation,true,Hit);
    if (!Hit.bBlockingHit && Travel.Size() > Step) return;
    if (!Hit.bBlockingHit)
        SafeMoveUpdatedComponent(-FVector::UpVector*6,Rotation,true,Hit);
    if (Hit.IsValidBlockingHit() && IsWalkable(Hit) && !Cast<APawn>(Hit.GetActor()))
    {
        ProcessLanded(Hit,0,Iterations+1);
        return;
    }
    // A player may intercept a dive. Strike the actual contact point, never the far side of cover.
    if (Hit.IsValidBlockingHit() && Cast<ACharacter>(Hit.GetActor()) && CharacterOwner->HasAuthority())
        PoundImpact(Hit.ImpactPoint,Cast<ACharacter>(Hit.GetActor()));
    Velocity = FVector(0,0,-380);
    Motion.bDiving = false;
}

void UFluxMovement::PoundImpact(const FVector& Point,ACharacter* Direct)
{
    PoundEffect(Point);
    const FVector Origin = Point+FVector::UpVector*32;
    for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
    {
        ACharacter* Target = *It;
        if (Target == CharacterOwner || !Target->GetController()) continue;
        const FVector Center = Target->GetActorLocation();
        const float H = Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        FVector Closest = Center;
        Closest.Z = FMath::Clamp(Origin.Z,Center.Z-H+32.,Center.Z+H-32.);
        const float Distance = FVector::Dist(Origin,Closest);
        if (Target!=Direct && Distance >= PoundRadius) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FluxPoundCover),false,CharacterOwner);
        Query.AddIgnoredActor(Target);
        if (Target!=Direct && GetWorld()->LineTraceTestByChannel(Origin,Closest,ECC_Visibility,Query)) continue;
        const float Scale = FMath::Clamp((PoundRadius-Distance)/FMath::Max(1.f,PoundRadius*.69f),0.f,1.f);
        const AVanguard* Victim = Cast<AVanguard>(Target);
        const float Before = Victim ? Victim->Shield : 0;
        // Direct is only provided by the authority's swept capsule, never by a client.
        const float Damage = Target==Direct && Victim ? FMath::Max(PoundDamage,Victim->HP+Before+1.f) : Scale*PoundDamage;
        const float Applied = UGameplayStatics::ApplyDamage(Target,Damage,CharacterOwner->GetController(),
            CharacterOwner,UDamageType::StaticClass());
        if (Applied > 0)
            if (UFluxCombat* Source = CharacterOwner->FindComponentByClass<UFluxCombat>())
                Source->ConfirmHit(false,Before>0 && Applied>=Before,!IsValid(Target) || (Victim && Victim->HP<=0));
    }
}

void UFluxMovement::PoundEffect_Implementation(FVector_NetQuantize Point)
{
    if (!CharacterOwner || GetNetMode()==NM_DedicatedServer) return;
    SignalAudio::Play(CharacterOwner,SignalAudio::Blast);
    const FVector Start = FVector(Point)+FVector::UpVector*9;
    auto Flash = [&](FVector From,FVector To,bool Blast,float Width)
    {
        if (auto* Pulse=GetWorld()->SpawnActor<AFluxPulse>(From,FRotator::ZeroRotator))
            Pulse->Light(To,Blast,false,Width);
    };
    Flash(Start,Start,true,PoundRadius*.42f);
    for (int32 I=0; I<10; ++I)
    {
        const FVector Dir=FRotator(0,I*36,0).Vector();
        Flash(Start+Dir*24,Start+Dir*PoundRadius+FVector::UpVector*(I%2 ? 26 : 4),false,4);
    }
}

void UFluxMovement::ProcessLanded(const FHitResult& Hit, float Remaining, int32 Iterations)
{
    if (Motion.bDiving)
    {
        Velocity = FVector::ZeroVector;
        if (CharacterOwner->HasAuthority()) PoundImpact(Hit.ImpactPoint);
    }
    Motion.Windup = Motion.HoverTime = 0;
    GravityScale = Weight;
    Motion.bDiving = false;
    Super::ProcessLanded(Hit, Remaining, Iterations);
}
