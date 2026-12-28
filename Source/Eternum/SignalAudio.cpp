#include "SignalAudio.h"
#include "Preferences.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"

namespace SignalAudio
{
namespace
{
constexpr int32 Rate = 32000;
constexpr float Step = 2.f * PI / Rate;

// Resonance in Hz, pressure decay in ms, brightness, near-field gain, range in cm.
struct FVoice { float Body, Decay, Edge, Gain, Range; };
constexpr FVoice Bank[] = {
    {112, 41, .92f, .38f, 6000}, // Vector
    {139, 33, .92f, .39f, 4100}, // Iris
    {123, 30, .81f, .35f, 5200}, // Cirrus
    { 71, 98, 1.2f, .55f, 9600}, // Zenith
    { 85, 73, 1.1f, .51f, 6800}, // Fault
    { 63,105, .51f, .49f, 7400}, // Quasar
    { 96, 60, 1.0f, .44f, 7300}, // Cipher
    {184, 21, .68f, .30f, 3600}, // Drift
    {218, 34, .48f, .34f, 4700}, // Corona
    {141, 54, .42f, .36f, 1800}, // Arc
    { 81, 92, .48f, .46f, 6800}  // Nebula
};

// Synthesize each layer once. The immutable PCM can feed independent overlapping voices.
struct FForge
{
    TArray<float> Mix;
    FRandomStream Random;
    explicit FForge(int32 Seed) : Random(Seed) {}
    static int32 Frames(float Ms) { return FMath::RoundToInt(.001f * Rate * Ms); }
    void Reserve(int32 N) { if (N > Mix.Num()) Mix.AddZeroed(N - Mix.Num()); }

    // Exponentially swept sinusoid with separate amplitude and pitch envelopes.
    void Tone(float Start, float From, float To, float Glide, float Decay, float Gain, float Rise=.35f)
    {
        const int32 First = Frames(Start), N = Frames(Rise + 5.f * Decay);
        Reserve(First + N);
        const float Slide = FMath::Exp(-1000.f / (Rate * Glide));
        const float Damp = FMath::Exp(-1000.f / (Rate * Decay));
        const float Ramp = 1.f / FMath::Max(1,Frames(Rise));
        float Phase = 0, Freq = From, Amp = Gain;
        for (int32 I=0; I<N; ++I)
        {
            Phase += Step * Freq;
            Freq += (To - Freq) * (1.f - Slide);
            Mix[First+I] += Amp * FMath::Min(I*Ramp,1.f) * FMath::Sin(Phase);
            Amp *= Damp;
        }
    }

    // A pair of one-pole filters isolates the pressure wave, crack, or fabric rustle.
    void Air(float Start, float Low, float High, float Decay, float Gain, float Rise=.25f)
    {
        const int32 First = Frames(Start), N = Frames(Rise + 5.f*Decay);
        Reserve(First+N);
        const float A = 1.f - FMath::Exp(-Step * Low);
        const float B = 1.f - FMath::Exp(-Step * High);
        const float Damp = FMath::Exp(-1000.f / (Rate * Decay));
        const float Ramp = 1.f / FMath::Max(1,Frames(Rise));
        float Slow=0, Fast=0, Amp=Gain;
        for (int32 I=0; I<N; ++I)
        {
            const float White = Random.FRandRange(-1.f,1.f);
            Fast += B * (White-Fast);
            Slow += A * (White-Slow);
            Mix[First+I] += (Fast-Slow) * Amp * FMath::Min(I*Ramp,1.f);
            Amp *= Damp;
        }
    }

    void Latch(float At,float Metal,float Gain)
    {
        Air(At,1600,11200,4,Gain);
        Tone(At,Metal*1.14f,Metal,2,10,Gain*.34f);
        Tone(At+1,Metal*2.57f,Metal*2.44f,5,15,Gain*.18f);
        Air(At+7,370,2600,6,Gain*.8f);
        Tone(At+8,360,170,6,13,Gain*.46f);
    }

    void Gun(int32 Id, const FVoice& V)
    {
        const float F = V.Body, D = V.Decay;
        if (Id == 9)
        {
            Air(0,240,6800,73,1.6f,36);
            Tone(0,210,1760,56,60,.42f,30);
            Tone(18,1040,140,43,67,.44f,24);
            Latch(85,1900,.4f);
            return;
        }
        Air(0,1650,13500,5,V.Edge*1.8f);
        Air(1,240,5100,D*.64f,V.Edge*1.7f);
        Air(3,49,800,D*1.28f,2.1f,4);
        Tone(0,F*5,F,4,D*.72f,.76f);
        Tone(4,F*1.35f,F*.76f,24,D,.63f,4);
        if (Id == 1)
        {
            // Iris slide unlock, a short magnetic chirp and the slide
            // returning to battery. Leave room for the hit-confirm chime.
            Tone(1,2150,505,4,11,.31f);
            Tone(5,157,81,12,34,.45f,3);
            Latch(19,1160,.56f);
            Air(30,420,3600,27,.49f,7);
            Latch(71,730,.39f);
        }
        else if (Id == 8 || Id == 10)
        {
            Tone(0,F*8,F*1.8f,D*.48f,D,.56f);
            Tone(2,F*9.7f,F*2.7f,D*.35f,D*.86f,.39f);
            Tone(13,F,F*6,D*1.6f,D*1.16f,.27f);
            Air(9,450,6800,D,.76f,16);
        }
        else if (Id == 5)
        {
            Air(20,80,1400,130,2.6f,36);
            Tone(15,110,490,160,105,.36f,45);
            Latch(70,405,.8f);
        }
        else
        {
            Latch(15+F*.08f,F*7,.62f);
            Tone(5,F*4.7f,F*2.8f,10,D*.69f,.24f);
            if (Id==3 || Id==6)
            {
                Air(28,170,4700,86,.94f);
                Tone(5,3040,760,28,43,.26f);
                Latch(139,580,.46f);
            }
            if (Id==4)
            {
                Air(8,90,8800,45,1.41f);
                Latch(246,520,.81f);
                Latch(373,880,.96f);
            }
        }
    }

    void Build(ECue Cue,int32 Id)
    {
        const FVoice& V = Bank[Id];
        const float Metal = 410.f + V.Body*3.4f;
        switch (Cue)
        {
        case Pulse: Gun(Id,V); break;
        case Blast:
            Air(0,420,13200,20,1.92f);
            Tone(0,260,43,16,115,.96f);
            Air(5,37,580,195,4.5f,9);
            Air(17,180,3100,96,1.91f,18);
            Tone(57,96,52,42,129,.44f,14);
            for(int32 I=0;I<11;++I) Latch(Random.FRandRange(90,541),530+I*143,.27f-.018f*I);
            break;
        case Impact:
            Air(0,2600,12800,6,1.05f);
            Tone(0,920,1430,4,18,.60f);
            Tone(5,2310,2070,9,19,.28f);
            break;
        case Fracture:
            Air(0,800,12300,25,1.4f);
            Tone(0,730,71,49,96,.74f);
            Tone(7,420,48,21,88,.52f);
            for(int32 I=0;I<9;++I)
                Tone(I*I*1.6f,3300-I*217,1310-I*129,25,37,.24f-I*.016f);
            break;
        case Recharge:
            Air(0,440,7200,137,.54f,96);
            Tone(0,155,605,135,154,.52f,88);
            Tone(31,309,1210,129,139,.31f,92);
            Tone(255,905,905,1,54,.29f,8);
            Tone(298,1208,1208,1,57,.18f,8);
            break;
        case Reload:
            Latch(0,Metal,1);
            Air(28,200,4200,69,.91f,28);
            Latch(119,Metal*.7f,.75f);
            Air(359,140,2200,100,1.24f,53);
            Latch(511,Metal*.59f,1.24f);
            Tone(517,231,90,21,49,.61f);
            Air(678,620,5600,48,.85f,20);
            Latch(741,Metal*1.43f,.88f);
            Latch(815,Metal,1.19f);
            break;
        case Switch:
            Air(0,230,3200,56,1.3f,21);
            Latch(53,Metal,.73f);
            Latch(144,Metal*.78f,1.03f);
            break;
        case Melee:
            Air(0,100,2500,51,2.2f,35);
            Tone(41,252,72,14,42,.73f);
            break;
        case Throw:
            Latch(0,1490,.8f);
            Air(47,490,5600,68,1.3f,52);
            break;
        case Boost:
            Air(0,98,5400,74,1.77f,7);
            Tone(0,111,550,55,70,.31f,12);
            Tone(24,185,78,47,79,.59f,15);
            break;
        case Land:
            Air(0,56,1100,47,2.4f);
            Tone(1,211,71,9,40,.69f);
            Latch(39,539,.58f);
            break;
        }
    }

    TArray<int16> Render(ECue Cue,int32 Id)
    {
        Build(Cue,Id);
        if (Cue==Pulse || Cue==Blast || Cue==Fracture)
        {
            // Short, damped reflections from metal walls. Preserve the direct transient.
            const int32 Dry = Mix.Num();
            Reserve(Dry+Frames(168));
            float Wall=0;
            for(int32 I=Dry-1; I>=0; --I)
            {
                Wall += .39f*(Mix[I]-Wall);
                Mix[I+Frames(23)] += Wall*.21f;
                Mix[I+Frames(41)] -= Wall*.17f;
                Mix[I+Frames(83)] += Wall*.11f;
                Mix[I+Frames(165)] -= Wall*.057f;
            }
        }
        TArray<int16> PCM;
        PCM.SetNumUninitialized(Mix.Num());
        for(int32 I=0;I<Mix.Num();++I)
        {
            const float X = Mix[I];
            const float Tail = FMath::Min(1.f,(Mix.Num()-I-1)/256.f);
            PCM[I] = int16(30300.f * Tail * X / FMath::Sqrt(1.f + X*X));
        }
        return PCM;
    }
};
}

void Play(AActor* Source, ECue Cue, int Style)
{
    if (!IsValid(Source)) return;
    UWorld* World = Source->GetWorld();
    if (!World || World->GetNetMode()==NM_DedicatedServer || !World->AllowAudioPlayback()) return;
    auto* PC = World->GetFirstPlayerController();
    if (!PC) return;
    const bool Local = Source == PC->GetPawn();
    if (!Local && (Cue==Impact || Cue==Recharge)) return;
    const int32 Id = (Cue==Pulse || Cue==Reload || Cue==Switch)
        ? FMath::Clamp(Style,0,int32(UE_ARRAY_COUNT(Bank))-1) : 0;
    const FVoice& V = Bank[Id];
    const float Range = Cue==Pulse ? V.Range : Cue==Blast ? 9500.f :
        Cue==Fracture ? 3300.f : Cue==Boost ? 2900.f : 1650.f;
    const FVector Pos = Source->GetActorLocation();
    if (!Local && PC->GetViewTarget() &&
        FVector::DistSquared(Pos,PC->GetViewTarget()->GetActorLocation()) > Range*Range) return;

    // Only game-thread callers enter this cache. A procedural wave's queue is consumable,
    // so cache samples instead of sharing a playing USoundWaveProcedural.
    static TMap<int32,TArray<int16>> Library;
    const int32 Key = int32(Cue)*16+Id;
    TArray<int16>& PCM = Library.FindOrAdd(Key);
    if (PCM.IsEmpty()) PCM = FForge(5731 + Key*73).Render(Cue,Id);
    auto* Wave = NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);
    Wave->NumChannels = 1;
    Wave->Duration = float(PCM.Num())/Rate;
    Wave->QueueAudio(reinterpret_cast<uint8*>(PCM.GetData()),PCM.Num()*sizeof(int16));

    const float Effects = PilotSettings::Active().Values[PilotSettings::EffectsVolume]*.01f;
    const float Gain = Effects * (Cue==Pulse ? V.Gain : Cue==Blast ? .54f : Cue==Impact ? .34f :
        Cue==Fracture ? .38f : Cue==Recharge ? .26f : Cue==Boost ? .33f : .24f);
    static FRandomStream Variation(4141);
    const float Pitch = (Cue==Impact || Cue==Recharge || Cue==Fracture) ? 1.f : Variation.FRandRange(.966f,1.037f);
    UAudioComponent* Voice = nullptr;
    if (Local)
    {
        Voice = UGameplayStatics::SpawnSound2D(World,Wave,Gain,Pitch);
    }
    else
    {
        auto* Spatial = NewObject<USoundAttenuation>(Wave);
        auto& Settings = Spatial->Attenuation;
        Settings.bSpatialize = true;
        Settings.bAttenuate = true;
        Settings.AttenuationShapeExtents = FVector(140,0,0);
        Settings.FalloffDistance = Range-140;
        Settings.bAttenuateWithLPF = true;
        Settings.LPFRadiusMin = 480;
        Settings.LPFRadiusMax = Range;
        Settings.LPFFrequencyAtMin = 15500;
        Settings.LPFFrequencyAtMax = 2100;
        // Trace only static geometry. A trace from inside the shooter's own capsule
        // must never make an unobstructed report sound like it came through a wall.
        const bool BehindWall = PC->GetViewTarget() && World->LineTraceTestByObjectType(
            Pos,PC->GetViewTarget()->GetActorLocation(),FCollisionObjectQueryParams(ECC_WorldStatic),
            FCollisionQueryParams(SCENE_QUERY_STAT(SignalOcclusion),false,Source));
        if (BehindWall)
        {
            Settings.LPFFrequencyAtMin = 1800;
            Settings.LPFFrequencyAtMax = 950;
        }
        Voice = UGameplayStatics::SpawnSoundAtLocation(World,Wave,Pos,FRotator::ZeroRotator,
            Gain*(BehindWall ? .30f : .72f),Pitch,0,Spatial);
    }
    if (Voice) Voice->StopDelayed(Wave->Duration/Pitch + .03f);
}
}
