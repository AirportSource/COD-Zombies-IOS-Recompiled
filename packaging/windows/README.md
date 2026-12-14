# Windows v0.3.16

The stable installer reuses the verified session and original archives. It derives the five updated archives under `data/arsenal-0.3.16` and verifies each before launching. The earlier files remain available. The launcher retains the existing Windows profile and settings directory and opens Hub and Updates through the installed setup.

- Installer SHA-256 — `400b072ab8d07b7d7aedade95e2d98190000592c74db708d3d2b9b0861560e92`
- Player SHA-256 — `8d0c41a6416edf91280e1fda84fa1e5fd7b97549311dc4046a86c918719b897f`
- The v0.3.13 upgrade retained the file hashes of the existing import, session, profile and settings. The player loaded all five maps. The local updater tests checked signature validation, version binding, tamper rejection and cache reuse. Microsoft Defender reported no threats in the build and release directories. The EXE has no Authenticode signature.

## Windows v0.3.13

One Window supports solo and LAN co-op. The renderer hides mobile controls in the tutorial and during gameplay across all three control schemes. F8 no longer shows them. Press Esc to pause.

- Installer SHA-256 — `94ab53e51c4a43db4ea7d30c600d80c0352ce402f10f6aa47731238ec17e2f1b`
- Player SHA-256 — `bfb35d8ebf6dc96427bc07a0a66a11aa020729495a9a65f8326b6629d64602a8`
- Microsoft Defender reported no threats in a local scan of the build directory. The update verification test accepted the signed release receipt and rejected a changed file. The EXE has no Authenticode publisher signature.

## Windows v0.3.11 archive

The launcher shows the current version in Updates, offers public downloads without a GitHub login and repairs the desktop shortcut after a verified upgrade. If an older launcher fails at the Windows attachment check, open the new EXE once to upgrade. See [Windows recovery](../UPDATES.md#windows-recovery).

- Installer SHA-256 — `a8cf0f3e1fb158b3ab6fb9ab7c36c7c93b125ec2c0a06fc8484874f77c343978`
- Player SHA-256 — `62ffb202558367157a11f8c892179721110cbb9405f650def484be403bc45036`
- Local Microsoft Defender scans reported no threats in either file. Both v0.3.9 and v0.3.10 accepted the release receipt and file in isolated Windows tests. The EXE has no Authenticode publisher signature.

## Windows v0.3.10 archive

The launcher checks the transfer format and checksum before contacting the Hub. Redemption sends a single-use proof. Use **Sign out others** to revoke other Hub links for the current profile. This does not sign out the external Online account.

- Installer SHA-256 — `db90d5e52e213a0d5c1777f2376bfd6057db09e87782c53147f476f52b610894`
- Player SHA-256 — `84aa988fe898464020621b6d89087e6da81af22cb1738b5b7edf0a61f46d47bb`
- Microsoft Defender found no threats in local scans of these two files. The signed ECDSA update receipt binds the installer to this version. There is no Authenticode publisher signature. SmartScreen may still warn.

## Windows v0.3.9 archive

The Hub now asks each Online account separately before sharing results. Switch accounts without sharing history between them. Use a transfer code to continue on another installation. Public update checks no longer need a saved GitHub credential.

- Installer SHA-256 — 2190e7e0fe6629670eee74f92655eaf87619ed0f226f19e901d65492491a7f8b
- Player SHA-256 — 8e448bd35b32d49bdd5e1851e381aeb9965dd77f081511c038b199f37081b53d
- Local Microsoft Defender scans found no threats in either file. The Windows update receipt uses ECDSA. An Authenticode certificate was unavailable. SmartScreen may still warn about an unknown publisher.

## Windows v0.3.8 archive

This build smooths remote co-op movement and supports opt-in guest reports, personal match statistics and automatic public Quick Game host detection. See the [update guide](../UPDATES.md) for private repository access.

- Installer SHA-256 — `a019e8843e442a47a4bc15a40815a3e53ce3a929eb491255c481e4f04a6a3644`
- Player SHA-256 — `93cf90cb86c5556a5e4069ae5b9fdd07fbdf90526dc42d131f859da2b81dbfc5`
- Microsoft Defender found no threats in local scans of these two files. The updater verifies the release with a separate ECDSA signature. Neither file has an Authenticode signature.

## Windows v0.3.7 archive

The launcher includes the [Community Hub](https://codzrecompiled.win), optional public room reporting and [verified updates](../UPDATES.md). It shares the Android airfield background. Run the new EXE once to reuse an existing verified import. The Hub uses the Microsoft Edge WebView2 Runtime and offers an external browser fallback.

- Installer SHA-256 — `9101197fd3df82a0da6d11d43a3e79d87555bcbbcce309a60980221f10f34137`
- Player SHA-256 — `71483e2e201adde1ac947badc1cb79208114d70fd0990f34e52ac456d795f0b4`
- The local installation passed the update and import checks. The simulated updater rejected invalid signatures and modified files, and reused a verified download.
- Defender found no threats in local scans of the installer and player. Neither file has an Authenticode signature. The release includes a separate ECDSA signature for the updater. SmartScreen may still warn.

## Windows v0.3.6 archive

This guide covers the Windows x64 package. Use your own supported iOS 1.5.0 IPA. Existing verified imports can update in place. Start the new installer, and point any old shortcut at it.

- Stalled walkers can take a short detour toward a barricade. The correction avoids injured zombies, player pursuit, close-range interactions and crowds. Some stalls right at windows remain.
- F1 or F2 opens Settings. F5 opens Server Browser directly and refreshes it when already open. Host or join from a running game with confirmation before switching.
- F4 shows gameplay RTT to the host, or each guest if hosting. Online readings use game acknowledgments. Sessions with no recent reply show a dash.
- Setup and the runtime check the generated session against a pinned SHA-256. No legacy executable is required for the upgrade.

**Verification** — All four maps reached solo gameplay in the release build. Live co-op and real VPN testing are still pending. Microsoft Defender reported no detections in the new installer, runtime or local translation during release checks. The Windows v0.3.5 alert remains unresolved. Avoid using the older Windows package.

**Windows installer SHA-256**

`8996204668aed3762372a9bb36391f8f39b94a7bde61fdc9f81d6b24acf4ca0d`

The [v0.3.6 release](https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/tag/v0.3.6) also includes separate Android ARM64 and ARM32 packages. Adding the APKs did not change the Windows binaries.

## Check results

A fresh offline import produced the same 25,572,864-byte session DLL as two earlier local copies. The native loader locates it beside the program and checks the compiled-in digest while holding a read lock. A test file with its own matching marker was rejected, including when a valid library was present in the working directory. This is an integrity improvement. The cause of the earlier Defender alert is unknown.

- Local session SHA-256 — `dbf532bab82f975e04fdcf97f8cf3ebf26b375977200e67eeaa423c47708fcc5`
- Player SHA-256 — `8bd0e692b9a7f72370af049595e6d3d67cb5425e47f3c230ea7af23d8644085c`
- Defender intelligence 1.465.67.0 with real-time protection enabled. Custom scans covered the build directory, fresh import, release EXE and installed player. A local scan is not a Microsoft classification verdict.
- The release player ran 1,200 offline frames per map and reached active play in each test. The detour observations in the navigation report come from earlier instrumented trials.
- The installer updated a verified existing import without reading older player binaries. All five existing settings and profile files kept their original hashes. The executable is unsigned.

## Maintainer build

Use Python 3, LLVM, the Windows SDK and the .NET Framework 4 compiler. Run in an isolated workspace with the original build inputs available.

~~~powershell
python packaging/windows/build.py <external-inputs-directory> <empty-output-directory>
~~~

The external input directory supplies Tools.zip (checked against the build digest), ZedBridge.ico, and theme/ with font families, OFL notices and title_cache.py. The current build reads the artwork from packaging/art and downloads a pinned WebView2 SDK from NuGet. These are separate build inputs. The setup program embeds only the compiler bundle, the player, notices and theme resources. Setup verifies the original files from the user's IPA before local compilation. Do not publish the installation directory or a generated session.dll.
