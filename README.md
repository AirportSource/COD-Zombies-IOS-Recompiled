# Call of Duty: Zombies IOS Recompiled

An unofficial, non-commercial project for the iOS 1.5.0 release.

## Arsenal preview

**[v0.3.14-arsenal.1 · Windows, Android ARM64 and ARM32](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/tag/v0.3.14-arsenal.1)** adds 28 Black Ops Mystery Box weapons, Mule Kick and online co-op for five maps. [Installation and controls](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/blob/v0.3.14-arsenal.1/tools/arsenal/README.md)

Install this preview manually. The stable updater skips prereleases. Windows uses a separate ZIP with game files. Android installs alongside the stable app, keeps its own saves and still needs your Zombies 1.5.0 IPA. Everyone in the room needs the same edition.

## Stable release

[Windows x64](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/download/v0.3.13/COD-Zombies-Recompiled-Windows-x64.exe) · [Android ARM64](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/download/v0.3.13/COD-Zombies-Recompiled-Android-ARM64.apk) · [Android ARM32](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/download/v0.3.13/COD-Zombies-Recompiled-Android-ARM32.apk)

**[v0.3.13](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/tag/v0.3.13)** adds [One Window](#one-window) for solo and LAN co-op, improves recovery for stuck zombies and keeps mobile controls hidden during Windows gameplay.

If an older Windows launcher reports “Update not verified”, close the game and open the new EXE once. Your verified import is reused. On Android, keep the same ARM variant. Upgrading from v0.3.6 or earlier requires a manual download.

> **Windows** — The v0.3.13 EXE has no Authenticode signature. SmartScreen may show a warning. Keep Windows security checks enabled. Avoid v0.3.5, which triggered an unresolved Defender detection. See the [Windows checks](packaging/windows/README.md).

## Community Hub and updates

Open **Community Hub** to browse [codzrecompiled.win](https://codzrecompiled.win) without signing in. To participate, sign in to Online and choose **My account** in the in-game Hub. Windows also offers account setup when the launcher verifies a profile. Each account has its own history and opt-in. Public listing and guest results are optional.

Solo reporting and achievement sync require a compatible Hub deployment. A client update alone does not activate these services.

**Achievements** — On a linked profile, enable **Import and sync achievements from this save** in **My account**. The Hub imports the unlocks already in the local save and tracks new ones. Only opt in if this save belongs to you. Public profiles show the collection to everyone. Turning sharing off and saving removes this installation’s contribution.

**The Hub never asks for your game password.** Use a unique password for the external Online service. The Hub cannot verify ownership of an external username.

Update both devices to v0.3.10 or later. Select **Transfer code** on the linked device. Sign in with the same Online name on the new device and enter the private `HUB-` code within ten minutes. It works once. If you lose a device, use **My account → Sign out others** from a trusted linked installation. This also cancels pending transfers. [Hub setup](browser)

The launcher checks for stable GitHub releases at startup and downloads a compatible update in the background. After a successful check it waits six hours before checking again. Open **Updates** and select **Check Now** or **Install Update**. No GitHub account is required. See the [update guide](packaging/UPDATES.md).

The [data audit](docs/community-data) describes the original service. Updated clients report the round, score, kills, headshots and available revive counts. Guest results arrive at game over. Private co-op and LAN games stay off the board. Imported save counters stay separate.

**Solo rankings** — Before playing, open **Community Hub → My account**, enable **Share live solo games and scores with the Hub** on this device and **Show my profile and scores in public leaderboards**, then save. Find completed games under **Leaderboards → Reported → Solo**. Solo games played before enabling reporting cannot be added retroactively.

## One Window

Open **Custom Maps → One Window** on Windows or Android. Choose **Play Solo** or play with 2–4 people on the same local network. Use v0.3.13 on every device. For mixed Windows and Android groups, we recommend hosting on Android.

1. One player selects **Host Co-op**.
2. Each guest selects **Join Co-op**, picks the room and selects **Ready**.
3. The host selects **Start Match**.

Discovery selects the first compatible open room. Other players on the same network can join while the room is open. If the PC host cannot be reached, try hosting on Android. Keep the Windows firewall enabled.

The challenge uses your local Der Riese files. It leaves the original map and saves unchanged. Custom matches stay off the Hub leaderboards and the public server browser. See the [playtest instructions](tests#custom-maps-on-windows-and-android).

## Game integration

The [source tree](src) contains the Windows and Android integration modules and headers. The Windows packaging scripts require external compiler tools and theme inputs. The original game, generated translations, profiles and signing material are excluded.

The [navigation checks](tests/navigation) cover a temporary path correction for stalled walkers. Both Android builds passed isolated navigation checks. Two public PC and ARM64 test matches ran on the same Wi-Fi network. Full ARM32 co-op verification is pending. See [test instructions](tests) for coverage.

## First launch

Select your own legally obtained **iOS 1.5.0 IPA**. Setup verifies the executable and game archives locally using SHA-256. Only the supported build works.

- **Windows 10 or 11, x64** — Open the new EXE. The installer reuses a verified import or recompiles your game locally. Keep the new EXE and update older shortcuts to point to it. Allow several minutes. Adjust mouse sensitivity in the launcher or press **F2** in game.
- **Android 8 or later** — Choose **ARM64** for a 64-bit ARM device or **ARM32** for a 32-bit ARM device. Install the APK, select the IPA and tap **Play**. The two apps store their files separately. To keep your profile when updating, use the same APK variant.

Both versions cache the files on your device. Choose the optional shortcut during setup to use the original icon from your IPA.

## Server Browser

On Windows, open **Online Profile** in the launcher to sign in with an existing community account or reconnect a saved account. The launcher checks the game profile at startup and when its files change. **Verified** means the Online service answered a signed-in search. To create an account, or to sign in on Android, use **Extras → Profile** in the game.

The browser checks all four maps in one request every 20 seconds. Choose a waiting room and select **Join**.

- **Windows** — The launcher opens on **Settings**. Press **F1** or **F2** in the menus or in a match to open the same controls. Use **Host / Join** to set up a public, private or LAN room, or **Online Profile** to sign in.
- **F5** opens **Server Browser** directly and refreshes the list when already open. **Host** opens room setup. **F1** returns to Settings. **Esc** backs out. Solo pauses while browsing and co-op keeps running. Confirm the switch to leave a running match.
- **Android** — Press and hold the top center of the screen, then select **Co-op Rooms → Server Browser**.

## Windows in-game display

Press **F4** to toggle ping independently of **F3** (FPS). In co-op, **Host** shows the round-trip time to the host. If you host, **Peer** or **Peers** shows one reading per guest. **--** means no recent measurement. Online UDP measurements use the game's own acknowledgments and include the remote game's response time. A VPN only changes this reading if it carries gameplay traffic. TCP connections use Windows socket statistics. **Server** is a separate solo-only service check. Solo gameplay runs locally.

The [latency tests](tests/peer-rtt/Checks.md) cover direct UDP and a USB tunnel. In-game VPN testing remains open.

The co-op spectator camera follows your horizontal FOV. Press **F1** to adjust it.

## Notice

This project is independent of Activision and Apple. All trademarks belong to their owners. The stable v0.3.13 downloads contain no game executable, precompiled game translation, maps, music, original game artwork or game license. The separate Arsenal preview bundles game content. The launchers and Hub use original ImageGen airfield artwork. Only use files you are authorized to use. Do not redistribute imported files or generated builds. Third-party online services may change or become unavailable.

Provided as is, without warranties. To the fullest extent permitted by law, contributors disclaim liability for loss or damage arising from use. Mandatory rights remain unaffected.

See [component notices](licenses) for source credits and licenses. The APK includes notices under `assets/notices/`.
