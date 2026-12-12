# Community Hub data sources

Windows v0.3.5 and iOS game data v1.5.0 · 12 December 2026 · Paris time

The community service returned waiting-room data. The strongest source for player stats was a local game save. The site at 127.0.0.1:4387 still uses fictional data. Its API reported demo mode, 28 distinct demo player names and 118 sessions, comprising 112 finished, three playing and three waiting.

The private captures and raw logs stay on the test machine. This repository includes only the sanitized observations and field inventory.

## What we actually received

The installed launcher returned its verified status, which requires a successful signed-in public search. The diagnostic client used the same search and reported the result count. It recorded whether specific fields were populated without retaining player names or network addresses.

| Query time | Result |
| --- | --- |
| 21:52:42 | Installed PC client verified. This check exposes status only. |
| 21:53:15 and 21:56:48 | Successful replies with zero rows. |
| 21:56:54 | One Nacht der Untoten room, displayed as 2/4. The session ID was present and the owner ID was zero. |
| 21:57:08 | Same displayed map and occupancy after the test host left. We did not retain the session ID for comparison. |
| 21:58:02, 22:02:25 and 22:05:17 | Successful replies with zero rows. |

The approved PC test host requested Der Riese, registered a public room in manual mode and left. The observed name did not match the test host, and the map differed. The test establishes that a nonempty result was returned. It does not show that the observer saw our own listing. No Internet match was started. Two initial diagnostic runs without a validated profile are excluded. Search durations in the JSON include startup and login.

The earlier test log records 20 successful searches across six runs, including two maps in one response and all four maps across controlled PC and Oppo trials. The raw logs from those older trials were unavailable for a fresh replay. We have no proof of completeness or of four simultaneous lobbies in a single live response.

### Waiting-room fields

The [client parser](../../src/windows/community.h) works with 352-byte decoded rows. This size describes an internal game record, not a network packet. [The search](../../src/windows/public_flow.inc) uses the normal signed-in game service, requests a page of up to 50 entries and refreshes the browser every 20 seconds.

| Field | How to use it |
| --- | --- |
| Map, occupied slots | Show the map and reported occupancy. The latest nonempty result was Nacht with two occupied slots. |
| Capacity | Displayed as four in the test. The parser defaults to four if the raw limit is outside 2–4. This run did not independently verify the raw limit. |
| Host label | Up to 32 bytes. May be missing, sanitized or replaced with a fallback. It cannot prove account ownership. |
| Session identifier | Present in the observed row. Useful for temporary matching inside the client. Keep it private. |
| Owner identifier | Empty in the observed row. Unsuitable as a universal player key. |
| Discovery mode | The client selects public, joinable rooms, excluding full, hidden, private and unrecognized records. |

An empty reply means no matching rows were returned to this client at that moment. It does not measure total players online. A missing room could have filled, closed, expired or started. The search did not provide a roster of all players, current rounds, results, game duration, historical sessions or a global account directory.

## Local game data

**Completed games.** A solo run and a two-client loopback game each reached the game-over screen. Both co-op clients displayed the same two player labels, round 1, 500 points per player, zero kills and zero headshots. This verifies the displayed fields. Nonzero scoring and an automated end-of-match exporter still require validation. These are local solo, host and guest captures.

**Live play.** The diagnostic run observed health, available points, elapsed simulation time, and gameplay and game-over phases. The existing game integration also tracks mode, map, peer presence, movement and ping when available. Available points can decrease after an interaction. They are distinct from accumulated score. The earlier repair and revive tests demonstrate observable events. Event attribution, disconnects, host migration and final results need separate handling.

**Local saves.** The older PC test profile had a valid version 1.8.0 save with an Adler-32 checksum. The current Recompiled PC profile loaded a separate valid save with zero unlocked achievements and no matching named progress counters in the tested slot. Neither result describes the Oppo account. No saves were modified or uploaded.

| Older PC test save | Zombies killed | Wave reached | Headless-zombie counter |
| --- | ---: | ---: | ---: |
| Nacht der Untoten | 12 | 3 | 3 |
| Verrückt | 13 | 2 | 8 |
| Shi No Numa | 374 | 19 | 195 |
| Der Riese | 51 | 5 | 42 |
| Global counters | 450 | — | 248 |

The four map values independently sum to both global counters. Wave reached is the recorded value. Treat it as provisional until repeated runs establish how it updates. The headless-zombie counter may differ from game-over headshots. Do not equate the two without a controlled comparison.

The same save recorded 60,010 points earned, 36,850 spent, 30 waves survived, 2,649 shots fired, 34 dogs killed, 11 barricade repairs, 110 repair points, nine mystery box uses and three perks used. The unlock list matched 19 of the 106 entries in the local achievement catalog, worth 17,900 achievement points. These are test-profile figures, including test activity, with no server validation.

**Inventory.** The [CSV](field-inventory.csv) includes 72 distinct keys from 330 values across 112 groups, with 50 directly observed labels, 19 candidate names matched against game strings by hash, and three unresolved keys. The [JSON](observations.json) contains the sanitized evidence. Several groups repeat per-session data. Other groups have no confirmed category. Never sum all groups together or treat each group as a match. Missing fields are unknown and some negative values appear to be sentinels. An intact checksum does not authenticate a score.

**Original Online leaderboard.** The in-game selector separates local single-player rankings from an external website. The four local boards had columns but no rows in the older test profile. The production stats URL in the game was [callofduty.com/mp_zombie_stats](https://callofduty.com/mp_zombie_stats). A direct HTTPS request returned HTTP 301 to the Call of Duty homepage. The game contains stats upload and auto-upload code. No manual upload was requested, and no working community stats reader or documented public statistics API was found.

## Implications for the website

| Feature | Data path |
| --- | --- |
| Public waiting rooms | A signed-in game client can report observed rooms and last-seen times. Ask the service operator for a supported feed before running a shared poller. |
| Player search and profiles | Opt-in hub profiles with a hub ID and device linking. A nickname alone should never merge PC and Android records. |
| Live matches | Participating hosts report start, map, mode, round, occupancy, elapsed time and periodic heartbeats. Expired sessions become unknown or abandoned. |
| Match history | Record future match IDs, start and end times and player results. Save totals cannot reconstruct a complete timeline. |
| Rankings | Separate solo and co-op, map and difficulty. Keep imported saves and self-reported runs distinct from corroborated results. Exclude developer-assisted runs. |

Keep profile data, credentials, raw saves and networking identifiers on the device. Share only agreed fields through an authenticated reporting service. No website integration, VPS change or release was made during this audit. Android stats extraction was not tested in this pass.
