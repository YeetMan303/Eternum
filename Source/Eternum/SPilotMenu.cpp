#include "SPilotMenu.h"
#include "PilotMenu.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SSafeZone.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SViewport.h"
#include "Widgets/Text/STextBlock.h"

namespace PilotMenuStyle
{
    const FLinearColor White(.91f,.98f,1.f),Ice(.14f,.91f,.94f),Pale(.46f,.65f,.78f);
    const FLinearColor Ink(.003f,.011f,.023f,.97f),Dim(.022f,.052f,.087f,1.f),Selected(.023f,.2f,.3f,1.f);
    FSlateFontInfo Font(int32 Size,const char* Face="Regular"){return FCoreStyle::GetDefaultFontStyle(Face,Size);}
    TSharedRef<STextBlock> Text(const FString& Value,int32 Size,const FLinearColor& Color)
    {
        return SNew(STextBlock).Text(FText::FromString(Value)).Font(Font(Size)).ColorAndOpacity(Color).AutoWrapText(true);
    }
}

void SPilotMenu::Construct(const FArguments& Args)
{
    Owner=Args._Owner;
    Rebuild();
}

void SPilotMenu::Rebuild()
{
    using namespace PilotMenuStyle;
    UPilotMenu* Menu=Owner.Get();
    if(!Menu)return;
    Rows.Reset();
    RowWidgets.Reset();
    List.Reset();
    if(Menu->Modals.IsEmpty())BuildRows(Menu->Stack.Top());
    ChildSlot
    [
        SNew(SBorder)
        .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
        .BorderBackgroundColor(FLinearColor(0,0,0,.8f))
        .Padding(0)
        [
            SNew(SSafeZone)
            .HAlign(HAlign_Center)
            .VAlign(VAlign_Center)
            [
                SNew(SDPIScaler)
                .DPIScale_Lambda([]()
                {
                    FVector2D Size(1280,720);
                    if(GEngine && GEngine->GameViewport)GEngine->GameViewport->GetViewportSize(Size);
                    return static_cast<float>(FMath::Max(.5,FMath::Min(Size.X/1280.,Size.Y/720.)));
                })
                [
                    Menu->Modals.IsEmpty()?Panel():ModalPanel()
                ]
            ]
        ]
    ];
    Scroll();
}

TSharedRef<SWidget> SPilotMenu::Button(const FString& Text,TFunction<bool()> Focused,TFunction<void()> Hover,TFunction<void()> Click)
{
    using namespace PilotMenuStyle;
    return SNew(SButton)
        .IsFocusable(false)
        .ButtonColorAndOpacity_Lambda([Focused](){return FSlateColor(Focused()?Ice:Pale);})
        .ContentPadding(FMargin(14,8))
        .OnHovered_Lambda([Hover](){Hover();})
        .OnClicked_Lambda([Click](){Click();return FReply::Handled();})
        [
            SNew(STextBlock).Text(FText::FromString(Text)).Font(Font(12,"Bold")).ColorAndOpacity(Ink)
        ];
}

TSharedRef<SWidget> SPilotMenu::ModalPanel()
{
    using namespace PilotMenuStyle;
    UPilotMenu* Menu=Owner.Get();
    const FMenuModal& Modal=*Menu->Modals.Current();
    TSharedRef<SHorizontalBox> Buttons=SNew(SHorizontalBox);
    const int32 Count=Modal.Kind==EMenuModal::Confirm?2:Modal.Kind==EMenuModal::Error?1:0;
    for(int32 i=0;i<Count;i++)
    {
        const FString Label=Modal.Kind==EMenuModal::Error?TEXT("OK"):i==0?TEXT("Confirm"):TEXT("Cancel");
        Buttons->AddSlot().AutoWidth().Padding(6)
        [
            Button(Label,
                [Menu,i](){const FMenuModal* M=Menu->Modals.Current();return M && (M->Kind==EMenuModal::Error || M->Focus==i);},
                [Menu,i](){if(FMenuModal* M=Menu->Modals.Current())M->Focus=i;},
                [Menu,i](){Menu->Resolve(i==0);})
        ];
    }
    return SNew(SBox).WidthOverride(560)
    [
        SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink).Padding(28)
        [
            SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Text(Modal.Title,22,White)]
            +SVerticalBox::Slot().AutoHeight().Padding(0,12)[Text(Modal.Body,13,Pale)]
            +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Buttons]
        ]
    ];
}

void SPilotMenu::BuildRows(FName Screen)
{
    using namespace PilotSettings;
    UPilotMenu* Menu=Owner.Get();
    auto Command=[this](const FString& Label,TFunction<void()> Action)
    {
        FPilotMenuRow Row;
        Row.Label=Label;
        Row.Confirm=MoveTemp(Action);
        Rows.Add(MoveTemp(Row));
    };
    auto Choice=[this](const FString& Label,TFunction<FString()> Value,TFunction<void(int32)> Adjust)
    {
        FPilotMenuRow Row;
        Row.Label=Label;
        Row.Value=MoveTemp(Value);
        Row.Adjust=MoveTemp(Adjust);
        Rows.Add(MoveTemp(Row));
    };
    auto Option=[&](int32 Index)
    {
        const FOptionInfo& Data=Info(Index);
        Choice(Data.Label,
            [Menu,Index]()
            {
                const int32 V=Menu->Edit.Draft.Values[Index];
                if(Index==InvertY)return FString(V?TEXT("On"):TEXT("Off"));
                if(Index==MouseX || Index==MouseY)return FString::Printf(TEXT("%.2f"),V*.01f);
                if(Index>=MasterVolume || Index==AimAccel || Index==MoveDeadZone || Index==LookDeadZone)
                    return FString::Printf(TEXT("%d%%"),V);
                return FString::FromInt(V);
            },
            [Menu,Index](int32 Direction)
            {
                const FOptionInfo& O=Info(Index);
                Menu->Edit.Draft.Values[Index]=FMath::Clamp(Menu->Edit.Draft.Values[Index]+Direction*O.Step,O.Lower,O.Upper);
                if(Index==MasterVolume)Menu->PreviewVolume();
            });
        if(Index!=InvertY)Rows.Last().Option=Index;
    };

    if(Screen==TEXT("Settings"))
    {
        Choice(TEXT("Resolution"),
            [Menu](){return FString::Printf(TEXT("%d x %d"),Menu->Edit.Graphics.Resolution.X,Menu->Edit.Graphics.Resolution.Y);},
            [Menu](int32 Direction)
            {
                const TArray<FIntPoint> All=Menu->Resolutions();
                const int32 At=FMath::Max(0,All.IndexOfByKey(Menu->Edit.Graphics.Resolution));
                if(All.Num())Menu->Edit.Graphics.Resolution=All[FMath::Clamp(At+Direction,0,All.Num()-1)];
            });
        Rows.Last().Section=TEXT("GRAPHICS");
        Choice(TEXT("Display mode"),
            [Menu](){return FString(Menu->Edit.Graphics.WindowMode==0?TEXT("Fullscreen"):Menu->Edit.Graphics.WindowMode==1?TEXT("Borderless"):TEXT("Windowed"));},
            [Menu](int32 Direction){Menu->Edit.Graphics.WindowMode=(Menu->Edit.Graphics.WindowMode+Direction+3)%3;});
        Choice(TEXT("VSync"),
            [Menu](){return FString(Menu->Edit.Graphics.bVSync?TEXT("On"):TEXT("Off"));},
            [Menu](int32){Menu->Edit.Graphics.bVSync=!Menu->Edit.Graphics.bVSync;});
        Choice(TEXT("Frame rate cap"),
            [Menu](){return Menu->Edit.Graphics.FrameCap?FString::FromInt(Menu->Edit.Graphics.FrameCap):FString(TEXT("Unlimited"));},
            [Menu](int32 Direction)
            {
                static const int32 Caps[]={30,60,90,120,144,165,240,0};
                constexpr int32 Num=UE_ARRAY_COUNT(Caps);
                int32 At=Num-1;
                for(int32 i=0;i<Num;i++)if(Caps[i]==Menu->Edit.Graphics.FrameCap)At=i;
                Menu->Edit.Graphics.FrameCap=Caps[(At+Direction+Num)%Num];
            });
        Option(MasterVolume);Rows.Last().Section=TEXT("AUDIO");
        // Saved, but the game has no music, dialogue or interface audio to apply them to yet.
        auto ComingSoon=[this](int32 Index)
        {
            FPilotMenuRow Row;
            Row.Label=Info(Index).Label;
            Row.bComingSoon=true;
            Rows.Add(MoveTemp(Row));
        };
        ComingSoon(MusicVolume);Option(EffectsVolume);ComingSoon(DialogueVolume);ComingSoon(InterfaceVolume);
        Option(FieldOfView);Rows.Last().Section=TEXT("VIEW AND AIM");
        Option(MouseX);Option(MouseY);Option(PadX);Option(PadY);
        Option(MoveDeadZone);Option(LookDeadZone);Option(AimAccel);Option(InvertY);
        Command(TEXT("Key and controller bindings"),[Menu](){Menu->Open(nullptr,TEXT("Bindings"));});
        Command(TEXT("Apply"),[Menu](){Menu->ApplySettings();});
        Rows.Last().Section=TEXT("CHANGES");
        Command(TEXT("Cancel"),[Menu](){Menu->CancelSettings();});
        Command(TEXT("Restore defaults"),[Menu](){Menu->RestoreDefaults();});
    }
    else if(Screen==TEXT("Bindings"))
    {
        for(int32 Pass=0;Pass<2;Pass++)
        {
            const bool bPad=Pass==1;
            bool bFirst=true;
            for(int32 i=0;i<ActionCount;i++)
            {
                const EAction Action=EAction(i);
                if(bPad && !HasPadBinding(Action))continue;
                FPilotMenuRow Row;
                Row.Label=FName::NameToDisplayString(ActionName(Action),false);
                if(bFirst)Row.Section=bPad?TEXT("CONTROLLER (sticks move and look)"):TEXT("KEYBOARD AND MOUSE");
                bFirst=false;
                Row.Value=[Menu,Action,bPad,i]()
                {
                    if(Menu->Capture==i && Menu->bCapturePad==bPad)return FString(TEXT("Press a button..."));
                    const FKey& Key=Menu->Edit.Draft.Binding(Action,bPad);
                    return Key.IsValid()?Key.GetDisplayName(false).ToString():FString(TEXT("Unbound"));
                };
                Row.Confirm=[Menu,i,bPad](){Menu->Capture=i;Menu->bCapturePad=bPad;};
                Rows.Add(MoveTemp(Row));
            }
        }
        Command(TEXT("Back"),[Menu](){Menu->Back();});
    }
    else
    {
        Command(TEXT("Back"),[Menu](){Menu->Back();});
        Rows.Last().Section=TEXT("NOT AVAILABLE YET. This screen is a placeholder.");
    }
}

TSharedRef<SWidget> SPilotMenu::Panel()
{
    using namespace PilotMenuStyle;
    UPilotMenu* Menu=Owner.Get();
    const FName Screen=Menu->Stack.Top();
    SAssignNew(List,SScrollBox);
    for(int32 i=0;i<Rows.Num();i++)
    {
        const FPilotMenuRow& Row=Rows[i];
        if(!Row.Section.IsEmpty())List->AddSlot().Padding(0,14,0,4)[Text(Row.Section,11,Ice)];
        if(Row.bComingSoon)
        {
            TSharedRef<SWidget> Disabled=SNew(SBorder)
                .BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
                .BorderBackgroundColor(Dim)
                .Padding(FMargin(14,7))
                [
                    SNew(SHorizontalBox)
                    +SHorizontalBox::Slot().FillWidth(1)[Text(Row.Label,13,Pale)]
                    +SHorizontalBox::Slot().AutoWidth()[Text(TEXT("Coming soon"),13,Pale)]
                ];
            Disabled->SetEnabled(false);
            RowWidgets.Add(Disabled);
            List->AddSlot().Padding(0,2)[Disabled];
            continue;
        }
        TSharedRef<SHorizontalBox> Line=SNew(SHorizontalBox);
        Line->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Text(Row.Label,13,White)];
        if(Row.Option>=0)
        {
            const int32 Index=Row.Option;
            const PilotSettings::FOptionInfo& O=PilotSettings::Info(Index);
            Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8,0)
            [
                SNew(SBox).WidthOverride(180)
                [
                    SNew(SSlider)
                    .IsFocusable(false)
                    .Value_Lambda([Menu,Index,&O](){return float(Menu->Edit.Draft.Values[Index]-O.Lower)/(O.Upper-O.Lower);})
                    .OnValueChanged_Lambda([Menu,Index,&O](float Value)
                    {
                        Menu->Edit.Draft.Values[Index]=O.Lower+O.Step*FMath::RoundToInt(Value*(O.Upper-O.Lower)/O.Step);
                        if(Index==PilotSettings::MasterVolume)Menu->PreviewVolume();
                    })
                ]
            ];
        }
        auto Arrow=[this,Menu,i,&Line](const FString& Label,int32 Direction)
        {
            Line->AddSlot().AutoWidth().Padding(2,0)
            [
                Button(Label,[Menu,i](){return Menu->Stack.Focus()==i;},[Menu,i](){Menu->Stack.SetFocus(i);},
                    [this,Direction,i](){if(Rows.IsValidIndex(i) && Rows[i].Adjust)Rows[i].Adjust(Direction);})
            ];
        };
        if(Row.Adjust)Arrow(TEXT("<"),-1);
        if(Row.Value)
        {
            const TFunction<FString()> Value=Row.Value;
            Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(6,0)
            [
                SNew(SBox).MinDesiredWidth(170).HAlign(HAlign_Center)
                [
                    SNew(STextBlock).Font(Font(13)).ColorAndOpacity(White)
                    .Text_Lambda([Value](){return FText::FromString(Value());})
                ]
            ];
        }
        if(Row.Adjust)Arrow(TEXT(">"),1);

        TSharedRef<SWidget> Widget=SNew(SButton)
            .IsFocusable(false)
            .ButtonColorAndOpacity_Lambda([Menu,i](){return FSlateColor(Menu->Stack.Focus()==i?Selected:Dim);})
            .ContentPadding(FMargin(14,7))
            .HAlign(HAlign_Fill)
            .OnHovered_Lambda([Menu,i](){if(Menu->Capture<0)Menu->Stack.SetFocus(i);})
            .OnClicked_Lambda([this,i](){Activate(i);return FReply::Handled();})
            [
                Line
            ];
        RowWidgets.Add(Widget);
        List->AddSlot().Padding(0,2)[Widget];
    }

    const FString Title=Screen==TEXT("Bindings")?FString(TEXT("Bindings")):Screen.ToString();
    return SNew(SBox).WidthOverride(760).HeightOverride(660)
    [
        SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Ink).Padding(28)
        [
            SNew(SVerticalBox)
            +SVerticalBox::Slot().AutoHeight()[Text(Title,24,White)]
            +SVerticalBox::Slot().FillHeight(1).Padding(0,10)[List.ToSharedRef()]
            +SVerticalBox::Slot().AutoHeight()
            [
                SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Ice)
                .Text_Lambda([Menu](){return FText::FromString(Menu->Notification());})
            ]
            +SVerticalBox::Slot().AutoHeight()
            [
                SNew(STextBlock).Font(Font(11)).ColorAndOpacity(Pale)
                .Text_Lambda([Menu]()
                {
                    return FText::FromString(FString::Printf(TEXT("%s  Navigate     %s  Change     %s  Select     %s  Back"),
                        *Menu->Glyph(EMenuVerb::Navigate),*Menu->Glyph(EMenuVerb::Adjust),
                        *Menu->Glyph(EMenuVerb::Confirm),*Menu->Glyph(EMenuVerb::Back)));
                })
            ]
        ]
    ];
}

void SPilotMenu::Scroll()
{
    UPilotMenu* Menu=Owner.Get();
    if(Menu && List.IsValid() && RowWidgets.IsValidIndex(Menu->Stack.Focus()))
        List->ScrollDescendantIntoView(RowWidgets[Menu->Stack.Focus()],false,EDescendantScrollDestination::IntoView);
}

void SPilotMenu::Move(int32 Step)
{
    UPilotMenu* Menu=Owner.Get();
    if(!Menu || Rows.IsEmpty())return;
    int32 Next=Menu->Stack.Focus();
    for(int32 i=0;i<Rows.Num();i++)
    {
        Next=(Next+Step+Rows.Num())%Rows.Num();
        if(!Rows[Next].bComingSoon)break;
    }
    Menu->Stack.SetFocus(Next);
    Scroll();
}

void SPilotMenu::Activate(int32 Index)
{
    UPilotMenu* Menu=Owner.Get();
    if(!Menu || !Rows.IsValidIndex(Index))return;
    Menu->Stack.SetFocus(Index);
    // Copies: the action may rebuild the rows while it runs.
    const TFunction<void()> Confirm=Rows[Index].Confirm;
    const TFunction<void(int32)> Adjust=Rows[Index].Adjust;
    if(Confirm)Confirm();
    else if(Adjust)Adjust(1);
}

void SPilotMenu::Tick(const FGeometry& Geometry,const double Time,const float Delta)
{
    SCompoundWidget::Tick(Geometry,Time,Delta);
    // A controller cannot click to recover focus, so take it back from the game viewport.
    if(!HasKeyboardFocus() && GEngine && GEngine->GameViewport)
    {
        const TSharedPtr<SViewport> Viewport=GEngine->GameViewport->GetGameViewportWidget();
        if(Viewport.IsValid() && FSlateApplication::Get().GetKeyboardFocusedWidget()==Viewport)
            FSlateApplication::Get().SetAllUserFocus(AsShared(),EFocusCause::SetDirectly);
    }
}

FReply SPilotMenu::OnPreviewMouseButtonDown(const FGeometry& Geometry,const FPointerEvent& Event)
{
    UPilotMenu* Menu=Owner.Get();
    if(!Menu || Menu->Capture<0 || Menu->bCapturePad)return FReply::Unhandled();
    if(Menu->Edit.Draft.Bind(PilotSettings::EAction(Menu->Capture),false,Event.GetEffectingButton()))Menu->Capture=-1;
    return FReply::Handled();
}

FReply SPilotMenu::OnKeyDown(const FGeometry& Geometry,const FKeyEvent& Event)
{
    UPilotMenu* Menu=Owner.Get();
    if(!Menu)return FReply::Unhandled();
    // Keep this widget alive: an action below can remove it from the viewport.
    const TSharedRef<SWidget> Self=AsShared();
    const FKey Key=Event.GetKey();
    if(Menu->Capture>=0)
    {
        // B also leaves a keyboard capture, so a controller player is never stuck in it.
        if(Key==EKeys::Escape || Key==EKeys::Gamepad_Special_Right || (!Menu->bCapturePad && Key==EKeys::Gamepad_FaceButton_Right))Menu->Capture=-1;
        else if(!Event.IsRepeat() && Menu->Edit.Draft.Bind(PilotSettings::EAction(Menu->Capture),Menu->bCapturePad,Key))Menu->Capture=-1;
        return FReply::Handled();
    }
    const bool Up=Key==EKeys::Up||Key==EKeys::W||Key==EKeys::Gamepad_DPad_Up||Key==EKeys::Gamepad_LeftStick_Up;
    const bool Down=Key==EKeys::Down||Key==EKeys::S||Key==EKeys::Gamepad_DPad_Down||Key==EKeys::Gamepad_LeftStick_Down;
    const bool Left=Key==EKeys::Left||Key==EKeys::A||Key==EKeys::Gamepad_DPad_Left||Key==EKeys::Gamepad_LeftStick_Left;
    const bool Right=Key==EKeys::Right||Key==EKeys::D||Key==EKeys::Gamepad_DPad_Right||Key==EKeys::Gamepad_LeftStick_Right;
    const bool Confirm=Key==EKeys::Enter||Key==EKeys::SpaceBar||Key==EKeys::Gamepad_FaceButton_Bottom;
    const bool Back=Key==EKeys::Escape||Key==EKeys::Gamepad_FaceButton_Right;
    if((Confirm || Back) && Event.IsRepeat())return FReply::Handled();
    if(FMenuModal* Modal=Menu->Modals.Current())
    {
        if(Modal->Kind==EMenuModal::Confirm && (Left||Right||Up||Down))Modal->Focus=1-Modal->Focus;
        else if(Confirm)Menu->Resolve(Modal->Kind==EMenuModal::Error || Modal->Focus==0);
        else if(Back)Menu->Back();
        return FReply::Handled();
    }
    if(Up)Move(-1);
    else if(Down)Move(1);
    else if(Left||Right)
    {
        const int32 Focus=Menu->Stack.Focus();
        if(Rows.IsValidIndex(Focus) && Rows[Focus].Adjust)Rows[Focus].Adjust(Right?1:-1);
    }
    else if(Confirm)Activate(Menu->Stack.Focus());
    else if(Back)Menu->Back();
    return FReply::Handled();
}
