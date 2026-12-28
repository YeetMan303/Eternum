# ETERNUM   /   NEXUS

Unreal Engine 5.9.0 • Win64 development build

Double-click **Play Eternum.cmd**. It prefers Releases/Windows/Eternum.exe and falls back to the UE 5.9 installation. The menu accepts number keys. Press 1 for practice, 2 for Foundry, 3 to host Nexus or 4 to host Foundry slot 1. Press 5 for Armory, 6 for Theater, or 7 for Settings. Select a row with the mouse, arrow keys or D-pad, then click or use Enter or controller A. Practice.cmd and Foundry.cmd bypass the menu.

## Armory

Warrior is the standard suit for both teams and bots. Its body and helmet have independent slots, each with one active choice. Choose a knee accent color and place a mark on the left chest, right chest or wrist. L opens the 5 by 5 logo grid. Click cells or move with the arrows and toggle with Space. R clears the grid. Press Enter to return, then Enter to save your full style. Escape discards the panel changes. Q and E rotate the preview, Space zooms and T previews the other team. Preview team does not change team assignment. Style and settings are stored locally in GameUserSettings.ini and appearance is sent to the match server on spawn.

## Settings and menus

Choose 7 on the main menu. Settings covers resolution, display mode, VSync, frame rate cap, five volumes, field of view, mouse and controller sensitivity, dead zones, aim acceleration, inverted look, and key and controller bindings. Changes take effect on Apply. Cancel or Back discards them, and Back asks first. Master and Effects volume affect sound today. Music, Dialogue and Interface are shown as Coming soon because the game has no such audio yet; their saved values are kept. Settings are stored in GameUserSettings.ini; values saved by earlier builds are carried over.
## Theater

Practice matches record locally in Saved/Theater/Last.etf under the running build. The newest recording replaces the previous one and holds up to 9,000 samples at roughly ten per second. Return to the menu with Escape and choose 6. Space pauses or resumes, Left and Right seek five seconds, Tab cycles players and C switches between chase and eye cameras. Escape returns to the menu. Theater reconstructs positions, animation, appearance, weapon states and scores. Audio, full projectile paths and the original first-person weapon view are omitted. LAN matches are not recorded.

## Weapon slots

1 and 2 select the two equipped weapons. F, the mouse wheel or gamepad Y toggles them. E collects a pickup into the selected slot. Weapons already owned supply ammunition. Swapping during reload cancels it and a three-round burst completes before a requested change.

For a LAN test use identical builds on each PC. The host chooses 3 or 4. Other players run Join.cmd and enter the host's IPv4 address. UDP port 7777 must be reachable. Server.cmd runs a headless session using the editor executable. Add -NoBots to leave vacant slots open. Add -ShowSpawns on the host to visualize scores. There is no matchmaking service or account authentication.

## Ground pound and burst rifle

Jump with Space. While rising, hold melee (V or right stick click) and aim down at clear ground. Release when the charge fills to dive at the marker. Direct contact eliminates an enemy through overshield. Nearby damage falls off with range and respects cover. Q cancels during targeting. A quick tap performs melee. The alternate hold binding is Z. The hover is limited and the maximum target distance is 13.5 m.

The starting rifle fires a three-round burst. Two complete bursts leave 25 shield. On the next burst, land the last round on the head for an elimination. The rifle counter tracks magazine ammo. Watch the reticle for hit and break feedback.

## Team Slayer

Red and blue each have four slots. The default round lasts 12 minutes or 50 eliminations. Vacancies are filled with simulated players. Replacements join the smaller human team. A match runs countdown, play, then 10 seconds of results before an automatic rematch; Backspace or gamepad X on the results screen leaves to the menu, and a host who leaves ends the match for everyone. Level scores at time are a draw. Match rules have editor tests under Eternum.Match. The arena contains a raised bridge, an underpass, sloped access to the catwalk, and a lower reactor lane.

| Input | Action |
| --- | --- |
| WASD, mouse | Move and look |
| Shift, Ctrl | Sprint, crouch or slide |
| Space, Space in air | Jump, attempt clamber |
| Q, Z, C | Boost, alternate ground pound, charge |
| Left and right mouse | Fire and zoom |
| R, F, E, I | Reload, swap, collect, inspect |
| G, T, V | Frag, sticky, melee |
| Tab, F3 | Scoreboard, telemetry |
| F2, Esc | Edit, menu in standalone play |

## Foundry

Start with Nexus or press N for an empty canvas. The first item for an empty map should be a floor. Place a light above it. The free camera faces the placement direction. A new part appears 7 metres ahead, rounded to the current grid. A player start is a capsule centre. Place it about 110 cm above a floor with at least 100 cm of overhead clearance. Use at least four separate starts of each color.

| Input | Action |
| --- | --- |
| WASD, Q/E, mouse | Fly, descend or rise, look |
| Shift or Ctrl | Fast or precision flight |
| Wheel, right click | Cycle library, place |
| Left click | Select under reticle |
| 1, 2, 3 | Move, rotate, scale |
| Up/down, right/left, Page Up/Down | Adjust X, Y, Z |
| Space | Cycle increment |
| C, B | Color, collision |
| J, Delete | Duplicate, remove |
| Z, Y | Undo, redo |
| Brackets | Change pad cooldown or light output |
| Comma, period | Change score limit |
| Tab, F5, F9 | Cycle nine slots, save, load |
| F8 | Restore 90-second autosave |
| F1, N | Original Nexus, empty canvas |
| F6, F2 | Validate and play, return to editing |

Layouts are ETM1 text files in Saved/Foundry under the active game directory. Packaged and editor saves are separate. A .bak preserves the previous save. Each layout references a version-specific Nexus base or empty canvas. The editor supports 256 edit records and a 28,000 character transfer limit. Host slot 1 from the same game in which you created the map. Check the slot in playtest before hosting.

## Development

The game starts in /Engine/Maps/Entry. Nexus geometry is generated during play. Source/Eternum contains the gameplay module. Config/DefaultGame.ini holds mode defaults. FluxMovement.h declares movement options under [/Script/Eternum.FluxMovement]. Sensitivities, dead zones and FieldOfView come from the in-game Settings screen, which overrides [/Script/Eternum.Vanguard] for the local player. The combat section [Eternum.Weapon0] through [Eternum.Weapon10] accepts Damage, Capacity, Stock, Cycle, Reload and Range.

Run the editor automation test Eternum.Combat.HitGeometry to check ray geometry. Run Practice.cmd -EternumTest for a local save/load and match smoke test. It writes QA_roundtrip.etm and logs team counts and scoring in Saved/Logs. These checks do not certify hit registration.

## Scope

Development prototype with procedural geometry, custom helmet and optic, and Epic Lyra sample character, animation and weapon assets. Weapon variants share three mesh families. The supported mode is Team Slayer. The editor supports local construction and host-loaded variants. Advanced objectives, collaborative editing, node graphs, publishing, full asset libraries, custom bot navigation, cinematic animation, production audio and competitive certification remain open.



See [the agent handoff](Docs/HANDOFF.md) for setup, code ownership, current scope and the original briefs.
