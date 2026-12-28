#include "Appearance.h"

namespace EternumAppearance
{
namespace
{
constexpr FOption Chests[] = {
    {"CarbineVest", true, true}, {"Strider", true, true}, {"Bastion", true, true}, {"Helios", true, true}};
constexpr FOption Helmets[] = {
    {"Sentinel", true, true}, {"Talon", true, true}, {"Cipher", true, true}, {"Apex", true, true}};
constexpr FOption Accents[] = {
    {"Cyan", true, false}, {"Orange", true, false}, {"White", true, false}, {"Violet", true, false}, {"Green", true, false}, {"Red", true, false}};
constexpr FOption Emblems[] = {
    {"None", true, false}, {"Chevron", true, true}, {"Nova", true, true}, {"Wings", true, true}, {"Custom", true, false}};
constexpr FOption Locations[] = {
    {"ChestLeft", true, false}, {"ChestRight", true, false}, {"Wrist", true, false}};
constexpr FSlotDefinition Catalog[SlotCount] = {
    {Chests, 4, 0}, {Helmets, 4, 0}, {Accents, 6, 0}, {Emblems, 5, 0}, {Locations, 3, 0}};
}

const FSlotDefinition& Definition(int Slot)
{
    return Catalog[Slot >= 0 && Slot < SlotCount ? Slot : Chest];
}

int OptionCount(int Slot)
{
    return Slot >= 0 && Slot < SlotCount ? Catalog[Slot].Count : 0;
}

const char* OptionId(int Slot, int Value)
{
    const FSlotDefinition& SlotDefinition = Definition(Slot);
    return Value >= 0 && Value < SlotDefinition.Count ? SlotDefinition.Options[Value].Id : SlotDefinition.Options[SlotDefinition.Default].Id;
}

bool HasBaseMesh(int Slot, int Value)
{
    const FSlotDefinition& SlotDefinition = Definition(Slot);
    return Value >= 0 && Value < SlotDefinition.Count && SlotDefinition.Options[Value].HasBaseMesh;
}

FPolicy DefaultPolicy()
{
    FPolicy Policy{};
    for (int Slot = 0; Slot < SlotCount; ++Slot)
    {
        Policy.Default[Slot] = Catalog[Slot].Default;
        for (int Value = 0; Value < Catalog[Slot].Count; ++Value)
            Policy.Active[Slot][Value] = Catalog[Slot].Options[Value].DefaultActive;
    }
    return Policy;
}

int Resolve(int Slot, int Value, const FPolicy& Policy)
{
    const FSlotDefinition& SlotDefinition = Definition(Slot);
    const int ConfiguredDefault = Policy.Default[Slot];
    if (ConfiguredDefault >= 0 && ConfiguredDefault < SlotDefinition.Count && Policy.Active[Slot][ConfiguredDefault])
    {
        if (Value >= 0 && Value < SlotDefinition.Count && Policy.Active[Slot][Value]) return Value;
        return ConfiguredDefault;
    }
    for (int Candidate = 0; Candidate < SlotDefinition.Count; ++Candidate)
        if (Policy.Active[Slot][Candidate]) return Candidate;
    return SlotDefinition.Default;
}

bool Normalize(FAppearance& Appearance, const FPolicy& Policy)
{
    bool Changed = false;
    for (int Slot = 0; Slot < SlotCount; ++Slot)
    {
        const int Resolved = Resolve(Slot, Appearance.Values[Slot], Policy);
        Changed |= Resolved != Appearance.Values[Slot];
        Appearance.Values[Slot] = Resolved;
    }
    if (Appearance.Logo < 0 || Appearance.Logo > LogoMask)
    {
        Appearance.Logo = DefaultLogo;
        Changed = true;
    }
    return Changed;
}

bool Decode(int Code, FAppearance& Appearance)
{
    if (Code < 0 || Code >= EncodedCount) return false;
    for (int Slot = 0; Slot < SlotCount; ++Slot)
    {
        Appearance.Values[Slot] = Code % OptionCount(Slot);
        Code /= OptionCount(Slot);
    }
    return true;
}

int Encode(const FAppearance& Appearance)
{
    int Code = 0;
    for (int Slot = SlotCount - 1; Slot >= 0; --Slot)
    {
        if (Appearance.Values[Slot] < 0 || Appearance.Values[Slot] >= OptionCount(Slot)) return -1;
        Code = Code * OptionCount(Slot) + Appearance.Values[Slot];
    }
    return Code;
}

bool MigrateLegacy(int LegacyCode, int LegacyLogo, FAppearance& Appearance)
{
    Appearance = FAppearance{};
    Appearance.Logo = LegacyLogo;
    return Decode(LegacyCode, Appearance);
}

bool IsTheaterCompatible(int Code)
{
    // ETF v3 stores the legacy mixed-radix suit code in uint16. Version 2
    // settings intentionally preserve that encoding, so Last.etf stays readable.
    return Code >= 0 && Code < EncodedCount;
}

FAppearance StableBotAppearance(uint32_t Seat, const FPolicy& Policy)
{
    FAppearance Appearance{};
    Decode(static_cast<int>((Seat * 73u) % EncodedCount), Appearance);
    Normalize(Appearance, Policy);
    return Appearance;
}
} // namespace EternumAppearance
