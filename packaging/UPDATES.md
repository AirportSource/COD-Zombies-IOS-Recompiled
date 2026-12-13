# Launcher updates

Starting with v0.3.7, the launchers check the latest stable GitHub Release at startup. A successful check is valid for six hours. **Updates** can check sooner. Only published stable releases tagged `vX.Y.Z` qualify. The launcher downloads a compatible newer build, verifies it and asks before installing. Android users install from **Updates** on the start screen and confirm in Android. Keep the same APK variant. Existing v0.3.6 users need a one-time manual upgrade.

## Private testing

Each tester needs access to the private repository. In **Updates**, enter a personal fine-grained GitHub token restricted to this repository with **Contents: Read-only**. The launcher protects it locally using Windows DPAPI or Android Keystore. Never put tokens in release assets, logs or source control. Use **Forget access** to clear the saved token. Public releases can be checked without a token. Hub pairing is separate.

## Publisher checklist

1. Set matching version numbers for the Windows setup, player and both Android builds. Increment the Android version code and keep the existing package IDs and signing key. Use fresh build directories. The scripts need external project inputs, compilers and signing material.
2. On the Windows build account, set `CODZ_SIGN_THUMBPRINT` to the thumbprint of the trusted code-signing certificate in the current user's personal store. Run `python packaging/windows/build.py <external-inputs> <empty-build> --require-signing`. This signs, timestamps and verifies both player and installer. The private v0.3.7 and v0.3.8 test releases lack Authenticode signatures. The update receipt below still verifies the exact EXE and version. [SmartScreen](https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/smartscreen-reputation) can still warn about a new file.
3. Build Android with `pwsh -File packaging/android/build.ps1 -Workspace <workspace> -Build <empty-build> -Output <release-directory>`. Use the original signing account. Verify both APK signatures against the previous release.
4. After the last change to the Windows EXE, run `pwsh -File packaging/windows/SignRelease.ps1 -Installer <path-to-final-exe> -Version X.Y.Z` on the release signing account. Include its single output line beginning with `CODZ-Windows-v1` unchanged on its own line in the release description. The embedded public key verifies the tag and EXE digest. This separate signature does not establish a Windows publisher identity.
5. Attach the following files to a draft release. Compare GitHub's SHA-256 digests with local files before publishing it as the latest stable release.

- `COD-Zombies-Recompiled-Windows-x64.exe`
- `COD-Zombies-Recompiled-Android-ARM64.apk`
- `COD-Zombies-Recompiled-Android-ARM32.apk`

Keep the Windows release signing account available. Its local non-exportable CNG key is required to sign the next release for existing installations. Distribute any replacement verification key in an update signed by the current key before retiring it. Loss of the key can force a manual upgrade. Keep Android signing material, private credentials, user profiles and imported game files outside the repository.
