# BO Zombies to One Window • Import guide

**Scope**  Windows x64, One Window, solo, Online and LAN build. The source is the player's iOS Black Ops Zombies 1.3.5 high-resolution archive. The target is the player's WaW Zombies 1.5.0 archive and the previously tested Mule Kick host.

## Build 9 · Community Online

Run the matching Windows build on every seat. Online uses the existing Windows client's encrypted sign-in and community Quick Game service. Only an explicit Online Profile edit can write the saved sign-in. Arsenal reads the regular Windows login until you save a separate encrypted Arsenal profile. An explicit edit stores the newest verified save in one atomic update so an older rotating slot cannot take priority after restarting. Arsenal keeps its own settings file and does not start the Community Hub reporter.

The game loads One Window in its existing internal level slot. During public registration the client advertises a separate map identifier derived from the Arsenal protocol version and the catalog digest. The browser admits only open public rows with that identifier. A selected room is rechecked by session, owner, host name and map before handoff. Only that local copy is translated back to the internal level. Joining cannot fall back to hosting. The identifier separates compatible clients in the browser and does not authenticate a peer.

Run `check_browser.py` after building to check both the stock and Arsenal parsers against synthetic listings. Live tests are separate from rebuilding. The local tests do not require a community profile or publish rooms.

### Test scope

The community service accepted the existing PC test sign-in and returned a successful empty search. A dry host run verified both map fields before publication. An unavailable selection returned to the browser without creating a replacement room. The local matchmaking emulator accepted two disposable accounts and registered the host. Its first response lacked the public map fields. A lab-only test supplied missing information from the host and reached the join attempt, which timed out. This does not establish two-player Online connectivity on the community service. The Windows package contains no test-server fallback or generated listings.

## Build 8 · LAN co-op

The play tab uses the native One Window lobby. The Windows build has its own discovery signature, an archive fingerprint, a separate room protocol version and independent settings. A room advertises only on the local network and accepts compatible peers until the host starts. The host runs the local transport. Each player loads their own matching game files.

The native game carries player movement, inventory changes, combat and round progression. Both alternate modes send an equip event before restoring their local ammo pair. Remote audio uses the emitting player's equipped item, so a teammate firing during a reload does not cancel the listener's reload. The selector remains available in this sandbox. Developer tools and test points stay exclusive to solo.

The LAN test harness runs multiple game processes over loopback with separate logs. Run `pair.py ui4 3000 33 47 15 25` after a lab build to exercise tab selection, host and join, readiness, launch, both alternate modes, movement and per-player sound. Use `pair.py finalPair 2300 -1 -1` for a two-process smoke test of the production executable. These LAN tests stay on this PC.

## Reproduce this build

Close Arsenal before replacing its files. From the project root in PowerShell, run the following command to repeat the full import and test suite.

```powershell
& .\work\mod-compat-0313\ios135\arsenal9\rebuild.ps1 -AllTests
```

Omit `-AllTests` for conversion, packaging, compilation and a startup smoke test only. The full run regenerates Inventory.csv and runs the secondary mode checks. The fast run leaves the last complete test report in place.

The scripts depend on the existing local Python environment in `work/mod-compat-0313/py315`, bozkit, Dade, LLVM, Windows SDK, the original WaW reference data, the offline Mule Kick host and its generated files. Run on this workstation. The game executable needs only its sibling `data` directory and `session.dll`. Keep local game resources and converted bundles out of public releases.

## Build 7 · First-person sound

Place the supplied `weapon_sounds_index.json` beside `all_weapon_sound_files` under `Desktop/bo1_weapon_sounds`. To choose another location, pass the parent folder to `audio_bank.py`. The original mobile archive is also required for rebuilding.

1. Run `pack.py` and `config.py`. The imported controllers emit nine dedicated sound markers. Two sets of start and end markers cover segmented reloads at both speeds. Four more markers cover partial and empty reloads and the last marks the draw animation. Place sound before any delayed inventory transfer. The original sound records remain intact.
2. Run `audio_bank.py`. Match each catalog entry by its PC reference ID, apply the upgrade overrides and resolve the two secondary IDs separately. Use the mobile archive for V-R11, Lazarus and the Black Ops Wunderwaffe. Scale event positions to each animation duration and mix variants at 48 kHz. Write the local coverage report, resource and C lookup table together.
3. Compile `runner.py lab build`, then run `audio_tests.py`. The private test client captures stereo PCM before device output. The tests exercise actual animation events, inventory changes, both secondary modes, sustained fire and empty clicks.
4. Compile `runner.py build run final 410 640x360`, then run `check_audio.py`. Check the embedded bank, original sound records, event counts and signal alignment. Regenerate the listening reel and inventory in the playable directory.

These cues cover first-person items in the solo selector. Unused equipment, third-person aliases, environmental effects and projectile impacts are outside the replacement bank. The build shares generic draw sounds where needed and uses a finite stop tail for the Death Machine. It does not require the desktop database at runtime.

## Build 6 · Trigger timing and motion

The solo controller records a cooldown per item using elapsed simulation time. Trigger release cancels the input state and leaves the cooldown in effect. Ammo changes confirm the shots. The three burst profiles use an extra 175 ms of recovery because the reference supplies the interval inside a burst only. Semi-auto requests rejected during a view transition can retry briefly while held. Confirmed shots stop retries.

The base HS10, Stakeout and SPAS-12 use individual insertion events in the opening pose and each repeat. The WaW reload graph checks the current load and remaining reserve before continuing. Its fast reload path uses the same data at double playback speed. The Olympia keeps its own two-round break action. Pack-a-Punch reloads keep their existing clips. The pump action uses the arm motion and the travel of moving bones in each item's exit animation. The base SPAS-12, Stakeout and China Lake take their target cycles from the complete mobile clips.

The crossbow calibration solves for a translation and a depth term using the front pin and rear notch. It affects both aiming variants only.

The Thundergun and Zeus Cannon use the supplied script notes. One reference unit is approximated as 16 mobile scene units. A native hit must pass the port's visibility and cone tests. The additional radius limit is 180 units. Distance below 480 uses the target's remaining health, below 900 applies 75 damage and below 1200 applies 15 damage. The native game processes each hit, score and death. Launch, dismemberment and knockdown physics remain unchanged. Narrow corners and close lateral targets may differ from the PC script.

Run `cycle_tests.py run` with the private lab binary available to replay rapid clicks at 60, 90 and 144 FPS, partial bursts, individual shell transfers, the upgraded reloads and the controlled pressure-wave lanes. The firing intervals include command processing and tick rounding. The diagnostics and synthetic target placements are compiled out of Arsenal.exe.

## Gameplay profiles

The supplied PC Zombies JSON and its Markdown companion describe the same reference. The generated file `pc_profiles.json` contains the numeric subset and input digest used by this version. To refresh it, run `import_stats.py` with a local path to the JSON after generating the catalog. The build needs no PC game install or original JSON at runtime.

- Map the base entries by exact ID and the upgrades through the catalog links. The 56 matches cover 29 base items and 27 upgrades. Retain the previous mobile behavior for V-R11 and Lazarus.
- Retarget the normal and perk animation states together. Scale each clip and its timed events to the new duration. Set partial and empty animations separately and rebuild the matching audio bank. The two secondary modes still use their parent rigs.
- Count burst rounds from changes in the live inventory. End a burst when its ammunition runs out or the selected item changes. The Death Machine uses elapsed game time for spin-up. The long automatic DG-2 action has a separate repeat guard.
- Preserve the existing effects of the launchers, Ray Gun and Wunderwaffe. Zero or placeholder damage in a PC script cannot express these effects. The local cone query approximates multiple pellets with one scaled hit per actor. The crossbow uses direct damage.
- Capacity is per local item. Mustang & Sally still uses one combined magazine. Tokyo & Rose retains its mobile aiming transition. Walking speed is relative to the normal local motion profile.
- `Inventory.csv` lists targets. The simulation samples input once a frame. Measured shot intervals and refill times include that overhead. `profile_tests.py` exercises the 58 entries, alternate inputs and matched combat checks. `check_profiles.py` verifies the recorded inventory, timing and health changes. These are local solo tests.

## Import gates

| Step | Action | Acceptance criterion |
|---|---|---|
| 1. Identify inputs | Verify the BO high-resolution archive and clean WaW main archive against the reference digests in convert.py. Reuse the independently checked One Window map. | Both inputs match. Build into a separate output directory. |
| 2. Enumerate | Run catalog.py on Kino, Ascension and Call of the Dead. Read the internal m_name before deduplicating. Preserve map membership, names and upgrade links. | 208 map records resolve to 75 unique definitions. Both Crossbow records survive their duplicated resource key. |
| 3. Classify | Select standalone inventory entries. Record all aliases, equipment and auxiliary modes in catalog.json. Use a short unique lowercase slug. | 30 regular, 28 upgraded and 17 ancillary records. No target item or derived asset hash collides with stock. |
| 4. Convert geometry | Run models.py through convert_all.py. Rebuild the first-person, ADS, reduced-detail and box mesh. Convert materials, skin weights and the skeleton. | Every mesh decodes again. Validate UV seams, material links, skin indices and bind pose. Log any alternate mesh reuse. |
| 5. Convert animation | Resolve the source arm and item state machines. Resample poses, prepare the shared clips and bind the separate per-insert states in cycles.py, hold static poses for missing durations and deduplicate serialized clips. | All referenced clips exist, including ADS. Preserve stock audio links until the separate sound pass. |
| 6. Register | Run pack.py. Assign a WaW gameplay profile, link item IDs and upgraded variants, generate the HUD silhouette and insert eligible base entries into the One Window box pool. | 50 pool entries, including all 22 originals. Confirm item count and IDs, upgraded links and preservation of every stock audio record. |
| 7. Package | Write a temporary archive, decode it and compare every entry. Replace the local output after validation. | 37 archive entries verified. Original resources retained except the extended HUD list and the One Window box settings. The host permits the larger main archive only. |
| 8. Align | Clear inherited pose offsets. Use calibrate.py and adjust.json for individual projection corrections. Review captures with inspect.ps1. | At rest, compare the visible sight or optic to the image centre. Check the hands follow the sight. Keep the world camera and hip-fire pose unchanged. |
| 9. Exercise | Use the lab build to equip, aim, fire, and reload each item. Verify ammo, box acquisition, third-slot rotation and one upgrade transaction. | Verify.py accepts the actual logged IDs, ammo changes and state transitions. Review screenshots before accepting the calibration. |
| 10. Deliver | Build without lab controls, launch the final executable and verify the log. | No automated input in the playable binary. Keep the gallery, QA traces and source files separate. |

## Calibration and regression

Run commands from `work/mod-compat-0313` after the full suite. The green guides are review marks drawn on the contact sheets. They do not appear in play.

```powershell
& .\ios135\arsenal9\inspect.ps1 keysB 0 30
& .\ios135\arsenal9\inspect.ps1 keysB 30 58
```

Read `order.json` for the zero-based test number. User-facing selector numbers start at 1. Check frame 91 for the standard pose and frame 164 for ADS. In the 640 × 360 reference frame the centre is (320, 180). Measure the offset toward the centre, with positive X to the right and positive Y down. The correction in calibrate.py is divided by the corresponding half-dimension and applied only to the viewmodel pass. Update the matching offset, rebuild and compare. Galil is also checked at 1280 × 720 and 1280 × 540. No artificial dot is drawn. Original markings on the source textures are retained. A weapon with no dedicated aiming pose retains its original stance.

To add a new entry, first verify its source ID in catalog.py, give it a collision-free slug, resolve its rig and choose its gameplay profile in pack.py. Confirm the model and state mappings before registering an upgrade. Add its calibration, update the expected inventory counts and batch ranges, then repeat all gates. Do not suppress count or reference failures.

## Motion and visibility checks

1. In clips.py, interpolate each bone's position and rotation on independent timelines. A key lacking one channel must preserve the neighboring authored values. Check the upgraded FAL over the 110-frame ADS firing sample in probeEPC.
2. Map run entry, loop and exit to states 13, 14 and 15. Preserve the WaW transition timings. Use the reversed exit for the missing M1911 entry and a time-based rigid camera transform for the static Death Machine loop. The stride batch logs run state and first-person vertices during motion and after release.
3. Inspect both standard and upgraded aim meshes. pack.py collapses selected bridge faces on the RPK, MP40, MP5K, SPAS-12, M14 and their upgraded variants. The operation is restricted to the ADS mesh in the converted archive. Inspect the contact sheets after changing mesh scale or source data.
4. For the eight scatter variants, convert relative spread values to the native four-plane hit query. The visual strands are sampled within the spread and do not run independent collision tests. Thundergun and Zeus use a wider query and a brief animated pressure wave. Body physics remain those of WaW. Effects trigger on a decrease in the equipped item's count. The reload suite checks the live aperture and effect timing.
5. The wave tests compare each enemy's recorded health before and after a single shot, plus inventory and score deltas. Keep the lab binary, both game archives and the captured frames local.

## Build 3 · Launchers and secondary modes

Use the original upgraded Colt's CProjectileSpec entity and its impact-spawn link. Keep the baseline intact for Mustang & Sally. The China Lake, China Beach and Skullcrusher secondary use separate projectile and splash records. Each link is checked in the packed archive. The splash values are 600, 800 and 450 respectively, against 1,000 for the original. The unmodified game still decides occlusion, injury responses, kills and any subsequent cap on remaining health. The raw hit is distinct from the final health change.

The source catalog contains two attachment modes without standalone rigs. Keep them out of the 58-item selector and 50-item box pool. Read each capacity from the supplied Kino group. Bind the launcher to Skullcrusher and the Masterkey to AUG-50M3. Both modes share their parent's viewmodel and animation controller. Build 3 used the original game sound bank.

B on keyboard and D-pad Left on XInput toggle the active record in the equipped slot. Cache only the inactive mode's counts, check that the item still belongs to the player and mark the native HUD for refresh. The alternate mode occupies no additional inventory slot. Mule Kick treats both IDs as one family. Each pair can be stowed and reselected during a session.

For a targeted regression run, use the local test commands in rebuild.ps1. check_modes.py checks the projectile links, input events, Pack-a-Punch exchanges, inventory, active mode after switching away and back, reloads, score changes and the clean binary. Automated gamepad tests supply a D-pad input event through the same game loop. Physical hardware is outside this test. The optional observe.py test measures health immediately after the engine's first damage event at 1,800 initial HP. Run it after a lab build. Power tests use controlled targets in the local test process only.

## One Window box rules

The standalone build uses a private copy of the Der Riese configuration. Keep all 22 original entries, including `wunderwaffe`. Exclude `humangun` and `bo_wunder` only when inserting imports into the random draw list. Both remain registered and selectable. Keep the original price and animation timings. Disable bear rolls by setting their probability to zero and both use thresholds to the largest signed 32-bit value. Other map settings stay unchanged.

The long test holds the player at the interaction point to prevent crowd displacement. It uses ordinary interactions with the box, checks consecutive charges and verifies the equipped items. This test control is excluded from the playable executable.

## What the tests establish

Inventory.csv records selector order, source map, gameplay profile, upgrade ID, box membership and attachment capacities. The check logs include the game's aiming state. The screenshots support a separate visual review and do not measure impact accuracy during motion. The box transaction checks a third inventory slot with Mule Kick. The upgrade transaction tested Galil to Lamentation. Other pool memberships and upgrade links were checked in the archive.

The port uses WaW behavior with selected local audio replacements. Special effects, alternate modes and upgraded material effects can differ from the mobile source. The remaining segmented reloads use a combined animation. The five additional equipment models outside the primary inventory are Sickle, Semtex, Claymore, Matryoshka Dolls and Gersh Device. They need separate equipment logic. Last Stand aliases, the two attachment modes and four perk-bottle definitions are excluded from the primary selector.
