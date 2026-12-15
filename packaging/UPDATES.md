# Launcher updates

Only published stable releases tagged `vX.Y.Z` qualify. Automatic downloads reuse a recent check for up to six hours. **Check Now** queries GitHub immediately. The launcher verifies a compatible download and asks before installing. On Android, install from **Updates** on the start screen, then confirm in Android. Keep the same APK variant.

## Public downloads

The launcher uses the stable channel on all three platforms. Start in your regular application. The earlier standalone preview has separate storage. Keep it installed if you need its saves. On Android, the version appears under the LAN buttons after installation. On Windows, check the title of the Updates window.

Select **Check Now** to check for a newer release and download it. Select **Install Update** to confirm installation. On Android, install from the start screen and confirm the system prompt.

The Windows launcher and both Android variants use public GitHub downloads. They remove obsolete local update credentials during checks. Game profiles and Community Hub links are independent. If GitHub limits requests, wait before checking again.

## Windows recovery

Older Windows launchers can fail during the Windows attachment check after GitHub finishes sending the file. If this happens, close the game and open the latest official EXE from [Releases](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/latest) once. No new IPA import is needed for a verified installation. Keep Windows security checks enabled.

Starting with v0.3.11, the Updates title shows the running version. When the launcher validates a newer player, it also updates an existing setup-created desktop shortcut. A manually downloaded EXE is kept in `%LOCALAPPDATA%\COD-Zombies-Recompiled\launcher` for this shortcut. Updates installed through the launcher already have a persistent copy in `updates`. Shortcuts with custom arguments and deleted shortcuts are left alone.

## Android installation

Reopen the app after the Android installation prompt closes. Check the version printed below **Game setup**. A download marked **Ready to install** still requires installation.

## Publisher checklist

For v0.3.14 and later, prepare the [Arsenal build inputs](arsenal/README.md) before building the two packages. The oldest supported updaters limit each Android download to 64 MiB and the Windows download to 256 MiB.

1. Set matching version numbers for the Windows setup, player and both Android builds. Increment the Android version code and keep the existing package IDs and signing key. Use fresh build directories. The scripts need external project inputs, compilers and signing material.
2. On the Windows build account, set `CODZ_SIGN_THUMBPRINT` to the thumbprint of the trusted code-signing certificate in the current user's personal store. Run `python packaging/windows/build.py <external-inputs> <empty-build> --require-signing`. This signs, timestamps and verifies both player and installer. Versions 0.3.7 through 0.3.11 and 0.3.13 lack Authenticode signatures. The update receipt below still verifies the exact EXE and version. [SmartScreen](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation) can still warn about a new file.
3. Build Android with `pwsh -File packaging/android/build.ps1 -Workspace <workspace> -Build <empty-build> -Output <release-directory>`. Use the original signing account. Verify both APK signatures against the previous release.
4. After the last change to the Windows EXE, run `pwsh -File packaging/windows/SignRelease.ps1 -Installer <path-to-final-exe> -Version X.Y.Z` on the release signing account. Include its single output line beginning with `CODZ-Windows-v1` unchanged on its own line in the release description. The embedded public key verifies the tag and EXE digest. This separate signature does not establish a Windows publisher identity.
5. Attach the following files to a draft release. Compare GitHub's SHA-256 digests with local files before publishing it as the latest stable release.

- `COD-Zombies-Recompiled-Windows-x64.exe`
- `COD-Zombies-Recompiled-Android-ARM64.apk`
- `COD-Zombies-Recompiled-Android-ARM32.apk`

Keep the Windows release signing account available. Its local non-exportable CNG key is required to sign the next release for existing installations. Distribute any replacement verification key in an update signed by the current key before retiring it. Loss of the key can force a manual upgrade. Keep Android signing material, private credentials, user profiles and imported game files outside the repository.

## Multiplayer version check

The Windows and Android launchers check the latest stable GitHub release at startup. Solo can start while the check runs. Online and LAN play require an exact version match. If a newer release is available, use **Updates → Check Now → Install Update** and reopen the game. If the check fails, solo remains available and multiplayer requires a successful retry.

This requirement applies to builds that include the startup check. Previously published builds must be upgraded to adopt it.
