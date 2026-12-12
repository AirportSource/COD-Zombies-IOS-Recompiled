# Windows v0.3.6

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

The external input directory supplies Tools.zip (checked against the build digest), ZedBridge.ico, and theme/ with original generated artwork, font families and OFL notices, night.rc and title_cache.py. These are separate build inputs. The setup program embeds only the compiler bundle, the player, notices and theme resources. Setup verifies the original files from the user's IPA before local compilation. Do not publish the installation directory or a generated session.dll.
