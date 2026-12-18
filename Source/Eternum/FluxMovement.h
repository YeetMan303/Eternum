#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "FluxMovement.generated.h"

// Custom movement state cached alongside each saved move, never trusted from a client.
struct FFluxMotion
{
    float BoostLock = 0, Burst = 0, SlideTime = 0, SlideLock = 0;
    float AttackLock = 0, ChargeTime = 0, HoverTime = 0, ReachTime = 0;
    bool bDiving = false, bHoverUsed = false;
    bool bPoundUsed = false;
    float Windup = 0;
    FVector Destination = FVector::ZeroVector;
    FVector Ledge = FVector::ZeroVector;
};

UCLASS(Config=Game)
class ETERNUM_API UFluxMovement : public UCharacterMovementComponent
{
    GENERATED_BODY()
public:
    UFluxMovement();
    void SetSprint(bool bHeld) { bSprint = bHeld; }
    void SetZoom(bool bHeld) { bZoom = bHeld; }
    void Slide() { Pending = Skid; }
    void Boost() { Pending = Thrust; }
    void Clamber() { Pending = Reach; }
    void Pound() { Pending = Dive; }
    void ReleasePound() { Pending = Commit; }
    void CancelPound() { if (Pending == Dive || Pending == Commit) Pending = Idle; }
    bool CanPound() const;
    bool IsAimingPound() const { return Motion.Windup > 0; }
    bool IsDiving() const { return Motion.bDiving; }
    float PoundAlpha() const { return FMath::Clamp(Motion.Windup / FMath::Max(.05f,PoundCharge),0.f,1.f); }
    bool GetPoundTarget(FVector& Point) const;
    void Charge() { Pending = Rush; }
    bool IsSprinting() const;
    bool IsSliding() const { return Motion.SlideTime > 0; }
    float BoostRemaining() const { return Motion.BoostLock; }
    float AttackRemaining() const { return Motion.AttackLock; }

    // [/Script/Eternum.FluxMovement] in DefaultGame.ini. Distances in cm, times in seconds.
    UPROPERTY(Config) float RunSpeed = 630;
    UPROPERTY(Config) float SprintSpeed = 890;
    UPROPERTY(Config) float DuckSpeed = 330;
    UPROPERTY(Config) float JumpSpeed = 745;
    UPROPERTY(Config) float AirSteering = .56f;
    UPROPERTY(Config) float GroundAccel = 4750;
    UPROPERTY(Config) float GroundBrake = 2650;
    UPROPERTY(Config) float Weight = 1.65f;
    UPROPERTY(Config) float Grip = 6;
    UPROPERTY(Config) float BoostSpeed = 1660;
    UPROPERTY(Config) float BoostCooldown = 2.6f;
    UPROPERTY(Config) float BoostDuration = .17f;
    UPROPERTY(Config) float SlideSpeed = 1180;
    UPROPERTY(Config) float SlideDuration = .48f;
    UPROPERTY(Config) float SlideCooldown = .85f;
    UPROPERTY(Config) float MaxLedge = 175;
    UPROPERTY(Config) float MantleSpeed = 980;
    UPROPERTY(Config) float ReachBuffer = .18f;
    UPROPERTY(Config) float HoverDuration = .46f;
    UPROPERTY(Config) bool bAllowPound = true;
    UPROPERTY(Config) bool bAllowCharge = true;
    UPROPERTY(Config) float PoundSpeed = 2130;
    UPROPERTY(Config) float PoundRadius = 285;
    UPROPERTY(Config) float PoundDamage = 225;
    UPROPERTY(Config) float PoundCharge = .38f;
    UPROPERTY(Config) float PoundHoldLimit = 1.85f;
    UPROPERTY(Config) float PoundRange = 1350;
    UPROPERTY(Config) float ChargeSpeed = 1510;
    UPROPERTY(Config) float ChargeDuration = .23f;
    UPROPERTY(Config) float ChargeDamage = 115;
    UPROPERTY(Config) float AttackCooldown = 1.5f;

    virtual void InitializeComponent() override;
    virtual float GetMaxSpeed() const override;
    virtual bool ClientUpdatePositionAfterServerUpdate() override;
    virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
    virtual void UpdateFromCompressedFlags(uint8 Flags) override;
    virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
    virtual void UpdateCharacterStateAfterMovement(float DeltaSeconds) override;
    virtual void CalcVelocity(float Dt, float Friction, bool bFluid, float Brake) override;
    virtual void PhysCustom(float Dt, int32 Iterations) override;
    virtual void PhysFalling(float Dt, int32 Iterations) override;
    virtual void ProcessLanded(const FHitResult& Hit, float Remaining, int32 Iterations) override;
private:
    friend class FFluxSavedMove;
    enum EInput : uint8 { Idle, Aim, Skid, Thrust, Reach, Dive, Rush, Commit };
    EInput Pending = Idle;
    bool bSprint = false, bZoom = false;
    FFluxMotion Motion;
    void TryMantle();
    void CheckCharge();
    void PoundImpact(const FVector& Point,ACharacter* Direct=nullptr);
    UFUNCTION(NetMulticast,Unreliable)
    void PoundEffect(FVector_NetQuantize Point);
};
