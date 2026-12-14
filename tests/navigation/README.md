# Walker recovery verification

## Final walker recovery

Run `python tests/navigation/offline.py` for 42 scenarios at eight simulation rates. Run `python tests/updates/test_round_recovery.py` for timing and movement boundaries. The offline fixture checks parity across Windows and both Android ABIs. It simulates actors in memory and observes the timeout request. Actual deaths, wave advancement and network replication require gameplay trials.

The solo player or validated co-op host can shorten the native AI countdown to one tick. Only one recognized walker may remain in the world census throughout observation. It must be intact, isolated from every player and pursuing a stable target or trying to approach a barrier with an exhausted route. No map names or spawn coordinates are used. A guest cannot request a timeout.

Normal recovery requires 18 seconds of stationary evidence with a decreasing countdown. Some replans restart that countdown. After at least two restarts, a second check allows 45 seconds of accumulated countdown activity around the same fixed position. A restart adds no time. A frozen timer, missing observation, change of target, significant displacement or loss of eligibility breaks the proof. A pending steering request or short path rebuild delays expiry.

### Controlled Windows gameplay test

An instrumented Windows client ran solo at 90 simulated FPS. The test held one pursuing walker in place, restarted its countdown whenever it fell below 19.5 seconds and expired the other spawns to isolate it. The recovery code requested a one-tick native timeout while the remaining countdown was still above 21 seconds in each run. The same actor ID was observed at isolation and recovery. The engine advanced the wave on all five maps.

| Map | Wave 2 at simulation time |
| --- | ---: |
| Nacht der Untoten | 92.92 s |
| Verrückt | 90.00 s |
| Shi No Numa | 78.99 s |
| Der Riese | 84.18 s |
| One Window | 85.04 s |

These are elapsed times from the start of the simulation. The observation window begins only after the last walker is isolated. The test forces the obstruction and timer resets. It does not measure naturally occurring stalls or verify live co-op replication. Both Android packages compiled with the checked policy. Device gameplay remains unverified.

## Previous solo recovery after v0.3.11

The original 32 scenarios ran at 30, 60, 90, 120, 165, 180, 240 and 360 simulated FPS. The Android command below runs the same suite separately for each ABI. The archived trace checks in `verify_trace.py` do not simulate a game.

A healthy, isolated walker that has exhausted its route close to a barricade may request a short alternate approach after three seconds. A distant pursuit also allows two temporary detours. If the last eligible solo actor remains stranded after both attempts, the game can process its own timeout early. This requires at least 12 seconds of continuous stall evidence, a matching native countdown and distance from the player. A timer reset restarts that observation period. No recovery code moves a character directly or edits collision, health or the wave counter. Network sessions retain the host's existing barrier detour.

Instrumented Windows solo trials at 180 FPS used a stationary invulnerable test player and scripted inputs with most rendering skipped. Both runs reached wave 2 without the timeout shortcut.

| Map | Observed recovery | Wave 2 in simulation time |
| --- | --- | --- |
| Nacht der Untoten | A window stall that had timed out in v0.3.11 cleared. The walker changed targets at full health and subsequently took damage from 80 to 60, 35, 10 and 0. | 120.49 s |
| Verrückt | Two walkers at the same obstruction took separate detours. Both changed targets, took damage and died. | 147.22 s |

In a separate Nacht trial at 240 simulated FPS, a distant walker returned to the same corner after both detours. To test the last-actor condition, the test harness expired the other three actors at 90.05 seconds. The candidate then triggered the isolated walker's native timeout at approximately 97.1 seconds, with 15.74 seconds left on its countdown. Wave 2 started at 101.15 seconds. This was a controlled isolation test. The client never expires the other actors to create this condition.

These checks confirm damage after recovery on the sampled routes. They cannot establish whether every apparent shot intersects an exposed hitbox during a stall. Mobile gameplay, later waves and live co-op require independent playtesting.

## Archived Windows trials

The saved results below came from instrumented Windows test runs completed before the security hold. These were deterministic offline runs at spawn with a stationary invulnerable test player. Most rendering was skipped. Durations use simulation time.

| Map | Target simulation rate | Detours | Native stall timer elapsed at request | Result |
| --- | --- | --- | --- | --- |
| Nacht der Untoten | 180 | 2 | 3.39 s, 2.33 s | Both advanced and switched targets |
| Verrückt | 180 | 2 | 3.51 s, 2.56 s | Both advanced and switched targets |
| Shi No Numa | 90 | 0 | — | No qualifying wall stall in the sampled interval |
| Der Riese | 180 | 1 | 2.27 s | Advanced and switched targets |

All five reached at least 250 units from the obstruction within 3.61 seconds of the request and had unchanged health at the end of observation. On three routes the unmodified game had reached its native timeout. One separate near-window timeout on Nacht and one on Der Riese remain. The engine rejected close-range steering in a separate experiment. No global timer was reduced.

The intervention uses a temporary steering target for intact walkers trying to follow a path toward a fixed barrier. It excludes player targets, nearby players, nearby AI, wounded actors, interactions and the immediate barrier area. It writes no positions, hit points or bleed-out timers. A temporary waypoint is not guaranteed to clear arbitrary geometry.

In a separate forced co-op test two loopback clients recorded the same native waypoint for the same actor, within 1 ms of simulation time. Peer flags were checked separately. Full automatic co-op recovery, live player trains, crawler scenarios and Android gameplay still need playtesting. The three source integrations passed Clang syntax checks during this initial investigation. The saved regression checks in verify_trace.py read existing traces only.

The included fixtures retain the numeric start, detour, movement and final rows used by the assertions. Unused columns have been zeroed. These small fixtures reproduce the checks on the archived runs. New movement behavior still needs new gameplay trials.

## Android v0.3.6

Both signed packages use versionName `0.3.6` and versionCode `5`. The ARM64 build was installed over the earlier release on an Oppo Find X3 Lite 5G without removing the app. Package checks covered certificate continuity, ABI, SDK level, unchanged importer bytecode, absence of bundled game files and source parity with the Windows navigation block.

The same handset ran 50 isolated steering checks per ABI at simulated 30, 60, 90, 120 and 165 FPS. Fixtures cover solo, host, guest, injury, nearby player, nearby window, pursuit, no requested movement, normal movement and a crowd. The test captures the outgoing game command using a stub. It does not open a lobby or establish a real connection. A separate interaction regression test passed eight checks per ABI using native build objects.

To repeat the steering checks, use a test phone with both ARM ABIs and authorized USB debugging. Put the two release APKs together in a local directory. From the repository root run the following command, replacing the example paths.

~~~sh
python tests/navigation/android.py --apks /path/to/apks --clang /path/to/ndk/clang --adb /path/to/adb --serial DEVICE
~~~

This test compiles a standalone fixture from the audited, hash-pinned source in each APK. It copies only the test programs into a temporary device directory and removes them afterwards. It does not install an application or read a profile.
