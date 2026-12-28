#include "PilotMenu.h"
#include "SPilotMenu.h"
#include "Slayer.h"
#include "FluxCombat.h"
#include "AudioDevice.h"
#include "AudioDeviceHandle.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UObject/UObjectGlobals.h"

namespace PilotMenuInput
{
    // Watches which device was used last. Never consumes input.
    class FDeviceWatcher : public IInputProcessor
    {
    public:
        explicit FDeviceWatcher(UPilotMenu* InOwner) : Owner(InOwner) {}
        virtual void Tick(const float DeltaTime,FSlateApplication& SlateApp,TSharedRef<ICursor> Cursor) override {}
        virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp,const FKeyEvent& Event) override
        {
            Use(Event.GetKey().IsGamepadKey());
            return false;
        }
        virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp,const FAnalogInputEvent& Event) override
        {
            if(FMath::Abs(Event.GetAnalogValue())>.5f)Use(true);
            return false;
        }
        virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp,const FPointerEvent& Event) override
        {
            if(!Event.GetCursorDelta().IsNearlyZero())Use(false);
            return false;
        }
        virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp,const FPointerEvent& Event,const FPointerEvent* Gesture) override
        {
            UPilotMenu* Menu=Owner.Get();
            if(!Menu || Menu->Capture<0 || Event.GetWheelDelta()==0)return false;
            Menu->TryBind(Event.GetWheelDelta()>0?EKeys::MouseScrollUp:EKeys::MouseScrollDown);
            return true;
        }
        virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp,const FPointerEvent& Event) override
        {
            Use(false);
            return false;
        }
    private:
        void Use(bool bPad)
        {
            if(UPilotMenu* Menu=Owner.Get())Menu->SetDevice(bPad?EPilotDevice::Gamepad:EPilotDevice::KeyboardMouse);
        }
        TWeakObjectPtr<UPilotMenu> Owner;
    };
}

UPilotMenu* UPilotMenu::Get(const UObject* Context)
{
    const UWorld* World=Context?Context->GetWorld():nullptr;
    const UGameInstance* Instance=World?World->GetGameInstance():nullptr;
    return Instance?Instance->GetSubsystem<UPilotMenu>():nullptr;
}

bool UPilotMenu::ShouldCreateSubsystem(UObject* Outer) const
{
    return !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

void UPilotMenu::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if(FSlateApplication::IsInitialized())
    {
        Watcher=MakeShared<PilotMenuInput::FDeviceWatcher>(this);
        FSlateApplication::Get().RegisterInputPreProcessor(Watcher);
    }
    MapHandle=FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this,&UPilotMenu::MapLoaded);
    if(GEngine)
    {
        TravelHandle=GEngine->OnTravelFailure().AddWeakLambda(this,
            [this](UWorld*,ETravelFailure::Type,const FString& Message){Failed(Message);});
        NetworkHandle=GEngine->OnNetworkFailure().AddWeakLambda(this,
            [this](UWorld*,UNetDriver*,ENetworkFailure::Type,const FString& Message){Failed(Message);});
    }
}

void UPilotMenu::Deinitialize()
{
    Stack.Entries.Reset();
    Modals.Queue.Reset();
    RemoveWidget(false);
    if(Watcher.IsValid() && FSlateApplication::IsInitialized())
        FSlateApplication::Get().UnregisterInputPreProcessor(Watcher);
    Watcher.Reset();
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapHandle);
    if(GEngine)
    {
        GEngine->OnTravelFailure().Remove(TravelHandle);
        GEngine->OnNetworkFailure().Remove(NetworkHandle);
    }
    Super::Deinitialize();
}

void UPilotMenu::Open(APlayerController* PC,FName Screen)
{
    if(PC)Controller=PC;
    if(Screen==TEXT("Settings") && !Stack.Entries.ContainsByPredicate(
        [](const FEternumMenuStack::FEntry& Entry){return Entry.Screen==TEXT("Settings");}))
    {
        PilotSettings::Reload();
        Edit.Begin(PilotSettings::Active(),ReadGraphics());
    }
    Capture=-1;
    Stack.Open(Screen);
    if(Screen==TEXT("Settings") && PilotSettings::ConsumeBindingReset())
        Notify(TEXT("Bindings reset to defaults. Apply to keep them."),8);
    Sync();
}

void UPilotMenu::ShowModal(APlayerController* PC,FMenuModal Modal)
{
    if(PC)Controller=PC;
    Capture=-1;
    Modals.Show(MoveTemp(Modal));
    Sync();
}

void UPilotMenu::Back()
{
    if(Capture>=0){Capture=-1;Sync();return;}
    if(!Modals.IsEmpty()){Resolve(false);return;}
    if(Stack.Top()==TEXT("Settings") && SettingsDirty())
    {
        FMenuModal Modal;
        Modal.Title=TEXT("Discard changes?");
        Modal.Body=TEXT("Your unapplied settings will be lost.");
        Modal.Focus=1;
        Modal.OnConfirm=[this](){CancelSettings();};
        ShowModal(nullptr,MoveTemp(Modal));
        return;
    }
    if(Stack.Top()==TEXT("Settings"))PilotSettings::Reload();
    Stack.Back();
    Sync();
}

void UPilotMenu::Resolve(bool bConfirmed)
{
    Modals.Resolve(bConfirmed);
    Sync();
}

void UPilotMenu::Notify(const FString& Message,double Seconds)
{
    Toast=Message;
    ToastUntil=FPlatformTime::Seconds()+Seconds;
}

void UPilotMenu::TryBind(const FKey& Key)
{
    if(Capture<0)return;
    FString Reason;
    if(Edit.Draft.Bind(PilotSettings::EAction(Capture),bCapturePad,Key,&Reason))
    {
        Capture=-1;
        Notify(FString());
    }
    else Notify(Reason+(bCapturePad?TEXT(". START cancels."):TEXT(". ESC or B cancels.")),6);
}

FString UPilotMenu::Notification() const
{
    return FPlatformTime::Seconds()<ToastUntil?Toast:FString();
}

PilotSettings::FGraphics UPilotMenu::ReadGraphics()
{
    PilotSettings::FGraphics Result;
    if(UGameUserSettings* User=GEngine?GEngine->GetGameUserSettings():nullptr)
    {
        Result.Resolution=User->GetScreenResolution();
        Result.WindowMode=int32(User->GetFullscreenMode());
        Result.bVSync=User->IsVSyncEnabled();
        Result.FrameCap=FMath::RoundToInt(User->GetFrameRateLimit());
    }
    return Result;
}

TArray<FIntPoint> UPilotMenu::Resolutions() const
{
    TArray<FIntPoint> Result;
    UKismetSystemLibrary::GetSupportedFullscreenResolutions(Result);
    Result.AddUnique(Edit.SavedGraphics.Resolution);
    Result.Sort([](const FIntPoint& A,const FIntPoint& B){return A.X!=B.X?A.X<B.X:A.Y<B.Y;});
    return Result;
}

bool UPilotMenu::SettingsDirty() const
{
    return Edit.IsDirty();
}

void UPilotMenu::PreviewVolume() const
{
    if(UWorld* World=GetWorld())
    {
        auto Audio=World->GetAudioDevice();
        if(Audio.IsValid())Audio->SetTransientPrimaryVolume(Edit.Draft.Values[PilotSettings::MasterVolume]*.01f);
    }
}

void UPilotMenu::ApplySettings()
{
    const bool bDisplayChanged=Edit.Apply();
    PilotSettings::Commit(Edit.Saved);
    // Touch the display only when a graphics value changed, to avoid a mode switch flicker.
    UGameUserSettings* User=GEngine?GEngine->GetGameUserSettings():nullptr;
    if(User && bDisplayChanged)
    {
        User->SetScreenResolution(Edit.Graphics.Resolution);
        User->SetFullscreenMode(EWindowMode::ConvertIntToWindowMode(Edit.Graphics.WindowMode));
        User->SetVSyncEnabled(Edit.Graphics.bVSync);
        User->SetFrameRateLimit(Edit.Graphics.FrameCap);
        User->ApplySettings(false);
        User->SaveSettings();
    }
    PreviewVolume();
    if(Controller.IsValid())ApplyPreferences(Cast<AVanguard>(Controller->GetPawn()));
    Notify(TEXT("Settings saved"));
}

void UPilotMenu::CancelSettings()
{
    Edit.Cancel();
    PreviewVolume();
    Capture=-1;
    while(!Stack.IsEmpty() && Stack.Top()!=TEXT("Settings"))Stack.Back();
    Stack.Back();
    Sync();
}

void UPilotMenu::RestoreDefaults()
{
    Edit.Draft=PilotSettings::FData();
    if(UGameUserSettings* User=GEngine?GEngine->GetGameUserSettings():nullptr)
        Edit.Graphics.Resolution=User->GetDesktopResolution();
    Edit.Graphics.WindowMode=int32(EWindowMode::WindowedFullscreen);
    Edit.Graphics.bVSync=false;
    Edit.Graphics.FrameCap=0;
    PreviewVolume();
    Notify(TEXT("Defaults restored. Apply to keep them."));
}

void UPilotMenu::SetDevice(EPilotDevice Value)
{
    if(Device==Value)return;
    Device=Value;
    OnDeviceChanged.Broadcast(Device);
}

FString UPilotMenu::Glyph(EMenuVerb Verb) const
{
    const bool bPad=Device==EPilotDevice::Gamepad;
    switch(Verb)
    {
        case EMenuVerb::Navigate: return bPad?TEXT("D-PAD / STICK"):TEXT("UP / DOWN");
        case EMenuVerb::Confirm: return bPad?TEXT("A"):TEXT("ENTER");
        case EMenuVerb::Back: return bPad?TEXT("B"):TEXT("ESC");
        default: return bPad?TEXT("LEFT / RIGHT"):TEXT("ARROWS");
    }
}

void UPilotMenu::Sync()
{
    if(!IsOpen()){RemoveWidget(true);return;}
    if(Widget.IsValid()){Widget->Rebuild();return;}
    UGameViewportClient* Viewport=GetGameInstance()->GetGameViewportClient();
    if(!Viewport || !FSlateApplication::IsInitialized())return;
    SAssignNew(Widget,SPilotMenu).Owner(this);
    Viewport->AddViewportWidgetContent(Widget.ToSharedRef(),100);
    if(!Controller.IsValid())Controller=GetGameInstance()->GetFirstLocalPlayerController();
    if(APlayerController* PC=Controller.Get())
    {
        // Stop anything held so it cannot carry on behind the menu.
        if(AVanguard* Unit=Cast<AVanguard>(PC->GetPawn()))if(Unit->Combat)Unit->Combat->StopFire();
        PC->FlushPressedKeys();
        Previous=FPilotInputState();
        Previous.bCursor=PC->bShowMouseCursor;
        Previous.bIgnoreInput=Viewport->IgnoreInput();
        Previous.bHideCursorDuringCapture=Viewport->HideCursorDuringCapture();
        Previous.Capture=Viewport->GetMouseCaptureMode();
        Previous.Lock=Viewport->GetMouseLockMode();
        Previous.Focus=FSlateApplication::Get().GetKeyboardFocusedWidget();
        FInputModeUIOnly Mode;
        Mode.SetWidgetToFocus(Widget);
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC->SetInputMode(Mode);
        PC->bShowMouseCursor=true;
    }
    FSlateApplication::Get().SetAllUserFocus(Widget,EFocusCause::SetDirectly);
}

void UPilotMenu::RemoveWidget(bool bRestoreInput)
{
    if(!Widget.IsValid())return;
    if(UGameViewportClient* Viewport=GetGameInstance()->GetGameViewportClient())
        Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
    Widget.Reset();
    APlayerController* PC=Controller.Get();
    if(!bRestoreInput || !PC)return;
    PC->FlushPressedKeys();
    PC->bShowMouseCursor=Previous.bCursor;
    UGameViewportClient* Viewport=GetGameInstance()->GetGameViewportClient();
    if(!Viewport || !FSlateApplication::IsInitialized())return;
    const TSharedPtr<SWidget> Focus=Previous.Focus.Pin();
    // Pick the matching mode for its mouse capture and focus behaviour...
    if(Previous.bIgnoreInput)
    {
        FInputModeUIOnly Mode;
        Mode.SetWidgetToFocus(Focus);
        Mode.SetLockMouseToViewportBehavior(Previous.Lock);
        PC->SetInputMode(Mode);
    }
    else if(Previous.Capture==EMouseCaptureMode::CapturePermanently ||
        Previous.Capture==EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown)
    {
        FInputModeGameOnly Mode;
        Mode.SetConsumeCaptureMouseDown(Previous.Capture==EMouseCaptureMode::CapturePermanently);
        PC->SetInputMode(Mode);
    }
    else
    {
        FInputModeGameAndUI Mode;
        Mode.SetWidgetToFocus(Focus);
        Mode.SetHideCursorDuringCapture(Previous.bHideCursorDuringCapture).SetLockMouseToViewportBehavior(Previous.Lock);
        PC->SetInputMode(Mode);
    }
    // ...then put back the exact values the caller had.
    Viewport->SetIgnoreInput(Previous.bIgnoreInput);
    Viewport->SetHideCursorDuringCapture(Previous.bHideCursorDuringCapture);
    Viewport->SetMouseCaptureMode(Previous.Capture);
    Viewport->SetMouseLockMode(Previous.Lock);
    if(Focus.IsValid())FSlateApplication::Get().SetAllUserFocus(Focus,EFocusCause::SetDirectly);
    else FSlateApplication::Get().SetAllUserFocusToGameViewport();
}
void UPilotMenu::MapLoaded(UWorld* World)
{
    if(!World || World->GetGameInstance()!=GetGameInstance())return;
    // Errors survive the load; screens and the loading state belong to the old map.
    Stack.Entries.Reset();
    Modals.FinishLoading();
    Capture=-1;
    RemoveWidget(false);
    Controller.Reset();
    PilotSettings::Reload();
    Edit.Begin(PilotSettings::Active(),ReadGraphics());
    PreviewVolume();
    Sync();
}

void UPilotMenu::Failed(const FString& Message)
{
    Modals.FinishLoading();
    FMenuModal Modal;
    Modal.Kind=EMenuModal::Error;
    Modal.Title=TEXT("Connection failed");
    Modal.Body=Message;
    ShowModal(nullptr,MoveTemp(Modal));
}
