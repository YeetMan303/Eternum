# Character gate A: persistent appearance

## Warrior assembly

The default player, bot, Armory preview and Theater pawn all use AVanguard. Warrior.cpp loads 27 skeletal pieces from Content/Characters/ArmoredWarrior. Part 0 drives the visible assembly and part 1 is the independent helmet. Keep the hidden Manny component ticking for animation and weapon sockets. First-person sleeves and weapon tracks remain separate. The imported rig is about 100 cm tall and has a different bind pose. The animation callback maps joints by name and fits the limb axes to the driver. M_Warrior remaps the original red panels to blue for the blue team and the accent appears on knee pieces.

Only Warrior ships in each equipment slot. To exercise the old Talon helmet for development, use Helmet.Active=0,1 in DefaultGame.ini and restart. A new skinned helmet must use the Warrior skeleton and bind pose. Add its asset mapping in AssembleWarrior and a corresponding catalog entry before activating it. Preserve the existing encoding for old recordings.

Run Automation RunTests Eternum.Character in the Unreal editor. WarriorAnimation creates a pawn, changes helmets and teams, checks all 27 parts, and samples 37 body animation entries at two times each. Check deformation, emblems and grips visually whenever changing assets.

## Scope

Appearance is now server-owned on `ARoster`, rather than only on the disposable `AVanguard` pawn. `AppearanceCode`, `AppearanceLogo`, and `AppearanceReady` replicate with the roster and are applied to every new pawn on the server. That preserves validated human and bot selections through death, respawn, and round reset. Bot appearance is derived once from the persistent roster player ID, giving each bot seat a stable selection for its lifetime.

The catalog is defined once in `Source/Eternum/Appearance.cpp`. The shipped configuration restricts armor and helmet choices to Warrior.

## Catalog configuration

The shipped `Config/DefaultGame.ini` contains this explicit configuration.

```ini
[Eternum.Appearance.Catalog]
Chest.Active=0
Chest.Default=0
Helmet.Active=0
Helmet.Default=0
Accent.Active=0,1,2,3,4,5
Accent.Default=0
Emblem.Active=0,1,2,3,4
Emblem.Default=0
Location.Active=0,1,2
Location.Default=0
```

Each `.Active` value is a comma-separated list of catalog indices. The Armory picker cycles only those active values, its labels/counts read this same catalog, and saving normalizes any stale selection before it reaches `GameUserSettings.ini`. If a saved or requested value is inactive, out of range, or its configured default is inactive, the first active option is used. Loading and server validation write a warning to `LogTemp` when they replace an invalid or retired selection.

## Save format and migration

`GameUserSettings.ini` now uses this versioned section:

```ini
[Eternum.Appearance]
Version=2
Chest=0
Helmet=0
Accent=0
Emblem=0
Location=0
Logo=14433774
```

On first load, version 2 migrates `Eternum.Armory.Style` and `Eternum.Armory.Logo`. The existing mixed-radix code remains `4 * 4 * 6 * 5 * 3 = 1440` combinations, so old encoded values decode without a remap. Invalid legacy style values use catalog defaults and emit a warning. Saves with a version newer than 2 are rejected with a warning and are not overwritten.

## Theater compatibility

**ETF compatibility is retained.** `Last.etf` remains ETF v3, and its `uint16 Suit` field keeps the existing `0..1439` mixed-radix encoding. `Theater.cpp` now uses `EternumAppearance::IsTheaterCompatible`, which intentionally enforces the same bound. Existing recordings therefore remain readable without a file-format version change.

## Verification status

- Added Unreal automation tests: `Eternum.Character.Encoding`, `.Migration`, `.ConfigMigration`, `.RetiredFallback`, `.RosterPersistence`, `.BotSeats`, `.TheaterCompatibility`, and `.TheaterFixture`. The fixture test serializes a legacy ETF v3 record and loads it through the real Theater reader.
- `Appearance.h` and `Appearance.cpp` use no UObject types and can be compiled with a standalone test main.
