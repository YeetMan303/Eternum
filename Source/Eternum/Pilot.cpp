#include "Slayer.h"
#include "Preferences.h"
#include "PilotMenu.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/SkeletalMesh.h"
#include "TimerManager.h"
#include "SignalAudio.h"
#include "FluxCombat.h"
#include "FluxMovement.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "InputCoreTypes.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AVanguard::AVanguard(const FObjectInitializer& O)
    : Super(O.SetDefaultSubobjectClass<UFluxMovement>(ACharacter::CharacterMovementComponentName))
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(60.f);
    SetMinNetUpdateFrequency(20.f);
    bUseControllerRotationYaw = true;
    GetCapsuleComponent()->InitCapsuleSize(39, 95);
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    BaseEyeHeight = 64;
    CrouchedEyeHeight = 33;
    Combat = CreateDefaultSubobject<UFluxCombat>(TEXT("Loadout"));
    Cam = CreateDefaultSubobject<UCameraComponent>(TEXT("Optics"));
    Cam->SetupAttachment(GetRootComponent());
    Cam->SetRelativeLocation(FVector(0,0,64));
    Cam->bUsePawnControlRotation = true;
    Cam->SetFieldOfView(FieldOfView);
    Rig = CreateDefaultSubobject<USceneComponent>(TEXT("Rig"));
    Rig->SetupAttachment(Cam);
    Spark = CreateDefaultSubobject<UPointLightComponent>(TEXT("Spark"));
    Spark->SetupAttachment(Rig);
    Spark->SetRelativeLocation(FVector(83,12,-11));
    Spark->SetCastShadows(false);
    Spark->SetUseInverseSquaredFalloff(false);
    Spark->SetAttenuationRadius(250);
    Spark->SetLightColor(FLinearColor(1,.54f,.14f));
    Spark->SetIntensity(0);
    // Model space is Y forward. Both views play the same authored grip and reload poses.
    auto Asset=[](const FString& Path){return Path+TEXT(".")+FPaths::GetBaseFilename(Path);};
    const FString Hero=TEXT("/Game/Characters/Heroes/Mannequin/");
    auto Skeletal=[&](FString Path){return ConstructorHelpers::FObjectFinder<USkeletalMesh>(*Asset(Path)).Object.Get();};
    auto Material=[&](FString Path){return ConstructorHelpers::FObjectFinder<UMaterialInterface>(*Asset(Path)).Object.Get();};
    auto Clip=[&](FString Path){return ConstructorHelpers::FObjectFinder<UAnimSequence>(*Asset(Path)).Object.Get();};
    USkeletalMesh* Body=Skeletal(Hero+TEXT("Meshes/SKM_Manny"));
    Alloy=Material(TEXT("/Game/Forge/M_Alloy"));
    Arms=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ViewSleeves"));
    Arms->SetupAttachment(Rig);
    GetMesh()->SetOwnerNoSee(true);
    GetMesh()->SetRelativeLocationAndRotation(FVector(0,0,-95),FRotator(0,-90,0));
    Arms->SetRelativeLocationAndRotation(FVector(4,0,-157.5),FRotator(0,-90,0));
    Gun=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ViewWeapon"));
    RemoteGun=CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Equipped"));
    RemoteGun->SetupAttachment(GetMesh(),TEXT("weapon_r"));
    Gun->SetupAttachment(Arms,TEXT("weapon_r"));
    RemoteGun->SetOwnerNoSee(true);
    for(auto* Part:{GetMesh(),Arms.Get(),Gun.Get(),RemoteGun.Get()}){
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Part->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        Part->SetDisablePostProcessBlueprint(true);
        if(Part==GetMesh()||Part==Arms)Part->SetSkeletalMesh(Body);
        if(Part==Gun||Part==Arms){
            Part->SetOnlyOwnerSee(true);Part->SetCastShadow(false);
            Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
        }
    }
    Cam->bEnableFirstPersonScale=true;Cam->FirstPersonScale=.42f;
    Cam->bEnableFirstPersonFieldOfView=true;Cam->FirstPersonFieldOfView=83;
    for(auto T:{TEXT("Red"),TEXT("Blue")})for(int i:{1,2})
        Finishes.Add(Material(Hero+FString::Printf(TEXT("Materials/Instances/Manny/MI_Manny_0%d_%s"),i,T)));
    for(FString Family:{FString(TEXT("Rifle")),FString(TEXT("Pistol")),FString(TEXT("Shotgun"))}){
        FString W=TEXT("/Game/Weapons/")+Family+TEXT("/");
        Arsenal.Add(Skeletal(W+TEXT("Mesh/")+(Family==TEXT("Shotgun")?TEXT("SKM_"):TEXT("SK_"))+Family));
        for(FString Pose:{TEXT("Idle_ADS"),TEXT("Idle_Hipfire"),TEXT("Jog_Fwd"),TEXT("Jog_Bwd"),TEXT("Jog_Left"),TEXT("Jog_Right"),TEXT("Crouch_Idle"),TEXT("Crouch_Walk_Fwd"),TEXT("Jump_Fall_Loop")}){
            FString Key=(Family==TEXT("Shotgun")&&!Pose.StartsWith(TEXT("Idle")))?TEXT("Rifle"):Family;
            Clips.Add(Clip(Hero+TEXT("Animations/Locomotion/")+Key+TEXT("/MM_")+Key+TEXT("_")+Pose));
        }
        for(FString Action:{TEXT("Reload"),TEXT("Melee"),TEXT("GrenadeToss")}){
            FString Key=Action==TEXT("GrenadeToss")?TEXT("Rifle"):Family;
            Clips.Add(Clip(Hero+TEXT("Animations/Actions/MM_")+Key+TEXT("_")+Action));
        }
        Clips.Add(Clip(W+TEXT("Animations/Weap_")+Family+TEXT("_Reload")));
    }
    Clips.Add(Clip(Hero+TEXT("Animations/Locomotion/Unarmed/MM_Unarmed_Idle_Ready")));
    Helmet=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sentinel"));
    Helmet->SetupAttachment(GetMesh(),TEXT("head"));
    Helmet->SetOwnerNoSee(true);
    Helmet->SetUsingAbsoluteRotation(true);
    Helmet->SetStaticMesh(ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Game/Forge/SM_Sentinel.SM_Sentinel")).Object);
    Counter=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Optic"));
    Counter->SetupAttachment(Gun);
    Counter->SetStaticMesh(ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Game/Forge/SM_Counter.SM_Counter")).Object);
    Counter->SetOnlyOwnerSee(true);Counter->SetCastShadow(false);
    Counter->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
    Digits=CreateDefaultSubobject<UTextRenderComponent>(TEXT("MagazineDisplay"));
    Digits->SetupAttachment(Counter);
    Digits->SetOnlyOwnerSee(true);Digits->SetCastShadow(false);
    Digits->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
    Digits->SetHorizontalAlignment(EHTA_Center);
    Digits->SetVerticalAlignment(EVRTA_TextCenter);
    Digits->SetWorldSize(4.2f);
    Digits->SetTextRenderColor(FColor(67,235,255));
    Digits->SetRelativeLocationAndRotation(FVector(-.52,0,-.55),FRotator(0,180,0));
    for(UPrimitiveComponent* Part:{static_cast<UPrimitiveComponent*>(Helmet),static_cast<UPrimitiveComponent*>(Counter),static_cast<UPrimitiveComponent*>(Digits)}){
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);Part->SetGenerateOverlapEvents(false);
    }
}
static int FamilyFor(int ID){return ID==1||ID==9?1:ID==4||ID==5||ID==10?2:0;}
void AVanguard::Paint(int32 Team)
{
    int ID=Combat->WeaponId,Family=FamilyFor(ID);
    if(Painted!=-1)SwitchTime=GetWorld()->GetTimeSeconds();
    Painted=Team*16+ID;
    int Side=Team==1?1:0;
    for(int i:{0,1}){
        GetMesh()->SetMaterial(i,Finishes[Side*2+i]);
        Arms->SetMaterial(i,Finishes[Side*2+i]);
    }
    Arms->HideBoneByName(TEXT("neck_01"),PBO_None);
    auto* Receiver=Family==0?LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Forge/M_Vector.M_Vector")):
        Family==1?LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Forge/M_Iris.M_Iris")):nullptr;
    for(auto* G:{Gun.Get(),RemoteGun.Get()}){
        G->SetAnimation(nullptr); G->SetSkeletalMesh(Arsenal[Family]);
        G->SetRelativeRotation(FRotator(0,Family==0 && G==Gun.Get()?-96:-90,0));
        G->SetMaterial(0,Receiver);
    }
    BodyClip=ViewClip=-1; WasReload=false; CounterValue=-1;
    Counter->SetVisibility(Family==0,true);
    Counter->SetRelativeLocationAndRotation(FVector(0,-4,15.15),FRotator(0,90,0));
    Counter->SetRelativeScale3D(FVector(1.06,.72,.81));
    const FLinearColor Paints[]={Side?FLinearColor(.025f,.11f,.52f):FLinearColor(.63f,.035f,.02f),
        {.013f,.021f,.032f},{.01f,.085f,.11f},{.05f,.8f,1.f},{.089f,.118f,.16f}};
    ApplyArmor();
    for(auto* Part:{Counter.Get()}){
        const TArray<FName> Slots=Part->GetMaterialSlotNames();
        for(int i=0;i<Slots.Num()&&Alloy;i++){
            FString Name=Slots[i].ToString();
            int N=Name.StartsWith(TEXT("A_"))?0:Name.StartsWith(TEXT("B_"))?1:Name.StartsWith(TEXT("C_"))?2:Name.StartsWith(TEXT("D_"))?3:4;
            auto* M=Part->CreateDynamicMaterialInstance(i,Alloy);
            if(!M)continue;
            M->SetVectorParameterValue(TEXT("Color"),N==2&&Part==Helmet?FLinearColor(.93f,.31f,.04f):Paints[N]);
            M->SetScalarParameterValue(TEXT("Glow"),N==3?3.5f:N==2?.5f:.08f);
            M->SetScalarParameterValue(TEXT("Wear"),.12f);
            M->SetScalarParameterValue(TEXT("Gloss"),N==2?.9f:.46f);
        }
    }
}
void AVanguard::Flash(){
    SignalAudio::Play(this,SignalAudio::Pulse,Combat->WeaponId);
    const bool Burst=Combat->WeaponId==0;
    KickV+=Combat->RecoilScale()*(Burst?60.f:50.f);
    if(Burst)RollKick+=Combat->Ammo%2?.66f:-.44f;
    Kick=FMath::Max(.22f,Kick);
    Spark->SetIntensity(9);
    GetWorldTimerManager().SetTimer(FlashTimer,FTimerDelegate::CreateWeakLambda(this,[this](){Spark->SetIntensity(0);}),.045f,false);
}
void AVanguard::Animate(float D){
    const float T=GetWorld()->GetTimeSeconds();
    const bool Local=IsLocallyControlled()&&IsPlayerControlled();
    const int Base=13*FamilyFor(Combat->WeaponId);
    FVector V=GetActorTransform().InverseTransformVectorNoScale(GetVelocity());
    bool Air=GetCharacterMovement()->IsFalling();
    float Speed=V.Size2D();
    int Walk=Speed<60?0:FMath::Abs(V.X)>FMath::Abs(V.Y)?(V.X>0?2:3):(V.Y<0?4:5);
    if(Air)Walk=8;
    if(bIsCrouched)Walk=Speed<60?6:7;
    int Action=Combat->bReloading?9:T-Combat->LastMeleeTime<.54?10:T-Combat->LastThrowTime<.68?11:-1;
    auto Play=[&](USkeletalMeshComponent* Skel,int& Current,int Next){
        Next+=Base;auto* Sequence=Clips[Next].Get();
        if(!Sequence)return;
        if(Current!=Next){Skel->PlayAnimation(Sequence,Action<0);Current=Next;}
        const float Duration=Action==9?Combat->ReloadDuration():Action==10?.54f:.68f;
        Skel->SetPlayRate(Action>=0?Sequence->GetPlayLength()/Duration:Next-Base>=2&&Next-Base<=5?FMath::Clamp(Speed/470.f,.72f,1.6f):1.f);
    };
    Play(GetMesh(),BodyClip,Action<0?Walk:Action);
    Helmet->SetWorldRotation(FRotator(FRotator::NormalizeAxis(GetBaseAimRotation().Pitch)*.7,GetActorRotation().Yaw,0));
    if(Local)Play(Arms,ViewClip,Action<0?0:Action);
    if(Combat->bReloading&&!WasReload){
        auto* Anim=Clips[Base+12].Get();
        if(Anim)for(auto* G:{Gun.Get(),RemoteGun.Get()}){G->PlayAnimation(Anim,false);G->SetPlayRate(Anim->GetPlayLength()/Combat->ReloadDuration());}
    }
    WasReload=Combat->bReloading;
    if(Local){DisplayReserve=Combat->Reserve;DisplayWeapon=Combat->WeaponId;}
    if(Local&&CounterValue!=Combat->Ammo){
        CounterValue=Combat->Ammo;
        Digits->SetText(FText::FromString(FString::Printf(TEXT("%02d"),CounterValue)));
        Digits->SetTextRenderColor(CounterValue<=6?FColor(255,73,26):FColor(66,240,255));
    }
}

void AVanguard::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    for (const FKey& Key : { EKeys::MouseX,EKeys::MouseY,EKeys::Gamepad_LeftX,EKeys::Gamepad_LeftY,
                            EKeys::Gamepad_RightX,EKeys::Gamepad_RightY })
        Input->BindAxisKey(Key).bConsumeInput = false;
}

void AVanguard::Controls(float D,APlayerController* PC)
{
    if (!PC->PlayerInput) return;
    if (const UPilotMenu* Menu = UPilotMenu::Get(this); Menu && Menu->IsOpen()) return;
    using PilotSettings::EAction;
    const PilotSettings::FData& Prefs = PilotSettings::Active();
    // Each action is its keyboard/mouse key or its controller button, both rebindable.
    auto Any = [&](EAction Action, auto&& Test)
    {
        const FKey& Key = Prefs.Binding(Action,false);
        const FKey& Pad = Prefs.Binding(Action,true);
        return (Key.IsValid() && Test(Key)) || (Pad.IsValid() && Test(Pad));
    };
    auto Down = [&](EAction Action) { return Any(Action,[&](const FKey& K) { return PC->IsInputKeyDown(K); }); };
    auto Tap = [&](EAction Action) { return Any(Action,[&](const FKey& K) { return PC->WasInputKeyJustPressed(K); }); };
    auto Up = [&](EAction Action) { return Any(Action,[&](const FKey& K) { return PC->WasInputKeyJustReleased(K); }); };
    auto Extra = [&](FKey Key) { return PC->WasInputKeyJustPressed(Key); };
    auto Stick = [&](FKey Key)
    {
        const float Value = PC->PlayerInput->GetRawKeyValue(Key);
        const bool bMove = Key == EKeys::Gamepad_LeftX || Key == EKeys::Gamepad_LeftY;
        const float Zone = FMath::Clamp(bMove ? Prefs.Values[PilotSettings::MoveDeadZone]*.01f : DeadZone,0.f,.95f);
        return FMath::Sign(Value) * FMath::Max(0.f,FMath::Abs(Value)-Zone)/(1-Zone);
    };
    auto* Move = CastChecked<UFluxMovement>(GetCharacterMovement());
    Zoom = Down(EAction::Zoom);
    Move->SetZoom(Zoom);
    Move->SetSprint(Down(EAction::Sprint));
    // Raw values avoid applying Engine.ini sensitivity and dead zones a second time.
    const float X=PC->PlayerInput->GetRawKeyValue(EKeys::MouseX);
    const float Y=PC->PlayerInput->GetRawKeyValue(EKeys::MouseY);
    const float Rate = Zoom ? (Combat->WeaponId==3?.29f:.66f) : 1.f;
    const float PadRate=PadSpeed*((FMath::Abs(Stick(EKeys::Gamepad_RightX))+FMath::Abs(Stick(EKeys::Gamepad_RightY)))>0?Combat->StickFriction():1.f);
    // Aim acceleration ramps the turn rate up over half a second at full stick deflection.
    // shortcut: one ramp timer for the single local player, make it a member for split screen.
    static float Ramp = 0.f;
    const bool bFullStick = FVector2D(Stick(EKeys::Gamepad_RightX),Stick(EKeys::Gamepad_RightY)).Size() > .9;
    Ramp = bFullStick ? FMath::Min(1.f,Ramp+D*2.f) : 0.f;
    const float Accel = 1.f + Ramp*Prefs.Values[PilotSettings::AimAccel]*.01f;
    const float Invert = Prefs.Values[PilotSettings::InvertY] ? -1.f : 1.f;
    const float PadPitchRate = PadRate*Prefs.Values[PilotSettings::PadY]/FMath::Max(1.f,PadSpeed);
    FRotator View = PC->GetControlRotation();
    View.Yaw += Rate * (X * MouseX + Stick(EKeys::Gamepad_RightX) * PadRate * Accel * D);
    // UE 5.9 SceneViewport negates gamepad right Y only. Mouse up is already positive.
    View.Pitch = FMath::Clamp(FRotator::NormalizeAxis(View.Pitch) +
        Invert * Rate * (Y * MouseY - Stick(EKeys::Gamepad_RightY) * PadPitchRate * Accel * D), -87.,87.);
    PC->SetControlRotation(View);
    const FVector Forward = FRotator(0,View.Yaw,0).Vector();
    AddMovementInput(Forward, Down(EAction::MoveForward)-Down(EAction::MoveBack)+Stick(EKeys::Gamepad_LeftY));
    AddMovementInput(FVector::CrossProduct(FVector::UpVector,Forward),
        Down(EAction::MoveRight)-Down(EAction::MoveLeft)+Stick(EKeys::Gamepad_LeftX));

    if (Tap(EAction::Crouch)) { Crouch(); Move->Slide(); }
    if (Up(EAction::Crouch)) UnCrouch();
    if (Tap(EAction::Jump))
    {
        if (Move->IsFalling()) Move->Clamber();
        else
        {
            if (bIsCrouched) { UnCrouch(); Move->UnCrouch(false); }
            Jump();
        }
    }
    if (Up(EAction::Jump)) StopJumping();
    if (Tap(EAction::Boost)) {
        AirHold=-1;HoverIntent=false;Move->CancelPound();
        if(Move->BoostRemaining()<=0)SignalAudio::Play(this,SignalAudio::Boost);
        Move->Boost();
    }
    if (Tap(EAction::Charge)) Move->Charge();
    const bool SlamKey=Down(EAction::Slam);
    const bool MeleeDown=Down(EAction::Melee);
    if(Tap(EAction::Melee)||Tap(EAction::Slam)){
        if(Move->CanPound()||bPressedJump)AirHold=0;
        else if(!SlamKey)Combat->Melee();
    }
    if(AirHold>=0){
        AirHold+=D;
        if(!MeleeDown&&!SlamKey){
            if(HoverIntent)Move->ReleasePound();
            else Combat->Melee();
            HoverIntent=false;AirHold=-1;
        }else if(AirHold>=.15f&&Move->CanPound()){
            if(!HoverIntent)Combat->StopFire();
            HoverIntent=true;Move->Pound();
        }else if(AirHold>.2f&&!Move->CanPound()){
            HoverIntent=false;AirHold=-1;
        }
    }
    if (Tap(EAction::Fire)) Combat->StartFire();
    if (Up(EAction::Fire)) Combat->StopFire();
    if (Tap(EAction::Reload)) Combat->Reload();
    if (Tap(EAction::Slot1) || Extra(EKeys::NumPadOne)) Combat->SelectSlot(1);
    else if (Tap(EAction::Slot2) || Extra(EKeys::NumPadTwo)) Combat->SelectSlot(2);
    else if (Extra(EKeys::MouseScrollUp) || Extra(EKeys::MouseScrollDown) || Tap(EAction::Swap)) Combat->Swap();
    if (Tap(EAction::Grenade)) Combat->Grenade();
    if (Tap(EAction::Sticky)) Combat->Sticky();
    if (Tap(EAction::Use)) Collect();
    if (Tap(EAction::Inspect)) Inspect=1;
}

ASimPilot::ASimPilot()
{
    bWantsPlayerState = true;
    bSetControlRotationFromPawnOrientation = false;
    PrimaryActorTick.bCanEverTick = true;
}

void ASimPilot::Tick(float Delta)
{
    Super::Tick(Delta);
    auto* Unit = GetPawn<AVanguard>();
    const auto* Round = GetWorld()->GetGameState<ARoundState>();
    const auto* Roster = GetPlayerState<ARoster>();
    if (!Unit || !Round || !Roster || !Round->Live() || Unit->HP <= 0)
    {
        RouteStep = -1;
        return;
    }
    const FVector P = Unit->GetActorLocation();
    const FVector Eye = Unit->GetPawnViewLocation();
    const float Now = GetWorld()->GetTimeSeconds();
    auto* Move = CastChecked<UFluxMovement>(Unit->GetCharacterMovement());
    if (RouteStep < 0 || ControlledLife.Get()!=Unit)
    {
        ControlledLife=Unit;
        TrackedPawn.Reset();
        SeenAt=Now-10;
        NextShot=EscapeUntil=DodgeAt=Now;
        WallSide=(GetUniqueID()&1)?1:-1;
        Stuck=0;
        Lane = FMath::Abs(P.Y)>1500 ? (P.Y>0 ? 1 : 2) :
            (FMath::Abs(P.Y)<500 ? 0 : (P.Y>0 ? 1 : 2));
        RouteSide = P.X<0 ? -1 : 1;
        RouteStep = 0;
    }
    // Cross the protected bay, switch lanes in the open junction, then reverse at the far end.
    const double Exit = Lane == 1 ? 875. : -875.;
    const double Track = Lane == 1 ? 1680. : (Lane == 2 ? -2370. : 0.);
    const double Side = RouteSide;
    const FVector Path[] = {
        {Side*3580,Exit,0},{Side*2530,Exit,0},{Side*2510,Track,0},
        {0,Track,0},{-Side*2510,Track,0},{-Side*2510,Exit,0}
    };
    FVector Goal = Path[RouteStep];
    if (FVector::Dist2D(Goal,P)<160)
    {
        if (++RouteStep == int32(UE_ARRAY_COUNT(Path)))
        {
            RouteStep = 2;
            RouteSide *= -1;
            Lane = (Lane+1)%3;
        }
    }

    AVanguard* Enemy = nullptr;
    double Best = 6000, Rank = 6000;
    FVector Separation=FVector::ZeroVector;
    const FVector Facing=GetControlRotation().Vector().GetSafeNormal2D();
    const bool UnderFire=Now-Unit->HurtAt<.65f;
    for (TActorIterator<AVanguard> It(GetWorld()); It; ++It)
    {
        const auto* Other = It->GetPlayerState<ARoster>();
        if (!Other || *It==Unit || It->HP<=0) continue;
        const FVector Offset=It->GetActorLocation()-P;
        const double Distance = Offset.Size();
        if (Other->Team==Roster->Team)
        {
            if (Distance<230) Separation-=Offset.GetSafeNormal2D()*(1.-Distance/230.);
            continue;
        }
        // A close rush or a hit can alert a pilot to a flank, but distant
        // opponents behind them are outside their field of view.
        if (Distance>6000 || (Distance>525 && !UnderFire &&
            FVector::DotProduct(Facing,Offset.GetSafeNormal2D())<.22)) continue;
        const double Priority=Distance*(TrackedPawn.Get()==*It?.72:1.);
        if (Priority>=Rank) continue;
        FHitResult Hit;
        if (GetWorld()->LineTraceSingleByChannel(Hit,Eye,It->GetActorLocation()+FVector(0,0,34),ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(PilotVision),false,Unit)) && Hit.GetActor()!=*It) continue;
        Rank=Priority;
        Best = Distance;
        Enemy = *It;
    }
    const float Phase = Now*2.4f+float(GetUniqueID()%37);
    FVector Direction = (Goal-P).GetSafeNormal2D();
    FVector Look = Direction;
    const bool Disengage=Unit->Shield<24 || Unit->Combat->bReloading || Unit->Combat->Ammo==0;
    if (Enemy)
    {
        if (TrackedPawn.Get()!=Enemy || Now-SeenAt>.55f)
            ReactAt=Now+.18f+.035f*float(GetUniqueID()%5);
        TrackedPawn=Enemy;
        SeenAt=Now;
        LastKnown=Enemy->GetActorLocation()+FVector(0,0,Enemy->Shield>0 ? 25 : 57);
        Look = LastKnown - Eye;
        const FVector Strafe = FVector::CrossProduct(FVector::UpVector,Look.GetSafeNormal2D());
        const double Lead=FMath::Clamp(Best/2200.,0.,1.);
        Look -= Enemy->GetVelocity()*(.032+.035*Lead);
        Look += Strafe * (FMath::Sin(Phase*1.7f) * (11. + Best*.014));
        const double Range=Enemy->Shield<20?620.:1200.;
        const double Advance=Disengage?-.86:FMath::Clamp((Best-Range)/750.,-1.,1.);
        Direction = (Strafe * (.90*FMath::Sin(Phase)+.17*WallSide) +
            Look.GetSafeNormal2D()*Advance).GetSafeNormal2D();
    }
    else if (Now-SeenAt<1.2f)
    {
        // Hold the last visible angle briefly without following through walls.
        Look=LastKnown-Eye;
        if (!Disengage && Look.Size2D()>360) Direction=Look.GetSafeNormal2D();
    }
    Direction=(Direction+Separation*1.35).GetSafeNormal2D();
    Move->SetSprint(!Enemy && Now-SeenAt>1.2f && !UnderFire);
    SetControlRotation(FMath::RInterpConstantTo(GetControlRotation(),Look.Rotation(),Delta,285));
    Unit->FaceRotation(GetControlRotation(),Delta);
    if (Unit->GetVelocity().Size2D()<85 || FVector::DotProduct(Direction,Unit->GetVelocity())<25) Stuck += Delta;
    else Stuck=0;
    // Pick a clear tangent and commit briefly so corner probes do not
    // alternate sides every frame. Probe above walkable ramp height.
    if (Now<EscapeUntil) Direction=EscapeDir;
    else if (Move->IsMovingOnGround())
    {
        const FVector Origin=P+FVector(0,0,35);
        FHitResult Wall;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(PilotSteer),false,Unit);
        if (GetWorld()->SweepSingleByChannel(Wall,Origin,Origin+Direction*154.,FQuat::Identity,
            ECC_Pawn,FCollisionShape::MakeSphere(35),Query) && Wall.ImpactNormal.Z<.62)
        {
            const FVector N=Wall.ImpactNormal.GetSafeNormal2D();
            FVector Tangent=FVector::CrossProduct(FVector::UpVector,N);
            const double Dot=FVector::DotProduct(Direction,Tangent);
            Tangent*=FMath::Abs(Dot)>.20?FMath::Sign(Dot):double(WallSide);
            if (GetWorld()->SweepTestByChannel(Origin,Origin+Tangent*182.,FQuat::Identity,
                ECC_Pawn,FCollisionShape::MakeSphere(32),Query)) Tangent*=-1.;
            EscapeDir=(Tangent+N*.16).GetSafeNormal2D();
            Direction=EscapeDir;
            EscapeUntil=Now+.32f;
        }
    }
    if (Stuck>.4f)
    {
        if (Move->IsFalling()) Move->Clamber();
        else Unit->Jump();
        Direction = FVector::CrossProduct(FVector::UpVector,Direction);
        if (Stuck>1.1f) {
            WallSide*=-1;
            EscapeDir=Direction*WallSide;
            EscapeUntil=Now+.55f;
            Move->Boost(); Stuck=0;
        }
    }
    else Unit->StopJumping();
    Unit->AddMovementInput(Direction);
    if (UnderFire && Disengage && Enemy && Now>DodgeAt && Move->BoostRemaining()<=0)
    {
        Move->Boost();
        DodgeAt=Now+4.f;
    }
    if (Now<NextShot || Unit->Combat->bReloading) return;
    if (!Unit->Combat->Ammo || (!Enemy && Now-SeenAt>.65f && Unit->Combat->Ammo<=6 && Unit->Combat->Reserve))
    {
        if (Unit->Combat->Reserve) Unit->Combat->Reload();
        else Unit->Combat->Swap();
        NextShot = Now+.5f;
    }
    else if (Enemy && Now>=ReactAt && FVector::DotProduct(GetControlRotation().Vector(),Look.GetSafeNormal())>.998)
    {
        if (Best<150) Unit->Combat->Melee();
        else { Unit->Combat->StartFire(); Unit->Combat->StopFire(); }
        NextShot = Now+.51f+.12f*FMath::Sin(Phase);
    }
}






