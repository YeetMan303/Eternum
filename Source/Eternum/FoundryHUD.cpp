#include "Theater.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Fonts/SlateFontInfo.h"
#include "Foundry.h"
#include "Slayer.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "GameFramework/PlayerController.h"

#include "Preferences.h"
#include "PilotMenu.h"
namespace Operations {
static const int Order[]={1,5,6,2,3,4,7,8};
struct FNavigation {
 TWeakObjectPtr<AFoundry> Owner;
 int Focus=0,Hover=-1,Action=0;
 float Active[8]={1},Start=0;
 FVector2D Pointer=FVector2D(-1,-1);
 bool Cursor=false,Root=false;
};
static FNavigation Nav;
static void Cursor(APlayerController* PC,bool Enabled){
 if(Enabled==Nav.Cursor)return;
 Nav.Cursor=Enabled;PC->bShowMouseCursor=Enabled;
 if(Enabled){FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);PC->SetInputMode(Mode);}
 else {FInputModeGameOnly Mode;Mode.SetConsumeCaptureMouseDown(false);PC->SetInputMode(Mode);}
}
}
int OperationChoice(){return Operations::Nav.Action;}
void UpdateOperations(AFoundry* E,APlayerController* PC,float Delta){
 using namespace Operations;
 if(Nav.Owner.Get()!=E){Nav=FNavigation{};Nav.Owner=E;}
 Nav.Action=0;
 const bool Home=E->State->Menu && !E->Model;
 UPilotMenu* Menu=UPilotMenu::Get(E);
 // While a menu screen or dialog is up it owns all input and the input mode.
 if(Menu&&Menu->IsOpen()){Nav.Action=-1;Nav.Root=false;return;}
 Cursor(PC,E->State->Menu);
 if(!Home){Nav.Root=false;return;}
 if(!Nav.Root){Nav.Start=E->GetWorld()->GetTimeSeconds();Nav.Root=true;
  if(PilotSettings::ConsumeBindingReset())E->Notice=TEXT("Bindings reset to defaults. Check Settings.");}
 const auto Tap=[&](FKey Key){return PC->WasInputKeyJustPressed(Key);};
 const bool OK=Tap(EKeys::Enter)||Tap(EKeys::Gamepad_FaceButton_Bottom);
 int32 PX=0,PY=0;PC->GetViewportSize(PX,PY);
 float K=FMath::Max(.01f,FMath::Min(PX/1280.f,PY/720.f));
 float X=0,Y=0; bool Pointer=PC->GetMousePosition(X,Y); X/=K;Y/=K;
 float Left=PX/K*.054f,Top=PY/K*.5f-303;
 const bool Click=Tap(EKeys::LeftMouseButton);
 Nav.Hover=-1;
 if(Pointer && X>=Left && X<=Left+381){
  for(int i=0;i<6;i++)if(FMath::Abs(Y-(Top+185+i*60))<27)Nav.Hover=i;
  if(FMath::Abs(Y-(Top+567))<25)Nav.Hover=X<Left+214?6:7;
 }
 if(Nav.Hover>=0&&(Click||!Nav.Pointer.Equals(FVector2D(X,Y),.4)))Nav.Focus=Nav.Hover;
 Nav.Pointer=FVector2D(X,Y);
 if(Tap(EKeys::Down)||Tap(EKeys::S)||Tap(EKeys::MouseScrollDown)||Tap(EKeys::Gamepad_DPad_Down)||Tap(EKeys::Gamepad_LeftStick_Down))Nav.Focus=(Nav.Focus+1)%8;
 if(Tap(EKeys::Up)||Tap(EKeys::W)||Tap(EKeys::MouseScrollUp)||Tap(EKeys::Gamepad_DPad_Up)||Tap(EKeys::Gamepad_LeftStick_Up))Nav.Focus=(Nav.Focus+7)%8;
 if(Nav.Focus>=6&&(Tap(EKeys::Left)||Tap(EKeys::Right)||Tap(EKeys::Gamepad_DPad_Left)||Tap(EKeys::Gamepad_DPad_Right)||Tap(EKeys::Gamepad_LeftStick_Left)||Tap(EKeys::Gamepad_LeftStick_Right)))Nav.Focus=13-Nav.Focus;
 for(int i=0;i<8;i++)Nav.Active[i]=FMath::Lerp(Nav.Active[i],Nav.Focus==i?1.f:0.f,1-FMath::Exp(-19.f*Delta));
 if(OK||(Click&&Nav.Hover>=0))Nav.Action=Order[Nav.Focus];
 const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven};
 for(int i=0;i<7;i++)if(Tap(Keys[i]))Nav.Action=i+1;
 if(Nav.Action==7){if(Menu)Menu->Open(PC,TEXT("Settings"));E->Notice.Empty();Nav.Action=-1;Nav.Root=false;}
 if(Nav.Action==8){
  if(Menu){
   FMenuModal Exit;Exit.Title=TEXT("Exit Eternum?");Exit.Body=TEXT("Return to the desktop.");
   TWeakObjectPtr<APlayerController> Player=PC;
   Exit.OnConfirm=[Player](){if(Player.IsValid())Player->ConsoleCommand(TEXT("quit"));};
   Menu->ShowModal(PC,MoveTemp(Exit));
  }
  Nav.Action=-1;
 }
 if(Nav.Action>0&&Nav.Action<=6)E->Notice.Empty();
 if(Nav.Action>0&&Nav.Action<=4)Cursor(PC,false);
}
namespace Foundry
{
    extern const TCHAR* Names[];
    AFoundry* Get(UWorld* W);

    struct FDisplay
    {
        AVisor* HUD; UCanvas* Surface=nullptr;
        float S,W,H;
        FLinearColor Ink{.003f,.011f,.023f,.93f}, Cyan{.14f,.91f,.94f}, White{.94f,1,1}, Gray{.49f,.67f,.76f}, Gold{1,.54f,.15f};
        explicit FDisplay(AVisor* Target) : HUD(Target)
        {
            int32 X=1280,Y=720;
            HUD->GetOwningPlayerController()->GetViewportSize(X,Y);
            S=FMath::Max(.01f,FMath::Min(X/1280.f,Y/720.f));
            W=X/S;
            H=Y/S;
        }
        void Rect(float X,float Y,float A,float B,FLinearColor C) const
        { HUD->DrawRect(C,X*S,Y*S,A*S,B*S); }
        void Line(float X,float Y,float A,float B,FLinearColor C,float T=1) const
        { HUD->DrawLine(X*S,Y*S,A*S,B*S,C,T*S); }
        void Text(FString Value,float X,float Y,float Size,FLinearColor C,float Align=0) const
        {
            if(Surface){
                struct FMenuLabel:FCanvasTextItem {
                    using FCanvasTextItem::FCanvasTextItem;
                    using FCanvasTextItem::GetTextSize;
                };
                const FSlateFontInfo Face(GEngine->GetMediumFont(),FMath::RoundToFloat(10.f*Size*S),Size>=1.35f?FName("Bold"):FName("Regular"));
                FMenuLabel Item(FVector2D::ZeroVector,FText::FromString(Value),Face,C);
                const FVector2D Extent=Item.GetTextSize(1.f);
                Item.Position=FVector2D(FMath::RoundToFloat(X*S-Align*Extent.X),FMath::RoundToFloat(Y*S-Extent.Y*.5f));
                Surface->DrawItem(Item);
                return;
            }
            float Width=0,Height=0;
            UFont* Font=GEngine->GetMediumFont();
            HUD->GetTextSize(Value,Width,Height,Font,Size*S);
            HUD->DrawText(Value,C,X*S-Align*Width,Y*S-Height*.5f,Font,Size*S);
        }
        void Logo(float X,float Y,float K) const
        {
            for (int i=0;i<3;++i)
            {
                const float V=Y+i*14*K;
                Line(X,V,X+20*K,V-10*K,Cyan,5*K);
                Line(X+20*K,V-10*K,X+40*K,V,White,5*K);
            }
        }
        void Menu(const FString& Note) const
        {
            using namespace Operations;
            const float Clock=HUD->GetWorld()->GetTimeSeconds();
            const float U=W*.054f,V=H*.5f-303;
            const float Age=FMath::Max(0.f,Clock-Nav.Start);
            static TWeakObjectPtr<UTexture2D> Horizon;
            if(!Horizon.IsValid())Horizon=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Forge/T_Horizon.T_Horizon"));
            if(Horizon.IsValid()){
                float SpanX=FMath::Min(1.f,W/(2*H))*.982f,SpanY=FMath::Min(1.f,2*H/W)*.982f;
                HUD->DrawTexture(Horizon.Get(),0,0,W*S,H*S,(1-SpanX)*.5f+.006f*FMath::Sin(Clock*.1f),(1-SpanY)*.5f+.005f*FMath::Cos(Clock*.12f),SpanX,SpanY);
            }
            const FLinearColor Deep(.002f,.009f,.021f),Blue(.22f,.8f,1.f),Soft(.52f,.72f,.82f);
            auto Fade=[&](float Start,float End,float One,float Two,bool Vertical){
                for(int i=0;i<128;i++){
                    const float A=FMath::RoundToFloat(FMath::Lerp(Start,End,i/128.f)*S)/S;
                    const float B=FMath::RoundToFloat(FMath::Lerp(Start,End,(i+1)/128.f)*S)/S;
                    const auto Tint=Deep.CopyWithNewOpacity(FMath::Lerp(One,Two,FMath::SmoothStep(0.f,128.f,float(i))));
                    if(Vertical)Rect(0,A,W,B-A,Tint);else Rect(A,0,B-A,H,Tint);
                }
            };
            Rect(0,0,U+217,H,Deep.CopyWithNewOpacity(.95f));
            Fade(U+217,U+615,.95f,0,false);
            Fade(H-200,H,0,.88f,true);
            Fade(0,110,.45f,0,true);
            Rect(U,V+2,28,2,Cyan);
            Text(TEXT("N E X U S     /     O P E R A T I O N S"),U+40,V+2,.87f,Cyan);
            Logo(U+2,V+52,1.25f);
            Text(TEXT("E T E R N U M"),U+70,V+68,3.26f,White);
            Rect(U,V+120,378,1,Soft.CopyWithNewOpacity(.36f));
            Rect(U,V+119,69,2,Cyan);
            Text(TEXT("MAIN MENU"),U,V+136,.87f,Gray);
            Text(FString::Printf(TEXT("%02d   /   08"),Nav.Focus+1),U+377,V+136,.82f,Gray,1);
            const TCHAR* Modes[]={TEXT("Practice"),TEXT("Armory"),TEXT("Theater"),TEXT("Foundry"),TEXT("Host Nexus"),TEXT("Host custom arena")};
            const TCHAR* Titles[]={TEXT("TEAM SLAYER"),TEXT("SUIT CONFIGURATION"),TEXT("MATCH REPLAY"),TEXT("ARENA EDITOR"),TEXT("HOST TEAM SLAYER"),TEXT("HOST SAVED MAP"),TEXT("PREFERENCES"),TEXT("EXIT")};
            const TCHAR* Info[]={TEXT("4 v 4     /     50 eliminations     /     12 minutes"),TEXT("Armor, helmets, stripes and emblems"),TEXT("Review your most recent local match"),TEXT("Build, save and playtest an arena"),TEXT("Start a LAN match with bot fill"),TEXT("Load Foundry slot 01 for LAN play"),TEXT("Field of view, controls and sound"),TEXT("Return to desktop")};
            for(int i=0;i<6;i++){
                float A=Nav.Active[i];
                float L=U-18*(1-FMath::SmoothStep(0.f,.35f,Age-i*.04f));
                float Y=V+185+i*60;
                const FLinearColor Highlight=i==1?Gold:Cyan;
                const FLinearColor C=FMath::Lerp(Soft,Highlight,A);
                Rect(L,Y-26,376,52,FLinearColor(.018f+.012f*A,.045f+.124f*A,.08f+.16f*A,.8f+.13f*A));
                Rect(L,Y-26,376,1,C.CopyWithNewOpacity(.17f+.65f*A));
                Rect(L,Y+25,376,1,C.CopyWithNewOpacity(.1f+.46f*A));
                Rect(L,Y-26,2+2*A,52,C.CopyWithNewOpacity(.2f+.8f*A));
                Rect(L+53,Y-11,1,22,C.CopyWithNewOpacity(.27f));
                Text(FString::Printf(TEXT("%02d"),Order[i]),L+28,Y,1.f,C,.5f);
                Text(Modes[i],L+110+5*A,Y,1.48f,White);
                float CX=L+81;
                auto Stroke=[&](float a,float b,float c,float d){Line(CX+a,Y+b,CX+c,Y+d,C,1.5f);};
                if(i==0){
                    for(int k=0;k<20;k++){float a=PI*k*.1f,b=a+PI*.1f;Stroke(8*FMath::Cos(a),8*FMath::Sin(a),8*FMath::Cos(b),8*FMath::Sin(b));}
                    for(int j:{-1,1}){Stroke(j*5,0,j*12,0);Stroke(0,j*5,0,j*12);}
                }else if(i==1){
                    for(int j:{-1,1}){Stroke(0,-10,j*9,-7);Stroke(j*9,-7,j*8,4);Stroke(j*8,4,0,11);Stroke(0,1,j*5,-2);}
                }else if(i==2){
                    Stroke(-6,-9,9,0);Stroke(9,0,-6,9);Stroke(-6,9,-6,-9);Stroke(-10,-9,-10,9);
                }else if(i==3){
                    for(int j:{-1,1}){Stroke(0,-10,j*9,-5);Stroke(j*9,-5,0,0);Stroke(j*9,-5,j*9,5);Stroke(j*9,5,0,10);} Stroke(0,0,0,10);
                }else{
                    for(int k=-1;k<=1;k++){Rect(CX-9,Y+k*7-2,18,4,C);Rect(CX+4,Y+k*7-1,3,2,Deep);}
                }
                CX=L+345+7*A; Stroke(-4,-6,2,0);Stroke(2,0,-4,6);
            }
            for(int i=0;i<2;i++){
                float L=U+214*i,B=i?162:204;
                Rect(L,V+545,B,44,FLinearColor(.02f,.095f,.15f,.6f+.4f*Nav.Active[6+i]));
                Rect(L,V+545,B,1,Cyan.CopyWithNewOpacity(.35f+.65f*Nav.Active[6+i]));
                Text(i?TEXT("EXIT"):TEXT("7     SETTINGS"),L+B*.5f,V+567,1.08f,Nav.Focus==6+i?Cyan:White,.5f);
            }
            const float R=W-66;
            Rect(R-164,V-13,164,31,Ink);
            Rect(R-149,V,6,6,Cyan);
            Text(TEXT("LOCAL    /    READY"),R-131,V+3,.95f,White);
            Rect(R-386,V+469,386,120,Deep.CopyWithNewOpacity(.8f));
            Rect(R-386,V+469,386,1,Blue);
            Rect(R-386,V+469,65,3,Cyan);
            Text(TEXT("AEGIS BASIN     /     NEXUS"),R-364,V+496,.9f,Blue);
            Text(Titles[Nav.Focus],R-364,V+528,1.9f,White);
            Text(Info[Nav.Focus],R-364,V+562,1.05f,Gray);
            const UPilotMenu* Pilot=UPilotMenu::Get(HUD);
            if(Pilot)Text(FString::Printf(TEXT("%s    Navigate         %s    Select"),*Pilot->Glyph(EMenuVerb::Navigate),*Pilot->Glyph(EMenuVerb::Confirm)),U,V+625,.95f,Soft);
            if(!Note.IsEmpty()){
                Rect(R-406,V+404,406,45,Ink);
                Text(Note.Left(56),R-203,V+426,.95f,Gold,.5f);
            }
#if !UE_BUILD_SHIPPING
            if(FParse::Param(FCommandLine::Get(),TEXT("MenuTrial"))){
                static bool Captured=false;
                if(!Captured && Clock>3){FScreenshotRequest::RequestScreenshot(false);Captured=true;}
                if(Clock>5)FPlatformMisc::RequestExit(false);
            }
#endif

        }
    };
}

bool DrawFoundry(AVisor* H, class UCanvas* Surface)
{
    AFoundry* Editor=Foundry::Get(H->GetWorld());
    return Editor && Editor->Draw(H,Surface);
}

bool AFoundry::Draw(AVisor* H, class UCanvas* Surface)
{
    if(State && DrawTheater(this,H,Surface))return true;
    if (!State || (!State->Menu && !State->Editing)) return false;
    Foundry::FDisplay D(H);
    if (State->Menu) {
        D.Surface=Surface;
        if(!Model){ D.Menu(Notice);return true; }
        const float Left=D.W*.05f, Top=D.H*.5f-298;
        D.Rect(0,0,Left+390,D.H,D.Ink);
        for(int j=0;j<100;j++) D.Rect(Left+390+j*1.5f,0,1.51f,D.H,D.Ink.CopyWithNewOpacity(.93f*(1-j*.01f)));
        D.Text(TEXT("E T E R N U M    /    PERSONALIZATION"),Left,Top+12,.98f,D.Cyan);
        D.Text(TEXT("ARMORY"),Left,Top+57,2.6f,D.White);
        D.Rect(Left,Top+90,360,1,D.Gray);
        static const TCHAR* const Names[]={TEXT("Chest armor"),TEXT("Helmet"),TEXT("Stripe color"),TEXT("Emblem"),TEXT("Emblem position")};
        static const TCHAR* const Styles[][6]={
            {TEXT("Vanguard"),TEXT("Strider"),TEXT("Bastion"),TEXT("Helios")},
            {TEXT("Sentinel"),TEXT("Talon"),TEXT("Cipher"),TEXT("Apex")},
            {TEXT("Cyan"),TEXT("Amber"),TEXT("White"),TEXT("Violet"),TEXT("Lime"),TEXT("Scarlet")},
            {TEXT("None"),TEXT("Chevron"),TEXT("Nova"),TEXT("Wings"),TEXT("Custom")},
            {TEXT("Right chest"),TEXT("Left chest"),TEXT("Wrist")}};
        const FLinearColor Colors[]={D.Cyan,D.Gold,D.White,{.55f,.1f,1.f},{.4f,1,.07f},{1,.04f,.06f}};
        if(Drawing){
            D.Text(TEXT("CUSTOM EMBLEM"),Left+180,Top+109,1.28f,D.Cyan,.5f);
            for(int i=0;i<25;i++){
                float X0=Left+40+56*(i%5),Y0=Top+136+56*(i/5);
                D.Rect(X0,Y0,53,53,i==Cell?D.White:D.Gray.CopyWithNewOpacity(.26f));
                D.Rect(X0+2,Y0+2,49,49,(Pattern&(1<<i))?Colors[Choices[2]]:D.Ink);
            }
            D.Text(TEXT("Click a cell or use arrows and Space"),Left+180,Top+454,1.08f,D.White,.5f);
            D.Text(TEXT("R    Clear   /   Save from the Armory"),Left+180,Top+487,1,D.Gray,.5f);
            D.Rect(Left,Top+530,360,55,FLinearColor(.02f,.16f,.22f,.97f));
            D.Text(TEXT("ENTER    BACK TO ARMORY"),Left+180,Top+558,1.06f,D.Cyan,.5f);
            return true;
        }
        for(int j=0;j<5;j++){
            float Y=Top+111+j*68;
            D.Rect(Left,Y,360,58,j==Row?FLinearColor(.028f,.15f,.22f,.94f):FLinearColor(.012f,.04f,.065f,.91f));
            D.Rect(Left,Y,3,58,j==Row?D.Cyan:D.Gray.CopyWithNewOpacity(.25f));
            D.Text(Names[j],Left+17,Y+29,1.02f,D.Gray);
            D.Text(Styles[j][Choices[j]],Left+328,Y+29,1.36f,j==2?Colors[Choices[2]]:D.White,1);
            if(j==Row){D.Text(TEXT("<"),Left+174,Y+29,1.3f,D.Cyan);D.Text(TEXT(">"),Left+340,Y+29,1.3f,D.Cyan);}
            if(j==2)for(int k=0;k<6;k++)D.Rect(Left+19+k*20,Y+44,16,k==Choices[2]?6:3,Colors[k]);
        }
        D.Text(TEXT("W / S    SELECT      A / D    CHANGE"),Left,Top+473,1,D.Gray);
        D.Text(TEXT("Q/E   Turn     SPACE   Zoom      L   Edit logo"),Left,Top+510,1,D.Cyan);
        D.Rect(Left,Top+530,360,55,FLinearColor(.02f,.16f,.22f,.97f));
        D.Text(TEXT("ENTER    SAVE        ESC    DISCARD"),Left+180,Top+558,1.06f,D.Cyan,.5f);
        D.Rect(D.W-259,38,220,42,D.Ink);
        D.Text(PreviewTeam?TEXT("T    /    BLUE PREVIEW"):TEXT("T    /    RED PREVIEW"),D.W-149,59,1.08f,D.White,.5f);
        return true;
    }
    const float X=D.W/2,Y=D.H/2;
    D.Rect(20,20,350,125,D.Ink);
    D.Rect(20,20,350,3,D.Gold);
    D.Logo(40,46,.68f);
    D.Text(TEXT("F O U N D R Y"),85,53,1.29f,D.White);
    D.Text(FString::Printf(TEXT("SLOT  %02d"),Slot),351,53,1,D.Gold,1);
    D.Text(FString::Printf(TEXT("SLAYER   /   %d kills   /   %d s respawn"),Layout.Limit,Layout.Respawn),40,93,1,D.Gray);
    D.Text(FString::Printf(TEXT("%d parts     %d pads     %d edits"),Items.Num(),Pads.Num(),Layout.Edits.Num()),40,119,1,D.Gray);
    const FPiece* P=Items.Find(Selected);
    D.Rect(20,155,350,P ? 194 : 104,D.Ink);
    D.Text(TEXT("PLACE   /   WHEEL"),40,179,.93f,D.Cyan);
    D.Text(FString(Foundry::Names[FMath::Clamp(Kind,0,24)]).ToUpper(),40,213,1.49f,D.White);
    D.Text(P ? TEXT("SELECTION") : TEXT("Select a part to inspect it"),40,242,.96f,P ? D.Gold : D.Gray);
    if (P)
    {
        const FVector Pos=P->Pose.GetLocation();
        D.Text(FString::Printf(TEXT("%s    /    #%d"),Foundry::Names[FMath::Clamp(P->Kind,0,24)],P->Id),40,268,1.05f,D.White);
        D.Text(FString::Printf(TEXT("X %.0f    Y %.0f    Z %.0f"),Pos.X,Pos.Y,Pos.Z),40,294,1,D.Gray);
        D.Text(FString::Printf(TEXT("%s    /    %d s timer"),P->Solid ? TEXT("Solid") : TEXT("Passable"),P->Delay),40,321,1,D.Gray);
        FVector2D Screen;
        if (H->GetOwningPlayerController()->ProjectWorldLocationToScreen(Pos,Screen,true))
        {
            const float A=Screen.X/D.S,B=Screen.Y/D.S;
            for (int I : {-1,1}) for (int J : {-1,1})
            {
                D.Line(A+I*15,B+J*15,A+I*7,B+J*15,D.Gold,2);
                D.Line(A+I*15,B+J*15,A+I*15,B+J*7,D.Gold,2);
            }
        }
    }
    const float U=D.W-321;
    D.Rect(U,20,301,519,D.Ink);
    D.Rect(U,20,301,3,D.Cyan);
    D.Text(TEXT("CONTROLS"),U+18,51,1.1f,D.White);
    const TCHAR* Keys[]={TEXT("WASD   Q / E"),TEXT("Shift / Ctrl"),TEXT("LMB / RMB"),TEXT("1 / 2 / 3"),TEXT("Arrows"),TEXT("PgUp / Dn"),TEXT("Space"),TEXT("C / B"),TEXT("J / Del"),TEXT("Z / Y"),TEXT("[ ]   /   , ."),TEXT("N / F1"),TEXT("Tab"),TEXT("F5 / F9"),TEXT("F8"),TEXT("F6 / F2"),TEXT("Esc")};
    const TCHAR* Actions[]={TEXT("Fly   /   Down, up"),TEXT("Fast / Precision"),TEXT("Select / Place"),TEXT("Move, rotate, scale"),TEXT("Adjust X and Y"),TEXT("Adjust Z"),TEXT("Cycle step"),TEXT("Tint / Collision"),TEXT("Duplicate / Delete"),TEXT("Undo / Redo"),TEXT("Timer / Kill limit"),TEXT("Blank / Nexus"),TEXT("Next save slot"),TEXT("Save / Load"),TEXT("Recover autosave"),TEXT("Playtest / Edit"),TEXT("Main menu")};
    for (int i=0;i<17;++i)
    {
        const float V=84+i*26.3f;
        D.Text(Keys[i],U+18,V,.96f,D.Cyan);
        D.Text(Actions[i],U+133,V,.94f,D.Gray);
    }
    D.Rect(X-2,Y-2,4,4,D.White);
    for (int i : {-1,1})
    {
        D.Line(X+i*7,Y,X+i*15,Y,D.Cyan,2);
        D.Line(X,Y+i*7,X,Y+i*15,D.Cyan,2);
    }
    D.Rect(X-298,D.H-98,596,69,D.Ink);
    const TCHAR* Modes[]={TEXT("MOVE"),TEXT("ROTATE"),TEXT("SCALE")};
    D.Text(FString::Printf(TEXT("%s     /     STEP %d     /     F6  PLAYTEST"),Modes[FMath::Clamp(Mode,0,2)],Step),X,D.H-76,1.15f,D.Cyan,.5f);
    D.Text(Notice.Left(72),X,D.H-50,1,D.White,.5f);
    return true;
}

void DrawPads(AVisor* H)
{
    AFoundry* Editor=Foundry::Get(H->GetWorld());
    if (!Editor || !Editor->State) return;
    APlayerController* PC=H->GetOwningPlayerController();
    APawn* Pawn=PC->GetPawn();
    if (!Pawn) return;
    Foundry::FDisplay D(H);
    ARoundState* State=Editor->State;
    const float Now=State->GetServerWorldTimeSeconds();
    const FVector Pos=Pawn->GetActorLocation();
    float Nearest=185;
    FString Prompt;
    for (int32 i=0;i<Editor->Pads.Num();++i)
    {
        const FPiece& Pad=Editor->Pads[i];
        if (Pad.Kind<11 || Pad.Kind>24) continue;
        const FVector Point=Pad.Pose.GetLocation();
        const float Dist=FVector::Dist(Pos,Point);
        if (Dist>3200) continue;
        const int32 Remain=State->ReadyAt.IsValidIndex(i) ? FMath::Max(0,FMath::CeilToInt(State->ReadyAt[i]-Now)) : 0;
        FString Label=Foundry::Names[Pad.Kind];
        if (!Remain && Dist<Nearest)
        {
            Nearest=Dist;
            Prompt=Label;
            continue;
        }
        if (Dist>1450 && !Remain) continue;
        FVector2D Pixel;
        if (!PC->ProjectWorldLocationToScreen(Point+FVector(0,0,112),Pixel,true)) continue;
        const float X=Pixel.X/D.S,Y=Pixel.Y/D.S;
        if (Y<120 || Y>D.H-110 || (FMath::Abs(X-D.W*.5f)<80 && FMath::Abs(Y-D.H*.5f)<40)) continue;
        if (Remain) Label+=FString::Printf(TEXT("   %ds"),Remain);
        const FLinearColor Accent=Remain ? D.Gold : D.Cyan;
        D.Rect(X-76,Y-11,152,22,D.Ink.CopyWithNewOpacity(.72f));
        D.Text(Label,X,Y,.88f,Accent,.5f);
        D.Line(X-4,Y+14,X,Y+18,Accent,1.5f);
        D.Line(X+4,Y+14,X,Y+18,Accent,1.5f);
    }
    if (!Prompt.IsEmpty())
    {
        D.Rect(D.W*.5f-143,D.H*.5f+83,286,38,D.Ink);
        const UPilotMenu* Pilot=UPilotMenu::Get(H);
        const FKey& UseKey=PilotSettings::Active().Binding(PilotSettings::EAction::Use,Pilot&&Pilot->GetDevice()==EPilotDevice::Gamepad);
        D.Text(TEXT("[ ")+UseKey.GetDisplayName(false).ToString()+TEXT(" ]    ")+Prompt.ToUpper(),D.W*.5f,D.H*.5f+102,1.16f,D.Cyan,.5f);
    }
}






