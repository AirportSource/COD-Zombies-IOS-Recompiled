# Arsenal 10

The [v0.3.14-arsenal.1 prerelease](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/tag/v0.3.14-arsenal.1) runs separately from the v0.3.13 launchers. All three builds use the same five maps and Mystery Box pool. Install the preview manually on every device that will join.

## Installation

- **Windows x64** — Extract the entire ZIP into its own folder. Start `Arsenal.exe` beside `Community.exe`, `session.dll` and `data`. The ZIP includes the runtime and game resources. The Windows build has no Authenticode signature.
- **Android** — Install **one** APK. Choose ARM64 on a 64-bit Android device, or ARM32 on a compatible 32-bit device. At first launch select your own original **Call of Duty Zombies iOS 1.5.0 IPA**. The APK includes the Arsenal maps and sounds. There is no second IPA or sound pack to select.
- Keep your stable installation. Android stores the preview's settings and saves separately. Existing Arsenal testers should install the same CPU variant to retain that variant's data. Android reports `10.0-local`, build 117. The GitHub tag identifies the release across platforms.

## Play

Select **Map** and **Play Solo**, or open **Online Profile** and sign in. For online co-op, choose **Online Start** and **Host Online**. Pick 2, 3 or 4 players for automatic start. With **Manual**, wait for a guest and press Enter or A on Windows, or **Start match** on Android. Guests select the same map, open **Server Browser** and join the waiting room. Everyone needs the same preview. Regular v0.3.13 rooms are separate.

On Windows, F5 opens the browser and F4 toggles latency. On Android, press **Select / View** or hold the top center of the screen for settings. You can open the browser and profile before a match. The launcher runs Online services in the background.

All 28 additional base weapons come from the Mystery Box. Starting equipment and wall purchases are unchanged. One Window keeps its box. Mule Kick costs 4,000 points and gives a third slot alongside the four original perks. Look for its round green emblem. Use the normal interaction control to buy it.

**Host** or **Peer** on Windows measures the gameplay path. **Server** in online co-op measures the community service using the existing sign-in and lobby connections. **Last server** marks a reading with no new response for more than 15 seconds. The service handles accounts and discovery. Actual play depends on direct connectivity between players.

Sharing with the [Community Hub](https://codzrecompiled.win) is optional. Public rooms can show both participants live. The guest's final stats arrive after Game Over. One Window has its own entry on the Hub, separate from Der Riese.

## Source layout

This directory records the conversion and integration stages used for this preview. It is a workstation build pipeline with external inputs. Checking out this repository alone will not rebuild the game.

- `archives.py` and `ios135/convert.py` read the verified game archives.
- `ios135/addon` and `ios135/mule` contain the initial conversion and perk stages.
- `ios135/arsenal9` builds the common equipment catalogue, view models, animation state changes, sound bank and multiplayer integration. Its [conversion guide](ios135/arsenal9/PROCEDURE.md) and test scripts describe that intermediate build.
- `ios135/arsenal10` applies the catalogue across maps, places the machines, updates interactions, launches online rooms, integrates Hub reports and builds the PC and Android clients. The numbered script names are internal development stages.
- `package_preview.py` checks the two signed APKs against the Windows data, checks the inventory and creates the ZIP from an explicit file list. `smoke_windows.py` runs each map in the Windows test mode.

The build workspace expects this checkout under `work/zedbridge/repository` and a separate copy of the contents of this directory under `work/mod-compat-0313`. Both are relative to the build workspace root. The host toolchain, imports, generated C files, compressed game archives, Windows runtime, texture inputs, audio sources and signing material remain outside version control.

The conversion uses the [BOZ Redux SDK](https://github.com/ZappaVinny/boz-redux-sdk/tree/a0b1bc1) and [Dade](https://github.com/Tatsh/dade/tree/9596c40), a Python environment, LLVM, the Windows SDK and the Java and Android toolchains. It requires the existing One Window build inputs in `work/ow-coop/w2`, the Zombies 1.5.0 and Black Ops Zombies 1.3.5 inputs, and the separate local recordings and graphics. The generic import-only packaging scripts continue to target the stable edition.

## Preview checks

The Windows preview entered gameplay on all five maps. The test harness checked cabinet placement and purchases, perk stacking, the drinking animation, the three sound mixers, room filtering and startup with manual and automatic player counts. The Hub tests cover map separation. The preview was tested over separate networks with a Windows host and an Oppo guest on ARM32 in One Window and ARM64 in Nacht. This covers two-player sessions. Three- and four-player start conditions were simulated. See the [component notices](../../licenses).

This is an independent, non-commercial project. The preview downloads contain game content. Use them only where you have the appropriate rights. The rights to the original games and their assets belong to their respective owners.
