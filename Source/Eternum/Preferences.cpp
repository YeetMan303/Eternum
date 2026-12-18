#include "Preferences.h"
#include "Slayer.h"
#include "Foundry.h"
#include "AudioDevice.h"
#include "AudioDeviceHandle.h"
#include "Camera/CameraComponent.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"

namespace PilotSettings
{
    struct FRange
    {
        const TCHAR* Key;
        const TCHAR* Label;
        int Lower,Upper,Step,Default;
    };
    constexpr FRange Options[]={
        {TEXT("FOV"),TEXT("Field of view"),75,120,1,100},
        {TEXT("MouseX"),TEXT("Mouse horizontal"),2,60,1,14},
        {TEXT("MouseY"),TEXT("Mouse vertical"),2,60,1,14},
        {TEXT("PadSpeed"),TEXT("Controller turn rate"),50,450,5,200},
        {TEXT("Volume"),TEXT("Master volume"),0,100,1,100}
    };
    constexpr int Count=UE_ARRAY_COUNT(Options);
    constexpr auto Section=TEXT("Eternum.Preferences");
    struct FSettings
    {
        int Values[Count]{};
        void Read(bool DefaultsOnly=false)
        {
            for(int i=0;i<Count;i++)
            {
                const auto& O=Options[i];
                int Value=O.Default;
                if(!DefaultsOnly)GConfig->GetInt(Section,O.Key,Value,GGameUserSettingsIni);
                Values[i]=FMath::Clamp(Value,O.Lower,O.Upper);
            }
        }
        void Write() const
        {
            for(int i=0;i<Count;i++)GConfig->SetInt(Section,Options[i].Key,Values[i],GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
        }
        void Sound(UWorld* World) const
        {
            if(!World)return;
            auto Device=World->GetAudioDevice();
            if(Device.IsValid())Device->SetTransientPrimaryVolume(Values[4]*.01f);
        }
        void Apply(AVanguard* Unit) const
        {
            if(!Unit)return;
            Unit->FieldOfView=Values[0];
            Unit->MouseX=Values[1]*.01f;
            Unit->MouseY=Values[2]*.01f;
            Unit->PadSpeed=Values[3];
            if(Unit->Cam)Unit->Cam->SetFieldOfView(Unit->FieldOfView);
        }
    };
    struct FScreen
    {
        float Scale,Left,Top;
        FScreen(int X,int Y)
        {
            Scale=FMath::Max(.01f,FMath::Min(X/1280.f,Y/720.f));
            Left=X/(Scale*2)-335;
            Top=Y/(Scale*2)-307;
        }
    };
    struct FPanel
    {
        TWeakObjectPtr<AFoundry> Owner;
        FSettings Draft;
        int Row=0,Drag=-1;
        float Repeat=0;
        bool ShowCursor=false;
    };
    static FPanel Panel;
}

void ApplyPreferences(AVanguard* Unit)
{
    if(!IsValid(Unit) || !Unit->IsLocallyControlled() || !Unit->IsPlayerControlled())return;
    PilotSettings::FSettings Current;
    Current.Read();
    Current.Apply(Unit);
    Current.Sound(Unit->GetWorld());
}

bool PreferencesTick(AFoundry* Editor,APlayerController* PC,float Delta,bool Open)
{
    using namespace PilotSettings;
    if(!PC || !Editor || !Editor->State || !Editor->State->Menu)return false;
    if(Panel.Owner.Get()!=Editor)
    {
        if(!Open)return false;
        Panel=FPanel{};
        Panel.Owner=Editor;
        Panel.Draft.Read();
        Panel.ShowCursor=PC->bShowMouseCursor;
        PC->bShowMouseCursor=true;
        return true;
    }
    auto Tap=[PC](FKey K){ return PC->WasInputKeyJustPressed(K); };
    auto Down=[PC](FKey K){ return PC->IsInputKeyDown(K); };
    bool Save=Tap(EKeys::Enter)||Tap(EKeys::Gamepad_FaceButton_Bottom);
    bool Cancel=Tap(EKeys::Escape)||Tap(EKeys::Gamepad_FaceButton_Right);
    bool Reset=Tap(EKeys::R)||Tap(EKeys::Gamepad_FaceButton_Left);
    if(Tap(EKeys::Up)||Tap(EKeys::Gamepad_DPad_Up)||Tap(EKeys::W))Panel.Row=(Panel.Row+Count-1)%Count;
    if(Tap(EKeys::Down)||Tap(EKeys::Gamepad_DPad_Down)||Tap(EKeys::S))Panel.Row=(Panel.Row+1)%Count;
    int X=0,Y=0;PC->GetViewportSize(X,Y);
    FScreen Screen(X,Y);
    float U=0,V=0;
    auto& Settings=Panel.Draft;
    const int OldVolume=Settings.Values[4];
    if(PC->GetMousePosition(U,V))
    {
        U=U/Screen.Scale-Screen.Left;
        V=V/Screen.Scale-Screen.Top;
        if(Tap(EKeys::LeftMouseButton)&&U>=26&&U<=644)
        {
            if(V>=112&&V<512)
            {
                Panel.Row=int((V-112)/80);
                if(U>=250)Panel.Drag=Panel.Row;
            }
            if(V>=534&&V<=588)
            {
                if(U<=213)Reset=true;
                else if(U>=230&&U<=422)Cancel=true;
                else if(U>=440)Save=true;
            }
        }
        if(Panel.Drag>=0)
        {
            const auto& O=Options[Panel.Drag];
            float A=FMath::Clamp((U-264)/263,0.f,1.f);
            Settings.Values[Panel.Drag]=O.Lower+O.Step*FMath::RoundToInt(A*(O.Upper-O.Lower)/O.Step);
        }
    }
    if(!Down(EKeys::LeftMouseButton))Panel.Drag=-1;
    int Dir=int(Down(EKeys::Right)||Down(EKeys::D)||Down(EKeys::Gamepad_DPad_Right))-
        int(Down(EKeys::Left)||Down(EKeys::A)||Down(EKeys::Gamepad_DPad_Left));
    const bool Wheel=Tap(EKeys::MouseScrollUp)||Tap(EKeys::MouseScrollDown);
    if(Wheel)Dir=Tap(EKeys::MouseScrollUp)?1:-1;
    bool Press=Tap(EKeys::Left)||Tap(EKeys::Right)||Tap(EKeys::Gamepad_DPad_Right)||
        Tap(EKeys::Gamepad_DPad_Left)||Tap(EKeys::A)||Tap(EKeys::D);
    Panel.Repeat-=Delta;
    if(Dir && (Wheel||Press||Panel.Repeat<=0))
    {
        auto& Value=Settings.Values[Panel.Row];
        const auto& O=Options[Panel.Row];
        Value=FMath::Clamp(Value+O.Step*Dir,O.Lower,O.Upper);
        Panel.Repeat=Press?.32f:.055f;
    }
    if(Reset)Settings.Read(true);
    if(OldVolume!=Settings.Values[4])Settings.Sound(PC->GetWorld());
    if(Cancel||Save)
    {
        if(Cancel)Settings.Read();
        else Settings.Write();
        Settings.Sound(PC->GetWorld());
        Settings.Apply(Cast<AVanguard>(PC->GetPawn()));
        Editor->Notice=Cancel?TEXT("Changes discarded"):TEXT("Settings saved");
        PC->bShowMouseCursor=Panel.ShowCursor;
        Panel=FPanel{};
    }
    return true;
}

bool DrawPreferences(AFoundry* Editor,AVisor* H,UCanvas* Surface)
{
    using namespace PilotSettings;
    if(!Editor || Panel.Owner.Get()!=Editor || !H || !Surface)return false;
    FScreen Screen(Surface->SizeX,Surface->SizeY);
    float K=Screen.Scale;
    const FLinearColor White(.91f,.98f,1),Ice(.14f,.91f,.94f),Pale(.46f,.65f,.78f),Ink(.003f,.011f,.023f,.96f);
    const FLinearColor Dim(.022f,.052f,.087f),Active(.023f,.116f,.172f);
    static TWeakObjectPtr<UTexture2D> Sky;
    if(!Sky.IsValid())Sky=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Forge/T_Horizon.T_Horizon"));
    float W=Surface->SizeX,B=Surface->SizeY;
    if(Sky.IsValid()&&W>0&&B>0)
    {
        float A=FMath::Min(1.f,W/(2*B)),Z=FMath::Min(1.f,2*B/W);
        H->DrawTexture(Sky.Get(),0,0,W,B,.5f*(1-A),.5f*(1-Z),A,Z);
    }
    H->DrawRect(FLinearColor(.003f,.007f,.02f,.54f),0,0,W,B);
    auto Box=[&](float X,float Y,float Width,float Height,FLinearColor Color)
    { H->DrawRect(Color,(Screen.Left+X)*K,(Screen.Top+Y)*K,Width*K,Height*K); };
    auto Label=[&](float X,float Y,float Size,const FString& Text,FLinearColor Color)
    {
        FSlateFontInfo Face(GEngine->GetMediumFont(),FMath::Max(6.f,FMath::RoundToFloat(Size*K)),Size>11?FName("Bold"):FName("Regular"));
        FCanvasTextItem Item(FVector2D((Screen.Left+X)*K,(Screen.Top+Y)*K),FText::FromString(Text),Face,Color);
        Surface->DrawItem(Item);
    };
    Box(0,0,670,614,Ink);Box(0,0,670,1,Pale);Box(0,0,112,3,Ice);
    Label(30,22,11,TEXT("E T E R N U M     /     P I L O T"),Ice);
    Label(30,46,23,TEXT("Settings"),White);
    Label(360,60,10,TEXT("Arrow keys, D-pad or drag a slider"),Pale);
    for(int i=0;i<Count;i++)
    {
        const auto& O=Options[i];
        int N=Panel.Draft.Values[i];
        bool Hot=i==Panel.Row;
        float Y=112.f+80*i;
        float Width=263.f*(N-O.Lower)/(O.Upper-O.Lower);
        Box(26,Y,618,73,Hot?Active:Dim);
        if(Hot)Box(26,Y,3,73,Ice);
        Label(48,Y+25,13,O.Label,Hot?Ice:White);
        Box(264,Y+35,263,4,Ink);
        Box(264,Y+35,Width,4,Hot?Ice:Pale);
        Box(261+Width,Y+28,6,18,White);
        FString Value=i==1||i==2?FString::Printf(TEXT("%.2f"),N*.01f):FString::FromInt(N);
        if(i==4)Value+=TEXT("%");
        Label(565,Y+25,13,Value,White);
    }
    Box(26,534,187,54,Dim);Box(230,534,192,54,Dim);Box(440,534,204,54,Ice);
    Label(42,550,12,TEXT("R  /  X    Defaults"),White);
    Label(246,550,12,TEXT("Esc  /  B    Cancel"),White);
    Label(461,550,12,TEXT("Enter  /  A    Save"),Ink);
    return true;
}
