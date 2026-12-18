# Eternum development build • 13 December 2026

## Passed on this PC

- UE 5.9.0 Editor and Windows Development targets compiled. BuildCookRun staged a Windows package. The package and the updated editor module are both on E.
- Packaged offscreen rendering showed the numbered main menu, Nexus in Foundry and the practice HUD. The Foundry capture used disabled occlusion queries to reveal the full arena immediately after the camera switch.
- The local test added a ramp to the 621-object Nexus layout, wrote QA_roundtrip.etm, cleared the layout and reloaded it. It checked the added ID and transform, the five-point test limit and spawn validation. Logs are in Saved/Tests/Build/PackageQA.log.
- Standalone play with seven bots reached a five-point round end and returned to 0–0 with eight live pawns. See Saved/Tests/Build/QA2.log. The regular default is 50.
- Packaged loopback listen server and bot-filled matches showed score and alive-count changes on clients. Client PktLag settings were 0, 30, 60, 100 and 150 ms. The 100 ms run included PktLoss 2 and PktLagVariance 10. These settings are simulated impairments, not measured round trips. See Saved/Tests/20261213-032322-* and Peer*.log. Player counts briefly dropped during disconnects until replacement bots joined.
- One packaged listen server and seven separate game clients ran on loopback with bots disabled. All eight processes logged two teams of four, eight live pawns and a live match. See Saved/Tests/Eight-032536. The clients were idle. This verifies session capacity and replicated roster state.

## Limits

No human playtest, remote internet match, dedicated-server load test, frame-time certification, competitive balance assessment or end-to-end shot accuracy test was performed. The ray intersection automation test is included in source. Input responsiveness, audio mix, controller behavior, exact reproduction of a hosted custom layout and manual editing sequences need further verification.

Foundry is an early single-creator editor. The complete CTF acceptance sequence is outstanding. No CTF, Strongholds, extra objective modes, real-time collaboration, public sharing, visual scripting, terrain sculpting, skeletal armor rig or production animation set is included.

## Repeating tests

NetworkTest.ps1 starts a loopback host and one peer, waits for a live replicated roster and logs to Saved/Tests. Its parameters are Port, Lag and Loss. Each process exits on its own timer. For the packaged local persistence check launch Practice.cmd -EternumTest -TestSeconds=65. The test uses its own QA_roundtrip slot.

## December 17 combat and interface pass

- UE 5.9 editor tests Eternum.Combat.Sandbox and Eternum.Combat.HitGeometry passed. The sandbox checks one buffered pistol tap, rejection of too-early or stacked taps and semi-auto configuration.
- Windows development build tests are logged in Saved/Tests/Iris. Run the executable with -QuickPlay -NoBots -EternumTest -TestSeconds=15 plus either -FluxTrial or -RangeTrial for repeatable local checks. These write the QA_roundtrip slot.
- FluxTrial simulated Space, held V, aimed at a clear floor and released. The initial package landed within 0.1 cm horizontally in this one case. RangeTrial checked three rifle bursts, a shield break, head elimination and reload. ViewTrial fired two pistol shots and reported 10 rounds left.
- The 40-second local 4v4 check with seven bots logged eliminations for both teams and respawns. Tactical behavior and responsiveness still need human playtesting. This pass did not repeat multiplayer latency tests.
- Launch with -MenuTrial to capture a menu frame or -QuickPlay -ViewTrial for first-person views. Each exits automatically. These are development-only test modes.
