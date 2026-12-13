# Integration checks

Run from the repository root using Python 3. Windows tests use Clang from the default LLVM install directory and the Windows SDK. The meter and menu checks compile disposable test programs. They do not start a game or connect to a community server.

~~~powershell
python -B tests/navigation/verify_trace.py
python -B tests/pc-menu/test_views.py
python -B tests/peer-rtt/test_meter.py
~~~

- [Navigation](navigation/README.md) compares recovery logic across platforms and replays compact offline fixtures.
- [Windows menus](pc-menu/Checks.md) covers keyboard routing and simulated room transitions.
- [Latency](peer-rtt/Checks.md) covers UDP, TCP, multiple guests, loss, disconnection and display timing. Recorded Oppo results are retained separately from new test runs.

## Remote co-op movement

Compile [the interpolation replay](coop/interpolation.c) as C17 and run it without game files. On Unix link with `-lm`. The test uses three independent tracks and simulates 300 ms RTT at 30, 60, 90, 120, 144 and 240 FPS. It exercises uneven delivery, missing updates, a sustained loss burst, reversals, idle periods, timestamp wrap, repeated draws, re-entry and warps. The same presentation code is built into Windows and both Android ABIs.

The host test replays the guest sprint from a two-client Nacht run. In iOS 1.5.0 the remote player stores its received X/Z at offsets 0x1b8 and 0x1c0, followed by the update time and valid flag. The destination at 0x180 and 0x188 may include a velocity prediction. During a burst it can move thousands of units in one frame. The host now samples the received position once per game tick and applies the difference to each draw. A direct relocation that bypasses this cache must still move the character immediately. The guest keeps its original filter.

For the optional Windows integration check, use a disposable imported test directory with a matching Player executable, session.dll and data. The [loopback test](coop/loopback.py) starts two hidden players on Nacht, delays the local room traffic in both directions and switches the observer between runs. No public service or VPN is required.

~~~powershell
python -B tests/coop/loopback.py <path-to-test-player.exe>
python -B tests/coop/loopback.py <path-to-test-player.exe> --view host --rtt 460 --fps 120
~~~

The default test targets 90 FPS with 300 ms base round trip plus jitter and occasional late bursts. It compares the packet and native destination, checks which client used the receive cache and measures horizontal body movement per elapsed game millisecond. Seven units/ms allows for the six-unit interpolation cap, rounding and animation. Intervals include any time between visible draws. The test measures presentation only. It cannot verify real VPN routing, input latency or collision behavior.

For in-game comparisons use the Windows two-player Nacht gait trial. In the observer log, `SMOOTH` and `GAIT` describe the draw **before** the current input step, whose time has already been added to the trial clock. Pair them with the preceding timestamp. Compare consecutive visible draws, exclude re-entry after culling and divide displacement by elapsed game time when comparing frame rates. Run jump and crouch trials separately. The actual peer RTT and game collision positions should be unaffected.

The optional layout check requires the Python capstone package and your own local decoded 1.5.0 image. The optional Oppo test uses an authorized CPH2145 on the same private subnet. Set ANDROID_NDK_HOME to the Android NDK directory and supply adb on PATH or in ADB. This test transfers a temporary reply helper and removes it when finished. Do not commit any private images or captures.

## Launcher and update checks

Use the release build account for the Windows test. It signs a receipt for the supplied v0.3.11 installer and simulates GitHub in a temporary directory. The shortcut test uses a temporary directory and leaves the real desktop untouched. The Android test compares v0.3.11 to v0.3.10 in adjacent version directories using the Android SDK build tools and JDK. It tests tampering on disposable copies. Compile tests/updates/sprint.c in C17 mode and run it to check sprint transitions from 30 to 240 FPS.

~~~powershell
python -B tests/updates/test_windows.py <path-to-v0.3.11-installer>
python -B tests/updates/test_shortcut.py
python -B tests/updates/test_android.py <toolchain-directory> <releases-directory>
~~~

## Community Hub

From the repository root, run `tests/hub/Progress.Tests.ps1` in PowerShell to check the local save reader against in-memory fixtures. Build `tests/hub/events.c` with Clang in C17 mode and run it to check lobby registration, Quick Game host detection, personal stats, privacy, dropped messages, invitation handling and guest results. See [the backend rehearsal](../browser/README.md#local-deployment-rehearsal) for database, privacy, local HTTPS and recovery checks. None of these tests needs game files, an online account or a public server.

Run `python -B tests/hub/test_accounts.py` on Windows to check per-account DPAPI storage and legacy link migration in a temporary folder. The test uses only a disposable loopback Hub. Run `python -B tests/hub/test_transfer.py` with a JDK on PATH to check the Android transfer parser offline. It does not exercise the hardware keystore.
