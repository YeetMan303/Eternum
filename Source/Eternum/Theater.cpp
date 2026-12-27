#include "Theater.h"
#include "Appearance.h"
#include "Foundry.h"
#include "Slayer.h"
#include "FluxCombat.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Fonts/SlateFontInfo.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/Crc.h"
#include "Misc/CommandLine.h"
#include "HAL/FileManager.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif
#include "UnrealClient.h"

namespace Theater
{
// Fixed-size, pointer-free records. All sizes and values are checked before
// instantiating any preview pawns. This local file is not a network replay.
constexpr int Limit=9000, Seats=8;
struct FBody
{
    float X,Y,Z,Yaw,Pitch,Eye,Fov,Phase;
    int32 Brand; uint16 Suit,Ammo,Stock,HP,Shield;
    uint8 Team,Clip,Weapon,Spare,Slot,Fire;
    FVector Point() const { return FVector(X,Y,Z); }
    bool Valid() const
    {
        return !Point().ContainsNaN() && Point().GetAbsMax()<200000 && FMath::Abs(Yaw)<=360 &&
            FMath::Abs(Pitch)<=90 && FMath::Abs(Eye)<300 && Fov>=5 && Fov<=175 &&
            Phase>=0 && Phase<100 && Brand>=0 && Brand<33554432 && EternumAppearance::IsTheaterCompatible(Suit) && Team<=1 && Clip<39 && Clip%13!=12 &&
            Weapon<=10 && Spare<=10 && Slot<=2 && Ammo<=500 && Stock<=5000 && Fire<=1;
    }
};
struct FFrame { float Time; uint16 Red,Blue,Clock,Alive; FBody Pilots[Seats]; };
struct FHeader { uint32 Magic,Count,MapBytes,Checksum; };
constexpr uint32 Magic=0x45544633;
struct FSession
{
    TWeakObjectPtr<AFoundry> Editor;
    TWeakObjectPtr<ACameraActor> Camera;
    TWeakObjectPtr<AActor> OldView;
    TWeakObjectPtr<AVanguard> Ghosts[Seats];
    TArray<FFrame> Frames;
    FLayout OldLayout;
    FString Map;
    int First=0, Cursor=0, Focus=0;
    float Start=-1,Last=-1,Clock=0,SaveAt=0,TrialTime=0;
    bool Dirty=false,Playing=false,Paused=false,Eye=false,WasCustom=false,WasHidden=false;
    int TrialStage=0;
    FFrame& At(int Index) { return Frames[(First+Index)%Limit]; }
    float Duration() { return At(Frames.Num()-1).Time-At(0).Time; }
};
static FSession S;
#if WITH_DEV_AUTOMATION_TESTS
static FString AutomationPath;
#endif
static FString Path(){
#if WITH_DEV_AUTOMATION_TESTS
 if(!AutomationPath.IsEmpty())return AutomationPath;
#endif
 const bool Test=FParse::Param(FCommandLine::Get(),TEXT("RecordTrial")) || FParse::Param(FCommandLine::Get(),TEXT("TheaterTrial"));
 return FPaths::ProjectSavedDir()/(Test?TEXT("Theater/Test.etf"):TEXT("Theater/Last.etf"));
}

static bool Save()
{
    if(!S.Dirty || S.Frames.Num()<2 || S.Map.Len()>28000) return false;
    FHeader H{Magic,uint32(S.Frames.Num()),uint32(S.Map.Len()),0};
    TArray<uint8> Bytes;
    Bytes.SetNumUninitialized(sizeof(H)+H.MapBytes+sizeof(FFrame)*H.Count);
    auto* Data=Bytes.GetData()+sizeof(H);
    for(int i=0;i<S.Map.Len();i++) Data[i]=uint8(S.Map[i]);
    for(int i=0;i<S.Frames.Num();i++)
        FMemory::Memcpy(Data+H.MapBytes+i*sizeof(FFrame),&S.At(i),sizeof(FFrame));
    H.Checksum=FCrc::MemCrc32(Data,Bytes.Num()-sizeof(H));
    FMemory::Memcpy(Bytes.GetData(),&H,sizeof(H));
    const FString File=Path(),Temp=File+TEXT(".tmp");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(File),true);
    if(!FFileHelper::SaveArrayToFile(Bytes,*Temp) || !IFileManager::Get().Move(*File,*Temp,true)) return false;
    UE_LOG(LogTemp,Display,TEXT("Theater saved %d frames %.1fs"),S.Frames.Num(),S.Duration());
    S.Dirty=false;
    return true;
}

static bool Read()
{
    TUniquePtr<FArchive> File(IFileManager::Get().CreateFileReader(*Path()));
    if(!File || File->TotalSize()<int64(sizeof(FHeader)))return false;
    FHeader H{};
    File->Serialize(&H,sizeof(H));
    if(File->IsError() || H.Magic!=Magic || H.Count<2 || H.Count>Limit || !H.MapBytes || H.MapBytes>28000)return false;
    int32 Size=H.MapBytes+H.Count*sizeof(FFrame);
    if(File->TotalSize()!=Size+int64(sizeof(H)))return false;
    TArray<uint8> Data;
    Data.SetNumUninitialized(Size);
    File->Serialize(Data.GetData(),Size);
    if(File->IsError() || FCrc::MemCrc32(Data.GetData(),Size)!=H.Checksum)return false;
    FString Map;
    for(uint32 i=0;i<H.MapBytes;i++)
    {
        const uint8 C=Data[i];
        if(C>126 || (C<32 && C!=10 && C!=13))return false;
        Map.AppendChar(TCHAR(C));
    }
    TArray<FFrame> Frames;
    Frames.SetNumUninitialized(H.Count);
    FMemory::Memcpy(Frames.GetData(),Data.GetData()+H.MapBytes,sizeof(FFrame)*H.Count);
    float Previous=-1;
    for(auto& F:Frames)
    {
        if(!(F.Time>Previous && F.Time>=0 && F.Time<86400) || F.Alive>255)return false;
        Previous=F.Time;
        for(int i=0;i<Seats;i++)if((F.Alive&(1<<i)) && !F.Pilots[i].Valid())return false;
    }
    S.Frames=MoveTemp(Frames);S.Map=MoveTemp(Map);S.First=0;
    return true;
}

static void Record(AFoundry* E)
{
    auto* R=E->State;
    if(!R->Live())
    {
        if(S.Start>=0)
        {
            if(S.Dirty && S.Frames.Num()>1 && !Save())E->Notice=TEXT("Unable to save replay");
            S.Start=-1;
        }
        return;
    }
    if(S.Start!=R->StartAt)
    {
        S.Start=R->StartAt;S.Last=-1;S.First=0;S.Frames.Reset();
        S.SaveAt=15;S.Map=E->Encode();S.Dirty=false;
    }
    const float Now=R->GetServerWorldTimeSeconds()-S.Start;
    if(Now-S.Last<.099f)return;
    S.Last=Now;
    FFrame F{};
    F.Time=Now;F.Red=R->Red;F.Blue=R->Blue;
    F.Clock=FMath::Clamp(FMath::CeilToInt(R->EndAt-R->GetServerWorldTimeSeconds()),0,65535);
    for(int i=0;i<FMath::Min(Seats,R->PlayerArray.Num());i++)
    {
        auto* Stats=Cast<ARoster>(R->PlayerArray[i]);
        auto* P=Stats?Cast<AVanguard>(Stats->GetPawn()):nullptr;
        if(!IsValid(P) || P->BodyClip<0)continue;
        auto& B=F.Pilots[i];
        const FVector Pos=P->GetActorLocation();
        B.X=Pos.X;B.Y=Pos.Y;B.Z=Pos.Z;
        B.Yaw=P->GetActorRotation().Yaw;
        B.Pitch=FRotator::NormalizeAxis(P->GetBaseAimRotation().Pitch);
        B.Eye=P->BaseEyeHeight;
        B.Fov=P->Cam->FieldOfView;
        B.Clip=P->BodyClip;B.Phase=P->GetMesh()->GetPosition();
        B.Brand=P->Brand;B.Suit=P->SuitCode;B.Team=Stats->Team;B.HP=P->HP;B.Shield=P->Shield;
        auto* Gun=P->Combat.Get();
        B.Weapon=Gun->WeaponId;B.Spare=Gun->OtherId;B.Slot=Gun->ActiveSlot;
        B.Ammo=Gun->Ammo;B.Stock=Gun->Reserve;
        B.Fire=S.Frames.Num() && (S.At(S.Frames.Num()-1).Alive&(1<<i)) &&
            S.At(S.Frames.Num()-1).Pilots[i].Weapon==B.Weapon && S.At(S.Frames.Num()-1).Pilots[i].Ammo>B.Ammo;
        if(B.Valid())F.Alive|=1<<i;
        else B=FBody{};
    }
    if(S.Frames.Num()<Limit)S.Frames.Add(F);
    else {S.Frames[S.First]=F;S.First=(S.First+1)%Limit;}
    S.Dirty=true;
    if(Now>=S.SaveAt){ Save();S.SaveAt=Now+30; }
}

static void Close(AFoundry* E,APlayerController* P)
{
    for(auto& G:S.Ghosts)if(G.IsValid())G->Destroy();
    if(P->GetPawn())P->GetPawn()->SetActorHiddenInGame(S.WasHidden);
    P->SetViewTarget(S.OldView.IsValid()?S.OldView.Get():P);
    if(S.Camera.IsValid())S.Camera->Destroy();
    E->Layout=MoveTemp(S.OldLayout);E->Custom=S.WasCustom;E->Rebuild();
    S.Playing=false;S.Start=-1;S.Dirty=false;
}

static void Show(AFoundry* E,APlayerController* P)
{
    float T=S.Clock+S.At(0).Time;
    while(S.Cursor>0 && S.At(S.Cursor).Time>T)--S.Cursor;
    while(S.Cursor+1<S.Frames.Num() && S.At(S.Cursor+1).Time<=T)++S.Cursor;
    const auto& F=S.At(S.Cursor);
    const auto& Next=S.At(FMath::Min(S.Cursor+1,S.Frames.Num()-1));
    float Alpha=FMath::Clamp((T-F.Time)/FMath::Max(.001f,Next.Time-F.Time),0.f,1.f);
    for(int n=0;n<Seats && !(F.Alive&(1<<S.Focus));n++)S.Focus=(S.Focus+1)%Seats;
    for(int i=0;i<Seats;i++)
    {
        auto* G=S.Ghosts[i].Get();
        if(!(F.Alive&(1<<i))){if(G)G->SetActorHiddenInGame(true);continue;}
        const auto& B=F.Pilots[i];
        const auto& N=(Next.Alive&(1<<i))?Next.Pilots[i]:B;
        if(!G)
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            G=E->GetWorld()->SpawnActor<AVanguard>(B.Point(),FRotator::ZeroRotator,Params);
            if(!G)continue;
            S.Ghosts[i]=G;
            G->SetActorEnableCollision(false);G->SetActorTickEnabled(false);
            G->GetCharacterMovement()->DisableMovement();
            G->Combat->SetComponentTickEnabled(false);
            G->Arms->SetVisibility(false,true);
            G->Spark->AttachToComponent(G->RemoteGun,FAttachmentTransformRules::SnapToTargetNotIncludingScale,TEXT("Muzzle"));
        }
        const FVector Pos=FMath::Lerp(B.Point(),N.Point(),double(Alpha));
        const float Y=B.Yaw+FMath::FindDeltaAngleDegrees(B.Yaw,N.Yaw)*Alpha;
        const float Pitch=FMath::Lerp(B.Pitch,N.Pitch,Alpha);
        G->SetActorHiddenInGame(S.Eye && i==S.Focus);
        G->SetActorLocationAndRotation(Pos,FRotator(0,Y,0));
        if(G->Painted!=16*B.Team+B.Weapon || G->SuitCode!=B.Suit || G->Brand!=B.Brand)
        {
            G->Brand=B.Brand;G->SuitCode=B.Suit;G->OnSuit();
            G->Combat->WeaponId=B.Weapon;G->Paint(B.Team);
            G->Counter->SetVisibility(false,true);
            if(G->WristMark)G->WristMark->SetVisibility(false,true);
        }
        G->HP=B.HP;G->Shield=B.Shield;
        G->Combat->OtherId=B.Spare;G->Combat->ActiveSlot=B.Slot;
        G->Combat->Ammo=B.Ammo;G->Combat->Reserve=B.Stock;
        G->Helmet->SetWorldRotation(FRotator(Pitch*.7,Y,0));
        G->Spark->SetIntensity(B.Fire && T-F.Time<.06f?8.f:0.f);
        if(auto* Clip=G->Clips[B.Clip].Get())
        {
            auto* Body=G->GetMesh();
            if(G->BodyClip!=B.Clip)
            {
                Body->PlayAnimation(Clip,false);Body->SetPlayRate(0);G->BodyClip=B.Clip;
            }
            float Phase=B.Phase;
            if(B.Clip==N.Clip)Phase=FMath::Lerp(B.Phase,N.Phase+(N.Phase<B.Phase?Clip->GetPlayLength():0.f),Alpha);
            Body->SetPosition(FMath::Fmod(Phase,FMath::Max(.001f,Clip->GetPlayLength())),false);
        }
        if(i==S.Focus && S.Camera.IsValid())
        {
            FRotator Look(Pitch,Y,0);
            FVector Eye=Pos+FVector(0,0,B.Eye);
            FVector Target=Eye;
            if(!S.Eye)
            {
                Target+=Look.Quaternion().GetRightVector()*65-Look.Vector()*265+FVector(0,0,65);
                FHitResult Hit;
                if(E->GetWorld()->LineTraceSingleByChannel(Hit,Eye,Target,ECC_Visibility,FCollisionQueryParams(NAME_None,false,P->GetPawn())))
                    Target=Hit.Location+Hit.Normal*12;
                Look.Pitch-=7;
            }
            S.Camera->SetActorLocationAndRotation(Target,Look);
            S.Camera->GetCameraComponent()->SetFieldOfView(S.Eye?B.Fov:88.f);
        }
    }
}
#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumCharacterTheaterFixture, "Eternum.Character.TheaterFixture",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumCharacterTheaterFixture::RunTest(const FString& Parameters){
 AutomationPath=FPaths::ProjectSavedDir()/TEXT("Theater/CharacterLegacyFixture.etf");
 IFileManager::Get().MakeDirectory(*FPaths::GetPath(AutomationPath),true);
 FFrame Frames[2]{};
 for(int Index=0;Index<2;Index++){
  Frames[Index].Time=float(Index);Frames[Index].Alive=1;
  auto& Pilot=Frames[Index].Pilots[0];Pilot.Fov=90;Pilot.Brand=EternumAppearance::DefaultLogo;
  Pilot.Suit=111;Pilot.HP=100;Pilot.Shield=100;Pilot.Team=0;Pilot.Clip=0;Pilot.Weapon=0;Pilot.Spare=1;Pilot.Slot=1;
 }
 constexpr char Map[]="ETM1";
 FHeader Header{Magic,2,uint32(sizeof(Map)-1),0};
 TArray<uint8> Bytes;Bytes.SetNumUninitialized(sizeof(Header)+Header.MapBytes+sizeof(Frames));
 auto* Data=Bytes.GetData()+sizeof(Header);
 FMemory::Memcpy(Data,Map,Header.MapBytes);FMemory::Memcpy(Data+Header.MapBytes,Frames,sizeof(Frames));
 Header.Checksum=FCrc::MemCrc32(Data,Bytes.Num()-sizeof(Header));
 FMemory::Memcpy(Bytes.GetData(),&Header,sizeof(Header));
 const bool Written=FFileHelper::SaveArrayToFile(Bytes,*AutomationPath);
 S=FSession{};
 TestTrue(TEXT("Legacy ETF v3 fixture writes"),Written);
 TestTrue(TEXT("Legacy ETF v3 fixture loads through Theater path"),Written&&Read());
 TestEqual(TEXT("Loaded ETF fixture retains legacy suit code"),S.Frames.Num()?int32(S.Frames[0].Pilots[0].Suit):-1,111);
 S=FSession{};IFileManager::Get().Delete(*AutomationPath);AutomationPath.Empty();
 return true;
}
#endif
} // Theater

void TheaterFlush(AFoundry* E)
{
    if(Theater::S.Editor.Get()==E && Theater::S.Dirty)Theater::Save();
}
bool TheaterTick(AFoundry* E,APlayerController* P,float D)
{
    using namespace Theater;
    static const bool Trial=FParse::Param(FCommandLine::Get(),TEXT("TheaterTrial"));
    static const bool Skip=(FParse::Param(FCommandLine::Get(),TEXT("EternumTest")) ||
        FParse::Param(FCommandLine::Get(),TEXT("ViewTrial")) || FParse::Param(FCommandLine::Get(),TEXT("RangeTrial")) ||
        FParse::Param(FCommandLine::Get(),TEXT("FluxTrial")) || FParse::Param(FCommandLine::Get(),TEXT("SlotTrial"))) &&
        !FParse::Param(FCommandLine::Get(),TEXT("RecordTrial"));
    if(Skip && !Trial)return false;
    if(S.Editor.Get()!=E){S=FSession{};S.Editor=E;}
    auto Tap=[P](FKey K){return P->WasInputKeyJustPressed(K);};
    if(!S.Playing)
    {
        Record(E);
        if(!E->State->Menu || (OperationChoice()!=6 && !Trial))return false;
        S.OldLayout=E->Layout;S.WasCustom=E->Custom;
        if(!Read() || !E->Decode(S.Map))
        {
            E->Notice=TEXT("No playable recording. Play a practice round first.");
            if(Trial){ UE_LOG(LogTemp,Error,TEXT("TheaterTrial FAIL load"));FPlatformMisc::RequestExit(false); }
            return true;
        }
        S.OldView=P->GetViewTarget();
        S.WasHidden=P->GetPawn() && P->GetPawn()->IsHidden();
        if(P->GetPawn())P->GetPawn()->SetActorHiddenInGame(true);
        S.Camera=E->GetWorld()->SpawnActor<ACameraActor>();
        if(!S.Camera.IsValid()){Close(E,P);return true;}
        P->SetViewTarget(S.Camera.Get());
        S.Playing=true;S.Paused=S.Eye=false;S.Clock=0;S.Cursor=S.Focus=0;
    }
    S.TrialTime+=D;
    if(Tap(EKeys::Escape) || (Trial && S.TrialTime>5))
    {
        Close(E,P);
        if(Trial){
            if(S.TrialStage==3){UE_LOG(LogTemp,Display,TEXT("TheaterTrial PASS playback pause seek cycle camera exit"));}
            else {UE_LOG(LogTemp,Error,TEXT("TheaterTrial FAIL controls"));}
            FPlatformMisc::RequestExit(false);
        }
        return true;
    }
    const bool Step1=Trial && S.TrialStage==0 && S.TrialTime>1;
    const bool Step2=Trial && S.TrialStage==1 && S.TrialTime>2;
    const bool Step3=Trial && S.TrialStage==2 && S.TrialTime>3;
    if(Tap(EKeys::SpaceBar) || Step1 || Step3)
    {
        if(S.Clock>=S.Duration())S.Clock=0;
        S.Paused=!S.Paused;
    }
    if(Tap(EKeys::Tab) || Step2)S.Focus=(S.Focus+1)%Seats;
    if(Tap(EKeys::C) || Step3)S.Eye=!S.Eye;
    if(Tap(EKeys::Left))S.Clock-=5;
    if(Tap(EKeys::Right) || Step2)S.Clock+=5;
    if(!S.Paused)S.Clock+=D;
    S.Clock=FMath::Clamp(S.Clock,0.f,S.Duration());
    if(S.Clock>=S.Duration())S.Paused=true;
    Show(E,P);
    if(Step1 || Step2 || Step3)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("nullrhi")))FScreenshotRequest::RequestScreenshot(false);
        S.TrialStage++;
    }
    return true;
}

bool DrawTheater(AFoundry* E,AVisor* HUD,UCanvas* Surface)
{
    using namespace Theater;
    if(S.Editor.Get()!=E || !S.Playing || !Surface)return false;
    const auto& F=S.At(S.Cursor);
    const auto& B=F.Pilots[S.Focus];
    float K=FMath::Min(Surface->SizeX/1280.f,Surface->SizeY/720.f);
    if(K<=0)return true;
    float W=Surface->SizeX/K,H=Surface->SizeY/K;
    FLinearColor Cyan(.2f,.85f,1),White(.94f,.97f,1),Ink(.004f,.012f,.024f,.89f);
    auto Label=[&](float X,float Y,float Size,const FString& Text,FLinearColor Color)
    {
        FSlateFontInfo Font(GEngine->GetMediumFont(),FMath::RoundToFloat(Size*K),FName("Bold"));
        FCanvasTextItem Item(FVector2D(X*K,Y*K),FText::FromString(Text),Font,Color);
        Surface->DrawItem(Item);
    };
    HUD->DrawRect(Ink,0,0,W*K,50*K);
    Label(32,15,12,TEXT("E T E R N U M    /    T H E A T E R"),Cyan);
    Label(W*.5f-130,11,16,FString::Printf(TEXT("RED   %02d      %02d:%02d      %02d   BLUE"),F.Red,F.Clock/60,F.Clock%60,F.Blue),White);
    Label(W-235,15,12,S.Eye?TEXT("01    /    EYE CAMERA"):TEXT("02    /    CHASE CAMERA"),Cyan);
    HUD->DrawRect(Ink,0,(H-112)*K,W*K,112*K);
    int T=int(S.Clock),L=int(S.Duration());
    Label(32,H-98,13,FString::Printf(TEXT("%s     %02d:%02d  /  %02d:%02d"),S.Paused?TEXT("PAUSED"):TEXT("PLAYING"),T/60,T%60,L/60,L%60),Cyan);
    if((F.Alive&(1<<S.Focus)) && S.Ghosts[S.Focus].IsValid())
        Label(365,H-98,13,FString::Printf(TEXT("PILOT %02d    /    %s      HP %d     SHIELD %d      [ %d ]  %s     %d  /  %d"),S.Focus+1,B.Team?TEXT("BLUE"):TEXT("RED"),B.HP,B.Shield,B.Slot,*S.Ghosts[S.Focus]->Combat->WeaponLabel(),B.Ammo,B.Stock),White);
    HUD->DrawRect(FLinearColor(.075f,.15f,.21f),32*K,(H-60)*K,(W-64)*K,4*K);
    HUD->DrawRect(Cyan,32*K,(H-60)*K,(W-64)*K*S.Clock/FMath::Max(.001f,S.Duration()),4*K);
    Label(32,H-40,12,TEXT("SPACE    Play / Pause            LEFT / RIGHT    Seek 5s            TAB    Next pilot            C    Camera            ESC    Menu"),White);
    return true;
}

bool InTheater(){return Theater::S.Playing;}



