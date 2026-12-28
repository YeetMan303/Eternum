#include "Preferences.h"
#include "Slayer.h"
#include "AudioDevice.h"
#include "AudioDeviceHandle.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"

namespace PilotSettings
{
    namespace
    {
        constexpr auto Section=TEXT("Eternum.Preferences");
        const FOptionInfo Table[OptionCount]={
            {TEXT("FOV"),TEXT("Field of view"),75,120,1,100},
            {TEXT("MouseX"),TEXT("Mouse horizontal"),2,60,1,14},
            {TEXT("MouseY"),TEXT("Mouse vertical"),2,60,1,14},
            {TEXT("PadX"),TEXT("Controller horizontal"),50,450,5,200},
            {TEXT("PadY"),TEXT("Controller vertical"),50,450,5,200},
            {TEXT("MoveDeadZone"),TEXT("Left stick dead zone"),0,40,1,16},
            {TEXT("LookDeadZone"),TEXT("Right stick dead zone"),0,40,1,16},
            {TEXT("AimAccel"),TEXT("Aim acceleration"),0,100,5,0},
            {TEXT("InvertY"),TEXT("Invert look"),0,1,1,0},
            // "Volume" is the version 1 name of the master volume.
            {TEXT("Volume"),TEXT("Master volume"),0,100,1,100},
            {TEXT("MusicVolume"),TEXT("Music volume"),0,100,1,100},
            {TEXT("EffectsVolume"),TEXT("Effects volume"),0,100,1,100},
            {TEXT("DialogueVolume"),TEXT("Dialogue volume"),0,100,1,100},
            {TEXT("InterfaceVolume"),TEXT("Interface volume"),0,100,1,100}
        };
        struct FActionInfo
        {
            const TCHAR* Name;
            FKey Key;
            FKey Pad;
        };
        // Function-local so the EKeys statics are constructed before they are copied.
        const FActionInfo& Action(int32 Index)
        {
            static const FActionInfo Actions[ActionCount]={
                {TEXT("MoveForward"),EKeys::W,EKeys::Invalid},
                {TEXT("MoveBack"),EKeys::S,EKeys::Invalid},
                {TEXT("MoveLeft"),EKeys::A,EKeys::Invalid},
                {TEXT("MoveRight"),EKeys::D,EKeys::Invalid},
                {TEXT("Jump"),EKeys::SpaceBar,EKeys::Gamepad_FaceButton_Bottom},
                {TEXT("Crouch"),EKeys::LeftControl,EKeys::Gamepad_FaceButton_Right},
                {TEXT("Sprint"),EKeys::LeftShift,EKeys::Gamepad_LeftThumbstick},
                {TEXT("Fire"),EKeys::LeftMouseButton,EKeys::Gamepad_RightTrigger},
                {TEXT("Zoom"),EKeys::RightMouseButton,EKeys::Gamepad_LeftTrigger},
                {TEXT("Reload"),EKeys::R,EKeys::Gamepad_FaceButton_Left},
                {TEXT("Melee"),EKeys::V,EKeys::Gamepad_RightThumbstick},
                {TEXT("Slam"),EKeys::Z,EKeys::Gamepad_DPad_Down},
                {TEXT("Boost"),EKeys::Q,EKeys::Gamepad_RightShoulder},
                {TEXT("Charge"),EKeys::C,EKeys::Gamepad_DPad_Right},
                {TEXT("Grenade"),EKeys::G,EKeys::Gamepad_LeftShoulder},
                {TEXT("Sticky"),EKeys::T,EKeys::Gamepad_DPad_Left},
                {TEXT("Swap"),EKeys::F,EKeys::Gamepad_FaceButton_Top},
                {TEXT("Slot1"),EKeys::One,EKeys::Invalid},
                {TEXT("Slot2"),EKeys::Two,EKeys::Invalid},
                {TEXT("Use"),EKeys::E,EKeys::Gamepad_DPad_Up},
                {TEXT("Inspect"),EKeys::I,EKeys::Invalid}
            };
            return Actions[Index];
        }
        bool ReadInt(const TMap<FString,FString>& Store,const TCHAR* Key,int32& Out)
        {
            const FString* Text=Store.Find(Key);
            if(!Text || !Text->IsNumeric())return false;
            Out=FCString::Atoi(**Text);
            return true;
        }
        // A missing or rejected entry leaves Out on its default.
        void ReadKey(const TMap<FString,FString>& Store,const FString& Name,bool bPad,FKey& Out)
        {
            const FString* Text=Store.Find(Name);
            if(!Text)return;
            if(*Text==TEXT("None")){Out=EKeys::Invalid;return;}
            const FKey Key{FName(**Text)};
            if(IsBindable(Key,bPad))Out=Key;
        }
        // Actions the game cannot be played without. Menu (Escape and Start) is fixed, not a binding.
        bool IsCritical(EAction Value)
        {
            return Value<=EAction::MoveRight || Value==EAction::Jump || Value==EAction::Fire || Value==EAction::Reload;
        }
        // Who keeps a shared key: these first, then everything else in EAction order.
        TArray<int32> Priority()
        {
            TArray<int32> Order;
            for(EAction Value:{EAction::Fire,EAction::Jump,EAction::MoveForward,EAction::MoveBack,
                EAction::MoveLeft,EAction::MoveRight,EAction::Reload})Order.Add(int32(Value));
            for(int32 i=0;i<ActionCount;i++)Order.AddUnique(i);
            return Order;
        }
        // Leaves every key on at most one action. Returns false if a critical action cannot be given a key.
        bool Resolve(FKey (&List)[ActionCount],bool bPad)
        {
            const TArray<int32> Order=Priority();
            for(int32 n=0;n<Order.Num();n++)
            {
                const int32 i=Order[n];
                const bool bCritical=IsCritical(EAction(i)) && (!bPad || HasPadBinding(EAction(i)));
                bool bTaken=false;
                for(int32 m=0;m<n && List[i].IsValid();m++)bTaken|=List[Order[m]]==List[i];
                if(!bTaken && !(bCritical && !List[i].IsValid()))continue;

                const FKey Default=bPad?Action(i).Pad:Action(i).Key;
                bool bFree=Default.IsValid();
                for(int32 j=0;j<ActionCount;j++)if(j!=i && List[j]==Default)bFree=false;
                if(!bFree && bCritical)return false;
                List[i]=bFree?Default:EKeys::Invalid;
                UE_LOG(LogTemp,Display,TEXT("Eternum bindings: %s %s was shared or missing, now %s"),
                    bPad?TEXT("controller"):TEXT("keyboard"),Action(i).Name,
                    bFree?*Default.GetFName().ToString():TEXT("unbound"));
            }
            return true;
        }
        TArray<FString> StoreKeys()
        {
            TArray<FString> Result={TEXT("Version"),TEXT("PadSpeed")};
            for(const FOptionInfo& Option:Table)Result.Add(Option.Key);
            for(int32 i=0;i<ActionCount;i++)
            {
                Result.Add(FString::Printf(TEXT("Key.%s"),Action(i).Name));
                Result.Add(FString::Printf(TEXT("Pad.%s"),Action(i).Name));
            }
            return Result;
        }
        bool bLoaded=false;
    }

    const FOptionInfo& Info(int32 Option){return Table[Option];}
    const TCHAR* ActionName(EAction Value){return Action(int32(Value)).Name;}
    bool HasPadBinding(EAction Value){return Value>EAction::MoveRight;}

    bool IsBindable(const FKey& Key,bool bPad)
    {
        if(!Key.IsValid() || Key.IsGamepadKey()!=bPad)return false;
        if(Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D())return false;
        // Menu keys stay reserved, and the sticks stay dedicated to move and look.
        if(Key==EKeys::Escape || Key==EKeys::Gamepad_Special_Right)return false;
        // AVanguard::Controls treats these as fixed slot and swap aliases.
        if(Key==EKeys::NumPadOne || Key==EKeys::NumPadTwo || Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown)return false;
        const FString Name=Key.GetFName().ToString();
        return !Name.StartsWith(TEXT("Gamepad_LeftStick_")) && !Name.StartsWith(TEXT("Gamepad_RightStick_"));
    }

    FData::FData()
    {
        for(int32 i=0;i<OptionCount;i++)Values[i]=Table[i].Default;
        for(int32 i=0;i<ActionCount;i++){Keys[i]=Action(i).Key;Pads[i]=Action(i).Pad;}
    }

    const FKey& FData::Binding(EAction Value,bool bPad) const
    {
        return bPad?Pads[int32(Value)]:Keys[int32(Value)];
    }

    bool FData::Bind(EAction Value,bool bPad,const FKey& Key,FString* Reason)
    {
        auto Refuse=[Reason](const FString& Message){if(Reason)*Reason=Message;return false;};
        if(Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown)return Refuse(TEXT("Mouse wheel is reserved for weapon switching"));
        if(Key==EKeys::NumPadOne || Key==EKeys::NumPadTwo)return Refuse(TEXT("Number pad 1 and 2 are reserved for weapon slots"));
        if(Key==EKeys::Escape || Key==EKeys::Gamepad_Special_Right)return Refuse(TEXT("That button is reserved for the menu"));
        if(Key.IsValid() && Key.IsGamepadKey()!=bPad)
            return Refuse(bPad?TEXT("Use a controller button"):TEXT("Use a keyboard key or mouse button"));
        if(!IsBindable(Key,bPad) || (bPad && !HasPadBinding(Value)))return Refuse(TEXT("That input cannot be bound here"));
        FKey* List=bPad?Pads:Keys;
        const FKey Previous=List[int32(Value)];
        // With nothing to hand back, taking a critical action's key would leave it unbound.
        for(int32 i=0;i<ActionCount;i++)
            if(i!=int32(Value) && List[i]==Key && !Previous.IsValid() && IsCritical(EAction(i)))
                return Refuse(FString::Printf(TEXT("%s needs a key; choose a different one"),
                    *FName::NameToDisplayString(Action(i).Name,false)));
        for(int32 i=0;i<ActionCount;i++)if(i!=int32(Value) && List[i]==Key)List[i]=Previous;
        List[int32(Value)]=Key;
        return true;
    }

    void FData::Load(const TMap<FString,FString>& Store)
    {
        *this=FData();
        int32 Version=1;
        ReadInt(Store,TEXT("Version"),Version);
        for(int32 i=0;i<OptionCount;i++)
        {
            int32 Value=Table[i].Default;
            ReadInt(Store,Table[i].Key,Value);
            // Version 1 had one controller turn rate for both axes.
            if(Version<2 && (i==PadX || i==PadY))ReadInt(Store,TEXT("PadSpeed"),Value);
            Values[i]=FMath::Clamp(Value,Table[i].Lower,Table[i].Upper);
        }
        for(int32 i=0;i<ActionCount;i++)
        {
            ReadKey(Store,FString::Printf(TEXT("Key.%s"),Action(i).Name),false,Keys[i]);
            if(HasPadBinding(EAction(i)))ReadKey(Store,FString::Printf(TEXT("Pad.%s"),Action(i).Name),true,Pads[i]);
        }
        if(!Resolve(Keys,false) || !Resolve(Pads,true))
        {
            UE_LOG(LogTemp,Warning,TEXT("Eternum bindings: saved set would leave a critical action unbound, resetting all bindings to defaults"));
            for(int32 i=0;i<ActionCount;i++){Keys[i]=Action(i).Key;Pads[i]=Action(i).Pad;}
            bBindingsReset=true;
        }
    }

    void FData::Save(TMap<FString,FString>& Store) const
    {
        Store.Add(TEXT("Version"),FString::FromInt(SchemaVersion));
        for(int32 i=0;i<OptionCount;i++)Store.Add(Table[i].Key,FString::FromInt(Values[i]));
        auto Name=[](const FKey& Key){return Key.IsValid()?Key.GetFName().ToString():FString(TEXT("None"));};
        for(int32 i=0;i<ActionCount;i++)
        {
            Store.Add(FString::Printf(TEXT("Key.%s"),Action(i).Name),Name(Keys[i]));
            Store.Add(FString::Printf(TEXT("Pad.%s"),Action(i).Name),Name(Pads[i]));
        }
    }

    bool FData::operator==(const FData& Other) const
    {
        for(int32 i=0;i<OptionCount;i++)if(Values[i]!=Other.Values[i])return false;
        for(int32 i=0;i<ActionCount;i++)if(Keys[i]!=Other.Keys[i] || Pads[i]!=Other.Pads[i])return false;
        return true;
    }

    FData& Active()
    {
        static FData Data;
        if(!bLoaded)
        {
            bLoaded=true;
            TMap<FString,FString> Store;
            for(const FString& Key:StoreKeys())
            {
                FString Value;
                if(GConfig->GetString(Section,*Key,Value,GGameUserSettingsIni))Store.Add(Key,Value);
            }
            Data.Load(Store);
        }
        return Data;
    }

    void Reload(){bLoaded=false;Active();}

    bool ConsumeBindingReset()
    {
        // The file keeps the old entries until the next Apply, so later loads reset again.
        static bool bTold=false;
        if(bTold || !Active().bBindingsReset)return false;
        bTold=true;
        return true;
    }

    void Commit(const FData& Data)
    {
        Active()=Data;
        TMap<FString,FString> Store;
        Data.Save(Store);
        for(const auto& Pair:Store)GConfig->SetString(Section,*Pair.Key,*Pair.Value,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
    }
}

void ApplyPreferences(AVanguard* Unit)
{
    using namespace PilotSettings;
    if(!IsValid(Unit) || !Unit->IsLocallyControlled() || !Unit->IsPlayerControlled())return;
    const FData& Data=Active();
    Unit->FieldOfView=Data.Values[FieldOfView];
    Unit->MouseX=Data.Values[MouseX]*.01f;
    Unit->MouseY=Data.Values[MouseY]*.01f;
    Unit->PadSpeed=Data.Values[PadX];
    Unit->DeadZone=Data.Values[LookDeadZone]*.01f;
    if(Unit->Cam)Unit->Cam->SetFieldOfView(Unit->FieldOfView);
    if(UWorld* World=Unit->GetWorld())
    {
        auto Device=World->GetAudioDevice();
        if(Device.IsValid())Device->SetTransientPrimaryVolume(Data.Values[MasterVolume]*.01f);
    }
}
