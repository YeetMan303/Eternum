#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DamageType.h"
#include "FluxCombat.generated.h"

UCLASS()
class UFluxHeadDamage : public UDamageType
{
    GENERATED_BODY()
};

UCLASS(Transient)
class AFluxPulse : public AActor
{
    GENERATED_BODY()
public:
    AFluxPulse();
    void Light(const FVector& End, bool bExplosion, bool bPlasma, float Width);
    virtual void Tick(float Dt) override;
private:
    UPROPERTY() TObjectPtr<class UStaticMeshComponent> Core;
    UPROPERTY() TObjectPtr<class UPointLightComponent> Glow;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Surface;
    float Age=0, Duration=.07f, Diameter=0;
    FVector StartAt=FVector::ZeroVector, Travel=FVector::ZeroVector;
    FLinearColor Color=FLinearColor::White;
    bool bBlast=false;
};

UCLASS()
class AFluxOrb : public AActor
{
    GENERATED_BODY()
public:
    AFluxOrb();
    virtual void Tick(float Dt) override;
    FVector Motion = FVector::ZeroVector;
    float Fuse = 5, Damage = 0, Radius = 0;
    bool bThrown = false, bSticky = false, bStopped = false;
    TWeakObjectPtr<AController> Credit;
    UFUNCTION(NetMulticast, Unreliable)
    void Burst(FVector_NetQuantize Point, float Size);
};

UCLASS()
class UFluxCombat : public UActorComponent
{
    GENERATED_BODY()
public:
    UFluxCombat();
    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    void StartFire();
    void StopFire();
    void Reload();
    void Swap();
    void SelectSlot(int32 Slot);
    void Melee();
    void Grenade();
    void Sticky();
    bool Pickup(int32 Id);
    FString WeaponLabel() const;
    FString OtherLabel() const;
    int32 Capacity() const;
    float StickFriction() const;
    float RecoilScale() const;
    float ChargeAlpha() const;
    float ReloadAlpha() const;
    float ReloadDuration() const;
    UPROPERTY(ReplicatedUsing=OnRep_WeaponId) int32 WeaponId = 0;
    // Slot numbers are stable even when a pickup replaces the equipped weapon.
    UPROPERTY(Replicated) int32 ActiveSlot = 1;
    UPROPERTY(Replicated) int32 OtherId = 1;
    UPROPERTY(Replicated) int32 OtherAmmo = 12;
    UPROPERTY(Replicated) int32 OtherReserve = 48;
    UPROPERTY(Replicated) int32 Ammo = 36;
    UPROPERTY(Replicated) int32 Reserve = 108;
    UPROPERTY(Replicated) int32 Grenades = 2;
    UPROPERTY(Replicated) bool bReloading = false;
    UPROPERTY(Replicated) int32 RejectedInputs = 0;
    UPROPERTY(Replicated) float RewindMs = 0;
    UPROPERTY(Replicated) int32 ServerHz = 0;
    int32 PredictedShots = 0, ConfirmedHits = 0;
    float LastHitTime = -100;
    float LastHeadTime=-100, LastBreakTime=-100, LastKillTime=-100;
    float LastMeleeTime=-100, LastThrowTime=-100;
    UFUNCTION(Client, Reliable)
    void ConfirmHit(bool bHead, bool bBroken, bool bKill);
private:
    struct FPose
    {
        FVector Center;
        float Height, Time;
    };
    TArray<FPose> History;
    FPose At(float T) const;
    friend class FEternumSlots;
    UFUNCTION() void OnRep_WeaponId();
    void ExchangeSlots();
    void ReplaceEquipped(int32 Id);
    float DrawEnd=-100;
    uint32 Sequence = 0, Accepted = 0;
    float Ready = 0, ChargeStart = 0;
    float TickWindow = 0;
    int32 TickCount = 0;
    int32 BurstLeft = 0;
    bool bHeld = false;
    uint8 Queued=255;
    bool bReleased=false;
    float PredictedReady=0, BurstStart=0;
    UPROPERTY(Replicated) float ReloadEnd=-100;
    float LocalCharge=-100;
    TArray<uint32> Predictions;
    uint32 Trigger=0;
    void ExecuteInput(uint8 Op,FVector Aim);
    UFUNCTION(NetMulticast, Unreliable)
    void Gesture(uint8 Action);
    void Input(uint8 Op);
    void Shoot(FVector Aim);
    void Swing(bool bBlade);
    void Launch(FVector Direction, float Speed, float Damage, float Radius, bool bThrown, bool bSticky);
    void ShowFlash();
    UFUNCTION(Server, Reliable)
    void Command(uint8 Op, uint32 Number, FVector_NetQuantizeNormal Direction);
    UFUNCTION(NetMulticast, Unreliable)
    void TraceFX(FVector_NetQuantize From, FVector_NetQuantize To, uint32 Prediction);
    bool bFirst = false;
};
