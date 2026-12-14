ONE WINDOW   /   BLACK OPS ZOMBIES ARSENAL
Windows x64   |   Arsenal 9   |   Solo, Online and LAN co-op

Start Arsenal.exe with the data folder and session.dll beside it.
One Window starts from the Play tab. Play Solo keeps the original test mode.

ONLINE CO-OP  /  2-4 PLAYERS  /  EXPERIMENTAL

  Community sign-in and search were verified. A full match on the
  community service still needs a test with two separate accounts.
  For confirmed two-player play on the same network, use LAN below.

  Each player needs this Windows build and a separate Online account.
  The Play tab uses the regular Windows client's saved Online sign-in.
  Use Online Profile to sign in or reconnect. A login saved here takes
  priority in Arsenal and leaves the regular client unchanged. It is
  protected by Windows under your current user account. Video, controls
  and LAN settings are separate.

  Host    Set the player count, then choose Host Online.
          Keep the game open. It starts once that many players are ready.
  Guest   Press F5 or choose Server Browser. Select the host and Join.
          Press F5 in the list to refresh. A room disappears when it
          starts or fills. The launcher rechecks the selection on join.

  The community service handles account sign-in and public discovery.
  Your Online name is visible in the room list. Gameplay uses the
  original peer-to-peer connection. Network restrictions can still
  prevent joining a visible room. There is no additional relay.
  Esc leaves the waiting screen. F1 opens settings during a match.
  Online uses normal in-game pickups. Test shortcuts are disabled.

LAN CO-OP  /  2-4 PLAYERS

  Each player needs the same complete Arsenal 9 Windows build.
  Connect to the same trusted local network and open Arsenal.exe.
  Enter a nickname of up to 13 letters, digits, underscores or hyphens.

  Host    Choose Host LAN. Keep the room open until guests are ready.
  Guest   Choose Join LAN and press Ready when the roster appears.
  Host    Press Start Match. The game opens automatically for everyone.

  Join finds the first open Arsenal 9 room. Anyone on that network with
  the same build can join before launch. LAN requires no account, password,
  public listing, relay service or host migration. Leave Match in the F1
  menu returns to the launcher. Closing the host ends the session.
  Use a trusted private LAN. The local discovery port is UDP 29865.
  Windows may ask about private network access. Guest Wi-Fi isolation
  and blocked broadcasts can prevent discovery.

  Keep the data folder, session.dll and Arsenal.exe together. Other
  editions of One Window, the standard online client and Android builds
  do not share these rooms. No Hub updates, public scores or saved games.

CONTROLS

Page Down / Page Up    Cycle imported items (solo and LAN only)
F8                     Equip the Galil (solo)
F11                    Equip the original Thompson (solo)
F12                    Add test points (solo)
Wheel, 1, 2 or Y        Switch inventory slots
F / E or D-pad Up      Interact
Right mouse button     Aim
Shift while moving     Sprint
B or D-pad Left        Toggle the secondary mode on items 34 and 48
Left click or RT       Fire the selected mode
R or X                 Reload the selected mode
F1                     Settings / Leave Match
F5                     Server Browser / Refresh
F10                    Exit

First-person and co-op audio

  Audio-preview.wav contains excerpts from the V7 solo sound tests.
  Compare 04 AK74u with 33 AK74fu2, 26 Thundergun with 56 Zeus Cannon,
  or 34 AUG-50M3 with its Masterkey mode. The numbers start at 1.

  All 58 selector entries and both alternate modes have imported audio.
  The PC sound index supplies 57 profiles. V-R11, Lazarus and the BO
  Wunderwaffe use the supplied BOZ mobile sounds. The Death Machine
  uses spin, loop and stop sounds. It has no magazine reload.

  The game drives the timing for equip, firing and reload events.
  Several upgrades share samples with the base version. Where the
  source lacks a dedicated draw sound, a shared handling cue plays.
  Original WaW items, world sounds and impact effects remain in place.

  Arsenal.exe contains the full local stereo bank. Keep the matching
  data folder and session.dll next to it. No source WAVs are needed to play.

Timing and animation

  02   M16              A released trigger finishes one burst.
  10   HS10             Six individual inserts from empty
  16   Stakeout         Pump cycle and six individual inserts
  19   China Lake       Full action between shots
  21   SPAS-12          Slower semi-auto cycle and eight inserts
  27 and 57             Aligned crossbow sights
  26 and 56             Thundergun and Zeus share distance-based damage.

  Tap R or X during the cycle to reload afterwards. Partial reloads use
  the missing rounds or the remaining reserve, whichever is smaller.
  Upgraded shotguns keep the previous reloads.

Handling

  Try 02 M16 and 48 Skullcrusher. The M16 fires three rounds per press.
  The upgrade stays automatic. Its secondary mode keeps separate ammo.
  Compare 08 FN FAL to 37 EPC WN, or 20 G11 to 50 G115 Generator.
  Move with 13 MP5K and 09 HK21 to feel the speed difference.
  The Death Machine takes a quarter second to spin up.

The selector includes 30 base weapons followed by 28 upgraded variants.
Inventory.csv gives selector numbers, upgrade links and tuning targets.
The reference covers 56 items. V-R11 and Lazarus keep the mobile profile.
The Mystery Box stays in place for unlimited draws at 950 points each.
Its 50 entries include all 22 WaW items and 28 imported items. The WaW
Wunderwaffe remains in the box. Use the selector for V-R11 (29) and
the Black Ops Wunderwaffe (30). Both are excluded from random draws.

Upgraded variants are accessible
through the selector or the Pack-a-Punch link of an eligible base item.

Launcher and Masterkey
  19   China Lake        Explosive projectile
  47   China Beach       Upgraded China Lake
  31   Mustang & Sally   Upgraded Colt effect
  48   Skullcrusher      Press B or D-pad Left for the grenade launcher
  34   AUG-50M3          Press B or D-pad Left for Masterkey

The M16 and AUG gain these modes through Pack-a-Punch. You can also
select their upgraded entries directly. Each mode keeps its own ammo.
Press the same key again to return to primary fire. The active secondary
mode is identified at the bottom of the screen. The underlying animation
controller still uses the parent rig. Audio follows the active mode.

Quick checks
  24 and 54  RPK and R115               Open sight frame
  37         EPC WN                     Stable aim while firing
  26 and 56  Thundergun and Zeus Cannon Pressure wave
  21 and 51  SPAS-12 and SPAZ-24        Visible scatter
  28         Death Machine              Procedural run cycle

Solo shortcut for testing the Galil
  1. Press F8 and aim. The previous Thompson offset has been removed.
  2. Press F12, approach Pack-a-Punch, interact and retrieve Lamentation.
  3. Find Mule Kick to the right of Juggernog for a third inventory slot.

Scope
The PC numbers guide this port. The game rounds actions to simulation ticks.
Some segmented reloads still use a single converted clip. Special effects,
range scaling and hit regions follow the port's available game systems.
The original game evaluates multi-target spread. Visible strands represent the cone.
The wind effect does not add physics-based knockback. Special powers, secondary
modes and some material effects differ from BOZ. The selector covers primary
inventory items only. There is no updater in this standalone build.

Keep this build and the original game data private.
