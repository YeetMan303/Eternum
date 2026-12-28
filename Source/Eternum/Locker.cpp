#include "Preferences.h"
#include "Appearance.h"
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
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif
#include "UnrealClient.h"

namespace Suits {
int Encode(const int* Values){
 EternumAppearance::FAppearance Appearance;
 for(int Index=0;Index<EternumAppearance::SlotCount;Index++)Appearance.Values[Index]=Values[Index];
 return EternumAppearance::Encode(Appearance);
}
}

namespace {
constexpr TCHAR AppearanceSection[]=TEXT("Eternum.Appearance");
constexpr TCHAR CatalogSection[]=TEXT("Eternum.Appearance.Catalog");
constexpr const TCHAR* SlotNames[]={TEXT("Chest"),TEXT("Helmet"),TEXT("Accent"),TEXT("Emblem"),TEXT("Location")};

EternumAppearance::FPolicy ReadCatalogPolicy(const FString& CatalogFile){
 auto Policy=EternumAppearance::DefaultPolicy();
 for(int Slot=0;Slot<EternumAppearance::SlotCount;Slot++){
  const FString Prefix=SlotNames[Slot];
  int Default=Policy.Default[Slot];
  GConfig->GetInt(CatalogSection,*(Prefix+TEXT(".Default")),Default,CatalogFile);
  Policy.Default[Slot]=Default;
  FString Active;
  if(GConfig->GetString(CatalogSection,*(Prefix+TEXT(".Active")),Active,CatalogFile)){
   for(int Value=0;Value<EternumAppearance::MaxOptions;Value++)Policy.Active[Slot][Value]=false;
   TArray<FString> Entries;Active.ParseIntoArray(Entries,TEXT(","),true);
   for(const FString& Entry:Entries){
    const int Value=FCString::Atoi(*Entry);
    if(Value>=0&&Value<EternumAppearance::OptionCount(Slot))Policy.Active[Slot][Value]=true;
   }
  }
 }
 return Policy;
}
EternumAppearance::FPolicy ReadCatalogPolicy(){return ReadCatalogPolicy(GGameIni);}

int ActiveOptionCount(int Slot,const EternumAppearance::FPolicy& Policy){
 int Count=0;
 for(int Value=0;Value<EternumAppearance::OptionCount(Slot);Value++)if(Policy.Active[Slot][Value])Count++;
 return Count;
}
int SelectActiveOption(int Slot,int Current,int Direction,const EternumAppearance::FPolicy& Policy){
 const int Resolved=EternumAppearance::Resolve(Slot,Current,Policy);
 const int Count=ActiveOptionCount(Slot,Policy);
 if(!Count)return Resolved;
 int Index=0;
 for(int Value=0;Value<EternumAppearance::OptionCount(Slot);Value++){
  if(!Policy.Active[Slot][Value])continue;
  if(Value==Resolved)break;
  Index++;
 }
 Index=(Index+Direction%Count+Count)%Count;
 for(int Value=0;Value<EternumAppearance::OptionCount(Slot);Value++){
  if(!Policy.Active[Slot][Value])continue;
  if(Index--==0)return Value;
 }
 return Resolved;
}

void WriteAppearance(const EternumAppearance::FAppearance& Appearance,const FString& SettingsFile){
 GConfig->SetInt(AppearanceSection,TEXT("Version"),EternumAppearance::SaveVersion,SettingsFile);
 for(int Slot=0;Slot<EternumAppearance::SlotCount;Slot++)
  GConfig->SetInt(AppearanceSection,SlotNames[Slot],Appearance.Values[Slot],SettingsFile);
 GConfig->SetInt(AppearanceSection,TEXT("Logo"),Appearance.Logo,SettingsFile);
 GConfig->Flush(false,SettingsFile);
}
void WriteAppearance(const EternumAppearance::FAppearance& Appearance){WriteAppearance(Appearance,GGameUserSettingsIni);}
bool SaveArmoryAppearance(EternumAppearance::FAppearance& Appearance,const EternumAppearance::FPolicy& Policy,const FString& SettingsFile){
 const bool Repaired=EternumAppearance::Normalize(Appearance,Policy);
 WriteAppearance(Appearance,SettingsFile);
 return Repaired;
}
bool SaveArmoryAppearance(EternumAppearance::FAppearance& Appearance){return SaveArmoryAppearance(Appearance,ReadCatalogPolicy(),GGameUserSettingsIni);}

EternumAppearance::FAppearance ReadAppearance(const FString& SettingsFile,const FString& CatalogFile){
 auto Policy=ReadCatalogPolicy(CatalogFile);
 EternumAppearance::FAppearance Appearance;
 int Version=0;
 GConfig->GetInt(AppearanceSection,TEXT("Version"),Version,SettingsFile);
 if(Version>EternumAppearance::SaveVersion){
  UE_LOG(LogTemp,Warning,TEXT("Appearance save version %d is newer than supported version %d; catalog defaults applied without overwriting the save."),Version,EternumAppearance::SaveVersion);
  for(int Slot=0;Slot<EternumAppearance::SlotCount;++Slot)Appearance.Values[Slot]=Policy.Default[Slot];
  EternumAppearance::Normalize(Appearance,Policy);
  return Appearance;
 }
 if(Version==EternumAppearance::SaveVersion){
  for(int Slot=0;Slot<EternumAppearance::SlotCount;Slot++)
   GConfig->GetInt(AppearanceSection,SlotNames[Slot],Appearance.Values[Slot],SettingsFile);
  GConfig->GetInt(AppearanceSection,TEXT("Logo"),Appearance.Logo,SettingsFile);
 }else{
  int LegacyCode=111,LegacyLogo=EternumAppearance::DefaultLogo;
  GConfig->GetInt(TEXT("Eternum.Armory"),TEXT("Style"),LegacyCode,SettingsFile);
  GConfig->GetInt(TEXT("Eternum.Armory"),TEXT("Logo"),LegacyLogo,SettingsFile);
  if(!EternumAppearance::MigrateLegacy(LegacyCode,LegacyLogo,Appearance)){
   Appearance=EternumAppearance::FAppearance{};
   UE_LOG(LogTemp,Warning,TEXT("Appearance save migration fell back to catalog defaults."));
  }else UE_LOG(LogTemp,Display,TEXT("Appearance save migrated from Eternum.Armory."));
  if(EternumAppearance::Normalize(Appearance,Policy))
   UE_LOG(LogTemp,Warning,TEXT("Appearance migration replaced a retired or invalid cosmetic with a catalog default."));
  WriteAppearance(Appearance,SettingsFile);
  return Appearance;
 }
 if(EternumAppearance::Normalize(Appearance,Policy)){
  UE_LOG(LogTemp,Warning,TEXT("Appearance save selected a retired or out-of-range cosmetic; catalog default applied."));
  WriteAppearance(Appearance,SettingsFile);
 }
 return Appearance;
}
EternumAppearance::FAppearance ReadAppearance(){return ReadAppearance(GGameUserSettingsIni,GGameIni);}

void ApplyAppearance(AVanguard* Vanguard,const EternumAppearance::FAppearance& Appearance){
 Vanguard->SuitCode=EternumAppearance::Encode(Appearance);
 Vanguard->Brand=Appearance.Logo;
 Vanguard->OnSuit();
}
}

int32 AppearanceActiveOptionCount(int32 Slot){
 return ActiveOptionCount(Slot,ReadCatalogPolicy());
}
int32 AppearanceSelectActiveOption(int32 Slot,int32 Current,int32 Direction){
 return SelectActiveOption(Slot,Current,Direction,ReadCatalogPolicy());
}
FString AppearanceOptionLabel(int32 Slot,int32 Value){
 return UTF8_TO_TCHAR(EternumAppearance::OptionId(Slot,Value));
}

void AVanguard::OnSuit(){
 EternumAppearance::FAppearance Appearance;
 const auto Policy=ReadCatalogPolicy();
 if(!EternumAppearance::Decode(SuitCode,Appearance)){
  Appearance=EternumAppearance::FAppearance{};
  UE_LOG(LogTemp,Warning,TEXT("Appearance code was out of range; catalog default applied."));
 }
 Appearance.Logo=Brand;
 if(EternumAppearance::Normalize(Appearance,Policy))
  UE_LOG(LogTemp,Warning,TEXT("Appearance contained retired cosmetic data; catalog default applied."));
 int Values[5];for(int Index=0;Index<5;Index++)Values[Index]=Appearance.Values[Index];
 ArmorStyle=Values[0]; HeadStyle=Values[1];AccentStyle=Values[2];
 BadgeStyle=Values[3];BadgeLocation=Values[4];
 if(Painted>=0 && GetNetMode()!=NM_DedicatedServer)ApplyArmor();
}
void AVanguard::ServerSuit_Implementation(int32 Code,int32 Pattern){
 auto* Roster=GetPlayerState<ARoster>();
 if(!Roster)return;
 auto Appearance=EternumAppearance::FAppearance{};
 const auto Policy=ReadCatalogPolicy();
 if(!EternumAppearance::Decode(Code,Appearance))UE_LOG(LogTemp,Warning,TEXT("Server rejected out-of-range appearance code; catalog default applied."));
 Appearance.Logo=Pattern;
 if(EternumAppearance::Normalize(Appearance,Policy))
  UE_LOG(LogTemp,Warning,TEXT("Server replaced retired or invalid appearance selection with catalog default."));
 const int32 ValidCode=EternumAppearance::Encode(Appearance);
 const bool RosterChanged=Roster->AppearanceCode!=ValidCode||Roster->AppearanceLogo!=Appearance.Logo||!Roster->AppearanceReady;
 if(RosterChanged)Roster->SetAppearance(ValidCode,Appearance.Logo);
 if(SuitCode!=ValidCode||Brand!=Appearance.Logo){
  ApplyAppearance(this,Appearance);
  ForceNetUpdate();
 }
}
void AVanguard::LoadSuit(){
 auto* Roster=GetPlayerState<ARoster>();
 if(!Roster||SentSuit)return;
 if(IsPlayerControlled()&&IsLocallyControlled()){
  SentSuit=true;ApplyPreferences(this);const auto Appearance=ReadAppearance();
  if(HasAuthority()){
   Roster->SetAppearance(EternumAppearance::Encode(Appearance),Appearance.Logo);
   ApplyAppearance(this,Appearance);
  }else ServerSuit(EternumAppearance::Encode(Appearance),Appearance.Logo);
  return;
 }
 if(HasAuthority()){
  const auto Policy=ReadCatalogPolicy();
  if(!Roster->AppearanceReady){
   const auto Appearance=Controller&&Controller->IsA<ASimPilot>()?
    EternumAppearance::StableBotAppearance(uint32(Roster->GetPlayerId()),Policy):EternumAppearance::FAppearance{};
   Roster->SetAppearance(EternumAppearance::Encode(Appearance),Appearance.Logo);
  }
  EternumAppearance::FAppearance Appearance;
  bool Repaired=!EternumAppearance::Decode(Roster->AppearanceCode,Appearance);
  Appearance.Logo=Roster->AppearanceLogo;
  Repaired|=EternumAppearance::Normalize(Appearance,Policy);
  const int32 CanonicalCode=EternumAppearance::Encode(Appearance);
  if(Repaired)UE_LOG(LogTemp,Warning,TEXT("Server repaired retired or invalid roster appearance to catalog defaults."));
  if(!Roster->AppearanceReady||Roster->AppearanceCode!=CanonicalCode||Roster->AppearanceLogo!=Appearance.Logo)
   Roster->SetAppearance(CanonicalCode,Appearance.Logo);
  ApplyAppearance(this,Appearance);SentSuit=true;
 }
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumCharacterConfigMigration, "Eternum.Character.ConfigMigration",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumCharacterConfigMigration::RunTest(const FString& Parameters){
 const FString Root=FPaths::ProjectSavedDir()/TEXT("Tests");
 const FString Settings=Root/TEXT("CharacterMigration.ini");
 const FString Invalid=Root/TEXT("CharacterMigrationInvalid.ini");
 const FString Partial=Root/TEXT("CharacterMigrationPartial.ini");
 const FString Future=Root/TEXT("CharacterMigrationFuture.ini");
 const FString Catalog=Root/TEXT("CharacterCatalog.ini");
 IFileManager::Get().MakeDirectory(*Root,true);
 for(const FString& File:{Settings,Invalid,Partial,Future,Catalog})GConfig->Add(File,FConfigFile());
 GConfig->SetInt(TEXT("Eternum.Armory"),TEXT("Style"),111,*Settings);
 GConfig->SetInt(TEXT("Eternum.Armory"),TEXT("Logo"),42,*Settings);
 GConfig->Flush(false,*Settings);
 const auto Migrated=ReadAppearance(*Settings,*Catalog);
 int Version=0;GConfig->GetInt(AppearanceSection,TEXT("Version"),Version,*Settings);
 TestEqual(TEXT("Legacy config migrates to version 2"),Version,EternumAppearance::SaveVersion);
 TestEqual(TEXT("Legacy style is retained through config migration"),EternumAppearance::Encode(Migrated),111);
 TestEqual(TEXT("Legacy logo is retained through config migration"),Migrated.Logo,42);
 GConfig->SetInt(TEXT("Eternum.Armory"),TEXT("Style"),1440,*Settings);
 TestEqual(TEXT("Version 2 reload ignores legacy keys"),EternumAppearance::Encode(ReadAppearance(*Settings,*Catalog)),111);
 GConfig->SetInt(TEXT("Eternum.Armory"),TEXT("Style"),-1,*Invalid);
 GConfig->SetInt(TEXT("Eternum.Armory"),TEXT("Logo"),-1,*Invalid);
 const auto InvalidLegacy=ReadAppearance(*Invalid,*Catalog);
 TestEqual(TEXT("Invalid legacy style falls back"),EternumAppearance::Encode(InvalidLegacy),0);
 TestEqual(TEXT("Invalid legacy logo falls back"),InvalidLegacy.Logo,EternumAppearance::DefaultLogo);
 GConfig->SetInt(AppearanceSection,TEXT("Version"),EternumAppearance::SaveVersion,*Partial);
 GConfig->SetInt(AppearanceSection,TEXT("Helmet"),2,*Partial);
 const auto PartialV2=ReadAppearance(*Partial,*Catalog);
 TestEqual(TEXT("Partial version 2 selection keeps provided cosmetic"),PartialV2.Values[EternumAppearance::Helmet],2);
 TestEqual(TEXT("Partial version 2 selection defaults missing cosmetic"),PartialV2.Values[EternumAppearance::Chest],0);
 GConfig->SetString(CatalogSection,TEXT("Helmet.Active"),TEXT("0,1"),*Catalog);
 GConfig->SetInt(CatalogSection,TEXT("Helmet.Default"),1,*Catalog);
 GConfig->SetInt(AppearanceSection,TEXT("Version"),EternumAppearance::SaveVersion,*Partial);
 GConfig->SetInt(AppearanceSection,TEXT("Helmet"),2,*Partial);
 const auto RetiredPolicy=ReadCatalogPolicy(*Catalog);
 TestEqual(TEXT("Retired catalog reports only active picker entries"),ActiveOptionCount(EternumAppearance::Helmet,RetiredPolicy),2);
 TestEqual(TEXT("Retired picker value resolves to configured default"),SelectActiveOption(EternumAppearance::Helmet,2,0,RetiredPolicy),1);
 TestEqual(TEXT("Picker cycles only configured active values"),SelectActiveOption(EternumAppearance::Helmet,1,1,RetiredPolicy),0);
 EternumAppearance::FAppearance ArmorySave{};ArmorySave.Values[EternumAppearance::Helmet]=2;
 TestTrue(TEXT("Armory save repairs retired picker values"),SaveArmoryAppearance(ArmorySave,RetiredPolicy,*Partial));
 TestEqual(TEXT("Retired picker value cannot be saved"),ReadAppearance(*Partial,*Catalog).Values[EternumAppearance::Helmet],1);
 GConfig->SetInt(AppearanceSection,TEXT("Version"),EternumAppearance::SaveVersion+1,*Future);
 EternumAppearance::FAppearance FutureDefault{};FutureDefault.Values[EternumAppearance::Helmet]=1;
 TestEqual(TEXT("Future save version is rejected without migration"),EternumAppearance::Encode(ReadAppearance(*Future,*Catalog)),EternumAppearance::Encode(FutureDefault));
 int FutureVersion=0;GConfig->GetInt(AppearanceSection,TEXT("Version"),FutureVersion,*Future);
 TestEqual(TEXT("Future save version remains untouched"),FutureVersion,EternumAppearance::SaveVersion+1);
 for(const FString& File:{Settings,Invalid,Partial,Future,Catalog}){GConfig->UnloadFile(File);IFileManager::Get().Delete(*File);}
 return true;
}
#endif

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
  const auto SavedAppearance=ReadAppearance();
  for(int Index=0;Index<EternumAppearance::SlotCount;Index++)Choices[Index]=SavedAppearance.Values[Index]; Pattern=SavedAppearance.Logo;Drawing=false;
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
   EternumAppearance::FAppearance SavedAppearance;
   for(int Index=0;Index<EternumAppearance::SlotCount;Index++)SavedAppearance.Values[Index]=Choices[Index];
   SavedAppearance.Logo=Pattern;
   const bool Repaired=SaveArmoryAppearance(SavedAppearance);
   for(int Index=0;Index<EternumAppearance::SlotCount;Index++)Choices[Index]=SavedAppearance.Values[Index];
   Notice=Repaired?TEXT("Retired armor replaced with catalog default"):TEXT("Armor saved");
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
  Choices[Row]=AppearanceSelectActiveOption(Row,Choices[Row],Change);ShowSuit();
 }
 if(Tap(EKeys::SpaceBar)||Tap(EKeys::Gamepad_FaceButton_Left)||(Click&&X>390&&PY/K>100))CloseUp=!CloseUp;
 Orbit+=D*85*((PC->IsInputKeyDown(EKeys::E)||PC->IsInputKeyDown(EKeys::Gamepad_RightShoulder))-
  (PC->IsInputKeyDown(EKeys::Q)||PC->IsInputKeyDown(EKeys::Gamepad_LeftShoulder)));
#if !UE_BUILD_SHIPPING
 if(Trial){
  static int Phase=0;
  if(Phase==0&&T>3){FScreenshotRequest::RequestScreenshot(false);Phase++;}
  if(Phase==1&&T>4){PreviewTeam=0;Choices[2]=1;Choices[3]=4;Choices[4]=1;CloseUp=true;ShowSuit();Phase++;}
  if(Phase==2&&T>6){FScreenshotRequest::RequestScreenshot(false);Phase++;}
  if(Phase==3&&T>7){PreviewTeam=1;Choices[2]=3;Choices[3]=3;Choices[4]=2;ShowSuit();Phase++;}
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





