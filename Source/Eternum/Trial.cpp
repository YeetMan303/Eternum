#include "UnrealClient.h"
#include "Slayer.h"
#include "FluxCombat.h"
#include "FluxMovement.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"

// Call alongside AVanguard::Controls during a live round. InputKey events are
// consumed on the next controller input pass, just like physical keyboard input.
void RunTrial(AVanguard* Unit, float Delta)
{
#if !UE_BUILD_SHIPPING
    static const bool Enabled = FParse::Param(FCommandLine::Get(),TEXT("FluxTrial"));
    static const bool Direct = FParse::Param(FCommandLine::Get(),TEXT("DirectTrial"))
        && FParse::Param(FCommandLine::Get(),TEXT("NoBots"))
        && FParse::Param(FCommandLine::Get(),TEXT("QuickPlay"));
    if (!Enabled || !IsValid(Unit) || Unit->GetNetMode()!=NM_Standalone || !Unit->IsLocallyControlled()) return;
    APlayerController* PC = Cast<APlayerController>(Unit->GetController());
    UFluxMovement* Move = Cast<UFluxMovement>(Unit->GetCharacterMovement());
    if (!PC || !PC->PlayerInput || !Move) return;

    enum class EStep : uint8 { Ground, Jump, Held, Charge, Released, Dive, Done };
    struct FTrial
    {
        TWeakObjectPtr<UWorld> World;
        EStep Phase = EStep::Ground;
        float Time = 0;
        FVector Start = FVector::ZeroVector;
        FVector Target = FVector::ZeroVector;
        FRotator View = FRotator::ZeroRotator;
        TWeakObjectPtr<ASimPilot> Pilot;
        TWeakObjectPtr<AVanguard> Victim;
        int32 InitialKills=0;
    };
    static FTrial Run;
    if (Run.World.Get()!=Unit->GetWorld())
    {
        Run=FTrial{};
        Run.World=Unit->GetWorld();
        Run.View=PC->GetControlRotation();
        UE_LOG(LogTemp,Display,TEXT("FluxTrial START standalone keyboard input"));
    }
    if (Run.Phase==EStep::Done) return;
    auto Cleanup=[]()
    {
        if (Run.Victim.IsValid()) Run.Victim->Destroy();
        if (Run.Pilot.IsValid()) Run.Pilot->Destroy();
    };
    ARoster* Self=Unit->GetPlayerState<ARoster>();
    // A swept collision may resolve before the next frame observes IsDiving.
    if (Direct && (Run.Phase==EStep::Released || Run.Phase==EStep::Dive)
        && Self && Self->Kills==Run.InitialKills+1 && (!Run.Victim.IsValid() || Run.Victim->HP<=0))
    {
        UE_LOG(LogTemp,Display,TEXT("DirectTrial PASS full-charge direct impact eliminated 200 shield + 100 HP, credited kill"));
        UE_LOG(LogTemp,Display,TEXT("FluxTrial PASS jump hold aim release direct kill"));
        PC->SetControlRotation(Run.View);
        Cleanup();
        Run.Phase=EStep::Done;
        return;
    }
    Run.Time+=Delta;
    auto Key=[PC](const FKey& K,bool Pressed)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Pressed ? IE_Pressed : IE_Released,Pressed ? 1.f : 0.f,false,FPlatformTime::Cycles64()));
    };
    if (Run.Time>4.f)
    {
        if (Direct)
        {
            UE_LOG(LogTemp,Error,TEXT("DirectTrial FAIL timeout victim alive=%d kills=%d"),
                int(Run.Victim.IsValid()),Self?Self->Kills:-1);
            Cleanup();
        }
        Key(EKeys::SpaceBar,false);
        Key(EKeys::V,false);
        PC->SetControlRotation(Run.View);
        UE_LOG(LogTemp,Error,TEXT("FluxTrial FAIL timeout phase=%d air=%d charge=%.2f dive=%d"),
            int(Run.Phase),int(Move->IsFalling()),Move->PoundAlpha(),int(Move->IsDiving()));
        Run.Phase=EStep::Done;
        return;
    }

    const FVector Pos=Unit->GetActorLocation();
    switch (Run.Phase)
    {
    case EStep::Ground:
        if (Run.Time>.15f && Move->IsMovingOnGround())
        {
            Run.Start=Pos;
            Key(EKeys::SpaceBar,true);
            Run.Phase=EStep::Jump;
            UE_LOG(LogTemp,Display,TEXT("FluxTrial Space down at %s"),*Pos.ToCompactString());
        }
        break;
    case EStep::Jump:
        if (Move->IsFalling() && Pos.Z>Run.Start.Z+56)
        {
            Key(EKeys::SpaceBar,false);
            PC->SetControlRotation(FRotator(-63,Run.View.Yaw,0));
            Key(EKeys::V,true);
            Run.Phase=EStep::Held;
            UE_LOG(LogTemp,Display,TEXT("FluxTrial jump observed, V down at %.2fs"),Run.Time);
        }
        break;
    case EStep::Held:
        if (Move->IsAimingPound())
        {
            Run.Phase=EStep::Charge;
            UE_LOG(LogTemp,Display,TEXT("FluxTrial charge started at %.2fs"),Run.Time);
        }
        break;
    case EStep::Charge:
        if (Move->PoundAlpha()>=1.f && Move->GetPoundTarget(Run.Target))
        {
            Key(EKeys::V,false);
            if (Direct)
            {
                UWorld* World=Unit->GetWorld();
                ASimPilot* Pilot=World->SpawnActor<ASimPilot>();
                Run.Pilot=Pilot;
                ARoster* Enemy=Pilot?Pilot->GetPlayerState<ARoster>():nullptr;
                AVanguard* Victim=World->SpawnActor<AVanguard>(Run.Target+FVector(0,0,98),FRotator::ZeroRotator);
                Run.Victim=Victim;
                if (!Enemy || !Self || !Victim)
                {
                    UE_LOG(LogTemp,Error,TEXT("DirectTrial FAIL stationary enemy setup"));
                    Cleanup();
                    PC->SetControlRotation(Run.View);
                    Run.Phase=EStep::Done;
                    return;
                }
                Enemy->Team=1-Self->Team;
                Enemy->SetIsABot(true);
                Enemy->SetPlayerName(TEXT("Impact target"));
                Pilot->Possess(Victim);
                Pilot->SetActorTickEnabled(false);
                Victim->Shield=200.f;
                Victim->HP=100.f;
                Run.InitialKills=Self->Kills;
                UE_LOG(LogTemp,Display,TEXT("DirectTrial START victim=%s shield=%.1f hp=%.1f"),
                    *Victim->GetActorLocation().ToCompactString(),Victim->Shield,Victim->HP);
            }
            if (!FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))) FScreenshotRequest::RequestScreenshot(false); Run.Phase=EStep::Released;
            UE_LOG(LogTemp,Display,TEXT("FluxTrial charge full, V up at %.2fs target=%s"),Run.Time,*Run.Target.ToCompactString());
        }
        break;
    case EStep::Released:
        if (Move->IsDiving())
        {
            Run.Phase=EStep::Dive;
            UE_LOG(LogTemp,Display,TEXT("FluxTrial dive at %.2fs speed=%.1f"),Run.Time,Unit->GetVelocity().Size());
        }
        break;
    case EStep::Dive:
        if (!Direct && Move->IsMovingOnGround())
        {
            const double ErrorCm=FVector::Dist2D(Pos,Run.Target);
            const bool Passed=ErrorCm<15. && FVector::Dist2D(Run.Start,Pos)>50. && !Move->IsDiving();
            PC->SetControlRotation(Run.View);
            UE_LOG(LogTemp,Display,TEXT("FluxTrial land at %.2fs location=%s horizontal error=%.1fcm"),
                Run.Time,*Pos.ToCompactString(),ErrorCm);
            if (Passed) { UE_LOG(LogTemp,Display,TEXT("FluxTrial PASS jump hold aim release dive landing")); }
            else { UE_LOG(LogTemp,Error,TEXT("FluxTrial FAIL landing missed requested target")); }
            Run.Phase=EStep::Done;
        }
        break;
    case EStep::Done:
        break;
    }
#endif
}

#if !UE_BUILD_SHIPPING
// Development-only standalone test. Use the same controller events as a human
// and call the authoritative pickup handler directly for deterministic loadouts.
static void RunSlotTrial(AVanguard* Unit,float D)
{
    if (!IsValid(Unit) || Unit->GetNetMode()!=NM_Standalone || !Unit->IsLocallyControlled()) return;
    APlayerController* PC=Cast<APlayerController>(Unit->GetController());
    UFluxCombat* Gun=Unit->Combat;
    if (!PC || !PC->PlayerInput || !Gun) return;
    struct FSlotRun
    {
        TWeakObjectPtr<UWorld> World;
        FKey Held;
        float Wait=.2f;
        int32 Stage=0;
    };
    static FSlotRun Run;
    if (Run.World.Get()!=Unit->GetWorld())
    {
        Run=FSlotRun{};
        Run.World=Unit->GetWorld();
        UE_LOG(LogTemp,Display,TEXT("SlotTrial START keyboard, wheel and pickup"));
    }
    if (Run.Stage<0) return;
    auto Key=[PC](const FKey& K,bool Down)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),K,
            Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
    };
    if (Run.Held.IsValid())
    {
        Key(Run.Held,false);
        Run.Held=FKey();
    }
    Run.Wait-=D;
    if (Run.Wait>0) return;
    auto Tap=[&](const FKey& K){Key(K,true); Run.Held=K;};
    auto Matches=[Gun](int32 Slot,int32 Id,int32 Clip,int32 Stock,int32 Stowed,int32 OtherClip,int32 OtherStock)
    {
        return Gun->ActiveSlot==Slot && Gun->WeaponId==Id && Gun->Ammo==Clip &&
            Gun->Reserve==Stock && Gun->OtherId==Stowed && Gun->OtherAmmo==OtherClip &&
            Gun->OtherReserve==OtherStock && !Gun->bReloading;
    };
    UE_LOG(LogTemp,Display,TEXT("SlotTrial step=%d slot=%d weapon=%d %d/%d stowed=%d %d/%d"),
        Run.Stage,Gun->ActiveSlot,Gun->WeaponId,Gun->Ammo,Gun->Reserve,
        Gun->OtherId,Gun->OtherAmmo,Gun->OtherReserve);
    Run.Wait=.45f;
    switch (Run.Stage++)
    {
    case 0:
        if (!Matches(1,0,36,108,1,12,48)) break;
        Gun->StartFire(); Gun->StopFire();
        Tap(EKeys::Two); // queue the change while the rifle burst is committed
        Run.Wait=.95f;
        return;
    case 1:
        if (!Matches(2,1,12,48,0,33,108)) break;
        Gun->StartFire(); Gun->StopFire();
        return;
    case 2:
        if (!Matches(2,1,11,48,0,33,108)) break;
        Gun->Reload();
        if (!Gun->bReloading) break;
        Tap(EKeys::One);
        return;
    case 3:
        if (!Matches(1,0,33,108,1,11,48)) break;
        Tap(EKeys::MouseScrollUp);
        return;
    case 4:
        if (!Matches(2,1,11,48,0,33,108) || !Gun->Pickup(6)) break;
        return;
    case 5:
        if (!Matches(2,6,15,45,0,33,108)) break;
        Gun->StartFire(); Gun->StopFire();
        Run.Wait=.6f;
        return;
    case 6:
        if (!Matches(2,6,14,45,0,33,108)) break;
        Tap(EKeys::MouseScrollDown);
        return;
    case 7:
        if (!Matches(1,0,33,108,6,14,45) || !Gun->Pickup(2)) break;
        return;
    case 8:
        if (!Matches(1,2,40,120,6,14,45)) break;
        Tap(EKeys::Two);
        return;
    case 9:
        if (!Matches(2,6,14,45,2,40,120)) break;
        UE_LOG(LogTemp,Display,TEXT("SlotTrial PASS keys 1/2, wheel up/down, burst, reload cancel, both replacements and ammo"));
        Run.Stage=-1;
        return;
    }
    UE_LOG(LogTemp,Error,TEXT("SlotTrial FAIL step=%d"),Run.Stage-1);
    Run.Stage=-1;
}
#endif

// Opt-in, standalone only. Exercise the same firing component and history
// sampling as a human player, with a stationary opponent in the spawn corridor.
void RunRange(AVanguard* Unit,float D)
{
#if !UE_BUILD_SHIPPING
    static const bool Slots=FParse::Param(FCommandLine::Get(),TEXT("SlotTrial"))
        && FParse::Param(FCommandLine::Get(),TEXT("NoBots"))
        && FParse::Param(FCommandLine::Get(),TEXT("QuickPlay"))
        && !FParse::Param(FCommandLine::Get(),TEXT("FluxTrial"));
    if (Slots) { RunSlotTrial(Unit,D); return; }
    static const bool Enabled = FParse::Param(FCommandLine::Get(),TEXT("RangeTrial"))
        && FParse::Param(FCommandLine::Get(),TEXT("NoBots"))
        && FParse::Param(FCommandLine::Get(),TEXT("QuickPlay"))
        && !FParse::Param(FCommandLine::Get(),TEXT("FluxTrial"));
    if (!Enabled || !IsValid(Unit) || Unit->GetNetMode()!=NM_Standalone || !Unit->IsLocallyControlled()) return;
    APlayerController* PC = Cast<APlayerController>(Unit->GetController());
    ARoster* Self = Unit->GetPlayerState<ARoster>();
    UFluxCombat* Gun = Unit->Combat;
    UWorld* World = Unit->GetWorld();
    if (!PC || !Self || !Gun) return;
    struct FRangeState
    {
        TWeakObjectPtr<UWorld> WorldRef;
        TWeakObjectPtr<ASimPilot> Controller;
        TWeakObjectPtr<AVanguard> Target;
        int32 Fired=0, Kills=0;
        float Time=0, Next=.38f;
        bool Passed=true, Done=false;
    };
    static FRangeState R;
    if (R.WorldRef.Get()!=World)
    {
        R=FRangeState{};
        R.WorldRef=World;
        R.Kills=Self->Kills;
        ASimPilot* Pilot=World->SpawnActor<ASimPilot>();
        R.Controller=Pilot;
        ARoster* Enemy=Pilot ? Pilot->GetPlayerState<ARoster>() : nullptr;
        if (!Enemy || Gun->WeaponId!=0 || Gun->Ammo!=36 || Gun->Reserve!=108)
        {
            UE_LOG(LogTemp,Error,TEXT("RangeTrial FAIL controller or starting loadout"));
            if (Pilot) Pilot->Destroy();
            R.Done=true;
            return;
        }
        Pilot->SetActorTickEnabled(false);
        Enemy->Team=1-Self->Team;
        Enemy->SetIsABot(true);
        Enemy->SetPlayerName(TEXT("Range target"));
        Unit->SetActorLocation(FVector(-3700,-725,108),false,nullptr,ETeleportType::TeleportPhysics);
        AVanguard* Target=World->SpawnActor<AVanguard>(FVector(-3700,725,108),FRotator(0,-90,0));
        if (!Target)
        {
            UE_LOG(LogTemp,Error,TEXT("RangeTrial FAIL blocked spawn"));
            Pilot->Destroy();
            R.Done=true;
            return;
        }
        Pilot->Possess(Target);
        Pilot->SetActorTickEnabled(false);
        R.Target=Target;
        UE_LOG(LogTemp,Display,TEXT("RangeTrial START stationary target, 14.5m"));
    }
    if (R.Done) return;
    R.Time+=D;
    AVanguard* Target=R.Target.Get();
    if (Target)
    {
        const FVector Aim=Target->GetActorLocation()+FVector(0,0,R.Fired>=3?74.:15.);
        PC->SetControlRotation((Aim-Unit->GetPawnViewLocation()).Rotation());
    }
    if (R.Time<R.Next) return;
    if (R.Fired<=2)
    {
        if (R.Fired)
        {
            const float Shield=Target?Target->Shield:-1.f;
            const float HP=Target?Target->HP:-1.f;
            R.Passed &= FMath::IsNearlyEqual(Shield,100.f-37.5f*R.Fired,.1f)
                && HP==100 && Gun->Ammo==36-3*R.Fired;
            UE_LOG(LogTemp,Display,TEXT("RangeTrial burst %d shield=%.1f hp=%.1f magazine=%d"),R.Fired,Shield,HP,Gun->Ammo);
        }
        if (R.Fired==0 && !FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))) FScreenshotRequest::RequestScreenshot(false); ++R.Fired;
        if (Target && R.Fired==3)
            PC->SetControlRotation((Target->GetActorLocation()+FVector(0,0,74)-Unit->GetPawnViewLocation()).Rotation());
        Gun->StartFire();
        Gun->StopFire();
        R.Next=R.Time+.55f;
        return;
    }
    if (R.Fired==3)
    {
        const bool Kill=(!Target || Target->HP<=0) && Self->Kills==R.Kills+1 && Gun->LastKillTime>0 &&
            Gun->LastBreakTime>0 && Gun->LastHeadTime>=Gun->LastBreakTime;
        R.Passed &= Kill && Gun->Ammo==27 && Gun->ConfirmedHits==9;
        UE_LOG(LogTemp,Display,TEXT("RangeTrial head kill=%d hits=%d magazine=%d break=%.3f head=%.3f"),
            int(Kill),Gun->ConfirmedHits,Gun->Ammo,Gun->LastBreakTime,Gun->LastHeadTime);
        Gun->Reload();
        R.Passed &= Gun->bReloading;
        R.Next=R.Time+Gun->ReloadDuration()+.25f;
        if (R.Fired==0 && !FParse::Param(FCommandLine::Get(),TEXT("nullrhi"))) FScreenshotRequest::RequestScreenshot(false); ++R.Fired;
        return;
    }
    R.Passed &= Gun->Ammo==36 && Gun->Reserve==99 && !Gun->bReloading;
    UE_LOG(LogTemp,Display,TEXT("RangeTrial reload magazine=%d reserve=%d"),Gun->Ammo,Gun->Reserve);
    if (R.Passed) { UE_LOG(LogTemp,Display,TEXT("RangeTrial PASS shield, head elimination, ammunition, reload")); }
    else { UE_LOG(LogTemp,Error,TEXT("RangeTrial FAIL inspect burst and reload checks")); }
    if (Target) Target->Destroy();
    if (R.Controller.IsValid()) R.Controller->Destroy();
    R.Done=true;
#endif
}

