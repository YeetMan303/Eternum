#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Nexus.generated.h"

// Construct once at the world origin on each peer. Only the server creates starts.
UCLASS()
class ETERNUM_API ANexus : public AActor
{
    GENERATED_BODY()
public:
    ANexus();
    // Stable build order across clients and servers. Actors own registered components.
    TArray<UStaticMeshComponent*> Pieces;
    static FString LocationName(const FVector& P);
    virtual void PostInitializeComponents() override;
    virtual void Tick(float DeltaTime) override;
private:
    TArray<class UInstancedStaticMeshComponent*> Facings;
    TArray<UStaticMeshComponent*> FacingHosts;
    UPROPERTY()
    TObjectPtr<UStaticMesh> Block;
    UPROPERTY()
    TObjectPtr<UMaterialInterface> Finish;
};
