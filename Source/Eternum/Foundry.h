#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Foundry.generated.h"
class ARoundState;
class ANexus;
class AVisor;
void InitFoundry(ARoundState* State,ANexus* Nexus);
bool DrawFoundry(AVisor* H, class UCanvas* Surface);
void DrawPads(AVisor* H);

struct FPiece {
 int32 Id=0, Kind=0, Tint=-1, Delay=45;
 FTransform Pose;
 bool Solid=true;
};
struct FLayout {
 bool Empty=false;
 int32 Limit=50, Respawn=5;
 TMap<int32,FPiece> Edits;
};
UCLASS()
class AFoundry : public AActor {
 GENERATED_BODY()
public:
 AFoundry();
 void EndPlay(const EEndPlayReason::Type Reason) override;
 void Tick(float D) override;
 void Init(ARoundState* S,ANexus* N);
 void Rebuild();
 void Input(APlayerController* P,float D);
 bool SuitInput(APlayerController* PC,float D);
 void ShowSuit();
 UPROPERTY() TObjectPtr<class AVanguard> Model;
 UPROPERTY() TObjectPtr<class ACameraActor> Studio;
 int32 Choices[5]={0,0,0,1,0};
 int32 Row=0, PreviewTeam=1;
 float Orbit=0, DetailZoom=0;
 bool CloseUp=false; int32 Pattern=14433774, Cell=12; bool Drawing=false;
 bool Draw(AVisor* H, class UCanvas* Surface);
 void Save(FString Slot);
 bool Load(FString Slot);
 FString Encode() const;
 bool Decode(const FString& Data);
 FString Validate();
 void Record();
 void Test();
 ARoundState* State=nullptr;
 ANexus* Map=nullptr;
 TArray<FPiece> Base,Pads;
 UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Original;
 TArray<TWeakObjectPtr<USceneComponent>> Extras;
 TMap<int32,FPiece> Items;
 TMap<int32,UStaticMeshComponent*> Visual;
 FLayout Layout;
 TArray<FLayout> Undo,Redo;
 FVector Eye=FVector(-2450,-700,740);
 FRotator Look=FRotator(-14,18,0);
 UPROPERTY() TObjectPtr<class ACameraActor> View;
 int32 Selected=-1,Kind=0,Step=50,Mode=0,Next=10000,Slot=1;
 float Autosave=0;
 FString Notice,Applied;
 bool Active=false,Custom=false;
 bool Checked=false;
 float Sample=0;
};



int OperationChoice();
void UpdateOperations(AFoundry* E,APlayerController* PC,float Delta);


