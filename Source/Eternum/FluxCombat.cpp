#include "FluxCombat.h"
#include "FluxRules.h"
#include "FluxWeaponData.h"
#include "SignalAudio.h"
#include "FluxMovement.h"
#include "Engine/SkeletalMesh.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Slayer.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#endif

extern int32 FamilyFor(int32 Id);

namespace Flux
{
    struct FSpec
    {
        const TCHAR* Name;
        int32 Capacity, Stock;
        float Damage, Cycle, Reload, Range;
        bool Precision, Auto;
        float Speed = 0;
        float Kick=1, Friction=.2f;
        int32 Burst=1, Pellets=1;
        float PelletCone=0;
        float Spread=0, Bloom=0, MaxSpread=0;
        float FalloffSlope=.52f, MinScale=.25f;
    };
    // Defaults only. A weapon data table, then [Eternum.WeaponN] ini keys, override them.
    FSpec Kit[] = {
        {TEXT("VECTOR / 03"),36,108,12.5f,.405f,1.55f,5500,true,false,0,.62f,.24f,3},
        {TEXT("IRIS"),12,48,25,.232f,1.1f,3300,true,false,0,.76f,.235f},
        {TEXT("CIRRUS"),40,120,13,.081f,1.65f,2200,false,true,0,.48f,.19f,1,1,0,.4f,.15f,1.8f},
        {TEXT("ZENITH"),4,4,155,1.1f,2.3f,18000,true,false,0,1.65f,.12f},
        {TEXT("FAULT"),6,12,26,.86f,1.95f,550,false,false,0,1.34f,.08f,1,11,.105f},
        {TEXT("QUASAR"),2,2,280,1.15f,2.35f,0,false,false,2850,1.53f,0},
        {TEXT("CIPHER"),15,45,37,.36f,1.5f,7000,true,false,0,.94f,.18f},
        {TEXT("DRIFT"),48,144,10,.051f,1.45f,1450,false,true,0,.39f,.17f,1,1,0,.8f,.12f,2.5f},
        {TEXT("CORONA"),100,0,17,.096f,0,2700,false,true,0,.42f,.18f,1,1,0,.3f,.05f,1.2f},
        {TEXT("ARC"),8,0,240,.78f,0,260,false,false,0,.73f,0},
        {TEXT("NEBULA"),6,6,255,.63f,2,0,false,false,2030,1.14f,0}
    };
    float BurstGap = .064f;
    int32 MaxGrenades = 2;
    float MeleeDamage=110, BackDamage=450, MeleeRange=175, MeleeCooldown=.72f;
    float GrenadeDamage=235, GrenadeRadius=490, GrenadeSpeed=1650, GrenadeFuse=1.85f, GrenadeCooldown=.46f;
    float DropLifetime=30, PickupRange=185, SpreadRecovery=4;

    void Apply(FSpec& K,const FFluxWeaponRow& R)
    {
        K.Capacity=R.Capacity; K.Stock=R.Stock; K.Damage=R.Damage; K.Cycle=R.Cycle;
        K.Reload=R.Reload; K.Range=R.Range; K.Precision=R.Precision; K.Auto=R.Auto;
        K.Speed=R.Speed; K.Kick=R.Recoil; K.Friction=R.Friction; K.Burst=R.Burst;
        K.Pellets=R.Pellets; K.PelletCone=R.PelletCone; K.Spread=R.Spread; K.Bloom=R.Bloom;
        K.MaxSpread=R.MaxSpread; K.FalloffSlope=R.FalloffSlope; K.MinScale=R.MinDamageScale;
    }

    void ReadFloat(const TCHAR* Group,const TCHAR* Key,float& Value,float Min,float Max)
    {
        float V;
        if (GConfig->GetFloat(Group,Key,V,GGameIni) && FMath::IsFinite(V))
            Value=FMath::Clamp(V,Min,Max);
    }

    // One weapon: its table row if there is one, then ini keys, then sanity limits.
    void LoadSpec(FSpec& K,int32 Index,const UDataTable* Table)
    {
        if (Table)
            if (const FFluxWeaponRow* Row=Table->FindRow<FFluxWeaponRow>(
                FName(*FString::Printf(TEXT("Weapon%d"),Index)),TEXT("Flux"),false))
                Apply(K,*Row);
        const FString Group=FString::Printf(TEXT("Eternum.Weapon%d"),Index);
        auto Read=[&](const TCHAR* Key,float& Value,float Min,float Max){ ReadFloat(*Group,Key,Value,Min,Max); };
        Read(TEXT("Damage"),K.Damage,1,1000);
        Read(TEXT("Cycle"),K.Cycle,.04f,8);
        Read(TEXT("Reload"),K.Reload,.05f,12);
        if (K.Range>0) Read(TEXT("Range"),K.Range,100,40000);
        if (K.Speed>0) Read(TEXT("Speed"),K.Speed,200,15000);
        Read(TEXT("Recoil"),K.Kick,0,3);
        Read(TEXT("Friction"),K.Friction,0,.3f);
        int32 N;
        if (GConfig->GetInt(*Group,TEXT("Capacity"),N,GGameIni)) K.Capacity=N;
        if (GConfig->GetInt(*Group,TEXT("Stock"),N,GGameIni)) K.Stock=N;
        // Table rows are not trusted to be sane either.
        K.Capacity=FMath::Clamp(K.Capacity,1,500);
        K.Stock=FMath::Clamp(K.Stock,0,5000);
        K.Burst=FMath::Clamp(K.Burst,1,10);
        K.Pellets=FMath::Clamp(K.Pellets,1,32);
        K.Cycle=FMath::Max3(K.Cycle,.04f,K.Burst>1 ? BurstGap*K.Burst : 0.f);
    }

    void ReadBalance()
    {
        // Called on the game thread before the first player starts.
        static bool bLoaded=false;
        if (bLoaded) return;
        bLoaded=true;
        const TCHAR* Shared=TEXT("Eternum.Combat");
        const UDataTable* Table=nullptr;
        FString Path;
        if (GConfig->GetString(Shared,TEXT("WeaponTable"),Path,GGameIni) && !Path.IsEmpty())
            Table=LoadObject<UDataTable>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
        ReadFloat(Shared,TEXT("MeleeDamage"),MeleeDamage,0,1000);
        ReadFloat(Shared,TEXT("BackDamage"),BackDamage,0,1000);
        ReadFloat(Shared,TEXT("MeleeRange"),MeleeRange,50,400);
        ReadFloat(Shared,TEXT("MeleeCooldown"),MeleeCooldown,.1f,5);
        ReadFloat(Shared,TEXT("GrenadeDamage"),GrenadeDamage,0,1000);
        ReadFloat(Shared,TEXT("GrenadeRadius"),GrenadeRadius,50,2000);
        ReadFloat(Shared,TEXT("GrenadeSpeed"),GrenadeSpeed,200,5000);
        ReadFloat(Shared,TEXT("GrenadeFuse"),GrenadeFuse,.2f,10);
        ReadFloat(Shared,TEXT("GrenadeCooldown"),GrenadeCooldown,.1f,5);
        ReadFloat(Shared,TEXT("DropLifetime"),DropLifetime,1,600);
        ReadFloat(Shared,TEXT("PickupRange"),PickupRange,50,500);
        ReadFloat(Shared,TEXT("SpreadRecovery"),SpreadRecovery,0,60);
        ReadFloat(TEXT("Eternum.Weapon0"),TEXT("BurstGap"),BurstGap,.02f,.3f);
        for (int32 i=0;i<int32(UE_ARRAY_COUNT(Kit));++i) LoadSpec(Kit[i],i,Table);
        GConfig->GetInt(Shared,TEXT("Grenades"),MaxGrenades,GGameIni);
        MaxGrenades=FMath::Clamp(MaxGrenades,0,8);
    }
    enum EInput : uint8 { Press, Release, Refill, Switch, Strike, Frag, Stick, SlotOne, SlotTwo };
    float RewindBudget(float RTT) { return FMath::Clamp(RTT,0.f,140.f); }

    constexpr float Buffer=.095f;
    // A quick tap can be released before the slide returns. Only one tap can
    // wait, and the authoritative Ready time still gates every actual shot.
    bool CanQueue(float Wait, bool bOccupied, bool bIrisTap=false)
    {
        return !bOccupied && Wait>=0.f && Wait<=(bIrisTap ? .115f : Buffer);
    }
    float Falloff(float Distance,float Range,float Slope=.52f,float MinScale=.25f)
    {
        return 1.f-FMath::Clamp((Distance/Range-1)*Slope,0.f,1.f-MinScale);
    }
    float Charge(float Age) { return FMath::Clamp(.33f+Age*.74f,.33f,1.f); }
    bool PoundBusy(ACharacter* Pawn)
    {
        const UFluxMovement* Move=Cast<UFluxMovement>(Pawn->GetCharacterMovement());
        return Move && (Move->IsAimingPound() || Move->IsDiving());
    }

    // Snapshot shields before ApplyDamage, which can destroy the pawn immediately.
    void Deal(ACharacter* Target,float Amount,AController* Credit,AActor* Cause,UFluxCombat* Source,bool bHead=false)
    {
        const AVanguard* Victim=Cast<AVanguard>(Target);
        const float Before=Victim ? Victim->Shield : 0;
        const float Applied=UGameplayStatics::ApplyDamage(Target,Amount,Credit,Cause,
            bHead ? UFluxHeadDamage::StaticClass() : UDamageType::StaticClass());
        if (Applied>0 && IsValid(Source) && Source->GetOwner()!=Target && IsValid(Source->GetOwner()))
            Source->ConfirmHit(bHead,Before>0 && Applied>=Before,!IsValid(Target) || (Victim && Victim->HP<=0));
    }

    using FluxRules::Intersect;
}

UFluxCombat::UFluxCombat()
{
    PrimaryComponentTick.bCanEverTick = true;
    SetIsReplicatedByDefault(true);
}

void UFluxCombat::BeginPlay()
{
    Super::BeginPlay();
    Flux::ReadBalance();
    if (!GetOwner()->HasAuthority()) return;
    Ammo=Flux::Kit[WeaponId].Capacity;
    Reserve=Flux::Kit[WeaponId].Stock;
    OtherAmmo=Flux::Kit[OtherId].Capacity;
    OtherReserve=Flux::Kit[OtherId].Stock;
    Grenades=Flux::MaxGrenades;
}

void UFluxCombat::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UFluxCombat, WeaponId);
    DOREPLIFETIME_CONDITION(UFluxCombat, ActiveSlot, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFluxCombat, OtherId, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFluxCombat, OtherAmmo, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFluxCombat, OtherReserve, COND_OwnerOnly);
    DOREPLIFETIME(UFluxCombat, bReloading);
    DOREPLIFETIME_CONDITION(UFluxCombat, ReloadEnd, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFluxCombat, Ammo, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFluxCombat, Reserve, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFluxCombat, Grenades, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFluxCombat, RejectedInputs, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFluxCombat, RewindMs, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(UFluxCombat, ServerHz, COND_OwnerOnly);
}

void UFluxCombat::UpdateAim()
{
    const ACharacter* Pawn=CastChecked<ACharacter>(GetOwner());
    const ARoster* Self=Pawn->GetPlayerState<ARoster>();
    EFluxAim Found=EFluxAim::None;
    if (Self)
    {
        const FVector Eye=Pawn->GetPawnViewLocation();
        const FVector Aim=Pawn->GetControlRotation().Vector();
        double Nearest=20000.;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ReticleAim),false,Pawn);
        for (TActorIterator<AVanguard> It(GetWorld());It;++It) Query.AddIgnoredActor(*It);
        // Geometry is traced first, so nothing behind it can be reported.
        FHitResult Wall;
        if (GetWorld()->LineTraceSingleByChannel(Wall,Eye,Eye+Aim*Nearest,ECC_Visibility,Query))
            Nearest=Wall.Distance;
        for (TActorIterator<AVanguard> It(GetWorld());It;++It)
        {
            if (*It==Pawn || It->HP<=0 || It->IsHidden()) continue;
            const ARoster* Other=It->GetPlayerState<ARoster>();
            if (!Other) continue;
            bool bHead=false;
            if (FluxRules::TraceBody(Eye,Aim,It->GetActorLocation(),
                It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),Nearest,bHead))
                Found=Other->Team==Self->Team ? EFluxAim::Friendly : bHead ? EFluxAim::EnemyHead : EFluxAim::Enemy;
        }
    }
    if (Found!=AimState)
    {
        AimState=Found;
        OnAimChanged.Broadcast(Found);
    }
}

FString UFluxCombat::WeaponLabel() const { return Flux::Kit[WeaponId].Name; }
FString UFluxCombat::OtherLabel() const { return Flux::Kit[OtherId].Name; }
void UFluxCombat::OnRep_WeaponId()
{
    LocalCharge=-100;
    // Let the server confirm any tap during the draw instead of playing
    // a local flash for a shot which may still be blocked.
    PredictedReady=GetWorld()->GetTimeSeconds()+.22f;
}
int32 UFluxCombat::Capacity() const { return Flux::Kit[WeaponId].Capacity; }
float UFluxCombat::ChargeAlpha() const
{
    return WeaponId==10 && LocalCharge>=0 ? Flux::Charge(GetWorld()->GetTimeSeconds()-LocalCharge) : 0;
}
float UFluxCombat::ReloadDuration() const { return FMath::Max(.05f,Flux::Kit[WeaponId].Reload); }
float UFluxCombat::ReloadAlpha() const
{
    const AGameStateBase* Round=GetWorld()->GetGameState();
    if (!Round || !bReloading) return 0;
    return FMath::Clamp(1.f-(ReloadEnd-Round->GetServerWorldTimeSeconds())/ReloadDuration(),0.f,1.f);
}
float UFluxCombat::RecoilScale() const { return Flux::Kit[WeaponId].Kick; }
float UFluxCombat::StickFriction() const
{
    const auto& K=Flux::Kit[WeaponId];
    const ACharacter* Pawn=Cast<ACharacter>(GetOwner());
    if (!Pawn || !Pawn->IsLocallyControlled() || K.Friction<=0) return 1;
    const ARoster* Self=Pawn->GetPlayerState<ARoster>();
    if (!Self) return 1;
    const FVector Eye=Pawn->GetPawnViewLocation();
    const FVector Aim=Pawn->GetBaseAimRotation().Vector();
    float Strength=0;
    for (TActorIterator<AVanguard> It(GetWorld());It;++It)
    {
        const ARoster* Other=It->GetPlayerState<ARoster>();
        if (!Other || Other->Team==Self->Team || It->HP<=0 || It->IsHidden()) continue;
        const FVector Target=It->GetActorLocation()+FVector(0,0,26);
        const FVector Offset=Target-Eye;
        const double Along=Offset|Aim;
        if (Along<90 || Along>K.Range) continue;
        const float Normalized=float((Offset-Along*Aim).Size()/(54+Along*.015));
        if (Normalized>=1) continue;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FluxFriction),false,Pawn);
        Query.AddIgnoredActor(*It);
        if (!GetWorld()->LineTraceTestByChannel(Eye,Target,ECC_Visibility,Query))
            Strength=FMath::Max(Strength,1-Normalized*Normalized);
    }
    return 1-FMath::Min(K.Friction,.12f)*Strength;
}
void UFluxCombat::StartFire() { Input(Flux::Press); }
void UFluxCombat::StopFire() { Input(Flux::Release); }
void UFluxCombat::Reload() { Input(Flux::Refill); }
void UFluxCombat::Swap() { Input(Flux::Switch); }
void UFluxCombat::SelectSlot(int32 Slot)
{
    // Explicit selections are idempotent even with stale client inventory.
    if (Slot==1 || Slot==2) Input(Slot==1 ? Flux::SlotOne : Flux::SlotTwo);
}
void UFluxCombat::Melee() { Input(Flux::Strike); }
void UFluxCombat::Grenade() { Input(Flux::Frag); }
void UFluxCombat::Sticky() { Input(Flux::Stick); }

void UFluxCombat::Input(uint8 Op)
{
    if (Op==Flux::Press && Flux::PoundBusy(CastChecked<ACharacter>(GetOwner()))) return;
    const float Now=GetWorld()->GetTimeSeconds();
    if (Op==Flux::Release) LocalCharge=-100;
    if (Op==Flux::Press && Ammo && !bReloading && WeaponId==10) LocalCharge=Now;
    if (Op==Flux::Press && Ammo && !bReloading && WeaponId!=10 && Now>=PredictedReady)
    {
        ++PredictedShots;
        PredictedReady=Now+Flux::Kit[WeaponId].Cycle;
        if (!GetOwner()->HasAuthority())
        {
            if (Predictions.Num()>=16) Predictions.RemoveAt(0);
            Predictions.Add(Sequence+1);
            ShowFlash();
        }
    }
    Command(Op, ++Sequence, CastChecked<ACharacter>(GetOwner())->GetBaseAimRotation().Vector());
}

void UFluxCombat::ExchangeSlots()
{
    ::Swap(WeaponId,OtherId);
    ::Swap(Ammo,OtherAmmo);
    ::Swap(Reserve,OtherReserve);
    ActiveSlot=3-ActiveSlot;
}

void UFluxCombat::Equip(int32 Id,int32 Clip,int32 Stock)
{
    WeaponId=Id;
    Ammo=Clip;
    Reserve=Stock;
    Bloom=0;
}

void UFluxCombat::ReplaceEquipped(int32 Id)
{
    Equip(Id,Flux::Kit[Id].Capacity,Flux::Kit[Id].Stock);
}

bool UFluxCombat::CanExchange() const
{
    return !((!bReloading && GetWorld()->GetTimeSeconds()<Ready) || BurstLeft || Queued==Flux::Switch);
}

// The weapon being replaced stays in the arena, so no ammunition is lost.
bool UFluxCombat::DrawNew(int32 Id,int32 Clip,int32 Stock)
{
    // Nothing changes unless the old weapon is safely stored first.
    if (!DropCarried()) return false;
    Queued=255;
    Equip(Id,Clip,Stock);
    OnRep_WeaponId();
    bHeld=bReloading=false;
    BurstLeft=0;
    PredictedReady=DrawEnd=Ready=GetWorld()->GetTimeSeconds()+.24f;
    GetOwner()->ForceNetUpdate();
    Gesture(Flux::Switch);
    return true;
}

bool UFluxCombat::Pickup(int32 Id)
{
    if (!GetOwner()->HasAuthority() || Id<0 || Id>12) return false;
    if (Id==11)
    {
        if (Grenades>=Flux::MaxGrenades) return false;
        ++Grenades;
        return true;
    }
    if (Id==12) Id=WeaponId;
    const Flux::FSpec& K = Flux::Kit[Id];
    if (Id==WeaponId || Id==OtherId)
    {
        int32& Value = Id==WeaponId ? (K.Stock ? Reserve : Ammo) : (K.Stock ? OtherReserve : OtherAmmo);
        const int32 Max = K.Stock ? K.Stock : K.Capacity;
        if (Value>=Max) return false;
        Value=Max;
        return true;
    }
    return CanExchange() && DrawNew(Id,K.Capacity,K.Stock);
}

bool UFluxCombat::DropCarried()
{
    AVanguard* Pawn=Cast<AVanguard>(GetOwner());
    if (!Pawn || !Pawn->HasAuthority()) return false;
    // An empty weapon holds nothing which could be lost.
    if (Ammo+Reserve<=0) return true;
    FVector Point=Pawn->GetActorLocation();
    // A drop down here could never be recovered.
    if (Point.Z<-800) return false;
    FHitResult Floor;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FluxDrop),false,Pawn);
    if (GetWorld()->LineTraceSingleByChannel(Floor,Point,Point-FVector(0,0,600),ECC_Visibility,Query))
        Point=Floor.Location+FVector(0,0,12);
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    // Lets a player who leaves take their drops with them.
    Params.Owner=Pawn->GetPlayerState();
    AFluxDrop* Drop=GetWorld()->SpawnActor<AFluxDrop>(Point,FRotator(0,Pawn->GetActorRotation().Yaw,90),Params);
    if (!Drop) return false;
    Drop->WeaponId=WeaponId;
    Drop->Ammo=Ammo;
    Drop->Reserve=Reserve;
    const int32 Family=FamilyFor(WeaponId);
    if (Pawn->Arsenal.IsValidIndex(Family)) Drop->Look=Pawn->Arsenal[Family];
    Drop->OnRep_Look();
    Drop->SetLifeSpan(Flux::DropLifetime);
    return true;
}

// Range and line of sight, shared by the pickup prompt and the server.
bool UFluxCombat::CanReach(const AFluxDrop& Drop) const
{
    const FVector Here=GetOwner()->GetActorLocation();
    if (Drop.IsActorBeingDestroyed() || Drop.WeaponId<0 || Drop.WeaponId>10 ||
        FVector::Dist(Here,Drop.GetActorLocation())>Flux::PickupRange) return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FluxPickup),false,GetOwner());
    return !GetWorld()->LineTraceTestByChannel(Here,Drop.GetActorLocation(),ECC_Visibility,Query);
}

bool UFluxCombat::DropInReach() const
{
    for (TActorIterator<AFluxDrop> It(GetWorld());It;++It)
    {
        if (!CanReach(**It)) continue;
        const int32 Id=It->WeaponId;
        if (Id!=WeaponId && Id!=OtherId) return true;
        // A carried weapon is only worth a prompt while there is room for its ammunition.
        const Flux::FSpec& K=Flux::Kit[Id];
        if (K.Stock ? (Id==WeaponId ? Reserve : OtherReserve)<K.Stock : (Id==WeaponId ? Ammo : OtherAmmo)<K.Capacity)
            return true;
    }
    return false;
}

bool UFluxCombat::CollectDrop()
{
    if (!GetOwner()->HasAuthority()) return false;
    const FVector Here=GetOwner()->GetActorLocation();
    AFluxDrop* Nearest=nullptr;
    double Best=Flux::PickupRange;
    for (TActorIterator<AFluxDrop> It(GetWorld());It;++It)
    {
        AFluxDrop* Drop=*It;
        if (!CanReach(*Drop)) continue;
        const double Distance=FVector::Dist(Here,Drop->GetActorLocation());
        const int32 Id=Drop->WeaponId;
        if (Id==WeaponId || Id==OtherId)
        {
            const Flux::FSpec& K=Flux::Kit[Id];
            int32& Clip=Id==WeaponId ? Ammo : OtherAmmo;
            int32& Stock=Id==WeaponId ? Reserve : OtherReserve;
            const int32 Moved=K.Stock
                ? FluxRules::TransferAmmo(Stock,K.Stock,Drop->Reserve)+FluxRules::TransferAmmo(Stock,K.Stock,Drop->Ammo)
                : FluxRules::TransferAmmo(Clip,K.Capacity,Drop->Ammo);
            if (!Moved) continue;
            if (Drop->Ammo+Drop->Reserve<=0) Drop->Destroy();
            else Drop->ForceNetUpdate();
            GetOwner()->ForceNetUpdate();
            return true;
        }
        if (Distance<=Best) { Best=Distance; Nearest=Drop; }
    }
    if (!Nearest || !CanExchange()) return false;
    const int32 Id=Nearest->WeaponId, Clip=Nearest->Ammo, Stock=Nearest->Reserve;
    // The incoming weapon stays in the arena unless the exchange succeeds.
    if (!DrawNew(Id,Clip,Stock)) return false;
    Nearest->Destroy();
    return true;
}

// Runs everywhere. The body lingers briefly so this arrives before the actor is
// destroyed, but it must already look and collide as if it were gone.
void UFluxCombat::Eliminated_Implementation()
{
    ACharacter* Pawn=CastChecked<ACharacter>(GetOwner());
    Pawn->SetActorHiddenInGame(true);
    Pawn->SetActorEnableCollision(false);
    Pawn->GetCharacterMovement()->StopMovementImmediately();
    Pawn->GetCharacterMovement()->DisableMovement();
    OnEliminated.Broadcast();
}

AFluxDrop::AFluxDrop()
{
    bReplicates=true;
    Mesh=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Weapon"));
    SetRootComponent(Mesh);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
}

void AFluxDrop::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AFluxDrop, WeaponId);
    DOREPLIFETIME(AFluxDrop, Ammo);
    DOREPLIFETIME(AFluxDrop, Reserve);
    DOREPLIFETIME(AFluxDrop, Look);
}

void AFluxDrop::OnRep_Look() { Mesh->SetSkeletalMesh(Look); }
void UFluxCombat::Command_Implementation(uint8 Op, uint32 Number, FVector_NetQuantizeNormal Direction)
{
    using namespace Flux;
    ACharacter* Pawn = CastChecked<ACharacter>(GetOwner());
    if (Number!=Accepted+1) { ++RejectedInputs; return; }
    Accepted=Number;
    if (!Pawn->GetController()) { ++RejectedInputs; return; }
    const float Now=GetWorld()->GetTimeSeconds();
    const ARoundState* Game=GetWorld()->GetGameState<ARoundState>();
    if (!Game || !Game->Live() || PoundBusy(Pawn)) { bHeld=false; Queued=255; BurstLeft=0; return; }
    const FVector Control=Pawn->GetBaseAimRotation().Vector();
    const FVector Aim=Direction.GetSafeNormal();
    if (Op==Switch || Op==SlotOne || Op==SlotTwo)
    {
        // Wheel detents in one draw gesture must not swap straight back.
        // A direct number key can always change or retract a pending request.
        if (Op==Switch && (Queued==Switch || Now<DrawEnd)) return;
        if ((Op==SlotOne && ActiveSlot==1) || (Op==SlotTwo && ActiveSlot==2))
        {
            if (Queued==Switch) Queued=255;
            return;
        }
        bHeld=bReleased=false;
        LocalCharge=-100;
        Queued=255;
        // Cancel an unfinished reload without transferring reserve ammo.
        // Finish committed shots and preserve all attack cooldowns.
        if (bReloading) { bReloading=false; Ready=Now; }
        if (BurstLeft || Now<Ready) Queued=Switch;
        else ExecuteInput(Switch,Control);
        return;
    }
    if (Op==Release)
    {
        if (Queued==Press) bReleased=true;
        const bool bCharged=bHeld && WeaponId==10;
        bHeld=false;
        if (bCharged && Ammo && Now>=Ready) Shoot(Control);
        return;
    }
    if (Op>Stick || (Op==Press && (bHeld || Aim.ContainsNaN() || (Control|Aim)<.94))) { ++RejectedInputs; return; }
    if (BurstLeft || Queued!=255) { ++RejectedInputs; return; }
    if (Now<Ready || bReloading)
    {
        const bool bIrisTap=WeaponId==1 && Op==Press;
        if (!CanQueue(FMath::Max(0.f,Ready-Now),false,bIrisTap) || (WeaponId==10 && Op==Press))
        { ++RejectedInputs; return; }
        Queued=Op;
        Trigger=Number;
        bReleased=false;
        bHeld=false;
        return;
    }
    Trigger=Number;
    ExecuteInput(Op,Aim);
}

void UFluxCombat::ExecuteInput(uint8 Op,FVector Aim)
{
    using namespace Flux;
    const FVector Control=CastChecked<ACharacter>(GetOwner())->GetBaseAimRotation().Vector();
    const float Now=GetWorld()->GetTimeSeconds();
    const FSpec& K=Kit[WeaponId];
    bHeld=false;
    switch(Op)
    {
    case Press:
        if (Aim.ContainsNaN() || (Control | Aim)<.94 || !Ammo) { ++RejectedInputs; return; }
        bHeld=true;
        BurstStart=ChargeStart=Now;
        if (WeaponId==10) return;
        BurstLeft=FMath::Min(K.Burst, Ammo);
        bFirst=true;
        Shoot(Aim);
        break;
    case Refill:
        if (Ammo<K.Capacity && Reserve)
        {
            bReloading=true;
            ReloadEnd=Ready=Now+K.Reload;
            Gesture(Refill);
        }
        break;
    case Switch:
        ExchangeSlots();
        OnRep_WeaponId();
        PredictedReady=DrawEnd=Ready=Now+.22f;
        GetOwner()->ForceNetUpdate();
        Gesture(Switch);
        break;
    case Strike:
        Ready=Now+MeleeCooldown;
        Gesture(Strike);
        Swing(false);
        break;
    case Frag:
    case Stick:
        if (Grenades)
        {
            --Grenades;
            Gesture(Op);
            Ready=Now+GrenadeCooldown;
            Launch((Control+FVector(0,0,.16)).GetSafeNormal(),GrenadeSpeed,GrenadeDamage,GrenadeRadius,true,Op==Stick);
        }
        break;
    default: ++RejectedInputs;
    }
}

void UFluxCombat::TickComponent(float Dt, ELevelTick Kind, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt,Kind,Fn);
    ACharacter* Pawn=CastChecked<ACharacter>(GetOwner());
    if (Flux::PoundBusy(Pawn))
    {
        LocalCharge=-100;
        bHeld=false;
        Queued=255;
        BurstLeft=0;
    }
    if (Pawn->IsLocallyControlled() && Pawn->IsPlayerControlled()) UpdateAim();
    if (!GetOwner()->HasAuthority()) return;
    TickWindow+=Dt;
    ++TickCount;
    if (TickWindow>=1)
    {
        ServerHz=FMath::RoundToInt(TickCount/TickWindow);
        TickWindow=0;
        TickCount=0;
    }
    const float Now=GetWorld()->GetTimeSeconds();
    History.Add(FPose{Pawn->GetActorLocation(),Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),Now});
    while (History.Num()>2 && History[1].Time<Now-.18f) History.RemoveAt(0,1,EAllowShrinking::No);
    if (!Pawn->GetController() || Now<Ready) return;
    const Flux::FSpec& K=Flux::Kit[WeaponId];
    if (bReloading)
    {
        const int32 Count=FluxRules::ReloadCount(Ammo,K.Capacity,Reserve);
        Ammo+=Count;
        Reserve-=Count;
        bReloading=false;
    }
    const ARoundState* Game=GetWorld()->GetGameState<ARoundState>();
    if (!Game || !Game->Live()) { bHeld=false; Queued=255; BurstLeft=0; return; }
    if (Queued!=255 && !BurstLeft)
    {
        const uint8 Next=Queued;
        Queued=255;
        ExecuteInput(Next,Pawn->GetBaseAimRotation().Vector());
        if (bReleased) bHeld=false;
        return;
    }
    if (Ammo && (BurstLeft || (bHeld && K.Auto))) Shoot(Pawn->GetBaseAimRotation().Vector());
}

UFluxCombat::FPose UFluxCombat::At(float T) const
{
    for (int32 i=1;i<History.Num();++i)
    {
        const FPose& A=History[i-1];
        const FPose& B=History[i];
        if (T<=B.Time)
        {
            const float W=FMath::Clamp((T-A.Time)/FMath::Max(.0001f,B.Time-A.Time),0.f,1.f);
            return {FMath::Lerp(A.Center,B.Center,W),FMath::Lerp(A.Height,B.Height,W),T};
        }
    }
    return History.Last();
}

void UFluxCombat::Shoot(FVector Aim)
{
    using namespace Flux;
    ACharacter* Pawn=CastChecked<ACharacter>(GetOwner());
    const float Now=GetWorld()->GetTimeSeconds();
    const FSpec& K=Kit[WeaponId];
    --Ammo;
    BurstLeft=FMath::Max(0,BurstLeft-1);
    const float Due=Ready;
    Ready=FluxRules::NextShot(Now,Due,K.Cycle,K.Burst,BurstLeft,BurstGap,BurstStart,K.Auto,bFirst);
    const uint32 bPredict=bFirst ? Trigger : 0;
    bFirst=false;
    const FVector Eye=Pawn->GetPawnViewLocation();
    if (WeaponId==9)
    {
        Gesture(Strike);
        Swing(true);
        TraceFX(Eye,Eye+Aim*180,bPredict);
        return;
    }
    if (K.Speed>0)
    {
        const float Power=WeaponId==10 ? Charge(Now-ChargeStart) : 1.f;
        Launch(Aim,K.Speed,K.Damage*Power,525*Power,false,false);
        TraceFX(Eye,Eye+Aim*75,bPredict);
        return;
    }
    // Use only server-observed ping. No client time or target ID crosses the RPC.
    const APlayerState* State=Pawn->GetPlayerState();
    RewindMs=State ? RewindBudget(State->GetPingInMilliseconds()) : 0;
    const float Sample=Now-RewindMs*.001f;
    struct FTarget { ACharacter* Actor; FPose Pose; };
    TArray<FTarget,TInlineAllocator<8>> Targets;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FluxShot),false,Pawn);
    for (TActorIterator<ACharacter> It(GetWorld());It;++It)
    {
        if (*It==Pawn) continue;
        Query.AddIgnoredActor(*It);
        const UFluxCombat* Victim=It->FindComponentByClass<UFluxCombat>();
        if (!Victim || Victim->History.IsEmpty() || !It->GetController()) continue;
        if (Sample<Victim->History[0].Time-.025f) continue;
        Targets.Add(FTarget{*It,Victim->At(Sample)});
    }

    const int32 Count=K.Pellets;
    Bloom=FMath::Max(0.f,Bloom-(Now-LastShotAt)*SpreadRecovery);
    LastShotAt=Now;
    Aim=FluxRules::Spread(Aim,FMath::Min(K.MaxSpread,K.Spread+Bloom),++ShotIndex);
    Bloom=FMath::Min(Bloom+K.Bloom,FMath::Max(0.f,K.MaxSpread-K.Spread));
    const FRotationMatrix Basis(Aim.Rotation());
    const FVector Right=Basis.GetUnitAxis(EAxis::Y);
    const FVector Up=Basis.GetUnitAxis(EAxis::Z);
    FVector End=Eye;
    struct FHurt { float Damage=0; bool bHead=false; };
    TMap<ACharacter*,FHurt> Hits;
    for (int32 i=0;i<Count;++i)
    {
        const float Theta=i*2.399963f;
        const float Spread=Count>1 ? K.PelletCone*FMath::Sqrt(float(i)/(Count-1)) : 0.f;
        const FVector Ray=(Aim+Spread*(Right*FMath::Cos(Theta)+Up*FMath::Sin(Theta))).GetSafeNormal();
        double Distance=K.Range*2.5;
        FHitResult Wall;
        if (GetWorld()->LineTraceSingleByChannel(Wall,Eye,Eye+Distance*Ray,ECC_Visibility,Query)) Distance=Wall.Distance;
        ACharacter* Target=nullptr;
        bool bHead=false;
        for (const FTarget& T : Targets)
        {
            bool bThisHead=false;
            if (FluxRules::TraceBody(Eye,Ray,T.Pose.Center,T.Pose.Height,Distance,bThisHead))
            {
                Target=T.Actor;
                bHead=bThisHead && K.Precision;
            }
        }
        if (!i) End=Eye+Ray*Distance;
        if (Target)
        {
            const float Scale=Falloff(float(Distance),K.Range,K.FalloffSlope,K.MinScale);
            FHurt& Hurt=Hits.FindOrAdd(Target);
            Hurt.Damage+=K.Damage*Scale;
            Hurt.bHead|=bHead;
        }
    }
    TraceFX(Eye,End,bPredict);
    for (const auto& Hit : Hits)
    {
        if (IsValid(Hit.Key)) Deal(Hit.Key,Hit.Value.Damage,Pawn->GetController(),Pawn,this,Hit.Value.bHead);
    }
}

void UFluxCombat::Swing(bool bBlade)
{
    ACharacter* Pawn=CastChecked<ACharacter>(GetOwner());
    const FVector Eye=Pawn->GetPawnViewLocation();
    const FVector Forward=Pawn->GetBaseAimRotation().Vector();
    FHitResult Hit;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FluxSwing),false,Pawn);
    if (!GetWorld()->SweepSingleByChannel(Hit,Eye,Eye+Forward*(bBlade ? Flux::Kit[9].Range : Flux::MeleeRange),FQuat::Identity,
        ECC_Pawn,FCollisionShape::MakeSphere(27),Query)) return;
    ACharacter* Target=Cast<ACharacter>(Hit.GetActor());
    if (!Target || (Forward | (Target->GetActorLocation()-Pawn->GetActorLocation()).GetSafeNormal())<.42) return;
    Query.AddIgnoredActor(Target);
    if (GetWorld()->LineTraceTestByChannel(Eye,Hit.ImpactPoint,ECC_Visibility,Query)) return;
    const bool bBack=(Target->GetActorForwardVector() | (Target->GetActorLocation()-Pawn->GetActorLocation()).GetSafeNormal2D())>.72;
    const float Damage=bBack ? Flux::BackDamage : (bBlade ? Flux::Kit[9].Damage : Flux::MeleeDamage);
    Flux::Deal(Target,Damage,Pawn->GetController(),Pawn,this);
}

void UFluxCombat::Gesture_Implementation(uint8 Action)
{
    if (GetNetMode()==NM_DedicatedServer) return;
    if (Action==Flux::Refill) SignalAudio::Play(GetOwner(),SignalAudio::Reload,WeaponId);
    else if (Action==Flux::Switch) SignalAudio::Play(GetOwner(),SignalAudio::Switch,WeaponId);
    else
    {
        const bool bMelee=Action==Flux::Strike;
        (bMelee ? LastMeleeTime : LastThrowTime)=GetWorld()->GetTimeSeconds();
        SignalAudio::Play(GetOwner(),bMelee ? SignalAudio::Melee : SignalAudio::Throw,WeaponId);
    }
}

void UFluxCombat::ConfirmHit_Implementation(bool bHead,bool bBroken,bool bKill)
{
    SignalAudio::Play(GetOwner(),SignalAudio::Impact);
    ++ConfirmedHits;
    LastHitTime=GetWorld()->GetTimeSeconds();
    if (bHead) LastHeadTime=LastHitTime;
    if (bBroken) LastBreakTime=LastHitTime;
    if (bKill) LastKillTime=LastHitTime;
    OnHitConfirmed.Broadcast(bHead ? EFluxHit::Head : EFluxHit::Body);
    if (bBroken) OnHitConfirmed.Broadcast(EFluxHit::ShieldBreak);
    if (bKill) OnHitConfirmed.Broadcast(EFluxHit::Elimination);
}

void UFluxCombat::ShowFlash()
{
    if (UFunction* Function=GetOwner()->FindFunction(TEXT("Flash")))
        GetOwner()->ProcessEvent(Function,nullptr);
}

void UFluxCombat::TraceFX_Implementation(FVector_NetQuantize From,FVector_NetQuantize To,uint32 Prediction)
{
    if (GetNetMode()==NM_DedicatedServer) return;
    const bool bLocal=CastChecked<ACharacter>(GetOwner())->IsLocallyControlled();
    if (!bLocal || !Prediction || Predictions.Remove(Prediction)==0) ShowFlash();
    if (WeaponId==5 || WeaponId==9 || WeaponId==10) return;
    const FVector Right=GetOwner()->GetActorRightVector();
    FVector Start=From+Right*19-FVector(0,0,14);
    if (const AVanguard* Pilot=Cast<AVanguard>(GetOwner()))
    {
        const bool View=bLocal && Pilot->IsPlayerControlled();
        const USkeletalMeshComponent* Mesh=View?Pilot->Gun.Get():Pilot->RemoteGun.Get();
        if (Mesh && Mesh->DoesSocketExist(TEXT("Muzzle")))
        {
            Start=Mesh->GetSocketLocation(TEXT("Muzzle"));
            if (View)
            {
                const UCameraComponent* Camera=Pilot->Cam.Get();
                const FTransform Frame=Camera->GetComponentTransform();
                FVector Local=Frame.InverseTransformPosition(Start);
                const float Ratio=FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView*.5f)) /
                    FMath::Tan(FMath::DegreesToRadians(Camera->FirstPersonFieldOfView*.5f));
                Local.Y*=Ratio;
                Local.Z*=Ratio;
                Start=Frame.TransformPosition(Local*Camera->FirstPersonScale);
            }
        }
    }
    if (AFluxPulse* Beam=GetWorld()->SpawnActor<AFluxPulse>(Start,FRotator::ZeroRotator))
        Beam->Light(To,false,WeaponId>=8,WeaponId==3 ? 2.2f : .95f);
}

void UFluxCombat::Launch(FVector Direction,float Speed,float Damage,float Radius,bool bThrown,bool bSticky)
{
    ACharacter* Pawn=CastChecked<ACharacter>(GetOwner());
    FActorSpawnParameters Params;
    Params.Owner=Pawn;
    Params.Instigator=Pawn;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AFluxOrb* Orb=GetWorld()->SpawnActor<AFluxOrb>(Pawn->GetPawnViewLocation(),Direction.Rotation(),Params);
    if (!Orb) return;
    Orb->Motion=Direction*Speed;
    Orb->Damage=Damage;
    Orb->Radius=Radius;
    Orb->bThrown=bThrown;
    Orb->bSticky=bSticky;
    Orb->Fuse=bThrown ? Flux::GrenadeFuse : 5.f;
    Orb->Credit=Pawn->GetController();
}

AFluxPulse::AFluxPulse()
{
    PrimaryActorTick.bCanEverTick=true;
    Core=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Core"));
    SetRootComponent(Core);
    Core->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Core->SetGenerateOverlapEvents(false);
    Core->SetCanEverAffectNavigation(false);
    Core->SetCastShadow(false);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Emit(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
    Core->SetStaticMesh(Ball.Object);
    if (Emit.Succeeded()) Core->SetMaterial(0,Emit.Object);
    Glow=CreateDefaultSubobject<UPointLightComponent>(TEXT("Flare"));
    Glow->SetupAttachment(Core);
    Glow->SetCastShadows(false);
    Glow->SetUseInverseSquaredFalloff(false);
}

void AFluxPulse::Light(const FVector& End,bool bExplosion,bool bPlasma,float Width)
{
    StartAt=GetActorLocation();
    Travel=End-StartAt;
    bBlast=bExplosion;
    Duration=bBlast ? .24f : .068f;
    Diameter=Width;
    Color=bPlasma ? FLinearColor(.06f,.71f,1) : FLinearColor(1,.4f,.08f);
    Surface=Core->CreateDynamicMaterialInstance(0);
    Glow->SetLightColor(Color);
    Glow->SetAttenuationRadius(bBlast ? Width*2 : 82);
    SetActorRotation(Travel.Rotation());
    SetLifeSpan(Duration+.01f);
    Tick(0);
}

void AFluxPulse::Tick(float Dt)
{
    Super::Tick(Dt);
    Age+=Dt;
    const float T=FMath::Clamp(Age/Duration,0.f,1.f);
    const float Fade=(1-T)*(1-T);
    if (Surface) Surface->SetVectorParameterValue(TEXT("Color"),Color*(1+Fade*15));
    Glow->SetIntensity((bBlast ? 28 : 3)*Fade);
    if (bBlast)
    {
        Core->SetWorldScale3D(FVector(FMath::Max(.001f,Diameter*(.16f+3.2f*T)*(1-T)/100)));
    }
    else
    {
        const double Head=FMath::Min(1.,.36+T*1.45);
        const double Tail=FMath::Min(.995,.015+T*1.22);
        const float Thin=Diameter*(1-T*.95f)/100;
        SetActorLocation(StartAt+Travel*((Head+Tail)*.5));
        Core->SetWorldScale3D(FVector(FMath::Max(.001,Travel.Size()*(Head-Tail)/100),Thin,Thin));
        Glow->SetWorldLocation(StartAt+Travel*Head);
    }
}

AFluxOrb::AFluxOrb()
{
    bReplicates=true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(60);
    PrimaryActorTick.bCanEverTick=true;
    UStaticMeshComponent* Mesh=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
    SetRootComponent(Mesh);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetRelativeScale3D(FVector(.16));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Asset(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    Mesh->SetStaticMesh(Asset.Object);
    UPointLightComponent* Beacon=CreateDefaultSubobject<UPointLightComponent>(TEXT("Beacon"));
    Beacon->SetupAttachment(Mesh);
    Beacon->SetLightColor(FLinearColor(1,.16f,.03f));
    Beacon->SetUseInverseSquaredFalloff(false);
    Beacon->SetIntensity(6);
    Beacon->SetCastShadows(false);
    Beacon->SetAttenuationRadius(125);
}

void AFluxOrb::Tick(float Dt)
{
    Super::Tick(Dt);
    if (!HasAuthority()) return;
    Fuse-=Dt;
    if (!bStopped)
    {
        if (bThrown) Motion.Z-=980*Dt;
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FluxOrb),false,GetOwner());
        const FVector Start=GetActorLocation();
        const FVector End=Start+Motion*Dt;
        if (GetWorld()->SweepSingleByChannel(Hit,Start,End,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeSphere(8),Query))
        {
            SetActorLocation(Hit.Location+Hit.Normal*1.5);
            if (!bThrown) Fuse=0;
            else if (bSticky)
            {
                bStopped=true;
                if (ACharacter* Victim=Cast<ACharacter>(Hit.GetActor()))
                    AttachToActor(Victim,FAttachmentTransformRules::KeepWorldTransform);
                Fuse=FMath::Min(Fuse,.78f);
            }
            else
            {
                Motion=Motion.MirrorByVector(Hit.Normal)*.61;
                bStopped=Motion.SizeSquared()<3600;
            }
        }
        else SetActorLocation(End);
    }
    if (Fuse>0) return;
    const FVector Point=GetActorLocation();
    Burst(Point,Radius);
    TArray<TWeakObjectPtr<ACharacter>> Targets;
    for (TActorIterator<ACharacter> It(GetWorld());It;++It)
        if (FVector::DistSquared(It->GetActorLocation(),Point)<Radius*Radius) Targets.Add(*It);
    for (auto Weak : Targets)
    {
        ACharacter* Target=Weak.Get();
        if (!Target) continue;
        const FVector Center=Target->GetActorLocation();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FluxBlast),false,Target);
        if (GetWorld()->LineTraceTestByChannel(Point,Center,ECC_Visibility,Query)) continue;
        const float Scale=FMath::Clamp(float((Radius-FVector::Dist(Point,Center))/(Radius*.75f)),0.f,1.f);
        UFluxCombat* Source=IsValid(GetOwner()) ? GetOwner()->FindComponentByClass<UFluxCombat>() : nullptr;
        Flux::Deal(Target,Damage*Scale,Credit.Get(),this,Source);
    }
    Destroy();
}

void AFluxOrb::Burst_Implementation(FVector_NetQuantize Point,float Size)
{
    SignalAudio::Play(this,SignalAudio::Blast);
    if (GetNetMode()==NM_DedicatedServer) return;
    if (AFluxPulse* Blast=GetWorld()->SpawnActor<AFluxPulse>(Point,FRotator::ZeroRotator))
        Blast->Light(Point,true,false,Size*.48f);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumSlots, "Eternum.Combat.Slots",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumSlots::RunTest(const FString& Parameters)
{
    UFluxCombat* Inventory=NewObject<UFluxCombat>();
    TestTrue(TEXT("Two equipped slots at spawn"),Inventory->ActiveSlot==1 &&
        Inventory->WeaponId==0 && Inventory->OtherId==1);
    Inventory->Ammo=19;
    Inventory->Reserve=27;
    Inventory->ExchangeSlots();
    Inventory->ReplaceEquipped(3);
    TestTrue(TEXT("Pickup fills selected second slot"),Inventory->ActiveSlot==2 &&
        Inventory->WeaponId==3 && Inventory->Ammo==Flux::Kit[3].Capacity &&
        Inventory->Reserve==Flux::Kit[3].Stock);
    Inventory->Ammo=2;
    Inventory->Reserve=1;
    Inventory->ExchangeSlots();
    TestTrue(TEXT("First slot retains rifle and spent ammo"),Inventory->ActiveSlot==1 &&
        Inventory->WeaponId==0 && Inventory->Ammo==19 && Inventory->Reserve==27);
    Inventory->ReplaceEquipped(8);
    Inventory->ExchangeSlots();
    TestTrue(TEXT("Replacing first slot preserves second"),Inventory->ActiveSlot==2 &&
        Inventory->WeaponId==3 && Inventory->Ammo==2 && Inventory->Reserve==1 &&
        Inventory->OtherId==8 && Inventory->OtherAmmo==Flux::Kit[8].Capacity);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumSandbox, "Eternum.Combat.Sandbox",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumSandbox::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Early tap within buffer"),Flux::CanQueue(.08f,false));
    TestTrue(TEXT("Iris quick follow-up buffered"),Flux::CanQueue(.11f,false,true));
    TestFalse(TEXT("Iris double tap cannot stack"),Flux::CanQueue(.06f,true,true));
    TestFalse(TEXT("Iris tap too early"),Flux::CanQueue(.12f,false,true));
    TestFalse(TEXT("Iris stays semi automatic"),Flux::Kit[1].Auto);
    TestFalse(TEXT("Tap too early"),Flux::CanQueue(.13f,false));
    TestFalse(TEXT("Input cannot replace queued shot"),Flux::CanQueue(.02f,true));
    TestEqual(TEXT("Full power through range"),Flux::Falloff(5500,5500),1.f);
    TestTrue(TEXT("Distance scaling"),Flux::Falloff(7200,5500)<1);
    TestEqual(TEXT("Minimum damage"),Flux::Falloff(18000,5500),.25f);
    TestEqual(TEXT("Plasma charge capped"),Flux::Charge(9),1.f);
    for (const auto& Spec : Flux::Kit)
    {
        TestTrue(TEXT("Valid cadence"),Spec.Cycle>0 && Spec.Capacity>0);
        TestTrue(TEXT("Stick friction cannot lock"),Spec.Friction>=0 && Spec.Friction<=.3f);
    }
    TestTrue(TEXT("Burst fits cycle"),Flux::Kit[0].Cycle>=3*Flux::BurstGap);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumHitGeometry, "Eternum.Combat.HitGeometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumHitGeometry::RunTest(const FString& Parameters)
{
    const FVector Eye=FVector::ZeroVector, Ray=FVector::ForwardVector;
    double Limit=500;
    TestFalse(TEXT("Static cover clips a ray"),Flux::Intersect(Eye,Ray,FVector(530,0,0),20,Limit));
    TestFalse(TEXT("Behind viewpoint"),Flux::Intersect(Eye,Ray,FVector(-120,0,0),20,Limit));
    TestFalse(TEXT("Near miss"),Flux::Intersect(Eye,Ray,FVector(120,21,0),20,Limit));
    TestTrue(TEXT("Tangent"),Flux::Intersect(Eye,Ray,FVector(350,20,0),20,Limit));
    TestTrue(TEXT("Closer volume replaces hit"),Flux::Intersect(Eye,Ray,FVector(240,0,0),20,Limit));
    TestEqual(TEXT("Entry distance"),Limit,220.0);
    TestFalse(TEXT("Farther volume no longer accepted"),Flux::Intersect(Eye,Ray,FVector(330,0,0),20,Limit));
    TestEqual(TEXT("Negative time bounded"),Flux::RewindBudget(-1),0.f);
    TestEqual(TEXT("Normal time preserved"),Flux::RewindBudget(60),60.f);
    TestEqual(TEXT("Excess time bounded"),Flux::RewindBudget(150),140.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumWeaponTable, "Eternum.Combat.WeaponTable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumWeaponTable::RunTest(const FString& Parameters)
{
    FString Csv;
    if (!TestTrue(TEXT("CSV present"),FFileHelper::LoadFileToString(Csv,
        *FPaths::Combine(FPaths::ProjectDir(),TEXT("Build/DT_Weapons.csv"))))) return false;
    UDataTable* Table=NewObject<UDataTable>();
    Table->RowStruct=FFluxWeaponRow::StaticStruct();
    TestEqual(TEXT("CSV imports cleanly"),Table->CreateTableFromCSVString(Csv).Num(),0);
    TestEqual(TEXT("One row per weapon"),Table->GetRowMap().Num(),int32(UE_ARRAY_COUNT(Flux::Kit)));
    for (int32 i=0;i<int32(UE_ARRAY_COUNT(Flux::Kit));++i)
    {
        const FFluxWeaponRow* Row=Table->FindRow<FFluxWeaponRow>(FName(*FString::Printf(TEXT("Weapon%d"),i)),TEXT("Test"));
        if (!TestNotNull(TEXT("Row"),Row)) continue;
        TestTrue(TEXT("Playable row"),Row->Capacity>0 && Row->Cycle>0 && Row->Damage>0 && Row->Pellets>0 && Row->Burst>0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumBalanceLoad, "Eternum.Combat.BalanceLoad",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumBalanceLoad::RunTest(const FString& Parameters)
{
    UDataTable* Table=NewObject<UDataTable>();
    Table->RowStruct=FFluxWeaponRow::StaticStruct();
    FFluxWeaponRow Row;
    Row.Capacity=9999; Row.Stock=77; Row.Damage=33; Row.Recoil=1.5f; Row.MinDamageScale=.4f;
    Row.Burst=50; Row.Cycle=.01f;
    Table->AddRow(TEXT("Weapon0"),Row);

    // Copies, so the live balance is untouched.
    Flux::FSpec Loaded=Flux::Kit[0];
    Flux::LoadSpec(Loaded,0,Table);
    TestEqual(TEXT("Row maps stock"),Loaded.Stock,77);
    TestEqual(TEXT("Row maps damage"),Loaded.Damage,33.f);
    TestEqual(TEXT("Row maps recoil"),Loaded.Kick,1.5f);
    TestEqual(TEXT("Row maps damage floor"),Loaded.MinScale,.4f);
    TestEqual(TEXT("Capacity limited"),Loaded.Capacity,500);
    TestEqual(TEXT("Burst limited"),Loaded.Burst,10);
    TestEqual(TEXT("Cycle fits the burst"),Loaded.Cycle,Flux::BurstGap*10,.001f);

    for (const UDataTable* Missing : {static_cast<const UDataTable*>(nullptr),static_cast<const UDataTable*>(Table)})
    {
        Flux::FSpec Kept=Flux::Kit[1];
        Flux::LoadSpec(Kept,1,Missing);
        TestTrue(TEXT("No table or no row keeps the current values"),Kept.Capacity==Flux::Kit[1].Capacity &&
            Kept.Stock==Flux::Kit[1].Stock && Kept.Damage==Flux::Kit[1].Damage && Kept.Cycle==Flux::Kit[1].Cycle);
    }
    return true;
}
#endif
