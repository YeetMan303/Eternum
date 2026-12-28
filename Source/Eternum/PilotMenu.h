#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "MenuStack.h"
#include "Preferences.h"
#include "PilotMenu.generated.h"

class APlayerController;
class IInputProcessor;
class SPilotMenu;

enum class EPilotDevice : uint8 {KeyboardMouse,Gamepad};
enum class EMenuVerb : uint8 {Navigate,Confirm,Back,Adjust};

struct FGraphicsDraft
{
    FIntPoint Resolution=FIntPoint(1280,720);
    int32 WindowMode=1;
    bool bVSync=false;
    int32 FrameCap=0;
    bool operator==(const FGraphicsDraft& Other) const
    {
        return Resolution==Other.Resolution && WindowMode==Other.WindowMode && bVSync==Other.bVSync && FrameCap==Other.FrameCap;
    }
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
    void Notify(const FString& Message);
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

    FMenuStack Stack;
    FMenuModals Modals;
    PilotSettings::FData Draft;
    FGraphicsDraft Graphics;
    // Index of the action waiting for a new key, or -1.
    int32 Capture=-1;
    bool bCapturePad=false;

private:
    void Sync();
    void RemoveWidget(bool bRestoreInput);
    void MapLoaded(UWorld* World);
    void Failed(const FString& Message);
    static FGraphicsDraft ReadGraphics();

    TWeakObjectPtr<APlayerController> Controller;
    TSharedPtr<SPilotMenu> Widget;
    TSharedPtr<IInputProcessor> Watcher;
    FGraphicsDraft AppliedGraphics;
    EPilotDevice Device=EPilotDevice::KeyboardMouse;
    FString Toast;
    double ToastUntil=0;
    bool bHadCursor=false;
    FDelegateHandle MapHandle,TravelHandle,NetworkHandle;
};
