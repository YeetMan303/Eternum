#include "Preferences.h"
#include "Slayer.h"
#include "Foundry.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

namespace Suits {
constexpr int Options[]={4,4,6,5,3};
constexpr int Count=4*4*6*5*3;
void Decode(int Code,int* Values){
 for(int i=0;i<5;i++){Values[i]=Code%Options[i];Code/=Options[i];}
}
int Encode(const int* Values){
 int Code=0;
 for(int i=4;i>=0;i--)Code=Code*Options[i]+Values[i];
 return Code;
}
int ReadLogo(){
 int Value=14433774;GConfig->GetInt(TEXT("Eternum.Armory"),TEXT("Logo"),Value,GGameUserSettingsIni);
 return Value&0x1ffffff;
}
int Read(){
 int Code=111;
 GConfig->GetInt(TEXT("Eternum.Armory"),TEXT("Style"),Code,GGameUserSettingsIni);
 return FMath::Clamp(Code,0,Count-1);
}
}

void AVanguard::OnSuit(){
 int Values[5];Suits::Decode(SuitCode,Values);
 ArmorStyle=Values[0]; HeadStyle=Values[1];AccentStyle=Values[2];
 BadgeStyle=Values[3];BadgeLocation=Values[4];
 if(Painted>=0 && GetNetMode()!=NM_DedicatedServer)ApplyArmor();
}
void AVanguard::ServerSuit_Implementation(int32 Code,int32 Pattern){
 if(Code<0||Code>=Suits::Count||(Code==SuitCode&&Pattern==Brand)||Pattern<0||Pattern>0x1ffffff)return;
 Brand=Pattern;SuitCode=Code;OnSuit();ForceNetUpdate();
}
void AVanguard::LoadSuit(){
 if(SentSuit)return;
 if(IsPlayerControlled()&&IsLocallyControlled()){
  SentSuit=true;ApplyPreferences(this);ServerSuit(Suits::Read(),Suits::ReadLogo());
 }else if(HasAuthority()&&Controller&&Controller->IsA<ASimPilot>()){
  SentSuit=true;SuitCode=(GetUniqueID()*73u)%Suits::Count;OnSuit();
 }
}
void AFoundry::ShowSuit(){
 if(!Model)return;
 Model->Brand=Pattern;Model->SuitCode=Suits::Encode(Choices);
 Model->OnSuit();
 if(Model->Painted/16!=PreviewTeam||Model->Painted<0)Model->Paint(PreviewTeam);
 Model->Helmet->SetOwnerNoSee(false);
 if(Model->WristMark)Model->WristMark->SetVisibility(false,true); for(const auto& Part:Model->ArmorParts)if(Part)Part->SetOwnerNoSee(false);
}
bool AFoundry::SuitInput(APlayerController* PC,float D){
 auto Tap=[PC](FKey Key){return PC->WasInputKeyJustPressed(Key);};
 const bool Trial=FParse::Param(FCommandLine::Get(),TEXT("ArmoryTrial"));
 const float T=GetWorld()->GetTimeSeconds();
 const bool Opening=!Model; if(!Model){
  if(OperationChoice()!=5&&!Tap(EKeys::Gamepad_FaceButton_Top)&&!Trial)return false;
  Suits::Decode(Suits::Read(),Choices); Pattern=Suits::ReadLogo();Drawing=false;
  Model=GetWorld()->SpawnActor<AVanguard>(FVector(0,0,3600),FRotator::ZeroRotator);
  if(!Model)return false;
  Model->GetCharacterMovement()->DisableMovement();
  Model->SetActorEnableCollision(false);
  Model->Arms->SetVisibility(false,true);
  Model->RemoteGun->SetVisibility(false,true);
  Model->GetMesh()->SetOwnerNoSee(false);
  Model->GetMesh()->PlayAnimation(Model->Clips.Last(),true);
  Studio=GetWorld()->SpawnActor<ACameraActor>();
  Studio->GetCameraComponent()->bConstrainAspectRatio=false;
  Studio->GetCameraComponent()->SetFieldOfView(48);
  PC->SetViewTarget(Studio);
  Model->Spark->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
  Model->Spark->SetWorldLocation(Model->GetActorLocation()+FVector(100,-75,110));
  Model->Spark->SetLightColor(FLinearColor(.72f,.9f,1.f));
  Model->Spark->SetIntensity(3.f);
  Orbit=-12;Row=0;CloseUp=false;DetailZoom=0;
  ShowSuit();
 }
 int VX=0,VY=0; PC->GetViewportSize(VX,VY);
 float K=FMath::Max(.01f,FMath::Min(VX/1280.f,VY/720.f)),PX=0,PY=0;
 const bool Click=!Opening&&Tap(EKeys::LeftMouseButton)&&PC->GetMousePosition(PX,PY);
 float X=PX/K-VX/K*.05f, Y=PY/K-VY/K*.5f+298;
 const bool InPanel=Click && X>=0 && X<=360;
 const bool Edit=Tap(EKeys::L)||Tap(EKeys::Gamepad_FaceButton_Top)||(InPanel&&Y>=494&&Y<526);
 if(!Opening&&Edit&&!Drawing){Drawing=true;Row=3;Choices[3]=4;ShowSuit();return true;}
 if(Drawing){
  if(Tap(EKeys::Escape)||Tap(EKeys::Enter)||Tap(EKeys::Gamepad_FaceButton_Right)||Edit||(InPanel&&Y>520)){Drawing=false;return true;}
  if(Tap(EKeys::Left)||Tap(EKeys::Gamepad_DPad_Left))Cell=(Cell+24)%25;
  if(Tap(EKeys::Right)||Tap(EKeys::Gamepad_DPad_Right))Cell=(Cell+1)%25;
  if(Tap(EKeys::Up)||Tap(EKeys::Gamepad_DPad_Up))Cell=(Cell+20)%25;
  if(Tap(EKeys::Down)||Tap(EKeys::Gamepad_DPad_Down))Cell=(Cell+5)%25;
  bool Pick=InPanel&&X>=40&&X<320&&Y>=136&&Y<416;
  if(Pick)Cell=int((Y-136)/56)*5+int((X-40)/56);
  if(Pick||Tap(EKeys::SpaceBar)||Tap(EKeys::Gamepad_FaceButton_Bottom)){Pattern^=1<<Cell;ShowSuit();}
  if(Tap(EKeys::R)||Tap(EKeys::Gamepad_FaceButton_Left)){Pattern=0;ShowSuit();}
  return true;
 }
 const bool Save=Tap(EKeys::Enter)||Tap(EKeys::Gamepad_FaceButton_Bottom)||(InPanel&&Y>=530&&Y<585&&X<180);
 if(!Opening&&(Save||Tap(EKeys::Escape)||Tap(EKeys::Gamepad_FaceButton_Right)||(InPanel&&Y>=530&&Y<585))){
  if(Save){
   GConfig->SetInt(TEXT("Eternum.Armory"),TEXT("Logo"),Pattern,GGameUserSettingsIni);
   GConfig->SetInt(TEXT("Eternum.Armory"),TEXT("Style"),Suits::Encode(Choices),GGameUserSettingsIni);
   GConfig->Flush(false,GGameUserSettingsIni);Notice=TEXT("Armor saved");
  }else Notice=TEXT("Changes discarded");
  if(PC->GetPawn())PC->SetViewTarget(PC->GetPawn());
  else PC->SetViewTarget(PC);
  Model->Destroy();Studio->Destroy();Model=nullptr;Studio=nullptr;return true;
 }
 if(Tap(EKeys::Up)||Tap(EKeys::W)||Tap(EKeys::Gamepad_DPad_Up))Row=(Row+4)%5;
 if(Tap(EKeys::Down)||Tap(EKeys::S)||Tap(EKeys::Gamepad_DPad_Down))Row=(Row+1)%5;
 int Change=(Tap(EKeys::Right)||Tap(EKeys::D)||Tap(EKeys::Gamepad_DPad_Right)||Tap(EKeys::MouseScrollUp))-
  (Tap(EKeys::Left)||Tap(EKeys::A)||Tap(EKeys::Gamepad_DPad_Left)||Tap(EKeys::MouseScrollDown));
  if(InPanel&&Y>=111&&Y<451){Row=int((Y-111)/68);Change=(X>=160&&X<210)?-1:1;}
 bool Team=Tap(EKeys::T)||(Click&&PX/K>=VX/K-259&&PY/K>=38&&PY/K<80);
 if(Team)PreviewTeam=1-PreviewTeam;
 if(Change||Team){
  const int N=Suits::Options[Row];
  Choices[Row]=(Choices[Row]+Change+N)%N;ShowSuit();
 }
 if(Tap(EKeys::SpaceBar)||Tap(EKeys::Gamepad_FaceButton_Left)||(Click&&X>390&&PY/K>100))CloseUp=!CloseUp;
 Orbit+=D*85*((PC->IsInputKeyDown(EKeys::E)||PC->IsInputKeyDown(EKeys::Gamepad_RightShoulder))-
  (PC->IsInputKeyDown(EKeys::Q)||PC->IsInputKeyDown(EKeys::Gamepad_LeftShoulder)));
#if !UE_BUILD_SHIPPING
 if(Trial){
  static int Phase=0;
  if(Phase==0&&T>3){FScreenshotRequest::RequestScreenshot(false);Phase++;}
  if(Phase==1&&T>4){Choices[0]=2;Choices[1]=1;Choices[2]=1;Choices[3]=4;Choices[4]=1;CloseUp=true;ShowSuit();Phase++;}
  if(Phase==2&&T>6){FScreenshotRequest::RequestScreenshot(false);Phase++;}
  if(Phase==3&&T>7){Choices[0]=1;Choices[1]=2;Choices[2]=3;Choices[3]=3;Choices[4]=2;ShowSuit();Phase++;}
  if(Phase==4&&T>8){FScreenshotRequest::RequestScreenshot(false);Phase++;}
  if(T>9)FPlatformMisc::RequestExit(false);
 }
#endif
 Model->SetActorRotation(FRotator(0,Orbit,0));
 Model->Helmet->SetWorldRotation(Model->GetActorRotation());
 DetailZoom=FMath::Lerp(DetailZoom,CloseUp?1.f:0.f,1-FMath::Exp(-10*D));
 float Dist=FMath::Lerp(439.f,212.f,DetailZoom);
 Studio->SetActorLocationAndRotation(Model->GetActorLocation()+FVector(Dist,Dist*.164,13+57*DetailZoom),FRotator(-1.5,180,0));
 return true;
}





