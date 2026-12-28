#pragma once

#include <cstdint>

// Plain C++ appearance serialization. This header intentionally has no Unreal
// types so it can be compiled and tested outside the Unreal build.
namespace EternumAppearance
{
enum ESlot : int
{
    Chest,
    Helmet,
    Accent,
    Emblem,
    Location,
    SlotCount
};

constexpr int SaveVersion = 2;
constexpr int LogoMask = 0x1ffffff;
constexpr int DefaultLogo = 14433774;
constexpr int MaxOptions = 6;
constexpr int EncodedCount = 4 * 4 * 6 * 5 * 3;

struct FOption
{
    const char* Id;
    bool DefaultActive;
    bool HasBaseMesh;
};

struct FSlotDefinition
{
    const FOption* Options;
    int Count;
    int Default;
};

struct FAppearance
{
    int Values[SlotCount] = {};
    int Logo = DefaultLogo;
};

struct FPolicy
{
    bool Active[SlotCount][MaxOptions] = {};
    int Default[SlotCount] = {};
};

const FSlotDefinition& Definition(int Slot);
int OptionCount(int Slot);
const char* OptionId(int Slot, int Value);
bool HasBaseMesh(int Slot, int Value);
FPolicy DefaultPolicy();
int Resolve(int Slot, int Value, const FPolicy& Policy);
bool Normalize(FAppearance& Appearance, const FPolicy& Policy);
bool Decode(int Code, FAppearance& Appearance);
int Encode(const FAppearance& Appearance);
bool MigrateLegacy(int LegacyCode, int LegacyLogo, FAppearance& Appearance);
bool IsTheaterCompatible(int Code);
FAppearance StableBotAppearance(uint32_t Seat, const FPolicy& Policy);
} // namespace EternumAppearance
