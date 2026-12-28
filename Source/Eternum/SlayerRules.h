#pragma once
#include "CoreMinimal.h"

// Match and Team Slayer rules the server runs, kept free of the world so they can be tested.
namespace SlayerRules
{
    constexpr int32 TeamSize=4, Seats=2*TeamSize;
    // Winner values. 0 and 1 are the Red and Blue team indices.
    constexpr int32 Undecided=-1, Draw=2;

    enum class EPhase : uint8 { Waiting, Countdown, Active, Results };

    // Humans balance against humans. Bots, and humans on level teams, fill the smaller roster.
    inline int32 PickTeam(const int32 (&Humans)[2], const int32 (&Total)[2], bool bHuman)
    {
        if (bHuman && Humans[0]!=Humans[1]) return Humans[0]<Humans[1] ? 0 : 1;
        return Total[0]<=Total[1] ? 0 : 1;
    }
    // A human joining a full team takes a bot's seat.
    inline bool MustReplaceBot(bool bHuman, int32 SideTotal) { return bHuman && SideTotal>=TeamSize; }
    inline int32 BotsNeeded(int32 Occupied) { return FMath::Max(0,Seats-Occupied); }

    inline bool ScoreReached(int32 Red, int32 Blue, int32 Limit) { return Limit>0 && FMath::Max(Red,Blue)>=Limit; }
    inline bool MatchOver(int32 Red, int32 Blue, int32 Limit, double Now, double EndAt)
    {
        return ScoreReached(Red,Blue,Limit) || Now>=EndAt;
    }
    // The brief sets no Team Slayer overtime, so level scores at time are a draw.
    inline int32 WinnerOf(int32 Red, int32 Blue) { return Red==Blue ? Draw : (Red>Blue ? 0 : 1); }

    inline EPhase PhaseAt(bool bIdle, double Now, double StartAt, double EndAt, double ResetAt)
    {
        if (bIdle || EndAt<=0) return EPhase::Waiting;
        if (ResetAt>0) return EPhase::Results;
        return Now<StartAt ? EPhase::Countdown : EPhase::Active;
    }

    inline bool CanRespawn(double Now, double ReturnAt, bool bResults) { return !bResults && ReturnAt<=Now; }

    // Records a death. Only an enemy's elimination scores; suicides, falls and team kills do not.
    template<class TStats>
    bool Eliminate(TStats& Victim, TStats* Killer, int32& RedScore, int32& BlueScore, float Now, float Delay)
    {
        ++Victim.Deaths;
        Victim.ReturnAt=Now+Delay;
        if (!Killer || Killer==&Victim || Killer->Team==Victim.Team) return false;
        ++Killer->Kills;
        ++(Killer->Team ? BlueScore : RedScore);
        return true;
    }

    // Damage recent enough to count towards an assist.
    inline bool AssistEarned(float Now, float DamagedAt, float Window) { return Now-DamagedAt<=Window; }

    template<class TStats>
    void ResetStats(TStats& Stats)
    {
        Stats.Kills=Stats.Deaths=Stats.Assists=0;
        Stats.ReturnAt=0;
    }

    template<class TRound>
    void ResetScores(TRound& Round)
    {
        Round.Red=Round.Blue=0;
        Round.Winner=Undecided;
        Round.bScoreVictory=false;
        Round.Results.Reset();
        Round.Feed.Reset();
        Round.FeedAt=-9;
    }
}
