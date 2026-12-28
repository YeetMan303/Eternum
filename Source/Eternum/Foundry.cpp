#include "Foundry.h"
#include "PilotMenu.h"
#include "Theater.h"
#include "Nexus.h"
#include "Slayer.h"
#include "FluxCombat.h"
#include "Camera/CameraActor.h"
#include "Engine/Canvas.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace Foundry {
const TCHAR* Names[]={TEXT("Block"),TEXT("Floor"),TEXT("Wall"),TEXT("Ramp"),TEXT("Platform"),TEXT("Pillar"),TEXT("Cover"),TEXT("Red start"),TEXT("Blue start"),TEXT("Kill volume"),TEXT("Light"),TEXT("Burst"),TEXT("Pistol"),TEXT("Automatic"),TEXT("Sniper"),TEXT("Scatter"),TEXT("Rocket"),TEXT("Marksman"),TEXT("SMG"),TEXT("Energy"),TEXT("Blade"),TEXT("Plasma"),TEXT("Grenades"),TEXT("Ammo"),TEXT("Overshield")};
FLinearColor Colors[]={{.16f,.24f,.31f},{.8f,.86f,.9f},{1,.05f,.02f},{.025f,.21f,1},{.03f,1,.72f},{1,.52f,.04f}};
FString Path(FString Name){return FPaths::ProjectSavedDir()/TEXT("Foundry")/(Name+TEXT(".etm"));}
AFoundry* Get(UWorld* W){TActorIterator<AFoundry> I(W);return I?*I:nullptr;}
}
using namespace Foundry;

AFoundry::AFoundry(){PrimaryActorTick.bCanEverTick=true;}
void InitFoundry(ARoundState* S,ANexus* N){
 if(N)S->GetWorld()->SpawnActor<AFoundry>()->Init(S,N);
}
void AFoundry::Init(ARoundState* S,ANexus* N){
 State=S;Map=N;
 for(auto* C:N->Pieces){
  FPiece B; B.Id=Base.Num();B.Pose=C->GetComponentTransform();B.Solid=C->GetCollisionEnabled()!=ECollisionEnabled::NoCollision;
  Base.Add(B);Original.Add(C->GetMaterial(0));
 }
 auto Add=[&](int K,FVector P,double Face=0){
  FPiece B;B.Kind=K;B.Id=Base.Num();B.Solid=false;B.Pose=FTransform(FRotator(0,Face,0),P,FVector(.85,.85,.14));
  B.Delay=K==24?120:K==16||K==14?90:35;Base.Add(B);
 };
 for(int X:{-1,1}){
  for(int Y:{-900,-340,340,900,-2010,2010})Add(X<0?7:8,FVector(X*3700,Y,108),(X<0?0:180)+(FMath::Abs(Y)==340?-X*FMath::Sign(Y)*49.:0));
  Add(13,FVector(X*2600,0,45));Add(15,FVector(X*2000,2400,45));Add(22,FVector(X*2000,-2400,45));
 }
 Add(14,{0,-2400,465});Add(16,{0,2400,45});Add(24,{0,0,505});Add(23,{0,0,45});
 int32 File=0;
 if(auto* G=GetWorld()->GetAuthGameMode<ASlayerMode>()){
  Layout.Limit=G->KillLimit;Layout.Respawn=int(G->RespawnDelay);
  File=UGameplayStatics::GetIntOption(G->OptionsString,TEXT("Custom"),0);
 }
 if(S->HasAuthority()&&(File>0||FParse::Value(FCommandLine::Get(),TEXT("Variant="),File))&&File>=1&&File<=9){
  Slot=File;
  if(Load(FString::FromInt(File))&&Validate().IsEmpty()){S->Variant=Encode();return;}
  Layout={};
 }
 Rebuild();
}
void AFoundry::Rebuild(){
 for(auto C:Extras)if(C.IsValid())C->DestroyComponent();
 Extras.Reset();Visual.Reset();Items.Reset();Pads.Reset();
 if(State->HasAuthority())for(TActorIterator<APlayerStart> I(GetWorld());I;++I)if(I->GetOwner()==Map)I->Destroy();
 TInlineComponentArray<UTextRenderComponent*> Signs(Map);
 for(auto* Sign:Signs)Sign->SetVisibility(!Layout.Empty);
 TInlineComponentArray<UPointLightComponent*> Lights(Map);
 for(auto* Light:Lights)Light->SetVisibility(!Layout.Empty);
 for(int i=0;i<Map->Pieces.Num();++i){
  auto* C=Map->Pieces[i];C->SetMobility(EComponentMobility::Movable);C->SetVisibility(false);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 }
 if(!Layout.Empty)for(auto B:Base)Items.Add(B.Id,B);
 for(auto& Pair:Layout.Edits){
  if(Pair.Value.Kind<0)Items.Remove(Pair.Key);else Items.Add(Pair.Key,Pair.Value);
  Next=FMath::Max(Next,Pair.Key+1);
 }
 Items.KeySort([](int A,int B){return A<B;});
 for(auto& Pair:Items){
  auto B=Pair.Value;int K=B.Kind;
  if((K==7||K==8)&&State->HasAuthority()){
   FActorSpawnParameters A;A.Owner=Map;A.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
   if(auto* Start=GetWorld()->SpawnActor<APlayerStart>(B.Pose.GetLocation(),B.Pose.Rotator(),A))Start->PlayerStartTag=K==7?TEXT("Red"):TEXT("Blue");
  }
  if(K>=11)Pads.Add(B);
  if(K==10){
   auto* L=NewObject<UPointLightComponent>(Map);
   L->SetMobility(EComponentMobility::Movable);L->SetWorldLocation(B.Pose.GetLocation());L->SetCastShadows(false);
   L->SetIntensity(B.Delay*75);L->SetLightColor(Colors[FMath::Max(B.Tint,0)]);L->RegisterComponent();Extras.Add(L);
  }
  bool Existing=Map->Pieces.IsValidIndex(B.Id);
  const bool NetPart=!Existing&&B.Solid&&K<7&&GetNetMode()!=NM_Standalone;
  const FName PartName=NetPart?FName(*FString::Printf(TEXT("Custom_%d"),B.Id)):NAME_None;
  auto* C=Existing?Map->Pieces[B.Id]:NewObject<UStaticMeshComponent>(Map,PartName);
  if(NetPart)C->SetNetAddressable();
  if(!Existing){
   C->SetMobility(EComponentMobility::Movable);C->SetStaticMesh(Map->Pieces[0]->GetStaticMesh());
   C->SetCollisionProfileName(TEXT("BlockAll"));C->SetGenerateOverlapEvents(false);Extras.Add(C);
  }
  C->SetWorldTransform(B.Pose);
  C->SetCollisionEnabled(B.Solid&&K<7?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
  C->SetVisibility(K<7||K>=11||State->Editing);
  if(Existing)C->SetMaterial(0,Original[B.Id]);
  if(B.Tint>=0||!Existing){
   auto* M=UMaterialInstanceDynamic::Create(Map->Pieces[0]->GetStaticMesh()->GetMaterial(0),C);
   M->SetVectorParameterValue(TEXT("Color"),Colors[B.Tint>=0?B.Tint:K==7?2:K==8?3:K>=11?5:4]);
   C->SetMaterial(0,M);
  }
  if(!Existing)C->RegisterComponent();
  if(B.Solid && GetNetMode()!=NM_Standalone)C->SetMobility(EComponentMobility::Static);Visual.Add(B.Id,C);
 }
 if(!Items.Contains(Selected))Selected=-1;
 if(auto* G=GetWorld()->GetAuthGameMode<ASlayerMode>()){
  if(Custom||Layout.Edits.Num()||Layout.Empty||State->Editing){G->KillLimit=Layout.Limit;G->RespawnDelay=Layout.Respawn;}
 }
}
FString AFoundry::Encode()const{
 FString Data=FString::Printf(TEXT("ETM1 %d %d %d\n"),Layout.Empty?1:0,Layout.Limit,Layout.Respawn);
 for(auto& P:Layout.Edits){
  auto B=P.Value;auto V=B.Pose.GetLocation();auto R=B.Pose.Rotator();auto A=B.Pose.GetScale3D();
  Data+=FString::Printf(TEXT("%d %d %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.5f %.5f %.5f\n"),B.Id,B.Kind,B.Tint,B.Delay,B.Solid?1:0,V.X,V.Y,V.Z,R.Pitch,R.Yaw,R.Roll,A.X,A.Y,A.Z);
 }
 return Data;
}
bool AFoundry::Decode(const FString& Data){
 if(Data.Len()>28000)return false;
 TArray<FString> Rows; Data.ParseIntoArrayLines(Rows);
 if(!Rows.Num()||Rows.Num()>257)return false;
 FLayout L;
 for(int i=0;i<Rows.Num();i++){
  TArray<FString> A;Rows[i].ParseIntoArrayWS(A);
  if(A.Num()!=(i?14:4))return false;
  double V[14]={};
  for(int j=i?0:1;j<A.Num();j++)if(!LexTryParseString(V[j],*A[j])||!FMath::IsFinite(V[j])||FMath::Abs(V[j])>100000)return false;
  if(!i){
   if(A[0]!=TEXT("ETM1")||V[2]<1||V[2]>200||V[3]<1||V[3]>30)return false;
   L.Empty=V[1]!=0;L.Limit=int(V[2]);L.Respawn=int(V[3]);continue;
  }
  FPiece B;B.Id=int(V[0]);B.Kind=int(V[1]);B.Tint=int(V[2]);B.Delay=int(V[3]);B.Solid=V[4]!=0;
  if(B.Id<0||L.Edits.Contains(B.Id)||B.Kind< -1||B.Kind>=int(UE_ARRAY_COUNT(Names))||B.Tint< -1||B.Tint>5||B.Delay<1||B.Delay>300)return false;
  if(B.Id<10000&&(!Base.IsValidIndex(B.Id)||(B.Kind!=-1&&Base[B.Id].Kind!=B.Kind)))return false;
  FVector Scale(V[11],V[12],V[13]);if(Scale.GetMin()<.01||Scale.GetMax()>200)return false;
  B.Pose=FTransform(FRotator(V[8],V[9],V[10]),FVector(V[5],V[6],V[7]),Scale);L.Edits.Add(B.Id,B);
 }
 Layout=MoveTemp(L);Custom=true;Rebuild();return true;
}
void AFoundry::Save(FString Name){
 auto File=Foundry::Path(Name);auto Data=Encode();
 IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
 if(IFileManager::Get().FileExists(*File))IFileManager::Get().Copy(*(File+TEXT(".bak")),*File);
 Notice=Data.Len()<=28000&&FFileHelper::SaveStringToFile(Data,*File)?TEXT("Saved  /  ")+Name:TEXT("Save failed or exceeds 28 KB");
}
bool AFoundry::Load(FString Name){
 FString Data;
 if(FFileHelper::LoadFileToString(Data,*Foundry::Path(Name))&&Decode(Data)){Notice=TEXT("Loaded  /  ")+Name;return true;}
 Notice=TEXT("Missing or invalid map");return false;
}

FString AFoundry::Validate(){
 int Reds=0,Blues=0;
 for(auto& P:Items){
  auto B=P.Value;if(B.Kind!=7&&B.Kind!=8)continue;
  (B.Kind==7?Reds:Blues)++;
  FCollisionQueryParams Q;
  for(TActorIterator<AVanguard> Pawn(GetWorld());Pawn;++Pawn)Q.AddIgnoredActor(*Pawn);
  for(auto& Other:Items)if(Other.Key!=B.Id&&(Other.Value.Kind==7||Other.Value.Kind==8)&&
   FVector::Dist(Other.Value.Pose.GetLocation(),B.Pose.GetLocation())<100)return TEXT("Separate overlapping starts");
  auto V=B.Pose.GetLocation();
  if(GetWorld()->OverlapBlockingTestByChannel(V,FQuat::Identity,ECC_WorldStatic,FCollisionShape::MakeCapsule(40,92),Q)
    ||!GetWorld()->LineTraceTestByChannel(V,V-FVector(0,0,400),ECC_WorldStatic,Q)){
   Selected=B.Id;return TEXT("Check spawn clearance and floor");
  }
 }
 if(Reds<4||Blues<4)return TEXT("Need four clear starts per team");
 if(Pads.Num()>256||Encode().Len()>28000)return TEXT("Layout exceeds network budget");
 return {};
}
void AFoundry::Record(){
 if(Undo.Num()>=60)Undo.RemoveAt(0);
 Undo.Add(Layout);Redo.Reset();Custom=true;
}
void AFoundry::Test(){
 Notice=Validate();if(!Notice.IsEmpty())return;
 State->Menu=false;State->Editing=false;Active=false;Rebuild();
 if(auto* G=GetWorld()->GetAuthGameMode<ASlayerMode>())G->ResetRound();
}
void AFoundry::Input(APlayerController* P,float D){
 if(!InTheater())UpdateOperations(this,P,D);
 if(!Model && TheaterTick(this,P,D))return;
 if(OperationChoice()<0)return;
 if(State->Menu && SuitInput(P,D))return;
 auto Hit=[P](FKey K){return P->WasInputKeyJustPressed(K);};
 auto Down=[P](FKey K){return P->IsInputKeyDown(K)?1:0;};
 if(Hit(EKeys::Escape)){State->Menu=true;State->Editing=false;Active=false;return;}
 if(State->Menu){
  if(OperationChoice()==1){Layout={};Rebuild();Test();}
  if(OperationChoice()==2){State->Menu=false;State->Editing=true;Rebuild();}
  if(OperationChoice()==3||OperationChoice()==4){
   bool Saved=OperationChoice()==4;
   if(Saved&&(!Load(TEXT("1"))||!(Notice=Validate()).IsEmpty()))return;
   if(UPilotMenu* Menu=UPilotMenu::Get(this)){
    FMenuModal Loading;Loading.Kind=EMenuModal::Loading;Loading.Title=TEXT("Starting session");Loading.Body=TEXT("Loading the arena...");
    Menu->ShowModal(P,MoveTemp(Loading));
   }
   UGameplayStatics::OpenLevel(this,FName(TEXT("/Engine/Maps/Entry")),true,Saved?TEXT("listen?Custom=1"):TEXT("listen"));
  }
  return;
 }
 if(!State->Editing){
  if(Hit(EKeys::F2)){State->Editing=true;Rebuild();}
  return;
 }
 if(!Active){
  if(!View)View=GetWorld()->SpawnActor<ACameraActor>();
  P->SetViewTarget(View);Active=true;
  if(APawn* Pawn=P->GetPawn()){Pawn->SetActorHiddenInGame(true);Pawn->SetActorEnableCollision(false);}
 }
 if(Hit(EKeys::F6)){Test();return;}
 float X,Y;P->GetInputMouseDelta(X,Y);
 Look.Yaw+=X*.16;Look.Pitch=FMath::Clamp(Look.Pitch-Y*.16,-89.,89.);
 FVector Right=FRotationMatrix(Look).GetUnitAxis(EAxis::Y);
 Eye+=(Look.Vector()*(Down(EKeys::W)-Down(EKeys::S))+Right*(Down(EKeys::D)-Down(EKeys::A))+FVector::UpVector*(Down(EKeys::E)-Down(EKeys::Q)))*D*(Down(EKeys::LeftShift)?2600:Down(EKeys::LeftControl)?100:850);
 View->SetActorLocationAndRotation(Eye,Look);
 if(Hit(EKeys::Tab))Slot=Slot%9+1;
 if(Hit(EKeys::F5))Save(FString::FromInt(Slot));
 if(Hit(EKeys::F9)||Hit(EKeys::F8)){Record();Load(Hit(EKeys::F8)?TEXT("Auto"):FString::FromInt(Slot));}
 if(Hit(EKeys::N)||Hit(EKeys::F1)){Record();Layout={};Layout.Empty=Hit(EKeys::N);Rebuild();}
 if(Hit(EKeys::Z)&&Undo.Num()){Redo.Add(Layout);Layout=Undo.Pop();Rebuild();}
 if(Hit(EKeys::Y)&&Redo.Num()){Undo.Add(Layout);Layout=Redo.Pop();Rebuild();}
 if(Hit(EKeys::One))Mode=0;
 if(Hit(EKeys::Two))Mode=1;
 if(Hit(EKeys::Three))Mode=2;
 if(Hit(EKeys::SpaceBar))Step=Step==50?100:Step==100?1:Step==1?10:50;
 Kind=(Kind+25+int(Hit(EKeys::MouseScrollUp))-int(Hit(EKeys::MouseScrollDown)))%25;
 if(Hit(EKeys::Period)||Hit(EKeys::Comma)){Record();Layout.Limit=FMath::Clamp(Layout.Limit+(Hit(EKeys::Period)?5:-5),5,200);}
 if(Hit(EKeys::LeftMouseButton)){
  Selected=-1;double Best=1.e9;
  for(auto& Pair:Items){
   auto B=Pair.Value;FVector A=B.Pose.InverseTransformPosition(Eye),End=B.Pose.InverseTransformPosition(Eye+Look.Vector()*30000);
   FVector Point,Normal;float T;
   if(FMath::LineExtentBoxIntersection(FBox(FVector(-50),FVector(50)),A,End,FVector::ZeroVector,Point,Normal,T)&&T<Best){Selected=B.Id;Best=T;}
  }
 }
 if(Hit(EKeys::RightMouseButton)&&Layout.Edits.Num()<256){
  Record();FPiece B;B.Kind=Kind;B.Id=Next++;B.Solid=Kind<7;
  FVector Dim[]={FVector(2),{12,12,.4},{8,.5,4},{9,4,.4},{6,6,.6},{1,1,6},{2,1,1.2},{1,1,.2},{1,1,.2},{4,4,2},{.4,.4,.4}};
  auto Pos=(Eye+Look.Vector()*700).GridSnap(Step);
  B.Pose=FTransform(FRotator(Kind==3?22:0,0,0),Pos,Kind<=10?Dim[Kind]:FVector(.8,.8,.18));
  B.Tint=Kind==7?2:Kind==8?3:Kind==9?2:Kind>=11?5:1;
  Layout.Edits.Add(B.Id,B);Selected=B.Id;Rebuild();
 }
 if(Items.Contains(Selected)){
  auto B=Items[Selected];auto V=B.Pose.GetLocation();
  DrawDebugBox(GetWorld(),V,B.Pose.GetScale3D()*50,B.Pose.GetRotation(),FColor::Cyan,false,0,0,3);
  for(int i=0;i<3;i++)DrawDebugDirectionalArrow(GetWorld(),V,V+(i==0?FVector::ForwardVector:i==1?FVector::RightVector:FVector::UpVector)*150,24,i==0?FColor::Red:i==1?FColor::Green:FColor::Blue,false,0,1,3);
  FVector Axis(int(Hit(EKeys::Up))-int(Hit(EKeys::Down)),int(Hit(EKeys::Right))-int(Hit(EKeys::Left)),int(Hit(EKeys::PageUp))-int(Hit(EKeys::PageDown)));
  if(!Axis.IsZero()||Hit(EKeys::Delete)||Hit(EKeys::J)||Hit(EKeys::C)||Hit(EKeys::B)||Hit(EKeys::LeftBracket)||Hit(EKeys::RightBracket)){
   Record();
   if(Hit(EKeys::J)){B.Id=Next++;Selected=B.Id;B.Pose.AddToTranslation(FVector(0,Step,0));}
   if(Hit(EKeys::Delete))B.Kind=-1;
   if(Hit(EKeys::C))B.Tint=(B.Tint+1)%6;
   if(Hit(EKeys::B))B.Solid=!B.Solid;
   B.Delay=FMath::Clamp(B.Delay+5*(int(Hit(EKeys::RightBracket))-int(Hit(EKeys::LeftBracket))),1,300);
   if(Mode==0)B.Pose.AddToTranslation(Axis*Step);
   if(Mode==1)B.Pose.SetRotation((B.Pose.Rotator()+FRotator(Axis.Y,Axis.Z,Axis.X)*(Step==1?1.:15.)).Quaternion());
   if(Mode==2)B.Pose.SetScale3D((B.Pose.GetScale3D()+Axis*(Step*.01)).BoundToBox(FVector(.01),FVector(200)));
   if(B.Kind<0&&B.Id>=10000)Layout.Edits.Remove(B.Id);else Layout.Edits.Add(B.Id,B);
   Rebuild();
  }
 }
 for(auto& Pair:Items)if(Pair.Value.Kind==7||Pair.Value.Kind==8){
  auto B=Pair.Value;auto V=B.Pose.GetLocation();
  DrawDebugDirectionalArrow(GetWorld(),V,V+B.Pose.GetRotation().GetForwardVector()*140,30,B.Kind==7?FColor::Red:FColor::Blue,false,0,0,5);
 }
 Autosave+=D;if(Autosave>90){Save(TEXT("Auto"));Autosave=0;}
}

void AFoundry::Tick(float D){
 Super::Tick(D);if(!State||!Map)return;
#if !UE_BUILD_SHIPPING
 if(FParse::Param(FCommandLine::Get(),TEXT("EternumTest"))){
  int32 Timeout=0;
  if(FParse::Value(FCommandLine::Get(),TEXT("TestSeconds="),Timeout)&&Timeout>0&&GetWorld()->GetTimeSeconds()>Timeout)
   FPlatformMisc::RequestExit(false);
  if(!Checked && GetNetMode()==NM_Standalone && GetWorld()->GetTimeSeconds()>.5){
   Checked=true;
   FPiece Probe;Probe.Id=10001;Probe.Kind=3;Probe.Tint=4;
   Probe.Pose=FTransform(FRotator(22,0,0),FVector(2400,600,450),FVector(6,2,.4));
   Layout.Edits.Add(Probe.Id,Probe);
   Layout.Limit=5;Rebuild();Save(TEXT("QA_roundtrip"));
   Layout={};Rebuild();
   bool Ok=Load(TEXT("QA_roundtrip"))&&Items.Contains(10001)&&Items[10001].Pose.Equals(Probe.Pose,.01)&&Layout.Limit==5;
   FString Errors=Validate();
   UE_LOG(LogTemp,Display,TEXT("Eternum roundtrip %s | %d objects | validation %s"),Ok?TEXT("PASS"):TEXT("FAIL"),Items.Num(),Errors.IsEmpty()?TEXT("PASS"):*Errors);
   Test();
  }
  Sample+=D;
  if(Sample>3){
   Sample=0;int Teams[2]={};int Alive=0;
   for(APlayerState* Entry:State->PlayerArray)if(auto* R=Cast<ARoster>(Entry))if(R->Team==0||R->Team==1)Teams[R->Team]++;
   for(TActorIterator<AVanguard> I(GetWorld());I;++I)if(I->HP>0)Alive++;
   UE_LOG(LogTemp,Display,TEXT("Eternum QA mode %d teams %d/%d alive %d score %d/%d live %d"),int(GetNetMode()),Teams[0],Teams[1],Alive,State->Red,State->Blue,int(State->Live()));
  }
 }
#endif
 if(GetNetMode()==NM_Client&&State->Variant!=Applied){
  Applied=State->Variant;
  if(!Decode(Applied))UE_LOG(LogTemp,Error,TEXT("Foundry rejected server variant"));
 }
 if(GetNetMode()==NM_Standalone)if(auto* P=GetWorld()->GetFirstPlayerController())Input(P,D);
 if(State->Editing||State->Menu)return;
 for(int i=0;i<Pads.Num()&&i<State->ReadyAt.Num();i++){
  auto* C=Visual.FindRef(Pads[i].Id);
  if(C)C->SetVisibility(State->GetServerWorldTimeSeconds()>=State->ReadyAt[i]);
 }
 if(State->HasAuthority()&&State->Live())for(auto& Pair:Layout.Edits)if(Pair.Value.Kind==9){
  for(TActorIterator<AVanguard> I(GetWorld());I;++I)
   if(Pair.Value.Pose.InverseTransformPosition(I->GetActorLocation()).GetAbsMax()<50)I->TakeDamage(9999,FDamageEvent(),nullptr,nullptr);
 }
}
void AVanguard::Collect_Implementation(){
 auto* F=Foundry::Get(GetWorld());if(!F||!F->State->Live())return;
 float T=F->State->GetServerWorldTimeSeconds();
 for(int i=0;i<F->Pads.Num()&&i<F->State->ReadyAt.Num();i++){
  auto B=F->Pads[i];auto V=B.Pose.GetLocation();
  if(T<F->State->ReadyAt[i]||FVector::Dist(GetActorLocation(),V)>185)continue;
  if(GetWorld()->LineTraceTestByChannel(GetActorLocation(),V,ECC_Visibility,FCollisionQueryParams(NAME_None,false,this)))continue;
  const float Overshield=2*GetDefault<ASlayerMode>()->MaxShield;
  if(B.Kind==24){if(Shield>=Overshield)continue;Shield=Overshield;}
  else if(!Combat->Pickup(B.Kind-11))continue;
  F->State->ReadyAt[i]=T+B.Delay;return;
 }
 Combat->CollectDrop();
}

void AFoundry::EndPlay(const EEndPlayReason::Type Reason){TheaterFlush(this);Super::EndPlay(Reason);}



