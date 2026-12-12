# Call of Duty: Zombies IOS Recompiled

An unofficial, non-commercial project for the iOS 1.5.0 release.

[Windows x64](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/latest/download/COD-Zombies-Recompiled-Windows-x64.exe) · [Android ARM64](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/latest/download/COD-Zombies-Recompiled-Android-ARM64.apk) · [Android ARM32](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/latest/download/COD-Zombies-Recompiled-Android-ARM32.apk)

**v0.3.5 for Windows and Android** — Co-op interactions now use the same 1 ms starting delay as solo, down from 750 ms. Repairs and revives keep their normal timing. Windows also adds a landing sound after jumps.

## First launch

Select your own legally obtained **iOS 1.5.0 IPA**. Setup verifies the executable and game archives locally using SHA-256. Only the supported build works.

- **Windows 10 or 11, x64** — Run the EXE. The included tools recompile the game locally once. Allow several minutes. Adjust mouse sensitivity in the launcher or press **F2** in game.
- **Android 8 or later** — Choose **ARM64** for a 64-bit ARM device or **ARM32** for a 32-bit ARM device. Install the APK, select the IPA and tap **Play**. The two apps store their files separately. To keep your profile when updating, use the same APK variant.

Both versions cache the files on your device. Choose the optional shortcut during setup to use the original icon from your IPA.

## Server Browser

On Windows, open **Online Profile** in the launcher to sign in with an existing community account or reconnect a saved account. The launcher checks the game profile at startup and when its files change. **Verified** means the Online service answered a signed-in search. To create an account, or to sign in on Android, use **Extras → Profile** in the game.

The browser checks all four maps in one request every 20 seconds. Choose a waiting room and select **Join**.

- **Windows** — Press **F1** in the launcher, menus or during a match. You can also use **Server Browser** in the **F2** panel. **F5** refreshes the list. **F1** or **Esc** closes it. Solo pauses while you browse. Co-op stays live. To switch from a match, select **Join**, then **Leave & Join**. The browser checks that the room is still listed before leaving your session.
- **Android** — Press and hold the top center of the screen, then select **Co-op Rooms → Server Browser**.

## Windows in-game display

Press **F4** to toggle ping independently of **F3** (FPS). **Peer** shows co-op round-trip time in milliseconds, using TCP statistics or an ICMP estimate for UDP peers. **--** means no measurement is available. **Server** measures the community service in solo or when peer ping is unavailable. Solo gameplay runs locally.

The co-op spectator camera follows your horizontal FOV. Press **F2** to adjust it.

## Notice

This project is independent of Activision and Apple. All trademarks belong to their owners. The downloads contain no game executable, precompiled game translation, maps, music, original game artwork or game license. The menu uses an ImageGen airfield backdrop and reads the foreground silhouettes locally from your IPA. Only use files you are authorized to use. Do not redistribute imported files or generated builds. Third-party online services may change or become unavailable.

Provided as is, without warranties. To the fullest extent permitted by law, contributors disclaim liability for loss or damage arising from use. Mandatory rights remain unaffected.

Third-party notices and covered sources are available in Windows setup and under `assets/notices/` in the APK.
