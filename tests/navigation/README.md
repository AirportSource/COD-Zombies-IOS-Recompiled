# Walker recovery verification

The saved results below came from instrumented Windows test runs completed before the security hold. These were deterministic offline runs at spawn with a stationary invulnerable test player. Most rendering was skipped. Durations use simulation time.

| Map | Target simulation rate | Detours | Native stall timer elapsed at request | Result |
| --- | --- | --- | --- | --- |
| Nacht der Untoten | 180 | 2 | 3.39 s, 2.33 s | Both advanced and switched targets |
| Verrückt | 180 | 2 | 3.51 s, 2.56 s | Both advanced and switched targets |
| Shi No Numa | 90 | 0 | — | No qualifying wall stall in the sampled interval |
| Der Riese | 180 | 1 | 2.27 s | Advanced and switched targets |

All five reached at least 250 units from the obstruction within 3.61 seconds of the request and had unchanged health at the end of observation. On three routes the unmodified game had reached its native timeout. One separate near-window timeout on Nacht and one on Der Riese remain. The engine rejected close-range steering in a separate experiment. No global timer was reduced.

The intervention uses a temporary steering target for intact walkers trying to follow a path toward a fixed barrier. It excludes player targets, nearby players, nearby AI, wounded actors, interactions and the immediate barrier area. It writes no positions, hit points or bleed-out timers. A temporary waypoint is not guaranteed to clear arbitrary geometry.

In a separate forced co-op test two loopback clients recorded the same native waypoint for the same actor, within 1 ms of simulation time. Peer flags were checked separately. Full automatic co-op recovery, live player trains, crawler scenarios and Android gameplay still need playtesting. The three source integrations passed Clang syntax checks. No new game build was installed, packaged or published. The saved regression checks in verify_trace.py read existing traces only.

The included fixtures retain the numeric start, detour, movement and final rows used by the assertions. Unused columns have been zeroed. These small fixtures reproduce the checks on the archived runs. New movement behavior still needs new gameplay trials.
