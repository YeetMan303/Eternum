#include "MenuStack.h"
#include "Preferences.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumMenuStack, "Eternum.UI.Stack",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumMenuStack::RunTest(const FString& Parameters)
{
    FMenuStack Stack;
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
        {TEXT("PadSpeed"),TEXT("450")},{TEXT("Key.Jump"),TEXT("NotAKey")},{TEXT("Pad.Jump"),TEXT("None")}};
    FData Data;
    Data.Load(Bad);
    TestEqual(TEXT("Out of range is clamped"),Data.Values[FieldOfView],120);
    TestEqual(TEXT("Text is ignored"),Data.Values[MouseX],14);
    TestEqual(TEXT("Legacy key ignored in version 2"),Data.Values[PadX],200);
    TestTrue(TEXT("Unknown key keeps the default"),Data.Binding(EAction::Jump,false)==EKeys::SpaceBar);
    TestFalse(TEXT("Unbound stays unbound"),Data.Binding(EAction::Jump,true).IsValid());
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
    FData Data;
    Data.Load({{TEXT("Version"),TEXT("2")},{TEXT("Key.Jump"),TEXT("NumPadOne")},{TEXT("Key.Reload"),TEXT("SpaceBar")}});
    TestTrue(TEXT("Saved key wins over a fallback default"),Data.Binding(EAction::Reload,false)==EKeys::SpaceBar &&
        !Data.Binding(EAction::Jump,false).IsValid());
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
