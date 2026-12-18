#include "Nexus.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

void BuildVista(UWorld* World){
    auto* Dome=World->SpawnActor<AActor>();
    if(!Dome)return;
    auto* Sky=NewObject<UStaticMeshComponent>(Dome);
    Dome->SetRootComponent(Sky);
    Sky->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    Sky->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Forge/M_Horizon.M_Horizon")));
    Sky->SetWorldScale3D(FVector(3800));
    Sky->SetCastShadow(false);Sky->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sky->SetCanEverAffectNavigation(false);Sky->RegisterComponent();
}
