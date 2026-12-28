# ETERNUM agent handoff

ETERNUM is an original 4v4 arena FPS prototype built in Unreal Engine 5.9 for Windows. Read README.md and TESTS.md first. Game-Brief.txt and Foundry-Brief.txt capture the original ambitions. Treat them as design input and verify implementation against the source. Preserve the existing original character and arena direction.

## Integrated systems

The character-appearance, combat-core, team-slayer and ui-framework branches are integrated. See Character.md for the Warrior default, helmet slot, rig fitting and tests. Run Automation RunTests Eternum in Unreal after changing the shared pawn or match lifecycle.

## Open and build

Install Git LFS before cloning and run git lfs pull if assets did not download. Install Unreal Engine 5.9 and a supported Windows C++ toolchain. Open Eternum.uproject or build the EternumEditor target. The launcher scripts assume the default Engine path, and Package.cmd uses an E-drive archive path. Adjust those paths on another machine. Installed Unreal binaries, cooked builds, caches, session logs and personal saves stay out of source control.

## Where to work

- Match.cpp and Nexus.cpp implement Team Slayer and the generated arena. Pilot.cpp contains input and bot behavior.
- FluxCombat implements hit validation, inventory, weapon tuning and replication. FluxMovement implements movement and ground pound. Vanguard.cpp and Visor.cpp handle view motion and HUD.
- Foundry.cpp and FoundryHUD.cpp handle editing, validation and layout persistence. Locker.cpp and Armor.cpp handle customization. Preferences.cpp and Theater.cpp handle settings and local practice replay.
- Content contains Unreal assets. Build contains Blender sources, FBX and import scripts. Some import scripts refer to a local Lyra installation. Existing cooked-ready assets are checked in through LFS.
- Art/References contains character concept sheets. Final meshes, rigging and Unreal integration for those sheets are future work. Some meshes, textures and animations in Content come from Epic's Lyra sample and retain their upstream terms.

## Current state and priorities

The Windows range test passed nine confirmed hits, shield break, headshot elimination and reload. Earlier smoke tests covered slot switching, direct ground pound, local replay, bots and Foundry save/load. Visually verify the newest reticle and playtest movement and controller tuning. Review TESTS.md for test flags and caveats.

Prioritize stronger combat feedback, controller feel, original character models, arena art, and repeatable multiplayer tests. Then add objective modes and deepen Foundry. Keep save compatibility and server authority in mind. Browser play is a future Pixel Streaming deployment. Theater currently replays local match snapshots and omits audio and complete projectile playback.
