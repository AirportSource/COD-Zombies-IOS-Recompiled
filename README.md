# Call of Duty: Zombies IOS Recompiled

An unofficial, non-commercial project for the iOS 1.5.0 release.

[Android ARM64](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/latest/download/COD-Zombies-Recompiled-Android-ARM64.apk) · [Android ARM32](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/latest/download/COD-Zombies-Recompiled-Android-ARM32.apk)

**Last release · v0.3.5** — Co-op interactions now use the same 1 ms starting delay as solo, down from 750 ms. Repairs and revives keep their normal timing. Windows also adds a landing sound after jumps.

> **Windows release on hold.** Microsoft Defender flagged the Windows v0.3.5 package. Avoid running or distributing it while the detection is under review. The changes on main are source updates only.

## Community browser prototype

The [web preview](browser) includes match listings, player search, profiles and map rankings. It starts with fictional data and has a read-only PostgreSQL mode. The [data audit](docs/community-data) describes which values a client can observe and which still require opt-in reporting. No live player feed is connected.

## Development changes

The Windows settings and hosting shortcuts, gameplay latency display and walker recovery changes below are unreleased. The [source tree](src) contains the Windows and Android integration modules and their headers. This is a partial development tree. It excludes the original game, generated translations, packaging tools, local profiles and signing material.

The [navigation checks](tests/navigation) cover a temporary path correction for stalled walkers on Windows, ARM32 and ARM64. Live Android and full co-op behavior still need verification. See [test instructions](tests) for coverage and limitations.

## First launch

Select your own legally obtained **iOS 1.5.0 IPA**. Setup verifies the executable and game archives locally using SHA-256. Only the supported build works.

- **Windows 10 or 11, x64** — Once a verified package is available, the included tools recompile the game locally once. Allow several minutes. Adjust mouse sensitivity in the launcher or press **F2** in game.
- **Android 8 or later** — Choose **ARM64** for a 64-bit ARM device or **ARM32** for a 32-bit ARM device. Install the APK, select the IPA and tap **Play**. The two apps store their files separately. To keep your profile when updating, use the same APK variant.

Both versions cache the files on your device. Choose the optional shortcut during setup to use the original icon from your IPA.

## Server Browser on main

On Windows, open **Online Profile** in the launcher to sign in with an existing community account or reconnect a saved account. The launcher checks the game profile at startup and when its files change. **Verified** means the Online service answered a signed-in search. To create an account, or to sign in on Android, use **Extras → Profile** in the game.

The browser checks all four maps in one request every 20 seconds. Choose a waiting room and select **Join**.

- **Windows** — The launcher opens on **Settings**. Press **F1** or **F2** in the menus or in a match to open the same controls. Use **Host / Join** to set up a public, private or LAN room, or **Online Profile** to sign in.
- **F5** opens **Server Browser** directly and refreshes the list when already open. **Host** opens room setup. **F1** returns to Settings. **Esc** backs out. Solo pauses while browsing and co-op keeps running. Confirm the switch to leave a running match.
- **Android** — Press and hold the top center of the screen, then select **Co-op Rooms → Server Browser**.

## Windows in-game display on main

Press **F4** to toggle ping independently of **F3** (FPS). In co-op, **Host** shows the round-trip time to the host. If you host, **Peer** or **Peers** shows one reading per guest. **--** means no recent measurement. Online UDP measurements use the game's own acknowledgments and include the remote game's response time. A VPN only changes this reading if it carries gameplay traffic. TCP connections use Windows socket statistics. **Server** is a separate solo-only service check. Solo gameplay runs locally.

The [latency tests](tests/peer-rtt/Checks.md) cover direct UDP and a USB tunnel. In-game VPN testing remains open.

The co-op spectator camera follows your horizontal FOV. Press **F1** to adjust it.

## Notice

This project is independent of Activision and Apple. All trademarks belong to their owners. The downloads contain no game executable, precompiled game translation, maps, music, original game artwork or game license. The menu uses an ImageGen airfield backdrop and reads the foreground silhouettes locally from your IPA. Only use files you are authorized to use. Do not redistribute imported files or generated builds. Third-party online services may change or become unavailable.

Provided as is, without warranties. To the fullest extent permitted by law, contributors disclaim liability for loss or damage arising from use. Mandatory rights remain unaffected.

See [component notices](licenses) for source credits and licenses. The APK includes notices under `assets/notices/`.
