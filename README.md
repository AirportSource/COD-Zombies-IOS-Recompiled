# Call of Duty Zombies iOS Recompiled

An unofficial, non-commercial project for the iOS 1.5.0 release.

**[v0.3.24 · Account switching and Mystery Box variety](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/tag/v0.3.24)**

[Windows x64](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/download/v0.3.24/COD-Zombies-Recompiled-Windows-x64.exe) · [Android ARM64](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/download/v0.3.24/COD-Zombies-Recompiled-Android-ARM64.apk) · [Android ARM32](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/download/v0.3.24/COD-Zombies-Recompiled-Android-ARM32.apk)

**Already playing v0.3.23?** Open **Updates → Check Now**. Once the download is ready, select **Install Update**. Confirm the system prompt and reopen the same app. Keep your current installation and Android architecture. The update reuses your verified import and retains your stable profile and settings.

**Base Game** opens the original main menu with the original maps. Use **Play Solo** or **Host Online** for the selected launcher map. The Server Browser lists compatible rooms across all five maps. Joining loads the host’s map. Hosts can see the roster and kick guests in the waiting lobby.

**New installation** — Choose your own supported **Zombies iOS 1.5.0 IPA**. The launcher checks its files locally. Windows x64 compiles the game once. Android 8 or later prepares the data on your device. The first map load can take longer. No separate Black Ops IPA or audio pack is needed.

The earlier Arsenal preview has its own identity and save files. Use the regular Recompiled app for stable updates. Preview saves do not automatically transfer. See the [update guide](packaging/UPDATES.md) for recovery.

The Windows update uses a signed release receipt. The EXE has no Authenticode signature and SmartScreen may show a warning. Keep Windows security checks enabled. Avoid v0.3.5, which triggered an unresolved Defender detection. See the [Windows checks](packaging/windows/README.md).

## Play

Choose **Nacht der Untoten**, **Verrückt**, **Shi No Numa**, **Der Riese** or **One Window** from the map dropdown. Select **Play Solo** to start.

- All five maps include 28 additional Black Ops weapons in the Mystery Box. Starting equipment and wall buys stay unchanged. One Window keeps its box.
- Mule Kick costs 4,000 points and gives a third slot alongside the four original perks. Look for its round green emblem.
- On Windows, F5 opens **Server Browser**, F4 toggles latency and F3 toggles FPS. Use F1 or F2 for settings.
- On Android, press **Select / View** on a controller or hold the top center of the display for settings.

## Co-op

Multiplayer, online and LAN, needs the latest stable release on every device. The launcher checks at every start; solo always stays available. Open the **Account** tab and **Sign in** with your name and password, or **Create account**. Each player needs a separate account, and you can create a new one at any time. Sharing your data publicly (leaderboards, scores, matches, achievements) is asked once when the account is created and kept for that account.

1. Choose **Manual** or a target of **2**, **3** or **4** players, then **Host Online**.
2. Guests open **Server Browser** and choose a waiting room across all five maps. The guest loads the host’s map automatically.
3. The host can see guest names and select **Kick** in the game lobby. Use **Start Game** in a manual lobby. Automatic rooms wait six seconds after the target is reached.

For a local network, choose **Host LAN** or **Join LAN**. Guests select **Ready** and the host starts the match.

Online uses community sign-in and matchmaking. Gameplay depends on direct connectivity between players. On Windows, **Host** or **Peer** shows gameplay latency. In online co-op, **Server** measures the community connection. **Last server** marks a reading with no new response for more than 15 seconds. **--** means no usable measurement.

## Community Hub and updates

Open **Community Hub** to browse the [Hub](https://codzrecompiled.win/hub) without signing in. New launcher accounts share their name, rooms, match history and solo and public co-op scores after acceptance. Existing profiles keep their settings. Open **My account** to review visibility, guest and solo reporting. On Android you can also open **Online Profile → Hub sharing**. Only completed, unassisted matches count toward the leaderboards.

Solo reporting and achievement sync require a compatible Hub deployment. A client update alone does not activate these services.

**Achievements** — On a linked profile, enable **Import and sync achievements from this save** in **My account**. The Hub imports the unlocks already in the local save and tracks new ones. Only opt in if this save belongs to you. Public profiles show the collection to everyone. Turning sharing off and saving removes this installation’s contribution.

**The Hub never asks for your game password.** Use a unique password for the external Online service. The Hub cannot verify ownership of an external username.

Update both devices to v0.3.10 or later. Select **Transfer code** on the linked device. Sign in with the same Online name on the new device and enter the private `HUB-` code within ten minutes. It works once. If you lose a device, use **My account → Sign out others** from a trusted linked installation. This also cancels pending transfers. [Hub setup](browser)

The launcher checks for stable GitHub releases at startup and downloads a compatible update in the background. After a successful check it waits six hours before checking again. Open **Updates** and select **Check Now** or **Install Update**. No GitHub account is required. See the [update guide](packaging/UPDATES.md).

The [data audit](docs/community-data) describes the original service. Updated clients report the round, score, kills, headshots and available revive counts. Guest results arrive at game over. Private co-op and LAN games stay off the board. Imported save counters stay separate.

**Solo rankings** — Before playing, open **Community Hub → My account**, enable **Share live solo games and scores with the Hub** on this device and **Show my profile and scores in public leaderboards**, then save. Find completed games under **Leaderboards → Reported → Solo**. Solo games played before enabling reporting cannot be added retroactively.

## Development

The [integration modules](src) and [Arsenal build stages](packaging/arsenal) use external tools and game inputs. The [test instructions](tests) cover launcher updates, networking and gameplay. One Window has its own Hub map ID.

## Notice

This project is independent of Activision and Apple. Trademarks and original game content belong to their respective owners. Stable v0.3.24 requires an original import and includes additional content, audio, artwork and map patches. No game license is provided. Only use files you are authorized to use. Do not redistribute imported files or generated builds. Third-party online services may change or become unavailable.

Provided as is, without warranties. To the fullest extent permitted by law, contributors disclaim liability for loss or damage arising from use. Mandatory rights remain unaffected.

See [component notices](licenses) for source credits and licenses. The APK includes notices under `assets/notices/`.
