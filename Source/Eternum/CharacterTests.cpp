#include "Appearance.h"
#include "Slayer.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumCharacterEncoding, "Eternum.Character.Encoding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumCharacterEncoding::RunTest(const FString& Parameters)
{
    EternumAppearance::FAppearance Source{};
    Source.Values[EternumAppearance::Chest] = 3;
    Source.Values[EternumAppearance::Helmet] = 2;
    Source.Values[EternumAppearance::Accent] = 5;
    Source.Values[EternumAppearance::Emblem] = 4;
    Source.Values[EternumAppearance::Location] = 2;
    Source.Logo = 17;
    const int Code = EternumAppearance::Encode(Source);
    EternumAppearance::FAppearance Decoded{};
    TestTrue(TEXT("Appearance code decodes"), EternumAppearance::Decode(Code, Decoded));
    for (int Slot = 0; Slot < EternumAppearance::SlotCount; ++Slot)
        TestEqual(TEXT("Decoded cosmetic matches source"), Decoded.Values[Slot], Source.Values[Slot]);
    TestEqual(TEXT("All legacy appearance values fit the historical Theater bound"), EternumAppearance::EncodedCount, 1440);
    TestFalse(TEXT("Custom emblem has no base mesh asset"), EternumAppearance::HasBaseMesh(EternumAppearance::Emblem, 4));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumCharacterMigration, "Eternum.Character.Migration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumCharacterMigration::RunTest(const FString& Parameters)
{
    EternumAppearance::FAppearance Migrated{};
    TestTrue(TEXT("Legacy Armory style migrates"), EternumAppearance::MigrateLegacy(111, 42, Migrated));
    TestEqual(TEXT("Legacy logo migrates"), Migrated.Logo, 42);
    TestFalse(TEXT("Out-of-range legacy style is rejected"), EternumAppearance::MigrateLegacy(1440, 42, Migrated));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumCharacterRetiredFallback, "Eternum.Character.RetiredFallback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumCharacterRetiredFallback::RunTest(const FString& Parameters)
{
    EternumAppearance::FPolicy Policy = EternumAppearance::DefaultPolicy();
    Policy.Active[EternumAppearance::Helmet][2] = false;
    Policy.Default[EternumAppearance::Helmet] = 1;
    EternumAppearance::FAppearance Appearance{};
    Appearance.Values[EternumAppearance::Helmet] = 2;
    Appearance.Values[EternumAppearance::Accent] = 99;
    Appearance.Logo = EternumAppearance::LogoMask + 1;
    TestTrue(TEXT("Retired or invalid choices report a fallback"), EternumAppearance::Normalize(Appearance, Policy));
    TestEqual(TEXT("Retired helmet uses configured default"), Appearance.Values[EternumAppearance::Helmet], 1);
    TestEqual(TEXT("Out-of-range accent uses configured default"), Appearance.Values[EternumAppearance::Accent], 0);
    TestEqual(TEXT("Invalid logo uses default"), Appearance.Logo, EternumAppearance::DefaultLogo);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumCharacterBotSeats, "Eternum.Character.BotSeats",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumCharacterBotSeats::RunTest(const FString& Parameters)
{
    const EternumAppearance::FPolicy Policy = EternumAppearance::DefaultPolicy();
    const auto First = EternumAppearance::StableBotAppearance(7, Policy);
    const auto Repeat = EternumAppearance::StableBotAppearance(7, Policy);
    const auto Other = EternumAppearance::StableBotAppearance(8, Policy);
    TestEqual(TEXT("Same bot seat keeps its appearance code"), EternumAppearance::Encode(First), EternumAppearance::Encode(Repeat));
    TestEqual(TEXT("Same bot seat keeps its logo"), First.Logo, Repeat.Logo);
    TestTrue(TEXT("Different bot seats have distinct appearance codes"), EternumAppearance::Encode(First)!=EternumAppearance::Encode(Other));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEternumCharacterTheaterCompatibility, "Eternum.Character.TheaterCompatibility",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FEternumCharacterTheaterCompatibility::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("Highest legacy appearance code remains valid for Last.etf"), EternumAppearance::IsTheaterCompatible(1439));
    TestFalse(TEXT("First out-of-range appearance code is rejected"), EternumAppearance::IsTheaterCompatible(1440));
    return true;
}
#endif
