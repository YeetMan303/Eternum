#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DamageType.h"
#include "FluxCombat.generated.h"

// What the local player's reticle is resting on. Never reports anyone behind cover.
UENUM(BlueprintType)
enum class EFluxAim : uint8 { None, Friendly, Enemy, EnemyHead };

UENUM(BlueprintType)
enum class EFluxHit : uint8 { Body, Head, ShieldBreak, Elimination };

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFluxAimEvent, EFluxAim, Aim);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFluxHitEvent, EFluxHit, Hit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFluxVitalEvent);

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

// A weapon lying in the arena. It keeps the exact ammunition it was dropped with.
UCLASS()
class AFluxDrop : public AActor
{
    GENERATED_BODY()
public:
    AFluxDrop();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    UPROPERTY(Replicated) int32 WeaponId = 0;
    UPROPERTY(Replicated) int32 Ammo = 0;
    UPROPERTY(Replicated) int32 Reserve = 0;
    UPROPERTY(ReplicatedUsing=OnRep_Look) TObjectPtr<class USkeletalMesh> Look;
    UFUNCTION() void OnRep_Look();
private:
    UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Mesh;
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
    // Server only. Takes ammo from, or exchanges the equipped weapon with, a nearby drop.
    bool CollectDrop();
    // Server only. Leaves the equipped weapon in the arena with its ammunition.
    // False means the ammunition could not be stored, so it must not be overwritten.
    bool DropCarried();
    bool DropInReach() const;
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

    // HUD and audio hooks. Aim fires on the owning client when the target changes.
    EFluxAim AimState = EFluxAim::None;
    UPROPERTY(BlueprintAssignable) FFluxAimEvent OnAimChanged;
    // Server-confirmed damage dealt by this player, on the owning client.
    UPROPERTY(BlueprintAssignable) FFluxHitEvent OnHitConfirmed;
    // This character's own shield broke (server and clients) or was eliminated.
    UPROPERTY(BlueprintAssignable) FFluxVitalEvent OnShieldBroken;
    UPROPERTY(BlueprintAssignable) FFluxVitalEvent OnEliminated;

    UFUNCTION(Client, Reliable)
    void ConfirmHit(bool bHead, bool bBroken, bool bKill);
    UFUNCTION(NetMulticast, Reliable)
    void Eliminated();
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
    void Equip(int32 Id, int32 Clip, int32 Stock);
    bool CanExchange() const;
    bool DrawNew(int32 Id, int32 Clip, int32 Stock);
    bool CanReach(const class AFluxDrop& Drop) const;
    void UpdateAim();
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
    float Bloom=0, LastShotAt=-100;
    int32 ShotIndex=0;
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
