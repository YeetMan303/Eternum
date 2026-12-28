#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "AIController.h"
#include "SlayerRules.h"
#include "Slayer.generated.h"

UCLASS()
class ARoster : public APlayerState {
 GENERATED_BODY()
public:
 void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
 UPROPERTY(Replicated) int32 Team=-1;
 UPROPERTY(Replicated) int32 Assists=0;
 // Server only. Set once this player has left, so nothing spawns them again.
 bool bLeaving=false;
 UFUNCTION(Server,Reliable) void ServerLeave();
 UPROPERTY(Replicated) int32 Kills=0;
 UPROPERTY(Replicated) int32 Deaths=0;
 UPROPERTY(Replicated) float ReturnAt=0;
 // Server-owned appearance persists while pawns are destroyed and recreated.
 UPROPERTY(Replicated) int32 AppearanceCode=111;
 UPROPERTY(Replicated) int32 AppearanceLogo=14433774;
 UPROPERTY(Replicated) bool AppearanceReady=false;
 void SetAppearance(int32 Code,int32 Logo);
};
// One scoreboard row, frozen when the match ends so leavers stay in the results.
USTRUCT()
struct FSlayerLine {
 GENERATED_BODY()
 UPROPERTY() FString Name;
 UPROPERTY() int32 Team=-1;
 UPROPERTY() int32 Kills=0;
 UPROPERTY() int32 Deaths=0;
 UPROPERTY() int32 Assists=0;
 UPROPERTY() int32 PlayerId=0;
};
FSlayerLine MakeSlayerLine(const ARoster& Stats);
DECLARE_MULTICAST_DELEGATE(FSlayerResultEvent);
// The only way out of a match, for menus and HUD. Call on a local player; the server does the cleanup.
void LeaveMatch(class APlayerController* PC);
UCLASS()
class ARoundState : public AGameStateBase {
 GENERATED_BODY()
public:
 UPROPERTY(Replicated) int32 ScoreLimit=0;
 // SlayerRules::Undecided until the match ends, then 0 Red, 1 Blue or SlayerRules::Draw.
 UPROPERTY(ReplicatedUsing=OnRep_Winner) int32 Winner=-1;
 UPROPERTY(Replicated) bool bScoreVictory=false;
 UPROPERTY(Replicated) TArray<FSlayerLine> Results;
 // Fires on server and clients once Winner and Results are set.
 FSlayerResultEvent OnMatchEnded;
 UFUNCTION() void OnRep_Winner();
 SlayerRules::EPhase Phase() const;
 void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
 void PostInitializeComponents() override;
 UPROPERTY(Replicated) bool Editing=false;
 UPROPERTY(Replicated) FString Variant;
 UPROPERTY(Replicated) bool Menu=false;
 UPROPERTY(Replicated) int32 Red=0;
 UPROPERTY(Replicated) int32 Blue=0;
 UPROPERTY(Replicated) float StartAt=0;
 UPROPERTY(Replicated) float EndAt=0;
 UPROPERTY(Replicated) float ResetAt=0;
 UPROPERTY(Replicated) FString Feed;
 UPROPERTY(Replicated) float FeedAt=-9;
 UPROPERTY(Replicated) TArray<float> ReadyAt;
 bool Live() const;
};
UCLASS()
class ASimPilot : public AAIController {
 GENERATED_BODY()
public:
 ASimPilot();
 int32 RouteStep=-1, RouteSide=1, Lane=0;
 float Stuck=0;
 void Tick(float Delta) override;
 float NextShot=0;
 TWeakObjectPtr<APawn> TrackedPawn, ControlledLife;
 FVector LastKnown=FVector::ZeroVector, EscapeDir=FVector::ZeroVector;
 float SeenAt=-10, ReactAt=0, EscapeUntil=0, DodgeAt=0;
 int32 WallSide=1;
};
UCLASS(Config=Game)
class ASlayerMode : public AGameModeBase {
 GENERATED_BODY()
public:
 ASlayerMode();
 UPROPERTY(Config) int32 KillLimit=50;
 UPROPERTY(Config) float RoundSeconds=720;
 UPROPERTY(Config) float RespawnDelay=5;
 UPROPERTY(Config) float CountdownSeconds=4;
 UPROPERTY(Config) float ResultsSeconds=10;
 UPROPERTY(Config) float AssistSeconds=5;
 UPROPERTY(Config) bool FriendlyFire=false;
 UPROPERTY(Config) bool BlockSprintRecharge=true;
 UPROPERTY(Config) float ShieldDelay=4;
 UPROPERTY(Config) float ShieldRate=40;
 UPROPERTY(Config) float MaxShield=100;
 UPROPERTY(Config) float MaxHealth=100;
 UPROPERTY(Config) float HealthRate=20;
 void StartPlay() override;
 void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
 APlayerController* Login(UPlayer* NewPlayer, ENetRole InRemoteRole, const FString& Portal, const FString& Options, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
 bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }
 bool PlayerCanRestart_Implementation(APlayerController* PC) override;
 void HandleStartingNewPlayer_Implementation(APlayerController* PC) override;
 AActor* ChoosePlayerStart_Implementation(AController* C) override;
 void Tick(float D) override;
 void RestartPlayer(AController* C) override;
 void Assign(AController* C);
 void ResetRound();
 // Server only. A remote client loses its own pawn and stats; the host ends the match for everyone.
 void Leave(APlayerController* PC);
 // Removes every bot and match pawn, then clears the match.
 void CloseMatch();
 // Clears everything a match leaves behind, except team assignment and pawns.
 void ClearMatch();
 void EndMatch();
 // Server only. Scores a death that damage has already confirmed.
 void HandleElimination(class AVanguard* Unit, ARoster* Victim, ARoster* Killer);
 TMap<FVector,float> Danger;
 float FillAt=0;
 bool bPawnsCleared=false, bHostClosing=false;
 FTimerHandle HostExit;
 double SpawnWarnedAt=-10;
};
UCLASS(Config=Game)
class AVanguard : public ACharacter {
 GENERATED_BODY()
public:
 AVanguard(const FObjectInitializer& O);
 int32 ArmorStyle=0, HeadStyle=0, AccentStyle=0, BadgeStyle=1, BadgeLocation=0;
 UPROPERTY(ReplicatedUsing=OnSuit) int32 SuitCode=96;
 UFUNCTION() void OnSuit();
 void LoadSuit();
 UFUNCTION(Server,Reliable) void ServerSuit(int32 Code,int32 Pattern);
 UPROPERTY(ReplicatedUsing=OnSuit) int32 Brand=14433774;
 bool SentSuit=false;
 float IdlePhase=0, WalkWeight=0, LowerWeight=0, RollKick=0;
 void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
 UPROPERTY() TObjectPtr<class UFluxCombat> Combat;
 UPROPERTY() TObjectPtr<class UCameraComponent> Cam;
 UPROPERTY() TObjectPtr<USceneComponent> Rig;
 UPROPERTY() TObjectPtr<USkeletalMeshComponent> Arms;
 UPROPERTY() TObjectPtr<USkeletalMeshComponent> Gun;
 UPROPERTY() TObjectPtr<USkeletalMeshComponent> RemoteGun;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> Helmet;
 UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> ArmorParts;
 UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> WristPixels;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> WristMark;
 UPROPERTY() TObjectPtr<class UPoseableMeshComponent> Warrior;
 UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> WarriorPieces;
 TArray<int32> DriverIndices;
 TArray<FQuat> BindCorrections;
 TArray<FVector> WarriorBindScales;
 int32 WarriorBlue=-1;
 double WarriorScale=1;
 bool AssembleWarrior();
 void UpdateWarrior();
 void ApplyArmor();
 UPROPERTY() TObjectPtr<UStaticMeshComponent> Counter;
 UPROPERTY() TObjectPtr<class UTextRenderComponent> Digits;
 UPROPERTY() TObjectPtr<UMaterialInterface> Alloy;
 UPROPERTY() TArray<TObjectPtr<USkeletalMesh>> Arsenal;
 UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Finishes;
 UPROPERTY() TArray<TObjectPtr<class UAnimSequence>> Clips;
 float AirHold=-1, SwitchTime=-1, LagX=0, LagY=0, KickV=0, Lean=0, Touch=0;
 bool HoverIntent=false, WasAir=false, WasReload=false;
 int32 BodyClip=-1, ViewClip=-1, CounterValue=-1;
 FRotator LastLook=FRotator::ZeroRotator;
 float Gait=0;
 void Animate(float D);
 UPROPERTY() TObjectPtr<class UPointLightComponent> Spark;
 UPROPERTY(Replicated) float HP=100;
 UPROPERTY(ReplicatedUsing=OnRep_Shield) float Shield=100;
 UFUNCTION() void OnRep_Shield(float Old);
 // Server only. Enemies who damaged this life, and when. A respawn starts empty.
 TMap<TWeakObjectPtr<ARoster>,float> Assisting;
 void PostInitializeComponents() override;
 UPROPERTY(Replicated) float HurtAt=-10;
 UPROPERTY(Replicated) FVector OriginHit=FVector::ZeroVector;
 UPROPERTY(Config) float MouseX=0.14f;
 UPROPERTY(Config) float MouseY=0.14f;
 UPROPERTY(Config) float PadSpeed=200;
 UPROPERTY(Config) float DeadZone=0.16f;
 UPROPERTY(Config) float FieldOfView=100;
 int32 Painted=-1;
 bool Zoom=false;
 float Kick=0;
 FTimerHandle FlashTimer;
 float LastShield=100;
 float Inspect=0;
 void Tick(float D) override;
 void SetupPlayerInputComponent(UInputComponent* Input) override;
 float TakeDamage(float Damage,const FDamageEvent& Event,AController* By,AActor* Cause) override;
 UFUNCTION() void Flash();
 UFUNCTION(Server,Reliable) void Collect();
 void Paint(int32 Team);
 void Controls(float D,APlayerController* PC);
};
UCLASS()
class AVisor : public AHUD {
 GENERATED_BODY()
public:
 void DrawHUD() override;
 bool Debug=false;
};

// Armory UI queries these helpers so picker values and labels share the
// configured appearance catalog used by save/load and server validation.
int32 AppearanceActiveOptionCount(int32 Slot);
int32 AppearanceSelectActiveOption(int32 Slot,int32 Current,int32 Direction);
FString AppearanceOptionLabel(int32 Slot,int32 Value);


