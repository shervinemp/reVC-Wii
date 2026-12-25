# REVC-71: revalidation of the REVC-68/69 rehearsals on the REVC-70 release ELF

Scope: re-run the REVC-68 rehearsal set (HD replay + co-op quicksave/load,
Pay'n'Spray respray with partner driver, hideout index 4 boundary/full flow,
wider garages index 0/3/6), attempt a driven Toy Race, exercise `CBike` if a
documented debug/cheat/script route exists, and re-run one Cop Shift rehearsal
on the unchanged REVC-70 release ELF. No game source was changed.

**Result: no defect found; release unchanged.** The release ELF/DOL remain the
REVC-70 build (identical sizes, MD5, SHA256, stamp and gate). All 23 host tests
pass (`count 23 failed 0`). Every cited history-style run: `killed=False`,
`exitCode=0`, 0 fault markers. The driven Toy Race completed three laps and
logged `rc race to player 3, +$1000` instead of `nobody raced`. A Cop Shift run
reproduced the scripted takedown (`case closed (cornered)`) with clean
on-ground spawn. `CBike` remains blocked: no documented Wii debug/cheat/script
route can spawn or seat a bike. The SD inputs were restored and verified
against the required hashes.

## 1. Release identity (re-verified, unchanged)

On-disk `build-wii-release/src/reVC.elf` and `reVC.dol` checked before and
after the runs, and with `revc44-release-gate.py` (`revc71-release-gate.txt`,
SHA256 `97ab46c11a8f2900fdda64023de811c22581529f79c891190737acc051a5cb19`,
byte-identical to `revc70-release-gate-final.txt`):

- ELF `build-wii-release/src/reVC.elf`: **37,516,480 B**, MD5
  `BEE9B044FFE311C4765163331398829D`, SHA256
  `a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,880 B**, MD5
  `30FEA44335B64D1960B8C84B5C9267F9`, SHA256
  `dc2861188bfbbc8979ccac0796229f5ff9b16525165172d0cb5465bf129aaa6b`.
- Gate output: `loadable bytes 5452608`; raw loadable SHA256
  `f2c0debc3d71a3c5882364afaefbe0b1009594cda6c149b09838c9f22ff2a299`;
  stamp `'Dec 25 2026 08:51:32 UTC'`; git SHA
  `78418affea10203d5cb9c67054882c4b559ce931`; normalized loadable SHA256
  `1d0465722cd99cac81e5fa70b7e3b0c6cd22226d99587b017de4b4d5b250f50a`;
  `__wrap_ symbols: 0`; `contains "WII memguard": False`.

Build artifacts were not rebuilt or modified (`git status` shows only the
pre-existing untracked `build-log.txt` and `build-wii-release/`).

## 2. Host tests

Command:
`C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`
output `revc71-tests-output.txt` (2,650 B, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`, same
content/hash as REVC-70's output). All 23 exit 0; exact tail:

```
wii_pitch_spot_test : exit=0 :
wii_rc_result_test : exit=0 :
wii_run_target_test : exit=0 :
wii_seat_torque_test : exit=0 : seat torque tests: all passed
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_speaker_test : exit=0 : ... wii_speaker: 227 checks, 0 failures - all tests passed
wii_venue_search_test : exit=0 :
count 23 failed 0
```

## 3. Inputs: reused vs reconstructed

Hidden muted Dolphin
(`D:/Emulators/dolphin-master-2503a-603-x64/Dolphin-x64/Dolphin.exe`), profile
`C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27`, SD
`F:/opencode_tmp/reVC-sd-39.img`, release ELF
`build-wii-release/src/reVC.elf`, runner `revc67-run.ps1` (own PID only,
hidden/muted, stops only its PID on timeout/fault). Logs under
`C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/`.
Scripts put with `revc45-sd.py put`; each put confirmed with
`revc58-check-sd.py` or the run immediately followed by the expected hashes.

Reused unchanged existing files under
`C:/Users/sherv/AppData/Local/Temp/opencode/` (hashes match REVC-68/69 docs):

| Role | File | Bytes | SHA256 |
|---|---|---:|---|
| HD replay + quicksave script | `revc64-input-script.txt` | 1088 | `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` |
| HD replay + quicksave autotest (`4 150`) | `revc64-autotest.txt` | 5 | `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` |
| Pay'n'Spray partner-driver script | `revc61-garage-passenger.txt` | 1088 | `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` |
| 120 s autotest (`4 120`) | `revc67-autotest.txt` | 5 | `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` |
| Hideout index-4 script | `revc67-input-script.txt` | 1088 | `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` |
| Wider garage index 0 script | `revc68-wider-idx0.txt` | 1088 | `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` |
| Wider garage index 3 script | `revc68-wider-idx3.txt` | 1088 | `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` |
| Wider garage index 6 script | `revc68-wider-idx6.txt` | 1088 | `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` |
| Wider garage autotest (`4 060`) | `revc68-autotest60.txt` | 5 | `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` |
| 200 s autotest (`4 200`) | `revc46-autotest-200.txt` | 5 | `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` |
| Cop Shift takedown script | repo `input-script-cop-shift-takedown.txt` | 1088 | `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` |

**Reconstructed: driven Toy Race script** `revc71-rc-drive.txt` (1,088 B,
SHA256 `f09261019d518741dd850e5a065be1add913d06bd7257b71b7a1d876d1a0fb3c`,
kept under Temp/opencode, not committed). No existing file was modified. It
reuses the exact committed `input-script-rc-race.txt` menu route (22 steps to
`menu minigame 3 armed`, 8,000-25,000 ms) and appends 23 `seek` debug steps for
player 3 driving the RC Bandit, starting at t=42,000 ms in 4,000 ms windows.
The venue is `STADIUM CAR PARK` at (-1120,1230) heading 0, so the four gates
are g0=(-1120,1246), g1=(-1104,1230), g2=(-1120,1214), g3=(-1136,1230)
(radius 16 m, gate range 7 m). Player 3 starts in the front-row toy at
(-1124,1236), clear of the other parked toys. The script targets each gate
(tolerance 4 m) and the integer midpoint of each gate-to-gate leg (tolerance
3 m) for three laps; `seek` applies real gas and steering to the driver's pad
and slows to 0.06-0.15 game speed inside 15 m.

## 4. Dolphin rehearsals on the release ELF

Every run: `killed=False`, `exitCode=0`; 0 fault markers in the whole log
(`Invalid read` 0, `Invalid write` 0, `VK_ERROR_DEVICE_LOST` 0,
`HLE_OS.cpp.*PANIC` 0, plain `PANIC` 0, `CoreTiming.*assert` 0). Runner output
saved as `revc71-run-*.txt`; logs are
`.../dolphin-profile-revc27/Logs/dolphin-revc56-<name>.log`.

| Rehearsal | Inputs (hashes above) | PID / elapsed | Log bytes, lines, SHA256 |
|---|---|---|---|
| REVC-64 HD replay + co-op quicksave/load | `revc64-input-script.txt` / `revc64-autotest.txt` | 26504, 76.4 s | `revc71-revc64-hd-quicksave.log` 1,480,123, 16,112, `0f980d830d2f2e7a210a6dd2ac0482568db28548e66ee5e3d0595f81e532f912` |
| REVC-65 Pay'n'Spray respray, partner 2 driving | `revc61-garage-passenger.txt` / `revc67-autotest.txt` | 50752, 55.1 s | `revc71-revc65-garage-passenger.log` 1,366,456, 14,673, `15ea30b013881dd40fc21966f64d582c23fd50c6effaaf6f8adb6b2444f28b0d` |
| REVC-67 hideout index 4 boundary/full | `revc67-input-script.txt` / `revc67-autotest.txt` | 5400, 59.6 s | `revc71-revc67-hideout-index4.log` 1,201,455, 13,046, `0cce661382b2c1a26ab841860376e20bd8d9caf78424c136e755780f201373fd` |
| Wider garage index 0 (type 17) | `revc68-wider-idx0.txt` / `revc68-autotest60.txt` | 22840, 34.7 s | `revc71-wider-idx0.log` 1,119,094, 11,915, `42d73253cb6a2f64beb731d3c1d281b182fb0200b40c22b0e53c05c18f71c9b0` |
| Wider garage index 3 (type 18) | `revc68-wider-idx3.txt` / `revc68-autotest60.txt` | 29536, 39.4 s | `revc71-wider-idx3.log` 1,030,511, 10,986, `16e6c90b7eb2e825db16eccddc25592a31d7f918aa74179d03dfccd20180b872` |
| Wider garage index 6 (type 25) | `revc68-wider-idx6.txt` / `revc68-autotest60.txt` | 43276, 36.9 s | `revc71-wider-idx6.log` 1,102,017, 11,741, `dfd60a18a205de0d3fd465fac4b2d166a891bfafc0ce6e0c8c3971545eccab15` |
| Driven Toy Race (mode 3), reconstructed script | `revc71-rc-drive.txt` / `revc46-autotest-200.txt` | 34164, 66.3 s | `revc71-toyrace-driven.log` 1,884,042, 20,461, `31c3c8fe63a9e29bc9cc920adc5c8cb876c27d6f90c249428001156d685234a3` |
| Cop Shift (mode 0), run 1 | `input-script-cop-shift-takedown.txt` / `revc46-autotest-200.txt` | 43308, 71.9 s | `revc71-copshift.log` 2,220,152, 23,949, `1c139100281a88e0ccb587ce3906f67653342e6ac49cf26438e5e080e15077fe` |
| Cop Shift (mode 0), run 2 | same | 46292, 58.4 s | `revc71-copshift2.log` 2,134,066, 22,976, `cfb70e2dc1c2959a3db2b7c64e2fb1c27b7f117a9c2baaa0c045d5b3a779a16b` |

### 4.1 Key outcome lines

HD replay + quicksave (`revc64-hd-quicksave`), matching REVC-68:

```
WII replay: save-to-HD result ok=1 bytes=800008 path=sd:/apps/reVC/replay.rep
WII replay: load-from-HD result ok=1 bytes=800008 slots=8 final=0 path=sd:/apps/reVC/replay.rep
WII replay: started mode=1 party_peds=4 partner_peds=3 from_slot=0 record_slot=7 record_offset=54884
WII replay: ended frames=474 player_peds=4 partner_peds=3
[SAVEDEBUG] GenericSave OK totalSize=201728
WII input: step 19 save quicksave ok=1 at t=85016
WII input: step 20 load quicksave valid=1 at t=95009
WII game: loading saved game / WII load: shutdown (live world) / WII load: done
WII autotest: 150 s played, quitting
Stop ---- Shutdown complete ----
```

All four partners rejoined after replay and after load (`WII coop: session on`,
`player 2/3/4 in`).

Pay'n'Spray (`revc65-garage-passenger`), matching REVC-68:

```
WII coop: respray on player 2's car
WII coop: respray froze player 2's controls
WII coop: garage released controls
WII autotest: 120 s played, quitting
Stop ---- Shutdown complete ----
```

Hideout index 4 (`revc67-hideout-index4`), same boundary/full semantics as
REVC-67/68: `gset garage=4 type=16 state=0 max=4 stored=0 bounds=-7.55,-1261.2..2.64,-1253.7
door1=1 door2=0`; on foot exact 2.8 m (`p2 pos=5.440000,-1257.449951
distSq=7.83999968`, `strict=0 onFootDoor=0`) stayed closed at t=13511 and
t=15013, then 2.79 m (`5.43`, `distSq=7.78409863`, `strict=1`) opened
(`WII hideout: garage type=16 open foot=1 car=0 stored=0 max=4 state=3 at
t=15532`). In car exact 10.0 m (`hcar model=145 pos=12.640000,-1257.449951
seated=1 inVeh=1`, `distSq=100 == carRadiusSq`, `strict=0`) stayed closed at
t=25006 and t=27008; 9.9 m (`12.54`, `distSq=98.0099945`, `strict=1`) opened
(`open foot=0 car=1 stored=0 max=4 state=3 at t=27528`). Stored 4
(`gset 29500 4 16 4 4`) gave `full branch stored=4 max=4 door=1 nearDoor=1 at
t=30030` and `full message GA_21 stored=4 max=4 door=1 nearDoor=1 at t=30030`,
with repeated messages every ~18,000 ms (t=48031, 66033, 84034, 102035) while
the garage remained state 0 stored=4.

Wider garages (`wider-idx0/3/6`): the same strict 2.8 m foot / 10 m car radius
equality rule and 4-stored full branch. Index 0 (type 17): outside point
`-910.214478,-1269.700073` (`distSq=7.84027338 > 7.83999968`) closed at t=10408
and 11209, 2.79 m `-910.214478,-1269.690063` (`distSq=7.78431797`, `strict=1`)
opened at t=12164; car exact `-910.214478,-1276.900024` (`distSq=100`,
`strict=0`) closed at t=16614/17416, 9.9 m (`-1276.800049`, `distSq=98.0104828`,
`strict=1`) opened at t=18354; `full branch/message ... nearDoor=1 at t=21557`
(store position `-910.001770,-1267.900024 distSq=1`, repeat t=39558). Index 3
(type 18): foot corner `329.099976,434.508270` had **exact equality**
`distSq=7.83999968 == footRadiusSq`, `strict=0` at t=10409/11209, no open line
until 2.79 m `329.089996,430.950012` (`distSq=7.78414774`, `strict=1`,
`open ... Foot=1 ... at t=12609`); car exact `336.299988,430.950012`
(`distSq=100`, `strict=0`) closed, 9.9 m (`336.199982`, `distSq=98.0098801`,
`strict=1`) opened at t=18799; full branch/message at t=22002, stored position
`327.299988,431.136597 distSq=1`, repeat t=40003. Index 6 (type 25): outside
`-838.343018,-1478.199951` (`distSq=7.84027338`) closed at t=10408/11209, 2.79 m
(`-1478.209961`, `distSq=7.78431797`, `strict=1`) opened at t=12260; car exact
`-838.343018,-1471.000000` (`distSq=100`, `strict=0`) closed, 9.9 m
(`-1471.099976`, `distSq=98.0104828`, `strict=1`) opened at t=18450; full
branch/message at t=21653, stored position `-832.980774,-1480.412231
distSq=0.345471859`, repeat t=39654. All three wider-garage runs ended
`WII autotest: 60 s played, quitting` and `Shutdown complete`.

Driven Toy Race (`toyrace-driven`), the successful full race:

```
WII coop: menu minigame 3 armed
WII coop: STADIUM CAR PARK venue at -1120 1230
WII coop: lobby armed for mode 3
WII coop: rc race armed (toy model loaded)
WII coop: rc car 1..4 at -1124/+/-..., z 8
WII coop: player 1..4 seated in rc car
WII coop: rc race on
... 23/23 "WII seek: p3 arrived ..." (last at t=132514, after the final gate)
WII coop: rc race to player 3, +$1000
WII coop: player 1..4 left rc car
WII coop: rc race off (over)
WII coop: the party wall is back
WII autotest: 200 s played, quitting
Stop ---- Shutdown complete ----
```

There is no `nobody raced` and no `rc race over on time` line in this log;
player 3 crossed all four gates in order for three laps and won the race.
The first frame seating contact is clean (`WII drive geo: base=0.175 z=7.872
colz=-7.87,-7.87,-7.87,-7.87 nz=1.00,1.00,1.00,1.00 ratio=1.00,1.00,1.00,1.00
... at t=10682`, `WII drive after: speed=0.0068 ... turn=0.0000`), then the
next frame settles at `z=7.821 ... nz=1.00,... ratio=0.84,0.88,0.84,0.88`.

Cop Shift run 1 (`copshift`): launch fix retained, no takedown this run:

```
WII coop: menu minigame 0 armed
WII coop: AIRPORT APRON venue at -1524 -1135
WII coop: lobby armed for mode 0
WII coop: cop shift on
WII drive geo: base=0.870 z=15.448 colz=-15.45,... nz=1.00,... ratio=1.00,...
WII drive geo: base=0.870 z=14.671 colz=-0.84,... nz=1.00,...
(no "-nan" and no "player 1 was moved" anywhere in the log)
WII coop: case open
WII coop: case lost (timeout)
WII coop: case open
WII coop: session off: player 1 down / cop shift off (session)
WII coop: session on / player 2/3/4 in / the party wall is back
WII autotest: 200 s played, quitting
Stop ---- Shutdown complete ----
```

Cop Shift run 2 (`copshift2`), clean spawn and takedown reproduced:

```
WII coop: cop shift on
WII drive geo: base=0.870 z=15.448 colz=-15.45,... nz=1.00,... (ratio=1.00)
WII drive geo: base=0.870 z=14.671 colz=-0.84,... nz=1.00,...
WII coop: case open
WII coop: case lost (timeout)
WII coop: case open
WII seek: case p1 d=2.4 ahead=-0.6 suspect=0.07 speed=0.01 ... at t=89704
WII coop: case closed (cornered), streak 1, pay +$100, money $100
WII seek: case p1 caught 1 at t=90472
WII coop: case open
WII coop: case lost (leash)
WII coop: case open
WII coop: cop shift off (siren off)
WII coop: the party wall is back
WII autotest: 200 s played, quitting
Stop ---- Shutdown complete ----
```

No `-nan` in `WII drive geo` and no `out (player 1 was moved)` line in either
Cop Shift log.

## 5. `CBike` rehearsal attempt and exact blocker

**Not exercised in Dolphin; no documented Wii route can spawn or enter a bike.**
Searched the source and existing fixtures:

- The engine source still contains a debug-menu spawn table with `Spawn PCJ
  600`, `Spawn Faggio`, `Spawn Freeway` (`src/core/re3.cpp:1071-1073`), but
  `src/core/config.h:302-307` defines `DEBUGMENU` only for non-master builds
  and then does `#ifdef NINTENDO_WII #undef DEBUGMENU`; the release is a Wii
  build, and `CMAKE_CXX_FLAGS` contains `-D__wii__ -DGEKKO` with no `DEBUGMENU`
  enable, so those commands are compiled out and `DebugMenuProcess` is not
  called.
- The input-script debug hooks (`src/wii-port/WiiPad.cpp:2369-2452`) contain no
  vehicle spawn except `hcar`, and `ApplyHcar` hardcodes `MI_CHEETAH` with
  `new CAutomobile(...)` (`WiiPad.cpp:3456`); `gset`/`glog` only touch garages,
  `warp` only moves an existing ped/occupied vehicle, and no step creates a
  `CBike` or seats a ped on a world bike.
- The Wii cheat menu's vehicle buttons (`MenuItem` rows in
  `src/core/MenuScreensCustom.cpp:560-569`) call `VehicleCheat` only for
  `MI_RHINO`, `MI_BLOODRA`, `MI_ROMERO`, `MI_LOVEFIST`, `MI_TRASH`,
  `MI_BLOODRB`, `MI_SABRETUR`, `MI_CADDY`, `MI_HOTRINA`, `MI_HOTRINB` - no
  bike model.
- The committed input scripts only route menus, seek in cars/boats, warp to
  garages/venues, and `hcar`; no script places a player on a bike or guarantees
  a bike at a teleport target.

Therefore `CBike::CBike` wheel-point initialisation remains host-test covered
(`wii_seat_torque_test`, source pins on `Bike.cpp`) but was not driven in
Dolphin on this release. Exact blocker: **no documented Wii debug/cheat/script
path spawns or deterministically seats a bike; the debug-menu bike spawns are
compiled out under `NINTENDO_WII` and the script/cheat vehicle hooks expose cars
only.**

## 6. SD restoration and verification

Restored with `revc45-sd.py put` from `revc67-sd-orig-input-script.bin` and
`revc67-sd-orig-autotest.bin`, then verified with `revc58-check-sd.py`:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

`Get-Process Dolphin` after the runs returned no Dolphin process; all launched
run PIDs exited on their own (`killed=False`, `exitCode=0`). Only pre-existing
untracked `build-log.txt` and `build-wii-release/` remain in the worktree after
the docs commit.

## 7. Not covered

- Hardware-only checks remain blocked: real Wii frame cost, Wiimote speaker,
  VRes/remote reconnection, four physical controllers.
- `CBike` wheel contact / bike riding cannot be exercised with the current Wii
  debug/cheat/script surface (blocker in section 5).
- Wider free-roam garage indices other than 0, 3, 6 (plus 4) and the
  property-purchase `CHANGE_GARAGE_TYPE` path were not re-run; same strict
  `CGarage::Update` rule and hideout conversions were revalidated.
- Cop Shift takedown timing remains traffic/geometry dependent: run 1 lost the
  case on timeout and lost player 1; run 2 reproduced the takedown. The launch
  fix was clean on both.
