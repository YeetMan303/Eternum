# Character gate A: persistent appearance

> **Status: uncompiled against UE 5.9.** This code-only milestone has not been built, run in Unreal, or verified in multiplayer.

## Scope

Appearance is now server-owned on `ARoster`, rather than only on the disposable `AVanguard` pawn. `AppearanceCode`, `AppearanceLogo`, and `AppearanceReady` replicate with the roster and are applied to every new pawn on the server. That preserves validated human and bot selections through death, respawn, and round reset. Bot appearance is derived once from the persistent roster player ID, giving each bot seat a stable selection for its lifetime.

The catalog is defined once in `Source/Eternum/Appearance.cpp`. It currently exposes all existing chest, helmet, accent, emblem, and location options as active. No supplied armor or helmet has been identified yet, so the default catalog intentionally does not retire today's options.

## Catalog configuration

The shipped `Config/DefaultGame.ini` contains this explicit configuration. It keeps every current option active because the owner has not yet identified the supplied armor and helmet:

```ini
[Eternum.Appearance.Catalog]
Chest.Active=0,1,2,3
Chest.Default=0
Helmet.Active=0,1,2,3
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
- **Uncompiled against UE 5.9:** UE 5.9 is unavailable on this machine. `vswhere.exe` and `cl.exe` were also unavailable when this branch was prepared, so the requested standalone MSVC check could not run.
- Runtime, replication, respawn, rematch, asset, Armory preview, and Theater playback behavior remain unverified.
