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
        // Assigns a key; an action that already owned it receives the previous key.
        bool Bind(EAction Action,bool bPad,const FKey& Key);
        // Missing or invalid entries keep their defaults. Older schemas are migrated.
        void Load(const TMap<FString,FString>& Store);
        void Save(TMap<FString,FString>& Store) const;
        bool operator==(const FData& Other) const;
    };

    // The applied settings, read from disk on first use.
    FData& Active();
    void Reload();
    void Commit(const FData& Data);
}

void ApplyPreferences(AVanguard* Unit);
