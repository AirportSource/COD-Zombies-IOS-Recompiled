# Windows menu changes

Local source changes only. The Windows 0.3.5 package is still on security hold. No game executable or installer was built or launched for this change.

## Shortcuts

| Action | Launcher | Game menus and gameplay |
| --- | --- | --- |
| F1 | Settings is already open | Open Settings |
| F2 | Settings is already open | Alternate Settings key |
| F5 | Open Server Browser | Open Server Browser |
| F5 in Server Browser | Refresh | Refresh |
| F1 in Server Browser | Settings | Settings |
| Host | Open room setup | Open room setup |

A running game keeps its own LAN and Online state while a room is configured separately. On the main, co-op and supported map-selection screens, the request returns to the current game. Switching from an active session requires confirmation. The outgoing game waits for startup and a local Online profile check. The community service can still reject the login or room request afterwards. A changed sign-in takes effect in the next session.

## Verification

- Both the source front end and the IPA-import front end passed Clang syntax checking.
- The standalone C test in test_views.py extracts the navigation functions from the working sources. It uses simulated menus, windows, signals and profile states. It has no networking or game runtime.
- The tests passed for F1, F2, F5, repeat keys, six menu or play states, desktop and LAN routing, 96 public and private combinations, manual and automatic starts, an unavailable profile, process startup failure, and cancelling a switch.
- The source patch was checked against the working files. The development notes describe unreleased changes.

## Pending live tests

After the security hold is resolved, verify that a second client sees a new public room, can join by name in private mode, and remains connected while the other player opens Settings or Server Browser. Check keyboard focus, controller input, window sizing, and cancellation on a real display.
