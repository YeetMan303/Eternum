#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class AVanguard;

// Player settings. Graphics live in UGameUserSettings; everything else is in the
// [Eternum.Preferences] section of GameUserSettings.ini.
namespace PilotSettings
{
    constexpr int32 SchemaVersion=2;
    enum EOption : int32
    {
        FieldOfView, MouseX, MouseY, PadX, PadY, MoveDeadZone, LookDeadZone, AimAccel, InvertY,
        MasterVolume, MusicVolume, EffectsVolume, DialogueVolume, InterfaceVolume, OptionCount
    };
    struct FOptionInfo
    {
        const TCHAR* Key;
        const TCHAR* Label;
        int32 Lower,Upper,Step,Default;
    };
    const FOptionInfo& Info(int32 Option);

    enum class EAction : int32
    {
        MoveForward, MoveBack, MoveLeft, MoveRight, Jump, Crouch, Sprint, Fire, Zoom, Reload, Melee,
        Slam, Boost, Charge, Grenade, Sticky, Swap, Slot1, Slot2, Use, Inspect, Count
    };
    constexpr int32 ActionCount=int32(EAction::Count);
    const TCHAR* ActionName(EAction Action);
    // Movement on a controller is always the left stick, so those four have no pad binding.
    bool HasPadBinding(EAction Action);
    bool IsBindable(const FKey& Key,bool bPad);

    struct FData
    {
        int32 Values[OptionCount];
        FKey Keys[ActionCount];
        FKey Pads[ActionCount];

        FData();
        const FKey& Binding(EAction Action,bool bPad) const;
        // Set by Load when the saved bindings had to be replaced with the defaults.
        bool bBindingsReset=false;

        // Assigns a key; an action that already owned it receives the previous key.
        // On refusal, Reason receives a message for the player.
        bool Bind(EAction Action,bool bPad,const FKey& Key,FString* Reason=nullptr);
        // Missing or invalid entries keep their defaults. Older schemas are migrated.
        void Load(const TMap<FString,FString>& Store);
        void Save(TMap<FString,FString>& Store) const;
        bool operator==(const FData& Other) const;
    };

    struct FGraphics
    {
        FIntPoint Resolution=FIntPoint(1280,720);
        int32 WindowMode=1;
        bool bVSync=false;
        int32 FrameCap=0;
        bool operator==(const FGraphics& Other) const
        {
            return Resolution==Other.Resolution && WindowMode==Other.WindowMode && bVSync==Other.bVSync && FrameCap==Other.FrameCap;
        }
    };

    // The draft behind the Settings screen. It has no engine side effects, so it can be tested.
    struct FEdit
    {
        FData Draft,Saved;
        FGraphics Graphics,SavedGraphics;
        void Begin(const FData& Data,const FGraphics& Display)
        {
            Draft=Saved=Data;
            Graphics=SavedGraphics=Display;
        }
        bool IsDirty() const {return !(Draft==Saved) || !(Graphics==SavedGraphics);}
        // The caller persists Saved, and applies Graphics to the display when this returns true.
        bool Apply()
        {
            const bool bDisplayChanged=!(Graphics==SavedGraphics);
            Saved=Draft;
            SavedGraphics=Graphics;
            return bDisplayChanged;
        }
        void Cancel()
        {
            Draft=Saved;
            Graphics=SavedGraphics;
        }
    };

    // The applied settings, read from disk on first use.
    FData& Active();
    void Reload();
    void Commit(const FData& Data);
    // True once per run if loading reset the bindings, so the player can be told.
    bool ConsumeBindingReset();
}

void ApplyPreferences(AVanguard* Unit);
