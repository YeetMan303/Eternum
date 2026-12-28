#include "SlayerRules.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Slayer.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/AutomationTest.h"

// The match rules the server runs, tested without a world.

namespace SlayerRulesTest
{
    struct FStats { int32 Team=0, Kills=0, Deaths=0, Assists=0; float ReturnAt=0; };
    struct FRound
    {
        int32 Red=0, Blue=0, Winner=SlayerRules::Undecided;
        bool bScoreVictory=false;
        TArray<int32> Results;
        FString Feed;
        float FeedAt=-9;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumTeamAssignment, "Eternum.Match.TeamAssignment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumTeamAssignment::RunTest(const FString& Parameters)
{
    int32 Humans[2]={0,0}, Total[2]={0,0};
    for (int32 Join=0; Join<SlayerRules::Seats; ++Join)
    {
        const int32 Side=SlayerRules::PickTeam(Humans,Total,true);
        ++Humans[Side]; ++Total[Side];
    }
    TestTrue(TEXT("Eight humans split 4v4"),Total[0]==4 && Total[1]==4);
    const int32 Uneven[2]={2,1}, Full[2]={4,4};
    TestEqual(TEXT("Human joins the side with fewer humans"),SlayerRules::PickTeam(Uneven,Full,true),1);
    TestTrue(TEXT("Human on a full team replaces a bot"),SlayerRules::MustReplaceBot(true,4));
    TestFalse(TEXT("Bot never replaces a bot"),SlayerRules::MustReplaceBot(false,4));
    TestFalse(TEXT("Open seat keeps the bots"),SlayerRules::MustReplaceBot(true,3));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumBotFill, "Eternum.Match.BotFill",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumBotFill::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Solo player gets seven bots"),SlayerRules::BotsNeeded(1),7);
    TestEqual(TEXT("Full match gets none"),SlayerRules::BotsNeeded(8),0);
    TestEqual(TEXT("Never negative"),SlayerRules::BotsNeeded(9),0);
    int32 Humans[2]={1,0}, Total[2]={1,0};
    for (int32 Bot=SlayerRules::BotsNeeded(1); Bot>0; --Bot) ++Total[SlayerRules::PickTeam(Humans,Total,false)];
    TestTrue(TEXT("Bots complete 4v4"),Total[0]==4 && Total[1]==4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumScoring, "Eternum.Match.Scoring",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumScoring::RunTest(const FString& Parameters)
{
    SlayerRulesTest::FStats Red, Mate, Blue;
    Blue.Team=1;
    SlayerRulesTest::FStats* None=nullptr;
    int32 RedScore=0, BlueScore=0;
    TestTrue(TEXT("Enemy elimination scores"),SlayerRules::Eliminate(Blue,&Red,RedScore,BlueScore,10,5));
    TestTrue(TEXT("Kill, death and team score"),Red.Kills==1 && Blue.Deaths==1 && RedScore==1 && BlueScore==0);
    TestFalse(TEXT("Team kill does not score"),SlayerRules::Eliminate(Mate,&Red,RedScore,BlueScore,11,5));
    TestFalse(TEXT("Suicide does not score"),SlayerRules::Eliminate(Red,&Red,RedScore,BlueScore,12,5));
    TestFalse(TEXT("Fall does not score"),SlayerRules::Eliminate(Red,None,RedScore,BlueScore,20,5));
    TestTrue(TEXT("Every death is recorded"),Red.Deaths==2 && Mate.Deaths==1 && Red.Kills==1 && RedScore==1);
    TestTrue(TEXT("Recent damage assists"),SlayerRules::AssistEarned(10,6,5));
    TestFalse(TEXT("Old damage does not"),SlayerRules::AssistEarned(10,4,5));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumScoreVictory, "Eternum.Match.ScoreVictory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumScoreVictory::RunTest(const FString& Parameters)
{
    TestFalse(TEXT("Below the limit"),SlayerRules::MatchOver(49,48,50,100,720));
    TestTrue(TEXT("Limit ends the match"),SlayerRules::MatchOver(12,50,50,100,720));
    TestEqual(TEXT("Blue wins"),SlayerRules::WinnerOf(12,50),1);
    TestEqual(TEXT("Red wins"),SlayerRules::WinnerOf(50,12),0);
    TestFalse(TEXT("Unset limit is ignored"),SlayerRules::ScoreReached(0,0,0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumTimeVictory, "Eternum.Match.TimeVictory",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumTimeVictory::RunTest(const FString& Parameters)
{
    using SlayerRules::EPhase;
    TestFalse(TEXT("Clock running"),SlayerRules::MatchOver(3,2,50,719.9,720));
    TestTrue(TEXT("Time ends the match"),SlayerRules::MatchOver(3,2,50,720,720));
    TestEqual(TEXT("Leader wins at time"),SlayerRules::WinnerOf(3,2),0);
    TestTrue(TEXT("Menu is waiting"),SlayerRules::PhaseAt(true,5,4,724,0)==EPhase::Waiting);
    TestTrue(TEXT("Before start"),SlayerRules::PhaseAt(false,3,4,724,0)==EPhase::Countdown);
    TestTrue(TEXT("Running"),SlayerRules::PhaseAt(false,4,4,724,0)==EPhase::Active);
    TestTrue(TEXT("Results"),SlayerRules::PhaseAt(false,724,4,724,734)==EPhase::Results);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumTie, "Eternum.Match.Tie",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumTie::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Level at time ends"),SlayerRules::MatchOver(7,7,50,720,720));
    TestEqual(TEXT("Level scores draw"),SlayerRules::WinnerOf(7,7),SlayerRules::Draw);
    TestEqual(TEXT("Scoreless draw"),SlayerRules::WinnerOf(0,0),SlayerRules::Draw);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumRematchReset, "Eternum.Match.RematchReset",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumRematchReset::RunTest(const FString& Parameters)
{
    SlayerRulesTest::FRound Round;
    Round.Red=50; Round.Blue=31; Round.Winner=0; Round.bScoreVictory=true;
    Round.Results.Add(1); Round.Feed=TEXT("last"); Round.FeedAt=99;
    SlayerRules::ResetScores(Round);
    TestTrue(TEXT("Round cleared"),Round.Red==0 && Round.Blue==0 && Round.Winner==SlayerRules::Undecided
        && !Round.bScoreVictory && Round.Results.Num()==0 && Round.Feed.IsEmpty() && Round.FeedAt==-9);
    SlayerRulesTest::FStats Stats;
    Stats.Team=1; Stats.Kills=4; Stats.Deaths=3; Stats.Assists=2; Stats.ReturnAt=50;
    SlayerRules::ResetStats(Stats);
    TestTrue(TEXT("Stats cleared"),Stats.Kills==0 && Stats.Deaths==0 && Stats.Assists==0 && Stats.ReturnAt==0);
    TestEqual(TEXT("Team survives a rematch"),Stats.Team,1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumRespawn, "Eternum.Match.Respawn",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumRespawn::RunTest(const FString& Parameters)
{
    SlayerRulesTest::FStats Victim;
    int32 RedScore=0, BlueScore=0;
    SlayerRules::Eliminate(Victim,static_cast<SlayerRulesTest::FStats*>(nullptr),RedScore,BlueScore,10,5);
    TestEqual(TEXT("Delay applied"),Victim.ReturnAt,15.f);
    TestFalse(TEXT("Waits for the delay"),SlayerRules::CanRespawn(14.9,Victim.ReturnAt,false));
    TestTrue(TEXT("Returns after it"),SlayerRules::CanRespawn(15,Victim.ReturnAt,false));
    TestFalse(TEXT("Nobody returns during results"),SlayerRules::CanRespawn(99,Victim.ReturnAt,true));
    return true;
}

// Real starts and capsules in a bare world. A null controller is on the Red side.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumSpawnSelection, "Eternum.Match.SpawnSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumSpawnSelection::RunTest(const FString& Parameters)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    FActorSpawnParameters Always;
    Always.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto Place=[&](const TCHAR* Tag,const FVector& At)
    {
        APlayerStart* Start=World->SpawnActor<APlayerStart>(At,FRotator::ZeroRotator,Always);
        if (Start) Start->PlayerStartTag=Tag;
        return Start;
    };
    ASlayerMode* Mode=World->SpawnActor<ASlayerMode>();
    Place(TEXT("Blue"),FVector(-2000,0,300));
    Place(TEXT("None"),FVector(-1000,0,300));
    if (TestNotNull(TEXT("Game mode"),Mode))
    {
        TestNull(TEXT("Never an untagged or enemy start"),Mode->ChoosePlayerStart_Implementation(nullptr));
        APlayerStart* Near=Place(TEXT("Red"),FVector(0,0,300));
        APlayerStart* Far=Place(TEXT("Red"),FVector(1000,500,300));
        TestTrue(TEXT("Best team start"),Mode->ChoosePlayerStart_Implementation(nullptr)==Near);
        World->SpawnActor<ACharacter>(FVector(0,0,300),FRotator::ZeroRotator,Always);
        TestTrue(TEXT("Blocked start is skipped"),Mode->ChoosePlayerStart_Implementation(nullptr)==Far);
        World->SpawnActor<ACharacter>(FVector(1000,500,300),FRotator::ZeroRotator,Always);
        AActor* Fallback=Mode->ChoosePlayerStart_Implementation(nullptr);
        TestTrue(TEXT("All blocked still stays on the team"),Fallback==Near || Fallback==Far);
    }
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}
#endif
