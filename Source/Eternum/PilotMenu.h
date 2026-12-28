#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/EngineBaseTypes.h"
#include "MenuStack.h"
#include "Preferences.h"
#include "PilotMenu.generated.h"

class APlayerController;
class IInputProcessor;
class SPilotMenu;
class SWidget;

enum class EPilotDevice : uint8 {KeyboardMouse,Gamepad};
enum class EMenuVerb : uint8 {Navigate,Confirm,Back,Adjust};

// What the caller had set up, read back from the viewport because the engine has no input mode getter.
struct FPilotInputState
{
    bool bCursor=false;
    bool bIgnoreInput=false;
    bool bHideCursorDuringCapture=false;
    EMouseCaptureMode Capture=EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown;
    EMouseLockMode Lock=EMouseLockMode::LockOnCapture;
    TWeakPtr<SWidget> Focus;
};

// Owns the single menu widget, the navigation stack, modals, input mode and input device.
UCLASS()
class UPilotMenu : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    static UPilotMenu* Get(const UObject* Context);
    bool ShouldCreateSubsystem(UObject* Outer) const override;
    void Initialize(FSubsystemCollectionBase& Collection) override;
    void Deinitialize() override;

    bool IsOpen() const {return !Stack.IsEmpty() || !Modals.IsEmpty();}
    void Open(APlayerController* PC,FName Screen);
    void ShowModal(APlayerController* PC,FMenuModal Modal);
    void Back();
    void Resolve(bool bConfirmed);
    void Notify(const FString& Message,double Seconds=3);
    // Offers a key to the waiting capture. A refused key keeps the capture open and says why.
    void TryBind(const FKey& Key);
    FString Notification() const;

    // Settings editing. Nothing is written until ApplySettings.
    void ApplySettings();
    void CancelSettings();
    void RestoreDefaults();
    void PreviewVolume() const;
    bool SettingsDirty() const;
    TArray<FIntPoint> Resolutions() const;

    void SetDevice(EPilotDevice Value);
    EPilotDevice GetDevice() const {return Device;}
    // Input glyph hook: text today, swap for icons by listening to OnDeviceChanged.
    FString Glyph(EMenuVerb Verb) const;
    TMulticastDelegate<void(EPilotDevice)> OnDeviceChanged;

    FEternumMenuStack Stack;
    FMenuModals Modals;
    PilotSettings::FEdit Edit;
    // Index of the action waiting for a new key, or -1.
    int32 Capture=-1;
    bool bCapturePad=false;

private:
    void Sync();
    void RemoveWidget(bool bRestoreInput);
    void MapLoaded(UWorld* World);
    void Failed(const FString& Message);
    static PilotSettings::FGraphics ReadGraphics();

    TWeakObjectPtr<APlayerController> Controller;
    TSharedPtr<SPilotMenu> Widget;
    TSharedPtr<IInputProcessor> Watcher;
    EPilotDevice Device=EPilotDevice::KeyboardMouse;
    FString Toast;
    double ToastUntil=0;
    FPilotInputState Previous;
    FDelegateHandle MapHandle,TravelHandle,NetworkHandle;
};
