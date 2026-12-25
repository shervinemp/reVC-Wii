# REVC-72: `CBike` wheel-contact diagnostic and wider free-roam garage validation

Scope: validate `CBike` wheel contact/suspension in Dolphin with a temporary
local-only diagnostic ELF, exercise at least three further free-roam garage
indices on the unchanged release ELF, investigate the property-purchase
`CHANGE_GARAGE_TYPE` path, re-check the host tests and release identity, and
restore/verify the SD inputs. No game source was changed.

**Result: no game defect found; release unchanged.** The diagnostic ELF was
built out-of-tree from the current HEAD (`aa5c402f`) with two local-only
instrumentation edits (`WiiPad.cpp`, `Bike.cpp`), kept entirely under
`C:/Users/sherv/AppData/Local/Temp/opencode/` and never committed to the
release tree. In the final Dolphin run, a spawned `MI_PCJ600` (`CBike` model
191) settled with four wheels on the ground, showed finite wheel collision
points/normals and suspension ratios, drove under direct gas/steer/handbrake
input with `up` near vertical, reached `speed=0.8648`, braked to rest, and
logged 0 `-nan` and 0 fault markers. Four additional free-roam garage indices
(1, 5, 8, 9), covering original types 5, 1, 19 and 4 and hideout types 24, 26,
27 and 28, passed the exact foot/car boundary, no-room message and full-branch
checks on `build-wii-release/src/reVC.elf`. All 23 host tests pass. The
release ELF/DOL hashes and release gate are byte-identical to REVC-71. The SD
inputs were restored and verified. `CHANGE_GARAGE_TYPE` property purchase
remains blocked by the release's free-roam-only autotest script and missing
shipped `main.scm` (section 5).

## 1. Release identity (re-verified, unchanged)

The release was not rebuilt; no file under `src/` was modified. On-disk
`build-wii-release/src/reVC.elf` and `reVC.dol` re-read after the runs and the
release gate re-run (`revc72-release-gate.txt`, SHA256
`97ab46c11a8f2900fdda64023de811c22581529f79c891190737acc051a5cb19`,
byte-identical to `revc71-release-gate.txt`):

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

The release build therefore remains the REVC-70 build from committed tree
`78418aff`; worktree HEAD before this docs commit is
`aa5c402f397d4110528babe8b9652f1394c31ac9`. The only untracked entries before
committing the docs are the pre-existing `build-log.txt` and
`build-wii-release/`.

## 2. Host tests

Command:
`C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`
output `revc72-tests-output.txt` (2,650 B, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`, identical
to the REVC-71 output). All 23 tests exit 0; exact tail:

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

`wii_seat_torque_test` still passes the committed `CBike::CBike` wheel-point
initialisation pins; those are host-only pins unless a bike is also driven in
Dolphin (section 3).

## 3. Local-only `CBike` diagnostic harness and drive evidence

The committed release still has no debug/cheat/script route that creates or
seats a `CBike` (see `docs/REVC-71-REVALIDATION.md` section 5), so a temporary
diagnostic build was made **outside the worktree** solely to exercise the
existing `CBike` code:

- Source: `git archive HEAD` (`aa5c402f`) extracted to
  `C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-src/`; the ignored
  `vendor/libntfs` directory was copied from the worktree so the archive copy
  could configure.
- Build directory: `C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-build/`.
- Diagnostic ELF: `revc72-diag-build/src/reVC.elf`, **37,545,860 B**, SHA256
  `81c0ddf21efbebd2191bc7488ede7b6454d04601f540117d40c52ccad9653bc2`.
  It is not the release ELF and was never copied into the worktree or SD.
- Local-only edits (`git diff --no-index` against the worktree: 2 files, 110
  insertions, 2 deletions; no tracked worktree file changed):
  - `src/wii-port/WiiPad.cpp`: includes `Bike.h`; adds `SCRIPT_BIKE`; parses
    `bike <ms> <player> <x> <y>`; `ApplyBikeForDiag` loads `MI_PCJ600`, finds
    ground, creates a dynamic `new CBike(MI_PCJ600, MISSION_VEHICLE)` at ground
    plus the model base plus `0.20`, faces it south (yaw `PI`) down the open
    airport apron, adds it to `CWorld`, seats the player through
    `OBJECTIVE_ENTER_CAR_AS_DRIVER` / `WarpPedIntoCar`, and logs the spawn
    (`WII input: step %d (player %d) bike model=...`).
  - `src/vehicles/Bike.cpp`: appends a once-per-second trace inside
    `CBike::ProcessControl` only while `this == FindPlayerVehicle()`. The
    `WII drive geo: bike=1 ...` line reports model, centre-to-base distance,
    body `z`, the four wheel collision-point z offsets relative to the body
    (`colz`), collision normal z (`nz`), suspension spring ratios, spring
    length/line length, and body `up` vector. The `WII drive after: bike=1 ...`
    line reports speed, forward/friction/turn-speed components, status,
    `m_nWheelsOnGround`, each wheel's contact timer, forward speed, gas,
    brake, steer and lean.

Input scripts are stage-only under `Temp/opencode` and were put to the SD with
`revc45-sd.py put`; each put was confirmed with `revc58-check-sd.py`.

| Role | File | Bytes | SHA256 |
|---|---|---:|---|
| Final `CBike` script | `revc72-cbike-diag.txt` | 1088 | `caf203ba4fc3802307fa2bb7da51e715339f6caf6d93c5e9f19a7ec496d7b783` |
| 60 s free-roam autotest (`4 060`) | `revc68-autotest60.txt` | 5 | `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` |

The script warps player 1 to the airport apron (`-1524,-1135`) at 2,000 ms and
again at 8,000 ms so collision streaming has loaded the ground, spawns the bike
at 11,000 ms, then applies direct pad input: gas 13,000-15,500 ms; gas plus
right stick 15,500-17,000 ms; gas plus left stick 17,000-18,500 ms; handbrake
18,500-21,000 ms. Earlier exploratory trials warped and spawned before the
ground was loaded, which could drop the bike through the world; that was a
harness timing artifact, fixed by the warm-up warp in the final script.

Final run `revc72-cbike-diag7` on the hidden/muted Dolphin profile
`dolphin-profile-revc27`, SD `F:/opencode_tmp/reVC-sd-39.img`:

- Runner output `revc72-run-cbike-diag7.txt`: `pid=26356`,
  `name=revc72-cbike-diag7 killed=False exitCode=0 elapsed=152.5s`.
- Log `C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc72-cbike-diag7.log`:
  **1,303,232 B**, **13,076 lines**, SHA256
  `eb9ebed2fa6d04e947b33c096dd8dd71567a054ca2ffdff92c280e5a5a819e23`.
- Fault markers in the whole log: `Invalid read` 0, `Invalid write` 0,
  `VK_ERROR_DEVICE_LOST` 0, `HLE_OS.cpp.*PANIC` 0 (plain `PANIC` 0),
  `CoreTiming.*assert` 0, `-nan` 0. The log ends
  `WII autotest: 60 s played, quitting` and
  `Stop ---- Shutdown complete ----`.

Key lines from the log (in order):

```
WII autotest: 4 player(s), 60 s of free roam, then quit
WII input: step 2 (player 1) bike model=191 pos=-1524.000000,-1135.000000,14.683401 seated=1 inVeh=1 status=0 wheelsOnGround=0 at t=11009
WII drive geo: bike=1 model=191 base=0.655 z=14.681 colz=-14.68,-14.68,-14.68,-14.68 nz=1.00,1.00,1.00,1.00 ratio=1.00,1.00,1.00,1.00 spring=0.31 line=0.64 up=0.00,0.00,1.00 t=10636
WII drive after: bike=1 speed=0.0096 fwd=0.0000 fric=0.0000 turn=0.0000 status=0 wheels=0 timers=0.0,0.0,0.0,0.0 fwdSpeed=0.0000 gas=0.00 brake=0.00 steer=0.00 lean=0.00 t=10636
WII drive geo: bike=1 model=191 base=0.655 z=14.338 colz=-0.51,-0.51,-0.51,-0.51 nz=1.00,1.00,1.00,1.00 ratio=0.45,0.48,0.60,0.63 spring=0.31 line=0.64 up=-0.00,-0.03,1.00 t=11637
WII drive after: bike=1 speed=0.0000 fwd=0.0000 fric=0.0000 turn=0.0000 status=0 wheels=4 timers=4.0,4.0,4.0,4.0 fwdSpeed=0.0000 gas=0.00 brake=0.00 steer=0.00 lean=-0.16 t=11637
WII drive geo: bike=1 model=191 base=0.655 z=14.397 colz=-0.57,-0.57,-0.57,-0.57 nz=1.00,1.00,1.00,1.00 ratio=0.99,0.89,0.52,0.42 spring=0.31 line=0.64 up=-0.00,0.09,1.00 t=13639
WII drive after: bike=1 speed=0.2478 fwd=0.2468 fric=0.0000 turn=0.0001 status=0 wheels=4 timers=4.0,4.0,4.0,4.0 fwdSpeed=0.2468 gas=1.00 brake=0.00 steer=0.00 lean=-0.01 t=13639
WII drive geo: bike=1 model=191 base=0.655 z=14.394 colz=-0.57,-0.57,-0.57,-0.57 nz=1.00,1.00,1.00,1.00 ratio=0.79,0.76,0.65,0.62 spring=0.31 line=0.64 up=0.03,0.02,1.00 t=15641
WII drive after: bike=1 speed=0.6033 fwd=0.6030 fric=0.0000 turn=0.0173 status=0 wheels=4 timers=4.0,4.0,4.0,4.0 fwdSpeed=0.6030 gas=1.00 brake=0.00 steer=-0.61 lean=0.66 t=15641
WII drive geo: bike=1 model=191 base=0.655 z=14.394 colz=-0.57,-0.57,-0.57,-0.57 nz=1.00,1.00,1.00,1.00 ratio=0.80,0.77,0.64,0.60 spring=0.31 line=0.64 up=0.01,0.03,1.00 t=17643
WII drive after: bike=1 speed=0.8648 fwd=0.8644 fric=0.0000 turn=0.0070 status=0 wheels=4 timers=4.0,4.0,4.0,4.0 fwdSpeed=0.8644 gas=1.00 brake=0.00 steer=0.61 lean=-0.74 t=17643
WII drive geo: bike=1 model=191 base=0.655 z=14.380 colz=-0.55,-0.55,-0.55,-0.55 nz=1.00,1.00,1.00,1.00 ratio=0.47,0.54,0.84,0.92 spring=0.31 line=0.64 up=-0.03,-0.07,1.00 t=18644
WII drive after: bike=1 speed=0.7098 fwd=0.7072 fric=0.0000 turn=0.0122 status=0 wheels=4 timers=4.0,4.0,4.0,4.0 fwdSpeed=0.7072 gas=0.00 brake=1.00 steer=0.00 lean=0.33 t=18644
WII drive geo: bike=1 model=191 base=0.655 z=14.373 colz=-0.55,-0.55,-0.55,-0.55 nz=1.00,1.00,1.00,1.00 ratio=0.26,0.42,1.00,1.00 spring=0.31 line=0.64 up=-0.04,-0.15,0.99 t=19645
WII drive after: bike=1 speed=0.1718 fwd=0.1700 fric=0.0000 turn=0.0045 status=0 wheels=3 timers=4.0,4.0,3.2,0.0 fwdSpeed=0.1700 gas=0.00 brake=1.00 steer=0.00 lean=0.01 t=19645
WII drive geo: bike=1 model=191 base=0.655 z=14.392 colz=-0.56,-0.56,-0.56,-0.56 nz=1.00,1.00,1.00,1.00 ratio=0.65,0.67,0.75,0.78 spring=0.31 line=0.64 up=-0.01,-0.02,1.00 t=21647
WII drive after: bike=1 speed=0.0000 fwd=-0.0000 fric=0.0000 turn=0.0009 status=0 wheels=4 timers=4.0,4.0,4.0,4.0 fwdSpeed=-0.0000 gas=0.00 brake=0.00 steer=0.00 lean=-0.05 t=21647
WII autotest: 60 s played, quitting
Stop ---- Shutdown complete ----
```

The spawn frame logs the initialized wheel points (`colz=-14.68` is point z 0
minus body z; normals `nz=1.00`, ratios `1.00`, `wheels=0` because no wheel
has touched yet). By the next sampled frame the bike rests on the apron:
`z=14.338`, wheel collision points `-0.51` relative to the body, normals
`nz=1.00`, suspension ratios `0.45..0.63`, `wheels=4`, timers `4.0`. During
direct gas/steer input the four contact ratios track the suspension
(0.26-0.99), `up` tilts only slightly during the turns
(`0.03,0.02,1.00` -> `0.01,0.03,1.00`) and braking
(`-0.04,-0.15,0.99`), and body `z` stays near `14.37-14.40` without runaway or
flip. On the first handbrake sample one wheel's contact timer drops
(`wheels=3 timers=4.0,4.0,3.2,0.0`), then returns to four wheels at rest
(`wheels=4 timers=4.0,...`, speed 0.0488 -> 0). All values in every sampled
line are finite; the whole log contains no `-nan` and no fault marker. Player
2 also rejoined during the ride via the normal passenger path (`WII coop:
player 2 in (riding along)`) and no co-op fault was logged.

No game defect was exposed by the diagnostic: the wheel-point initialisation,
ground settle, suspension ratios, wheel-contact timers, steering lean and
braking all behaved within finite bounds. The local diagnostic edits were not
committed, and the release identity above is unchanged.

## 4. Further free-roam garage indices on the release ELF

Four additional indices from the compiled free-roam script's 21 `SET_GARAGE`
entries were exercised on `build-wii-release/src/reVC.elf` with the existing
REVC-67 `gset`/`glog`/`hcar` debug hooks and the REVC-68 wider-garage flow.
The four scripts were generated by a Temp-only helper
(`revc72-make-garages.py`) using the exact float32 bounds/door positions logged
by the release ELF. Each run used the unchanged 60 s autotest
`revc68-autotest60.txt` (`4 060`, SHA256
`e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8`), the
hidden/muted `revc67-run.ps1` runner, profile `dolphin-profile-revc27`, and SD
`F:/opencode_tmp/reVC-sd-39.img`. Each run reused a fresh process/session.

| Garage index | Original `SET_GARAGE` type (REVC-66 decode) | Tested hideout type (safehouse slot) | Script SHA256 (1,088 B) |
|---:|---|---|---|
| 1 | 5 `GARAGE_RESPRAY` | 24 `GARAGE_HIDEOUT_FOUR` (slot 3) | `5ebb87b7e2ef7eda23373358afa69a48e4b53c432f8e9903ed88046b1c132062` |
| 5 | 1 `GARAGE_MISSION` | 26 `GARAGE_HIDEOUT_SIX` (slot 5) | `178d269619385c1b403a7970a0550a800ce82dcea9b36fccb61891ed87e6ed41` |
| 8 | 19 `GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE` | 27 `GARAGE_HIDEOUT_SEVEN` (slot 6) | `2f5e1b499381feeaf03c9cd61171d4b2b4274327759035ef8653920d10d53fd5` |
| 9 | 4 `GARAGE_BOMBSHOP3` | 28 `GARAGE_HIDEOUT_EIGHT` (slot 7) | `51acc1e2240c3163d7002f96d15e444875d2154f5f248812e698b5fc24d14981` |

Together with REVC-67/68/71's indices 4 (type 16), 0 (type 17), 3 (type 18)
and 6 (type 25), this now covers free-roam indices **0, 1, 3, 4, 5, 6, 8 and
9** and hideout types 16, 17, 18, 24, 25, 26, 27 and 28.

| Run | PID / elapsed | Runner output | Log (under `dolphin-profile-revc27/Logs/`) | Bytes / lines / SHA256 |
|---|---|---|---:|---|
| `revc72-wider-idx1` | 24608 / 104 s | `revc72-run-wider-idx1.txt` | `dolphin-revc56-revc72-wider-idx1.log` | 1,167,397 / 11,996 / `02e9f35cf1c26151d7824185dca78cbbe3ee0205bc5a56f0766c8dfd252d4887` |
| `revc72-wider-idx5` | 34892 / 131.3 s | `revc72-run-wider-idx5.txt` | `dolphin-revc56-revc72-wider-idx5.log` | 1,192,647 / 12,263 / `327f2934d8466c18e1c65ce12471b21cb0fbbbc821fa0f5b6755d0a9da0b9294` |
| `revc72-wider-idx8` | 30996 / 104.7 s | `revc72-run-wider-idx8.txt` | `dolphin-revc56-revc72-wider-idx8.log` | 1,053,564 / 10,736 / `b472854c4e1a068f17417f4e614e7d100479ce45298f7b558313eab3b77f828b` |
| `revc72-wider-idx9` | 14504 / 80.7 s | `revc72-run-wider-idx9.txt` | `dolphin-revc56-revc72-wider-idx9.log` | 1,049,510 / 10,711 / `d47cdc0f2db2bd24f5168df852904f213216f847adeceb192c7694a6794c4488` |

All four runner outputs report `killed=False exitCode=0`. All four logs have
0 occurrences of `Invalid read`, `Invalid write`, `VK_ERROR_DEVICE_LOST`,
`HLE_OS.cpp.*PANIC`, plain `PANIC`, `CoreTiming.*assert` and `-nan`; each ends
`WII autotest: 60 s played, quitting` and `Stop ---- Shutdown complete ----`.

### 4.1 Boundary, full-branch and message evidence

For each index the foot point is 2.80007 m outside the garage rectangle and
the inside point 2.79 m outside; the car points are exact rectangle distance
10.0 m (`distSq=100`, strict equality keeps the garage closed) and 9.9 m
(`distSq≈98.01`, opens). In all four runs player 1 and partners 3/4 stay at the
parking point (rectangle distance squared at least 338.56), so only player 2
at the door or in the test car decides:

| Index | Exact foot outside (`strict=0`) | Foot inside (`strict=1`, open) | Car at exact 10.0 m (`strict=0`) | Car at 9.9 m (`strict=1`, open) | Full branch / `GA_21` / stored point / repeat |
|---:|---|---|---|---|---|
| 1 | at t=10410,11210: `p2 pos=-1007.945923,-838.731934 distSq=7.84027338`, `strict=0 onFootDoor=0` | `p2 pos=-1007.945923,-838.742004 distSq=7.78397751`, `strict=1 onFootDoor=1`; `WII hideout: garage type=24 open foot=1 car=0 stored=0 max=4 state=3 at t=12046` | `p2 veh=1 pos=-1007.945923,-831.531982 distSq=100`, `strict=0` at t=16616,17400 | `p2 veh=1 pos=-1007.945923,-831.631958 distSq=98.0104828`, `strict=1`; `open foot=0 car=1 ... at t=18236` | `full branch stored=4 max=4 door=1 nearDoor=1` / `full message GA_21` both at t=21439; p2 veh=1 `pos=-1007.945923,-840.531982 distSq=1`; repeat `GA_21` t=39440 |
| 5 | at t=10408,11209: `p2 pos=-1058.850098,-478.073425 distSq=7.84027338`, `strict=0 onFootDoor=0` | `p2 pos=-1058.840088,-478.073425 distSq=7.78431797`, `strict=1 onFootDoor=1`; `open foot=1 car=0 ... state=3 at t=12129` | `p2 veh=1 pos=-1066.050049,-478.073425 distSq=100`, `strict=0` at t=16614,17415 | `p2 veh=1 pos=-1065.950073,-478.073425 distSq=98.0104828`, `strict=1`; `open foot=0 car=1 ... at t=18319` | `full branch stored=4 max=4 door=1 nearDoor=1` / `full message GA_21` both at t=21522; p2 veh=1 `pos=-1057.050049,-478.073425 distSq=1`; repeat `GA_21` t=39523 |
| 8 | at t=10409,11209: `p2 pos=457.631409,342.802094 distSq=7.84044456`, `strict=0 onFootDoor=0` | `p2 pos=457.631409,342.792023 distSq=7.78414774`, `strict=1 onFootDoor=1`; `open foot=1 car=0 ... state=3 at t=12625` | `p2 veh=1 pos=457.631409,350.002014 distSq=100`, `strict=0` at t=16614,17416 | `p2 veh=1 pos=457.631409,349.902008 distSq=98.0098801`, `strict=1`; `open foot=0 car=1 ... at t=18815` | `full branch stored=4 max=4 door=1 nearDoor=1` / `full message GA_21` both at t=22018; p2 veh=1 `pos=457.631409,341.002014 distSq=1`; repeat `GA_21` t=40019 |
| 9 | at t=10408,11209: `p2 pos=-1156.537964,-1402.474976 distSq=7.84027338`, `strict=0 onFootDoor=0` | `p2 pos=-1156.547974,-1402.474976 distSq=7.78431797`, `strict=1 onFootDoor=1`; `open foot=1 car=0 ... state=3 at t=12611` | `p2 veh=1 pos=-1149.338013,-1402.474976 distSq=100`, `strict=0` at t=16614,17418 | `p2 veh=1 pos=-1149.437988,-1402.474976 distSq=98.0104828`, `strict=1`; `open foot=0 car=1 ... at t=18801` | `full branch stored=4 max=4 door=1 nearDoor=1` / `full message GA_21` both at t=22004; p2 veh=1 `pos=-1158.338013,-1402.474976 distSq=1`; repeat `GA_21` t=40005 |

Exact bounds logged by `gset`/`glog` and used for those points:

- index 1: `-1014.341003,-857.731995 .. -1001.315002,-841.531982`, door
  `-1007.945923,-841.778992`.
- index 5: `-1056.050049,-486.610992 .. -1038.965942,-467.674988`, door
  `-1054.399658,-478.073425`.
- index 8: `449.136993,326.187012 .. 465.429993,340.002014`, door
  `457.631409,340.408081`.
- index 9: `-1178.291992,-1407.281982 .. -1159.338013,-1397.812988`, door
  `-1161.317017,-1402.474976`.

The `gset` type conversion, foot/car strict radius rule, store seed count,
`GS_FULLYCLOSED` full branch, `GA_21` HUD message and its ~18 s repeat all
behave consistently on the additional original-type/geometry combinations; no
game defect was exposed.

## 5. `CHANGE_GARAGE_TYPE` property-purchase blocker

The property-purchase `CHANGE_GARAGE_TYPE` path was investigated but not
exercised. Exact blocker:

- The release runtime's autotest path forces `CTheScripts::ScriptToLoad = 1`
  (`src/wii-port/wii_game.cpp:1280`), and `CTheScripts::OpenScript()` maps case
  1 to `data/freeroam_miami.scm` and case 0 to `data/main.scm`
  (`src/control/Script.cpp:737-739`). Every Dolphin rehearsal above is an
  autotest run, so it loads the free-roam script.
- The worktree/release `gamefiles/data/` contains only the compiled
  `freeroam_miami.scm` (38,197 B, SHA256
  `3bf53e996439584372d5c3d455466865bf146366349d63d0ea3f8dcb496f2e58`); no
  `main.scm` exists in `git ls-files` or in the worktree. REVC-66's decode of
  `freeroam_miami.scm` found 21 `SET_GARAGE` (opcode `0x0219`) instructions and
  zero `CHANGE_GARAGE_TYPE` (opcode `0x02fa`) instructions, so those garages
  never enter the hideout types by themselves. An offline analysis copy
  `revc66-main.scm` exists under `Temp/opencode` from REVC-66, but it is not in
  `gamefiles/`, not staged in the SD app folder and not used by the autotest
  runtime.
- `CGarages::ChangeGarageType` is only called by the script opcode handler
  `COMMAND_CHANGE_GARAGE_TYPE` (`src/control/Script3.cpp:2136-2139`); the
  with-car-model variant is commented out (`src/control/Script4.cpp:1550-1556`).
  It is not exposed by any input-script directive: `input-script.txt` only
  supports pad input, menu/seek helpers, warp/money/down/arrest/attacks/hurt/
  cheat/speaker/replay/save/load, plus the debug-only `gset`/`glog`/`hcar`
  hooks (and the temporary local `bike` harness). There is no script-opcode
  injection or `main.scm` loader switch in the script format.
- The existing `gset` hook (`ApplyGarageSet`, `src/wii-port/WiiPad.cpp:3354`)
  writes `m_eGarageType`, `m_eGarageState`, `m_nMaxStoredCars` and
  `aCarsInSafeHouses` directly; it deliberately does not call
  `ChangeGarageType`, and the release `input-script.txt` cannot invoke the
  opcode. `DEBUGMENU`/debug script loading is also compiled out under
  `NINTENDO_WII` (REVC-71).
- The SD app folder (`python revc45-sd.py ls`) holds only `autotest.txt`,
  `boot.dol`, `input-script.txt`, `meta.xml`, probe/debug files, `reVC.ini`,
  `REPLAY.REP` and `GTAVCsf9.b`; there is no `main.scm` or story data there.

Unblocking the real property-purchase conversion would require a runnable
full `main.scm`/story property-purchase flow (or a debug script-opcode bridge
calling `ChangeGarageType`, which would still not exercise the property script
itself). That is outside the available free-roam autotest surface, so the
property-purchase path remains not covered rather than tested via `gset`.

## 6. SD restoration and final state

The SD was restored with `revc45-sd.py put` from
`revc67-sd-orig-input-script.bin` and `revc67-sd-orig-autotest.bin`, then
verified with `revc58-check-sd.py`:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

No Dolphin process using `dolphin-profile-revc27` remained after the runs.
Before committing these docs the worktree had no tracked modifications; only
the pre-existing untracked `build-log.txt` and `build-wii-release/` remained.
The diagnostic source/build, scripts, runner outputs and logs stay under
`C:/Users/sherv/AppData/Local/Temp/opencode/` only.

## 7. Not covered

- Hardware-only checks remain blocked: real Wii frame cost, Wiimote speaker,
  VRes/remote reconnection and four physical controllers.
- The property-purchase `CHANGE_GARAGE_TYPE`/full-story `main.scm` path is
  blocked as described in section 5.
- Free-roam garage indices 2, 7 and 10-20 (13 of the 21 `SET_GARAGE` entries)
  were not rerun; the tested indices now cover 0, 1, 3, 4, 5, 6, 8 and 9 and
  eight of the twelve hideout types. Indices 2 and 7 are additional original
  type-5/type-1 garages; 10-20 are original type-1 entries.
- `CBike` was exercised only through the temporary local diagnostic harness on
  one `MI_PCJ600` at the airport apron under a 60 s autotest: not on a shipped
  Wii console, not on other bike models (`FAGGIO`/`FREEWAY`), not on
  stairs/ramps/off-road collisions, and not through the release's normal
  (non-diagnostic) spawn/cheat surface, which still cannot create a bike.
