#include "Slayer.h"
#include "Nexus.h"
#include "Foundry.h"
#include "FluxCombat.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "DrawDebugHelpers.h"
#include "Misc/CommandLine.h"

void ARoster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARoster, Team);
    DOREPLIFETIME(ARoster, Assists);
    DOREPLIFETIME(ARoster, Kills);
    DOREPLIFETIME(ARoster, Deaths);
    DOREPLIFETIME(ARoster, ReturnAt);
    DOREPLIFETIME(ARoster, AppearanceCode);
    DOREPLIFETIME(ARoster, AppearanceLogo);
    DOREPLIFETIME(ARoster, AppearanceReady);
}

void ARoster::SetAppearance(int32 Code,int32 Logo)
{
    if (!HasAuthority()) return;
    AppearanceCode = Code;
    AppearanceLogo = Logo;
    AppearanceReady = true;
    ForceNetUpdate();
}

void ARoundState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARoundState, Menu);
    DOREPLIFETIME(ARoundState, Editing);
    DOREPLIFETIME(ARoundState, Variant);
    DOREPLIFETIME(ARoundState, Red);
    DOREPLIFETIME(ARoundState, Blue);
    DOREPLIFETIME(ARoundState, StartAt);
    DOREPLIFETIME(ARoundState, EndAt);
    DOREPLIFETIME(ARoundState, ResetAt);
    DOREPLIFETIME(ARoundState, Feed);
    DOREPLIFETIME(ARoundState, FeedAt);
    DOREPLIFETIME(ARoundState, ReadyAt);
    DOREPLIFETIME(ARoundState, ScoreLimit);
    DOREPLIFETIME(ARoundState, Winner);
    DOREPLIFETIME(ARoundState, bScoreVictory);
    DOREPLIFETIME(ARoundState, Results);
}

void ARoundState::OnRep_Winner()
{
    if (Winner != SlayerRules::Undecided) OnMatchEnded.Broadcast();
}

SlayerRules::EPhase ARoundState::Phase() const
{
    return SlayerRules::PhaseAt(Editing || Menu,GetServerWorldTimeSeconds(),StartAt,EndAt,ResetAt);
}

// Travelling to the default map with no options lands in the front end. From the server this is a client RPC.
static void TravelToMenu(APlayerController* PC)
{
    PC->ClientTravel(TEXT("/Engine/Maps/Entry"),TRAVEL_Absolute);
}

void LeaveMatch(APlayerController* PC)
{
    if (!PC || !PC->IsLocalController()) return;
    if (auto* Stats = PC->GetPlayerState<ARoster>()) Stats->ServerLeave();
    // Not joined yet, so the server holds nothing to clean.
    else TravelToMenu(PC);
}

void ARoster::ServerLeave_Implementation()
{
    auto* Mode = GetWorld()->GetAuthGameMode<ASlayerMode>();
    auto* PC = Cast<APlayerController>(GetOwner());
    if (Mode && PC) Mode->Leave(PC);
}

FSlayerLine MakeSlayerLine(const ARoster& Stats)
{
    FSlayerLine Line;
    Line.Name = Stats.GetPlayerName();
    Line.PlayerId = Stats.GetPlayerId();
    Line.Team = Stats.Team;
    Line.Kills = Stats.Kills;
    Line.Deaths = Stats.Deaths;
    Line.Assists = Stats.Assists;
    return Line;
}

void ARoundState::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    if (!GetWorld()->IsGameWorld()) return;
    if (HasAuthority())
    {
        Editing = GetNetMode() == NM_Standalone && FParse::Param(FCommandLine::Get(),TEXT("Foundry"));
        Menu = !Editing && GetNetMode() == NM_Standalone && !FParse::Param(FCommandLine::Get(),TEXT("QuickPlay"));
        ReadyAt.Init(0.f,256);
    }
    FActorSpawnParameters Spawn;
    Spawn.Name=TEXT("NexusRuntime");
    if (auto* Arena = GetWorld()->SpawnActor<ANexus>(Spawn)) InitFoundry(this,Arena);
}

bool ARoundState::Live() const
{
    if (SlayerRules::ScoreReached(Red,Blue,ScoreLimit)) return false;
    return Phase() == SlayerRules::EPhase::Active && GetServerWorldTimeSeconds() < EndAt;
}

ASlayerMode::ASlayerMode()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
    DefaultPawnClass = AVanguard::StaticClass();
    PlayerStateClass = ARoster::StaticClass();
    GameStateClass = ARoundState::StaticClass();
    HUDClass = AVisor::StaticClass();
}

void ASlayerMode::StartPlay()
{
    Super::StartPlay();
    FillAt = GetWorld()->GetTimeSeconds() + .3f;
}

void ASlayerMode::PreLogin(const FString& Options,const FString& Address,const FUniqueNetIdRepl& UniqueId,FString& ErrorMessage)
{
    Super::PreLogin(Options,Address,UniqueId,ErrorMessage);
    if (ErrorMessage.IsEmpty() && GetNumPlayers() >= SlayerRules::Seats)
        ErrorMessage = TEXT("All eight seats in Nexus are occupied.");
    if (ErrorMessage.IsEmpty() && bHostClosing)
        ErrorMessage = TEXT("The host has ended the match.");
}

// Re-check capacity after map loading. Several clients can pass PreLogin in parallel.
APlayerController* ASlayerMode::Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal,
    const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    if (GetNumPlayers() >= SlayerRules::Seats)
    {
        ErrorMessage = TEXT("All eight seats in Nexus are occupied.");
        return nullptr;
    }
    if (bHostClosing)
    {
        ErrorMessage = TEXT("The host has ended the match.");
        return nullptr;
    }
    return Super::Login(NewPlayer,InRemoteRole,Portal,Options,UniqueId,ErrorMessage);
}

bool ASlayerMode::PlayerCanRestart_Implementation(APlayerController* PC)
{
    const auto* Stats = PC ? PC->GetPlayerState<ARoster>() : nullptr;
    const auto* Round = GetGameState<ARoundState>();
    // An inactive player in the menu could otherwise click their way back to a pawn.
    if (bHostClosing || (bPawnsCleared && Round && Round->Menu)) return false;
    return Stats && !Stats->bLeaving &&
        SlayerRules::CanRespawn(GetWorld()->GetTimeSeconds(),Stats->ReturnAt,Round && Round->ResetAt > 0) &&
        Super::PlayerCanRestart_Implementation(PC);
}

static void RetirePilot(ASimPilot* Pilot)
{
    if (APawn* Body = Pilot->GetPawn()) Body->Destroy();
    Pilot->Destroy();
}

void ASlayerMode::Leave(APlayerController* PC)
{
    auto* Round = GetGameState<ARoundState>();
    auto* Stats = PC ? PC->GetPlayerState<ARoster>() : nullptr;
    if (!Round || !Stats || Stats->bLeaving || bHostClosing) return;
    if (GetNetMode() == NM_Standalone)
    {
        CloseMatch();
        Round->Editing = false;
        Round->Menu = true;
        return;
    }
    if (PC->IsLocalController())
    {
        // Listen host: the match ends for everyone.
        bHostClosing = true;
        CloseMatch();
        for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
            if (APlayerController* Other = It->Get())
                if (!Other->IsLocalController()) TravelToMenu(Other);
        // Let the clients' travel go out before the host closes the net driver.
        GetWorldTimerManager().SetTimer(HostExit,
            FTimerDelegate::CreateWeakLambda(PC,[PC]() { TravelToMenu(PC); }),.5f,false);
        return;
    }
    Stats->bLeaving = true;
    if (APawn* Body = PC->GetPawn())
    {
        PC->UnPossess();
        Body->Destroy();
    }
    for (TActorIterator<AFluxOrb> Orb(GetWorld()); Orb; ++Orb)
        if (Orb->Credit.Get() == PC) Orb->Destroy();
    for (TActorIterator<AFluxDrop> Drop(GetWorld()); Drop; ++Drop)
        if (Drop->GetOwner() == Stats) Drop->Destroy();
    SlayerRules::ResetStats(*Stats);
    Stats->Team = -1;
    Stats->ForceNetUpdate();
    TravelToMenu(PC);
}

void ASlayerMode::CloseMatch()
{
    auto* Round = GetGameState<ARoundState>();
    if (!Round) return;
    for (TActorIterator<ASimPilot> It(GetWorld()); It; ++It) RetirePilot(*It);
    for (auto It = GetWorld()->GetControllerIterator(); It; ++It)
    {
        AController* C = It->Get();
        if (APawn* Body = C ? C->GetPawn() : nullptr)
        {
            C->UnPossess();
            Body->Destroy();
        }
    }
    // Bodies still waiting out their death are already unpossessed.
    for (TActorIterator<AVanguard> It(GetWorld()); It; ++It)
        if (It->HP <= 0) It->Destroy();
    ClearMatch();
    Round->StartAt = Round->EndAt = Round->ResetAt = 0;
    bPawnsCleared = true;
}

void ASlayerMode::RestartPlayer(AController* C)
{
    if (!C || C->IsPendingKillPending()) return;
    const auto* Stats = C->GetPlayerState<ARoster>();
    if (Stats && Stats->bLeaving) return;
    // FindPlayerStart would turn "no start" into the world origin, so choose here.
    if (AActor* Start = ChoosePlayerStart(C)) RestartPlayerAtPlayerStart(C,Start);
}

void ASlayerMode::Assign(AController* C)
{
    auto* Stats = C->GetPlayerState<ARoster>();
    if (!Stats || Stats->Team >= 0) return;
    int32 Humans[2] = {}, Total[2] = {};
    ASimPilot* Replace[2] = {};
    for (APlayerState* Other : GameState->PlayerArray)
    {
        auto* Peer = Cast<ARoster>(Other);
        if (!Peer || Peer->Team < 0 || Peer->Team > 1) continue;
        const int Side = Peer->Team;
        ++Total[Side];
        if (auto* Pilot = Cast<ASimPilot>(Peer->GetOwner())) Replace[Side] = Pilot;
        else ++Humans[Side];
    }
    const bool bHuman = C->IsPlayerController();
    const int32 Side = SlayerRules::PickTeam(Humans,Total,bHuman);
    if (SlayerRules::MustReplaceBot(bHuman,Total[Side]) && Replace[Side]) RetirePilot(Replace[Side]);
    Stats->Team = Side;
    Stats->ForceNetUpdate();
}

void ASlayerMode::HandleStartingNewPlayer_Implementation(APlayerController* PC)
{
    Assign(PC);
    Super::HandleStartingNewPlayer_Implementation(PC);
}

AActor* ASlayerMode::ChoosePlayerStart_Implementation(AController* C)
{
    // Login may request a provisional point before team assignment. Restart always re-evaluates.
    auto* Stats = C ? C->GetPlayerState<ARoster>() : nullptr;
    const int Side = Stats && Stats->Team == 1 ? 1 : 0;
    const FName TeamTag(Side ? TEXT("Blue") : TEXT("Red"));
    UWorld* World = GetWorld();
    const double Now = World->GetTimeSeconds();
    APlayerStart* Best = nullptr;
    APlayerStart* Crowded = nullptr;
    double BestScore = -1.e10, CrowdedScore = -1.e10;
    const UCapsuleComponent* Capsule = GetDefault<AVanguard>()->GetCapsuleComponent();
    // Slightly short, so resting on the floor does not read as blocked.
    const FCollisionShape Body = FCollisionShape::MakeCapsule(Capsule->GetUnscaledCapsuleRadius(),
        Capsule->GetUnscaledCapsuleHalfHeight()-2.f);
    const bool DebugStarts = FParse::Param(FCommandLine::Get(),TEXT("ShowSpawns"));
    for (TActorIterator<APlayerStart> It(World); It; ++It)
    {
        if (It->PlayerStartTag != TeamTag) continue;
        const FVector Spot = It->GetActorLocation();
        double Rank = -FMath::Abs(Spot.Y)*.02;
        for (TActorIterator<AVanguard> Pawn(World); Pawn; ++Pawn)
        {
            auto* Peer = Pawn->GetPlayerState<ARoster>();
            if (!Peer || Pawn->HP <= 0) continue;
            const FVector From = Pawn->GetActorLocation();
            const double Dist = FVector::Dist(Spot,From);
            if (Dist < 170) Rank -= 100000;
            if (Peer->Team == Side)
            {
                if (Dist > 350 && Dist < 1700) Rank += 25;
                continue;
            }
            Rank -= FMath::Max(0.,2200.-Dist)*.45;
            FCollisionQueryParams Params(SCENE_QUERY_STAT(NexusSpawn),false,*Pawn);
            const FVector Eye = Pawn->GetPawnViewLocation();
            if (!World->LineTraceTestByChannel(Eye,Spot+FVector(0,0,50),ECC_Visibility,Params))
            {
                Rank -= 750;
                if (FVector::DotProduct(Pawn->GetBaseAimRotation().Vector(),(Spot-Eye).GetSafeNormal()) > .8)
                    Rank -= 800;
            }
        }
        for (const auto& Loss : Danger)
            Rank -= FMath::Max(0.,8.-(Now-Loss.Value))*FMath::Max(0.,1.-FVector::Dist(Spot,Loss.Key)/1550.)*70;
        if (DebugStarts)
            DrawDebugString(World,Spot,FString::Printf(TEXT("%.1f"),Rank),nullptr,FColor::Yellow,4);
        if (World->OverlapBlockingTestByChannel(Spot,FQuat::Identity,ECC_Pawn,Body,
            FCollisionQueryParams(SCENE_QUERY_STAT(NexusSpawnRoom),false,*It)))
        {
            if (Rank > CrowdedScore) { CrowdedScore=Rank; Crowded=*It; }
        }
        else if (Rank > BestScore) { BestScore=Rank; Best=*It; }
    }
    if (Best && DebugStarts)
        DrawDebugSphere(World,Best->GetActorLocation(),90,12,FColor::Green,false,4);
    if (Best) return Best;
    // Never an untagged or enemy start. A blocked team start lets the engine adjust or refuse, then we retry.
    if (Now-SpawnWarnedAt > 5)
    {
        SpawnWarnedAt = Now;
        UE_LOG(LogTemp,Warning,TEXT("Eternum spawn: no %s %s start"),
            Crowded ? TEXT("unblocked") : TEXT("tagged"),*TeamTag.ToString());
    }
    return Crowded;
}

void ASlayerMode::HandleElimination(AVanguard* Unit, ARoster* Victim, ARoster* Killer)
{
    auto* Round = GetGameState<ARoundState>();
    if (!Unit || !Victim || !Round) return;
    const float Now = Round->GetServerWorldTimeSeconds();
    if (SlayerRules::Eliminate(*Victim,Killer,Round->Red,Round->Blue,Now,RespawnDelay))
    {
        for (const auto& Hit : Unit->Assisting)
        {
            ARoster* Helper = Hit.Key.Get();
            if (!Helper || Helper == Killer || Helper->Team == Victim->Team ||
                !SlayerRules::AssistEarned(Now,Hit.Value,AssistSeconds)) continue;
            ++Helper->Assists;
            Helper->ForceNetUpdate();
        }
        Killer->ForceNetUpdate();
    }
    Unit->Assisting.Reset();
    Victim->ForceNetUpdate();
    Danger.Add(Unit->GetActorLocation(),Now);
    Round->FeedAt = Now;
    Round->Feed = (Killer ? Killer->GetPlayerName() : FString(TEXT("NEXUS"))) + TEXT("   /   ") + Victim->GetPlayerName();
    UE_LOG(LogTemp,Display,TEXT("Eternum elimination %s score %d-%d"),*Round->Feed,Round->Red,Round->Blue);
}

void ASlayerMode::EndMatch()
{
    auto* Round = GetGameState<ARoundState>();
    Round->ResetAt = GetWorld()->GetTimeSeconds() + FMath::Max(ResultsSeconds,1.f);
    Round->bScoreVictory = SlayerRules::ScoreReached(Round->Red,Round->Blue,Round->ScoreLimit);
    Round->Results.Reset();
    for (APlayerState* Entry : Round->PlayerArray)
    {
        const auto* Stats = Cast<ARoster>(Entry);
        if (!Stats || Stats->Team < 0) continue;
        Round->Results.Add(MakeSlayerLine(*Stats));
    }
    Round->Results.Sort([](const FSlayerLine& A,const FSlayerLine& B)
    {
        if (A.Team != B.Team) return A.Team < B.Team;
        return A.Kills != B.Kills ? A.Kills > B.Kills : A.Deaths < B.Deaths;
    });
    Round->Winner = SlayerRules::WinnerOf(Round->Red,Round->Blue);
    Round->OnRep_Winner();
    Round->ForceNetUpdate();
}

void ASlayerMode::ClearMatch()
{
    auto* Round = GetGameState<ARoundState>();
    SlayerRules::ResetScores(*Round);
    Round->ReadyAt.Init(0.f,256);
    Danger.Reset();
    for (TActorIterator<AFluxOrb> Orb(GetWorld()); Orb; ++Orb) Orb->Destroy();
    for (TActorIterator<AFluxDrop> Drop(GetWorld()); Drop; ++Drop) Drop->Destroy();
    for (APlayerState* Entry : Round->PlayerArray)
    {
        auto* Stats = Cast<ARoster>(Entry);
        if (!Stats) continue;
        SlayerRules::ResetStats(*Stats);
        Stats->ForceNetUpdate();
    }
    Round->ForceNetUpdate();
}

void ASlayerMode::ResetRound()
{
    auto* Round = GetGameState<ARoundState>();
    const float Now = GetWorld()->GetTimeSeconds();
    ClearMatch();
    bPawnsCleared = false;
    Round->ScoreLimit = KillLimit;
    Round->StartAt = Now + FMath::Max(CountdownSeconds,0.f);
    Round->EndAt = Round->StartAt + FMath::Max(RoundSeconds,1.f);
    Round->ResetAt = 0;
    for (APlayerState* Entry : Round->PlayerArray)
    {
        if (auto* C = Cast<AController>(Entry->GetOwner()))
        {
            if (APawn* Pawn = C->GetPawn()) Pawn->Destroy();
            if (auto* Pilot = Cast<ASimPilot>(C)) Pilot->RouteStep = -1;
        }
    }
    for (APlayerState* Entry : Round->PlayerArray)
        if (auto* C = Cast<AController>(Entry->GetOwner())) RestartPlayer(C);
    Round->ForceNetUpdate();
}

void ASlayerMode::Tick(float D)
{
    Super::Tick(D);
    auto* Round = GetGameState<ARoundState>();
    if (!Round || bHostClosing) return;
    const float Now = GetWorld()->GetTimeSeconds();
    if (Round->Menu || Round->Editing || GetNumPlayers() == 0)
    {
        for (TActorIterator<ASimPilot> It(GetWorld()); It; ++It) RetirePilot(*It);
        // Leaving a match: nothing from it may carry into the menu, editor or next session.
        // Escape sets Menu directly, so pawns go here too. The editor keeps its hidden pawn.
        if (Round->EndAt > 0)
        {
            if (Round->Menu) CloseMatch();
            else ClearMatch();
        }
        Round->StartAt = Round->EndAt = Round->ResetAt = 0;
        return;
    }
    if (Round->EndAt <= 0) ResetRound();
    if (Round->ResetAt > 0)
    {
        if (Now >= Round->ResetAt) ResetRound();
        return;
    }
    if (SlayerRules::MatchOver(Round->Red,Round->Blue,Round->ScoreLimit,Now,Round->EndAt))
    {
        EndMatch();
        return;
    }
    if (Now >= FillAt)
    {
        FillAt = Now + 1.f;
        for (auto It=Danger.CreateIterator(); It; ++It)
            if (Now-It.Value() > 8) It.RemoveCurrent();
        if (!FParse::Param(FCommandLine::Get(),TEXT("NoBots")))
        {
            const int32 Open = SlayerRules::BotsNeeded(Round->PlayerArray.Num());
            for (int32 I=0; I<Open; ++I)
            {
                auto* Pilot = GetWorld()->SpawnActor<ASimPilot>();
                if (!Pilot) break;
                auto* Stats = Pilot->GetPlayerState<ARoster>();
                if (!Stats) { Pilot->Destroy(); break; }
                Stats->SetIsABot(true);
                Stats->SetPlayerName(FString::Printf(TEXT("SIM %02d"),Pilot->GetUniqueID()%100));
                Assign(Pilot);
            }
        }
    }
    for (APlayerState* Entry : Round->PlayerArray)
    {
        auto* Stats = Cast<ARoster>(Entry);
        if (!Stats || Stats->Team < 0 || Stats->ReturnAt > Now || Stats->IsOnlyASpectator()) continue;
        auto* C = Cast<AController>(Stats->GetOwner());
        if (!IsValid(C) || C->GetPawn()) continue;
        RestartPlayer(C);
        Stats->ReturnAt = C->GetPawn() ? 0.f : Now + .25f;
        Stats->ForceNetUpdate();
    }
}
