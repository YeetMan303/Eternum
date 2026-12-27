#include "Slayer.h"
#include "Nexus.h"
#include "Foundry.h"
#include "FluxCombat.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "DrawDebugHelpers.h"
#include "Misc/CommandLine.h"

void ARoster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARoster, Team);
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
    if (const auto* Rules = GetWorld()->GetAuthGameMode<ASlayerMode>())
        if (FMath::Max(Red,Blue) >= Rules->KillLimit) return false;
    const double Clock = GetServerWorldTimeSeconds();
    return !Editing && !Menu && ResetAt == 0 && Clock >= StartAt && Clock < EndAt;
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
    if (ErrorMessage.IsEmpty() && GetNumPlayers() >= 8)
        ErrorMessage = TEXT("All eight seats in Nexus are occupied.");
}

// Re-check capacity after map loading. Several clients can pass PreLogin in parallel.
APlayerController* ASlayerMode::Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal,
    const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    if (GetNumPlayers() >= 8)
    {
        ErrorMessage = TEXT("All eight seats in Nexus are occupied.");
        return nullptr;
    }
    return Super::Login(NewPlayer,InRemoteRole,Portal,Options,UniqueId,ErrorMessage);
}

bool ASlayerMode::PlayerCanRestart_Implementation(APlayerController* PC)
{
    const auto* Stats = PC ? PC->GetPlayerState<ARoster>() : nullptr;
    const auto* Round = GetGameState<ARoundState>();
    return Stats && Stats->ReturnAt <= GetWorld()->GetTimeSeconds() &&
        (!Round || Round->ResetAt == 0) && Super::PlayerCanRestart_Implementation(PC);
}

static void RetirePilot(ASimPilot* Pilot)
{
    if (APawn* Body = Pilot->GetPawn()) Body->Destroy();
    Pilot->Destroy();
}

void ASlayerMode::Assign(AController* C)
{
    auto* Stats = C->GetPlayerState<ARoster>();
    if (!Stats || Stats->Team >= 0) return;
    int Humans[2] = {}, Total[2] = {};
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
    int Side = Total[0] <= Total[1] ? 0 : 1;
    if (C->IsPlayerController())
    {
        if (Humans[0] != Humans[1]) Side = Humans[0] < Humans[1] ? 0 : 1;
        if (Total[Side] >= 4 && Replace[Side]) RetirePilot(Replace[Side]);
    }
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
    double BestScore = -1.e10;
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
        if (Rank > BestScore) { BestScore=Rank; Best=*It; }
    }
    if (Best && DebugStarts)
        DrawDebugSphere(World,Best->GetActorLocation(),90,12,FColor::Green,false,4);
    if (Best) return Best;
    return Super::ChoosePlayerStart_Implementation(C);
}

void ASlayerMode::ResetRound()
{
    auto* Round = GetGameState<ARoundState>();
    const float Now = GetWorld()->GetTimeSeconds();
    Round->Red = Round->Blue = 0;
    Round->Feed.Reset();
    Round->FeedAt = -9;
    Round->ReadyAt.Init(0.f,256);
    Round->StartAt = Now + 4.f;
    Round->EndAt = Round->StartAt + FMath::Max(RoundSeconds,1.f);
    Round->ResetAt = 0;
    Danger.Reset();
    for (TActorIterator<AFluxOrb> Orb(GetWorld()); Orb; ++Orb) Orb->Destroy();
    for (APlayerState* Entry : Round->PlayerArray)
    {
        auto* Stats = Cast<ARoster>(Entry);
        if (!Stats) continue;
        Stats->Kills = Stats->Deaths = 0;
        Stats->ReturnAt = 0;
        Stats->ForceNetUpdate();
        if (auto* C = Cast<AController>(Stats->GetOwner()))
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
    if (!Round) return;
    const float Now = GetWorld()->GetTimeSeconds();
    if (Round->Menu || Round->Editing || GetNumPlayers() == 0)
    {
        for (TActorIterator<ASimPilot> It(GetWorld()); It; ++It) RetirePilot(*It);
        Round->StartAt = Round->EndAt = Round->ResetAt = 0;
        return;
    }
    if (Round->EndAt <= 0) ResetRound();
    if (Round->ResetAt > 0)
    {
        if (Now >= Round->ResetAt) ResetRound();
        return;
    }
    if (Now >= Round->EndAt || FMath::Max(Round->Red,Round->Blue) >= KillLimit)
    {
        Round->ResetAt = Now + 10;
        Round->ForceNetUpdate();
        return;
    }
    if (Now >= FillAt)
    {
        FillAt = Now + 1.f;
        for (auto It=Danger.CreateIterator(); It; ++It)
            if (Now-It.Value() > 8) It.RemoveCurrent();
        if (!FParse::Param(FCommandLine::Get(),TEXT("NoBots")))
        {
            const int Seats = 8 - Round->PlayerArray.Num();
            for (int I=0; I<Seats; ++I)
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
