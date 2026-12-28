#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "FluxWeaponData.generated.h"

// One row per weapon, named Weapon0 .. Weapon10. Source CSV: Build/DT_Weapons.csv.
USTRUCT(BlueprintType)
struct FFluxWeaponRow : public FTableRowBase
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) int32 Capacity=12;
    UPROPERTY(EditAnywhere) int32 Stock=48;
    UPROPERTY(EditAnywhere) float Damage=20;
    UPROPERTY(EditAnywhere) float Cycle=.25f;
    UPROPERTY(EditAnywhere) float Reload=1.5f;
    // Full damage out to Range, then falls off.
    UPROPERTY(EditAnywhere) float Range=3000;
    UPROPERTY(EditAnywhere) bool Precision=false;
    UPROPERTY(EditAnywhere) bool Auto=false;
    // Above zero makes this a projectile weapon.
    UPROPERTY(EditAnywhere) float Speed=0;
    UPROPERTY(EditAnywhere) float Recoil=1;
    UPROPERTY(EditAnywhere) float Friction=.2f;
    UPROPERTY(EditAnywhere) int32 Burst=1;
    UPROPERTY(EditAnywhere) int32 Pellets=1;
    UPROPERTY(EditAnywhere) float PelletCone=0;
    // Spread in degrees: first shot, growth per shot, ceiling. Recovers when not firing.
    UPROPERTY(EditAnywhere) float Spread=0;
    UPROPERTY(EditAnywhere) float Bloom=0;
    UPROPERTY(EditAnywhere) float MaxSpread=0;
    UPROPERTY(EditAnywhere) float FalloffSlope=.52f;
    UPROPERTY(EditAnywhere) float MinDamageScale=.25f;
};
