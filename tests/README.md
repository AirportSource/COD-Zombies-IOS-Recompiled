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

The optional layout check requires the Python capstone package and your own local decoded 1.5.0 image. The optional Oppo test uses an authorized CPH2145 on the same private subnet. Set ANDROID_NDK_HOME to the Android NDK directory and supply adb on PATH or in ADB. This test transfers a temporary reply helper and removes it when finished. Do not commit any private images or captures.

## Launcher and update checks

Use the release build account for the Windows test. It signs a receipt for the supplied v0.3.7 installer and simulates GitHub in a temporary directory. The Android test compares v0.3.7 to v0.3.6 in adjacent version directories using the Android SDK build tools and JDK. It tests tampering on disposable copies. Compile tests/updates/sprint.c in C17 mode and run it to check sprint transitions from 30 to 240 FPS.

~~~powershell
python -B tests/updates/test_windows.py <path-to-v0.3.7-installer>
python -B tests/updates/test_android.py <toolchain-directory> <releases-directory>
~~~

## Community Hub

From the repository root, run `tests/hub/Progress.Tests.ps1` in PowerShell to check the local save reader against in-memory fixtures. Build `tests/hub/events.c` with Clang in C17 mode and run it to check host-only public events. See [the backend rehearsal](../browser/README.md#local-deployment-rehearsal) for database, privacy, local HTTPS and recovery checks. None of these tests needs game files, an online account or a public server.
