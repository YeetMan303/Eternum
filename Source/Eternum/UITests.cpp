#include "MenuStack.h"
#include "Preferences.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumMenuStackTest, "Eternum.UI.Stack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumMenuStackTest::RunTest(const FString& Parameters)
{
    FEternumMenuStack Stack;
    Stack.Open(TEXT("Settings"));
    Stack.SetFocus(7);
    Stack.Open(TEXT("Bindings"));
    TestEqual(TEXT("New screen starts at the first row"),Stack.Focus(),0);
    Stack.Back();
    TestEqual(TEXT("Returning restores focus"),Stack.Focus(),7);
    Stack.Open(TEXT("Settings"));
    TestEqual(TEXT("No duplicate instance"),Stack.Entries.Num(),1);
    Stack.Open(TEXT("Bindings"));
    Stack.Open(TEXT("Settings"));
    TestTrue(TEXT("Reopening unwinds to the existing screen"),Stack.Entries.Num()==1 && Stack.Focus()==7);
    Stack.Back();
    Stack.Back();
    TestTrue(TEXT("Back on an empty stack is safe"),Stack.IsEmpty() && Stack.Top()==NAME_None);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumMenuModals, "Eternum.UI.Modals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumMenuModals::RunTest(const FString& Parameters)
{
    FMenuModals Modals;
    int32 Confirmed=0;
    FMenuModal Exit;
    Exit.Title=TEXT("Exit?");
    Exit.OnConfirm=[&Confirmed](){Confirmed++;};
    Modals.Show(Exit);
    Modals.Show(Exit);
    TestEqual(TEXT("Same dialog is not queued twice"),Modals.Queue.Num(),1);
    Modals.Resolve(false);
    TestTrue(TEXT("Cancel runs nothing"),Confirmed==0 && Modals.IsEmpty());
    Modals.Show(Exit);
    FMenuModal Loading;
    Loading.Kind=EMenuModal::Loading;
    Modals.Show(Loading);
    Modals.Resolve(true);
    TestTrue(TEXT("Loading blocks confirm and cancel"),Confirmed==0 && Modals.Queue.Num()==2);
    Modals.FinishLoading();
    Modals.Resolve(true);
    TestTrue(TEXT("Confirm runs the action once"),Confirmed==1 && Modals.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumSettingsRoundTrip, "Eternum.Settings.SaveLoad",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumSettingsRoundTrip::RunTest(const FString& Parameters)
{
    using namespace PilotSettings;
    FData Saved;
    Saved.Values[FieldOfView]=110;
    Saved.Values[InvertY]=1;
    Saved.Values[MusicVolume]=35;
    TestTrue(TEXT("Rebind accepted"),Saved.Bind(EAction::Jump,false,EKeys::J));
    TestTrue(TEXT("Controller rebind accepted"),Saved.Bind(EAction::Reload,true,EKeys::Gamepad_FaceButton_Top));
    TestTrue(TEXT("Conflict swaps the old button"),Saved.Binding(EAction::Swap,true)==EKeys::Gamepad_FaceButton_Left);
    TestFalse(TEXT("Escape is reserved"),Saved.Bind(EAction::Jump,false,EKeys::Escape));
    TestFalse(TEXT("A pad key cannot fill a keyboard slot"),Saved.Bind(EAction::Jump,false,EKeys::Gamepad_FaceButton_Top));

    TMap<FString,FString> Store;
    Saved.Save(Store);
    FData Loaded;
    Loaded.Load(Store);
    TestTrue(TEXT("Every value and binding survives"),Loaded==Saved);
    TestEqual(TEXT("Schema version written"),Store.FindRef(TEXT("Version")),FString(TEXT("2")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumSettingsMigration, "Eternum.Settings.Migration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumSettingsMigration::RunTest(const FString& Parameters)
{
    using namespace PilotSettings;
    TMap<FString,FString> Old={
        {TEXT("FOV"),TEXT("90")},{TEXT("MouseX"),TEXT("22")},{TEXT("MouseY"),TEXT("18")},
        {TEXT("PadSpeed"),TEXT("305")},{TEXT("Volume"),TEXT("40")}};
    FData Data;
    Data.Load(Old);
    TestTrue(TEXT("Version 1 values carried over"),Data.Values[FieldOfView]==90 && Data.Values[MouseX]==22 &&
        Data.Values[MouseY]==18 && Data.Values[MasterVolume]==40);
    TestTrue(TEXT("One turn rate becomes both axes"),Data.Values[PadX]==305 && Data.Values[PadY]==305);
    TestTrue(TEXT("Missing values use defaults"),Data.Values[MusicVolume]==100 &&
        Data.Binding(EAction::Jump,false)==EKeys::SpaceBar);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumSettingsFallback, "Eternum.Settings.Fallback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumSettingsFallback::RunTest(const FString& Parameters)
{
    using namespace PilotSettings;
    TMap<FString,FString> Bad={
        {TEXT("Version"),TEXT("2")},{TEXT("FOV"),TEXT("999")},{TEXT("MouseX"),TEXT("fast")},
        {TEXT("PadSpeed"),TEXT("450")},{TEXT("Key.Jump"),TEXT("NotAKey")},{TEXT("Pad.Boost"),TEXT("None")}};
    FData Data;
    Data.Load(Bad);
    TestEqual(TEXT("Out of range is clamped"),Data.Values[FieldOfView],120);
    TestEqual(TEXT("Text is ignored"),Data.Values[MouseX],14);
    TestEqual(TEXT("Legacy key ignored in version 2"),Data.Values[PadX],200);
    TestTrue(TEXT("Unknown key keeps the default"),Data.Binding(EAction::Jump,false)==EKeys::SpaceBar);
    TestFalse(TEXT("Unbound stays unbound"),Data.Binding(EAction::Boost,true).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumSettingsReserved, "Eternum.Settings.ReservedAliases",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumSettingsReserved::RunTest(const FString& Parameters)
{
    using namespace PilotSettings;
    for(const FKey& Alias:{EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::MouseScrollUp,EKeys::MouseScrollDown})
    {
        FData Data;
        TestFalse(TEXT("Capture rejects a fixed alias"),Data.Bind(EAction::Jump,false,Alias));
        Data.Load({{TEXT("Version"),TEXT("2")},{TEXT("Key.Jump"),Alias.GetFName().ToString()}});
        TestTrue(TEXT("Load rejects a fixed alias"),Data.Binding(EAction::Jump,false)==EKeys::SpaceBar);
    }
    return true;
}

namespace EternumBindingTests
{
    bool Unique(const PilotSettings::FData& Data)
    {
        for(int32 i=0;i<PilotSettings::ActionCount;i++)
            for(int32 j=i+1;j<PilotSettings::ActionCount;j++)
                if((Data.Keys[i].IsValid() && Data.Keys[i]==Data.Keys[j]) ||
                    (Data.Pads[i].IsValid() && Data.Pads[i]==Data.Pads[j]))return false;
        return true;
    }
    PilotSettings::FData Load(TMap<FString,FString> Store)
    {
        Store.Add(TEXT("Version"),TEXT("2"));
        PilotSettings::FData Data;
        Data.Load(Store);
        return Data;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumSettingsDuplicates, "Eternum.Settings.Duplicates",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumSettingsDuplicates::RunTest(const FString& Parameters)
{
    using namespace PilotSettings;
    using namespace EternumBindingTests;

    FData Data=Load({{TEXT("Key.Reload"),TEXT("G")},{TEXT("Key.Grenade"),TEXT("G")}});
    TestTrue(TEXT("Priority action keeps the key"),Unique(Data) && Data.Binding(EAction::Reload,false)==EKeys::G);
    TestFalse(TEXT("Loser with a taken default is unbound when not critical"),Data.Binding(EAction::Grenade,false).IsValid());

    Data=Load({{TEXT("Key.Inspect"),TEXT("Q")},{TEXT("Pad.Use"),TEXT("Gamepad_RightShoulder")}});
    TestTrue(TEXT("Loser returns to its free default"),Unique(Data) && Data.Binding(EAction::Boost,false)==EKeys::Q &&
        Data.Binding(EAction::Inspect,false)==EKeys::I && Data.Binding(EAction::Use,true)==EKeys::Gamepad_DPad_Up);

    Data=Load({{TEXT("Key.Jump"),TEXT("H")},{TEXT("Key.Fire"),TEXT("H")}});
    TestTrue(TEXT("Critical loser takes its free default"),Unique(Data) && Data.Binding(EAction::Fire,false)==EKeys::H &&
        Data.Binding(EAction::Jump,false)==EKeys::SpaceBar);

    AddExpectedError(TEXT("resetting all bindings"),EAutomationExpectedErrorFlags::Contains,2);
    Data=Load({{TEXT("Key.Jump"),TEXT("SpaceBar")},{TEXT("Key.Fire"),TEXT("SpaceBar")},{TEXT("Key.Boost"),TEXT("H")}});
    TestTrue(TEXT("Critical loser without a free default resets everything"),Data==FData());
    Data=Load({{TEXT("Pad.Fire"),TEXT("Gamepad_FaceButton_Bottom")},
        {TEXT("FOV"),TEXT("90")},{TEXT("MouseX"),TEXT("22")},{TEXT("MusicVolume"),TEXT("30")}});
    FData Expected;
    Expected.Values[FieldOfView]=90;
    Expected.Values[MouseX]=22;
    Expected.Values[MusicVolume]=30;
    TestTrue(TEXT("Same on the controller, keeping view, sensitivity and audio values"),Data==Expected && Data.bBindingsReset);

    Data=Load({{TEXT("Key.Fire"),TEXT("None")},{TEXT("Pad.Jump"),TEXT("None")}});
    TestTrue(TEXT("Critical actions cannot stay unbound"),Data.Binding(EAction::Fire,false)==EKeys::LeftMouseButton &&
        Data.Binding(EAction::Jump,true)==EKeys::Gamepad_FaceButton_Bottom);

    // Boost can have a controller binding but has none here, so there is nothing to hand back to Fire.
    Data=Load({{TEXT("Pad.Boost"),TEXT("None")}});
    FString Reason;
    TestFalse(TEXT("Capture cannot strip a critical action"),
        Data.Bind(EAction::Boost,true,EKeys::Gamepad_RightTrigger,&Reason));
    TestTrue(TEXT("Refusal names the action and changes nothing"),Reason.StartsWith(TEXT("Fire needs a key")) &&
        Data.Binding(EAction::Fire,true)==EKeys::Gamepad_RightTrigger && !Data.Binding(EAction::Boost,true).IsValid());
    TestFalse(TEXT("Wheel capture is refused"),Data.Bind(EAction::Jump,false,EKeys::MouseScrollUp,&Reason));
    TestTrue(TEXT("Wheel refusal says why"),Reason.StartsWith(TEXT("Mouse wheel is reserved")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumSettingsCollisions, "Eternum.Settings.RejectedCollisions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumSettingsCollisions::RunTest(const FString& Parameters)
{
    using namespace PilotSettings;
    using namespace EternumBindingTests;

    // Reserved or invalid entry, while a lower priority action holds the default.
    FData Data=Load({{TEXT("Key.Jump"),TEXT("NumPadOne")},{TEXT("Key.Reload"),TEXT("SpaceBar")}});
    TestTrue(TEXT("Jump keeps Space"),Unique(Data) && Data.Binding(EAction::Jump,false)==EKeys::SpaceBar &&
        Data.Binding(EAction::Reload,false)==EKeys::R);
    Data=Load({{TEXT("Key.Fire"),TEXT("NotAKey")},{TEXT("Key.Inspect"),TEXT("LeftMouseButton")}});
    TestTrue(TEXT("Fire keeps the mouse button"),Unique(Data) &&
        Data.Binding(EAction::Fire,false)==EKeys::LeftMouseButton && Data.Binding(EAction::Inspect,false)==EKeys::I);
    Data=Load({{TEXT("Key.MoveForward"),TEXT("MouseScrollUp")},{TEXT("Key.Use"),TEXT("W")}});
    TestTrue(TEXT("Movement keeps W"),Unique(Data) && Data.Binding(EAction::MoveForward,false)==EKeys::W &&
        Data.Binding(EAction::Use,false)==EKeys::E);

    // Reserved or invalid entry, while a higher priority action holds the default.
    AddExpectedError(TEXT("resetting all bindings"),EAutomationExpectedErrorFlags::Contains,3);
    Data=Load({{TEXT("Key.Jump"),TEXT("NumPadOne")},{TEXT("Key.Fire"),TEXT("SpaceBar")}});
    TestTrue(TEXT("Jump collision resets"),Data==FData());
    Data=Load({{TEXT("Key.Fire"),TEXT("NumPadTwo")},{TEXT("Key.Jump"),TEXT("LeftMouseButton")},{TEXT("Key.Inspect"),TEXT("SpaceBar")}});
    TestTrue(TEXT("Fire keeps its default and Jump resets the set"),Data==FData());
    Data=Load({{TEXT("Key.MoveLeft"),TEXT("NotAKey")},{TEXT("Key.Jump"),TEXT("A")}});
    TestTrue(TEXT("Movement collision resets"),Data==FData());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumSettingsApplyCancel, "Eternum.Settings.ApplyCancel",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumSettingsApplyCancel::RunTest(const FString& Parameters)
{
    using namespace PilotSettings;
    FEdit Edit;
    Edit.Begin(FData(),FGraphics());
    Edit.Draft.Values[FieldOfView]=110;
    Edit.Graphics.bVSync=true;
    TestTrue(TEXT("Changes mark the draft dirty"),Edit.IsDirty());
    Edit.Cancel();
    TestTrue(TEXT("Cancel reverts values and display"),!Edit.IsDirty() &&
        Edit.Draft.Values[FieldOfView]==100 && !Edit.Graphics.bVSync);
    Edit.Draft.Values[FieldOfView]=110;
    TestFalse(TEXT("A value change leaves the display alone"),Edit.Apply());
    TestTrue(TEXT("Apply keeps the draft"),!Edit.IsDirty() && Edit.Saved.Values[FieldOfView]==110);
    Edit.Graphics.FrameCap=60;
    TestTrue(TEXT("A display change is reported"),Edit.Apply());
    Edit.Draft.Values[FieldOfView]=90;
    Edit.Cancel();
    TestEqual(TEXT("Cancel returns to the last applied value"),Edit.Draft.Values[FieldOfView],110);
    return true;
}
#endif
