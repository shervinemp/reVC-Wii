# REVC-73: remaining free-roam garages and broader `CBike` model/terrain diagnostics

Scope: finish the free-roam garage sweep with the 13 remaining `SET_GARAGE`
indices (2, 7 and 10-20) on the unchanged release ELF; extend the temporary
local-only `CBike` diagnostic harness to the other four bike models and to an
off-road/uneven sand location; re-run the host tests; re-check release
identity; and restore/verify the shared SD inputs. No game source was changed.

**Result: no game defect found; release unchanged; docs/evidence only.** All
13 remaining free-roam indices passed the exact foot/car boundary, open-state,
no-room/full-branch, stored-car and `GA_21` message-repeat checks on
`build-wii-release/src/reVC.elf` with 0 fault markers and `Shutdown complete`.
All 21 free-roam `SET_GARAGE` indices (0-20) and all 12 hideout types
(16-18, 24-32) have now been exercised through the debug garage hooks. The
local-only `CBike` diagnostic recorded 44 one-second samples over ~43 s for
each of the five bike models (`PCJ600`, `FAGGIO`, `FREEWAY`, `SANCHEZ`,
`PIZZABOY`) on the airport apron and for `SANCHEZ` on beach sand; every sample
was finite, every grounded sample had four wheel contacts with valid normals,
and every log had 0 fault markers and `Shutdown complete`. All 23 host tests
pass. The release ELF/DOL and release gate are byte-identical to REVC-72. The
SD inputs were restored through PyFatFS and verified.

## 1. Release identity (re-verified, unchanged)

The release was not rebuilt; no file under `src/` was modified. HEAD before
this docs commit is `0f3a8945eb587008e7dae59bc6a1447276660170`. On-disk
`build-wii-release/src/reVC.elf` and `reVC.dol` were re-read after all runs,
and the release gate was re-run against
`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release`:

- ELF `build-wii-release/src/reVC.elf`: **37,516,480 B**, MD5
  `BEE9B044FFE311C4765163331398829D`, SHA256
  `a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,880 B**, MD5
  `30FEA44335B64D1960B8C84B5C9267F9`, SHA256
  `dc2861188bfbbc8979ccac0796229f5ff9b16525165172d0cb5465bf129aaa6b`.
- Gate output `revc73-release-gate.txt` (SHA256
  `97ab46c11a8f2900fdda64023de811c22581529f79c891190737acc051a5cb19`,
  byte-identical to `revc72-release-gate.txt`): `loadable bytes 5452608`; raw
  loadable SHA256
  `f2c0debc3d71a3c5882364afaefbe0b1009594cda6c149b09838c9f22ff2a299`;
  stamp `'Dec 25 2026 08:51:32 UTC'`; git SHA
  `78418affea10203d5cb9c67054882c4b559ce931`; normalized loadable SHA256
  `1d0465722cd99cac81e5fa70b7e3b0c6cd22226d99587b017de4b4d5b250f50a`;
  `__wrap_ symbols: 0`; `contains "WII memguard": False`.

The release therefore remains the REVC-70 build from committed tree
`78418affea10203d5cb9c67054882c4b559ce931`. The only untracked entries in
the worktree are the pre-existing `build-log.txt` and `build-wii-release/`.

## 2. Host tests

Command:
`C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`

Final output `revc73-tests-output.txt`: **2,650 B**, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`, identical
to the REVC-72 output. All 23 tests exit 0; exact tail:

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

## 3. Local-only `CBike` diagnostic harness, extended

The harness is still entirely outside the worktree:

- Source: `git archive HEAD` (`0f3a8945`) extracted to
  `C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-src/` (the same
  out-of-tree copy used by REVC-72).
- Build directory: `C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-build/`.
- Diagnostic ELF: `revc72-diag-build/src/reVC.elf`, **37,546,856 B**, SHA256
  `247e7223a642968095d296ac1c2e8ca09b237396b8bb23de19b4b4f4771039ec`.
  It is not the release ELF and was never copied into the worktree or SD.
- Local-only edits versus the worktree: **2 files, 143 insertions, 2 deletions**
  (no tracked worktree file changed):
  - `src/wii-port/WiiPad.cpp` (+95/-2): `bike <ms> <player> <x> <y> [model]
    [yaw]`; `ApplyBikeForDiag` accepts `MI_PCJ600` (191), `MI_FAGGIO` (192),
    `MI_FREEWAY` (193), `MI_SANCHEZ` (198) and `MI_PIZZABOY` (178), applies
    the per-step yaw, keeps the same model-base + `0.20` ground placement and
    `WarpPedIntoCar` seating, and logs model, yaw, ground-found flag and
    `wheelsOnGround`.
  - `src/vehicles/Bike.cpp` (+48/-0): extends the once-per-second trace while
    `this == FindPlayerVehicle()`. `WII drive geo:` now prints model, base,
    body `pos`, all four wheel collision-point offsets (`colx`, `coly`, `colz`
    relative to body), all normals (`nx`, `ny`, `nz`), `ratio`, `prev`, all
    `spring` and `line` lengths and body `up`. `WII drive after:` prints
    model, `speed`, forward/friction/turn magnitudes, status, `wheels`, four
    wheel timers, `fwdSpeed`, gas, brake, steer, lean and four surface IDs.

Trace semantics worth noting when reading the tables:

- `CBike::ProcessControl` copies each frame's computed spring ratio into
  `m_aSuspensionSpringRatioPrev[i]` and resets `m_aSuspensionSpringRatio[i]` to
  `1.0f` (`src/vehicles/Bike.cpp:1203-1204`) before the trace site at the end
  of the function. The trace's `ratio` field is therefore `1.000` after the
  reset; **`prev` is the computed per-frame suspension ratio** and is the
  field used as suspension evidence below.
- At spawn the wheel collision points still hold their constructor world point
  `(0,0,0)`, so the first sample has huge relative `colx`/`coly` and
  `wheels=0 timers=0.0`. After the first grounded sample the points track the
  wheels (`colz` around `-0.5` to `-0.75` relative to the body).
- When a wheel's contact timer is `0.0` (the wheel is off the ground), the
  engine keeps that wheel's last contact world point, so its body-relative
  offset grows while the bike keeps moving. The wheel timer and `wheels` count
  show the lift; the point re-tracks the wheel as soon as contact returns.

Input scripts are stage-only under `Temp/opencode` and were put to the SD with
`revc45-sd.py put`; each put was confirmed with `revc58-check-sd.py`.

| Role | File | Bytes | SHA256 |
|---|---|---:|---|
| PCJ600 apron | `revc73-cbike-pcj600-apron.txt` | 1088 | `c397a48202e0844353921a7929f9cf327db7fbe26effc6894484931161682b1a` |
| Faggio apron | `revc73-cbike-faggio-apron.txt` | 1088 | `38ddec288cacc13caa5045130680c2169e3a586713fa643c3a73061779b39ff1` |
| Freeway apron | `revc73-cbike-freeway-apron.txt` | 1088 | `183e76897b86d93a0328c137a6824bd665e139addc34344da99cbdd2a26bf868` |
| Sanchez apron | `revc73-cbike-sanchez-apron.txt` | 1088 | `838f982ee4138a87a7494e9e909f9ca439b351d2d883c56c6403dc1c94c0ebdf` |
| Pizzaboy apron | `revc73-cbike-pizzaboy-apron.txt` | 1088 | `4cb4f889117911f8d1abb93fa0c61d4ea70cf5cef396e9c4764f9d2cec8ddab3` |
| Sanchez beach sand | `revc73-cbike-sanchez-sand.txt` | 1088 | `6a343936e830cba63ae24a7411277b98c5fb8c78275df81c0d68de102dcc0861` |
| 60 s free-roam autotest (`4 060`) | `revc68-autotest60.txt` | 5 | `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` |

All runs used the hidden/muted Dolphin profile `dolphin-profile-revc27` and
SD `F:/opencode_tmp/reVC-sd-39.img`; every run used the 60 s autotest
(`WII autotest: 60 s played, quitting`) and ended `Shutdown complete`.

### 3.1 Airport apron sweep

Each apron script warps player 1 to `-1524,-1135` at 2,000 ms and again at
8,000 ms so the ground is streamed, spawns the bike at 11,000 ms facing south
(yaw `PI`, down the open apron), applies gas 13,000-17,500 ms, then L/brake
17,500-21,500 ms, and leaves the rider seated while the trace samples until
the 60 s autotest ends. Each run produced **44 samples** spanning `t=10654`
to `t=53697` (43.0 s). In the tables `surface IDs` are `0 SURFACE_DEFAULT`
(initial sample), `1 SURFACE_TARMAC` and `2 SURFACE_GRASS`.

| Model (ID) | Run | Script SHA256 (1,088 B) | PID / elapsed | Runner output | Log bytes / lines / SHA256 |
|---|---|---|---|---|---|
| PCJ600 (191) | `revc73-cbike-pcj600-apron` | `c397a48202e0844353921a7929f9cf327db7fbe26effc6894484931161682b1a` | 31876 / 64.6 s | `revc73-run-cbike-pcj600-apron.txt` | 1,228,108 / 12,915 / `11643a906e9cce065e456eb505196e4e358c0e98fc94ae9e34f72683e2437d07` |
| Faggio (192) | `revc73-cbike-faggio-apron` | `38ddec288cacc13caa5045130680c2169e3a586713fa643c3a73061779b39ff1` | 16208 / 76 s | `revc73-run-cbike-faggio-apron.txt` | 1,220,220 / 12,828 / `92e387e9fa319d0cf40fd51686dd9edce63c456fa26ad53b9fa067b7e522989f` |
| Freeway (193) | `revc73-cbike-freeway-apron` | `183e76897b86d93a0328c137a6824bd665e139addc34344da99cbdd2a26bf868` | 42420 / 74.1 s | `revc73-run-cbike-freeway-apron.txt` | 1,227,419 / 12,901 / `5be02191ac490a7eab2d1e45cd3b1cce89241da43f4a2cb211303c2f62fe9bd7` |
| Sanchez (198) | `revc73-cbike-sanchez-apron` | `838f982ee4138a87a7494e9e909f9ca439b351d2d883c56c6403dc1c94c0ebdf` | 8596 / 75.5 s | `revc73-run-cbike-sanchez-apron.txt` | 1,233,720 / 12,972 / `9c872940325edf3e6a498d902c0d76e52495643d18b5b2cfad48679c9dc852f4` |
| Pizzaboy (178) | `revc73-cbike-pizzaboy-apron` | `4cb4f889117911f8d1abb93fa0c61d4ea70cf5cef396e9c4764f9d2cec8ddab3` | 39000 / 72.6 s | `revc73-run-cbike-pizzaboy-apron.txt` | 1,218,587 / 12,808 / `0d5bc88617a7f2b39f06b63a74bcd823b2d09c640d311d1d7c82a0bba768fe95` |

All six runner outputs (including the sand run below) report
`killed=False exitCode=0`. All six logs have 0 occurrences of `Invalid read`,
`Invalid write`, `VK_ERROR_DEVICE_LOST`, `HLE_OS.cpp.*PANIC`, plain `PANIC`,
`CoreTiming.*assert` and `-nan`; all have `bad_drive_lines=0` and
`zero_normals=0`.

| Run | speed max | body z range | surface IDs | `prev` spring range | `up.z` min | normal `nz` range | wheels / timers after first sample |
|---|---:|---|---|---:|---:|---|---|
| PCJ600 apron | 0.7573 | 14.338-14.681 | 0, 1, 2 | 0.246-1.000 | 0.989 | 1.000-1.000 | 4 with timers 4.0; 3 briefly during braking (t=17661 `timers=4.0,4.0,2.3,0.0`; t=18662 `4.0,4.0,4.0,0.0`), back to 4 at t=19663 |
| Faggio apron | 0.5207 | 14.365-14.695 | 0, 1 | 0.417-1.000 | 0.993 | 1.000-1.000 | 4 with timers 4.0; 3 once during braking at t=17661 (`...,0.0`), back to 4 |
| Freeway apron | 0.6605 | 14.336-14.637 | 0, 1 | 0.114-1.000 | 0.997 | 1.000-1.000 | 4 throughout after settle (minimum timer 3.2) |
| Sanchez apron | 0.7327 | 14.451-14.791 | 0, 1, 2 | 0.278-1.000 | 0.991 | 1.000-1.000 | 4 with timers 4.0; 3 once during braking at t=17661, back to 4 |
| Pizzaboy apron | 0.5207 | 14.365-14.695 | 0, 1 | 0.416-1.000 | 0.993 | 1.000-1.000 | 4 with timers 4.0; 3 once during braking at t=17661, back to 4 |
| Sanchez sand | 0.4048 | 8.863-12.215 | 0, 18 | 0.351-1.000 | 0.975 | 0.985-1.000 | 4 with timers 4.0 throughout after settle |

Every sampled value is finite. The large body-relative wheel offsets that
appear on the one-second samples where a wheel is lifted are the engine's
last-contact point described above; e.g. PCJ600 at t=17661 has
`coly=-0.807,-0.468,1.721,13.450`, `wheels=3`, `timers=4.0,4.0,2.3,0.0`, and
tracking is normal again at t=19663 (`coly=-0.872,-0.539,0.722,1.055`,
`wheels=4`, `timers=4.0,...`). Faggio and Pizzaboy produced the same observed
body geometry and speed limit (both base `0.670`, spring `0.310`, line `0.640`,
speed max `0.5207`), which is consistent with their shared scooter
size/handling; no divergence or fault appeared.

Representative PCJ600 apron lines:

```
WII drive geo: bike=1 model=191 base=0.655 pos=-1524.000,-1135.011,14.338 colx=0.000,0.000,0.000,0.000 coly=-0.864,-0.529,0.741,1.076 colz=-0.510,-0.510,-0.510,-0.510 nx=-0.000,-0.000,-0.000,-0.000 ny=0.000,0.000,0.000,0.000 nz=1.000,1.000,1.000,1.000 ratio=1.000,1.000,1.000,1.000 prev=0.452,0.483,0.600,0.631 spring=0.310,0.310,0.310,0.310 line=0.645,0.645,0.645,0.645 up=-0.000,-0.029,1.000 t=11655
WII drive after: bike=1 model=191 speed=0.0000 fwd=0.0000 fric=0.0000 turn=0.0000 status=0 wheels=4 timers=4.0,4.0,4.0,4.0 fwdSpeed=0.0000 gas=0.00 brake=0.00 steer=0.00 lean=-0.16 surf=1,1,1,1 t=11655
...
WII drive after: bike=1 model=191 speed=0.7573 fwd=0.7560 fric=0.0000 turn=0.0000 status=0 wheels=4 timers=4.0,4.0,4.0,4.0 fwdSpeed=0.7560 gas=1.00 brake=0.00 steer=0.00 lean=-0.00 surf=1,1,1,1 t=16660
...
WII drive geo: bike=1 model=191 base=0.655 pos=-1524.000,-1256.751,14.373 colx=-0.015,-0.011,0.018,0.149 coly=-0.807,-0.468,1.721,13.450 colz=-0.545,-0.545,-0.545,-0.545 nx=0.000,0.000,0.000,-0.000 ny=0.000,0.000,0.000,-0.000 nz=1.000,1.000,1.000,1.000 ratio=1.000,1.000,1.000,1.000 prev=0.246,0.405,1.000,1.000 spring=0.310,0.310,0.310,0.310 line=0.645,0.645,0.645,0.645 up=0.008,-0.146,0.989 t=17661
WII drive after: bike=1 model=191 speed=0.5356 fwd=0.5298 fric=0.0000 turn=0.0026 status=0 wheels=3 timers=4.0,4.0,2.3,0.0 fwdSpeed=0.5298 gas=0.00 brake=1.00 steer=0.00 lean=0.01 surf=1,1,1,1 t=17661
...
WII drive geo: bike=1 model=191 base=0.655 pos=-1524.526,-1264.766,14.392 colx=0.094,0.058,-0.080,-0.117 coly=-0.861,-0.528,0.733,1.066 colz=-0.564,-0.564,-0.564,-0.564 nx=0.000,0.000,0.000,0.000 ny=0.000,0.000,0.000,0.000 nz=1.000,1.000,1.000,1.000 ratio=1.000,1.000,1.000,1.000 prev=0.646,0.669,0.754,0.777 spring=0.310,0.310,0.310,0.310 line=0.645,0.645,0.645,0.645 up=0.002,-0.021,1.000 t=53697
WII drive after: bike=1 model=191 speed=0.0000 fwd=0.0000 fric=0.0000 turn=0.0000 status=0 wheels=4 timers=4.0,4.0,4.0,4.0 fwdSpeed=0.0000 gas=0.00 brake=0.00 steer=0.00 lean=-0.17 surf=2,2,2,2 t=53697
```

### 3.2 Off-road / uneven sand run (Sanchez)

`revc73-cbike-sanchez-sand.txt` (`6a343936...`, 1,088 B) warps to and spawns
`MI_SANCHEZ` at `(480,-1560)` yaw `0` (north, parallel to the shoreline on
dry beach sand, surface ID `18 SURFACE_SAND`), applies gas 13,000-16,500 ms,
then brake 16,500-20,500 ms, then stays seated to the 60 s quit. Run
`revc73-cbike-sanchez-sand`: PID 39920, `killed=False exitCode=0`, 41.6 s;
log `dolphin-revc56-revc73-cbike-sanchez-sand.log`, **1,044,702 B**, **10,974
lines**, SHA256
`ef75fde163f0ee13335ecd073fd55811d75163860ed41a075a4a7740ff8b17f8`;
44 samples over a 43.0 s span (`t=11032..54075`), 0 fault markers, 0 `-nan`,
`Shutdown complete`.

Evidence: the bike settled on the slope at `pos=480.066,-1559.983,9.167`,
wheel `colz=-0.691,-0.680,-0.635,-0.624`, normals
`nx=0.169 ny=0.035 nz=0.985`, `prev=0.653,0.665,0.712,0.723`, `up=0.172,0.046,0.984`,
`wheels=4 timers=4.0,4.0,4.0,4.0`, `surf=18,18,18,18`. Under gas the body
climbed/undulated between `z=8.863` and `12.215`, with `up.z` down to `0.975`,
normals `nz=0.985-0.986`, and per-wheel compression ratios down to `0.351`
(lowest at t=15036: `prev=0.763,0.694,0.420,0.351`, `up=0.158,-0.154,0.975`,
`wheels=4`, `timers=4.0,...`, `speed=0.2978`). Peak speed was `0.4048` at
t=16037 (`pos=479.439,-1527.633,10.558`, `prev=0.915,0.848,0.585,0.519`,
`up=0.147,-0.152,0.977`, `wheels=4`). All 43 post-settle samples kept four
wheel contacts with timers `4.0`, and the final sample at t=54075 was at rest
(`speed=0.0000`, `wheels=4`, `surf=18,18,18,18`). No wheel-contact,
suspension or normals defect was exposed on sand.

### 3.3 Discarded exploratory runs (placement/timing, not defects)

- A first straight PCJ600 script used 9,000 ms of gas; the bike drove from
  `y=-1135` to the south edge of the airport apron (`y` about `-1449`, body
  `z` falling to `7.467`), left the vehicle and the player respawned at
  `-108,-974`. The final apron scripts use 4,500 ms of gas and stop around
  `y=-1270`.
- A first sand attempt from `(480,-1550)` heading east drove down the beach
  slope into the sea (`z=3.39` after crossing water level `6.0`) and the
  rider respawned. A second attempt at `(440,-1600)` logged `ground=0` and
  spawned at `z=-74.842` (outside loaded ground collision), so that run was
  discarded. The final sand run starts at `(480,-1560)` and travels north
  along dry sand.
- The first park point for garage indices 10-13/18 was 20 m outside a
  rectangle edge; for those Vice Point/car-yard geometries that point could
  fail the ground query, leave player 1 relocated at a safe spot outside the
  garage, or (index 18) prevent player 2 from rejoining. A temporary
  park-probe run (`revc73-parkprobe`, PID 35060, exit 0, 78.3 s, log
  1,455,284 B) and `revc73-probe13` (PID 37240, exit 0, 26.6 s, log
  1,060,970 B) selected grounded park points that keep player 1/2 valid and
  within the 28 m co-op leash (section 4); the final 13 garage runs all use
  valid parks and are analyzed below.

No game defect was found in these explorations; they were harness placement
issues and are not used as pass evidence.

## 4. Remaining free-roam garage indices on the release ELF

`gamefiles/data/freeroam_miami.scm` contains 21 `SET_GARAGE` entries for
indices 0-20, with decoded original types
`[5,5,5,5,5,1,23,1,19,4,1,1,1,1,1,1,1,1,1,1,1]`. REVC-66/67/68/71/72
covered indices 0, 1, 3, 4, 5, 6, 8, 9; REVC-73 covers the remaining 13
indices **2, 7 and 10-20**. The 13 scripts were generated by the Temp-only
helper `revc73-make-garages.py` from exact float32 bounds/door positions; each
is 1,088 B and each run used `revc68-autotest60.txt` (`4 060`, SHA256
`e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8`), the
hidden/muted `revc67-run.ps1` runner, profile `dolphin-profile-revc27`, SD
`F:/opencode_tmp/reVC-sd-39.img`, and a fresh process.

Index 2 uses the earlier timing (p1 warp park 8000 ms, gset 8800 ms, p2 foot
warp 9600 ms, ...). The other 12 use the robust co-op warm-up timing: p1 warp
to park 4000 ms, p2 warp to park 6500 ms (plus a second p2 warm-up at
7000-8000 ms for 10-13/18), gset 8800 ms, p2 warp to the foot-outside point
at 9500/9800 ms, then the same foot/car/full sequence. For indices 10, 11,
12, 13 and 18 the parked/co-op point was changed to a grounded point from the
probe: 10 `315.997986,402.028992` (east), 11 `-844.041992,1291.119019`
(south), 12 `-805.158997,1312.927002` (east), 13 `-796.090027,1316.053955`
(east), 18 `-1010.188171,-833.864990` (south).

| Index | Original `SET_GARAGE` type | Tested hideout type (slot) | Bounds | Door (`doorpos`) | Script SHA256 (1,088 B) |
|---:|---:|---|---|---|---|
| 2 | 5 `GARAGE_RESPRAY` | 29 `GARAGE_HIDEOUT_NINE` (slot 8) | -886.156982,-119.830002 .. -876.700012,-108.311996 | -874.696167,-116.695641 | `1a9af91d30dabe4dea32c107d44ae513a864613017932d19b7c0b0fdfc01c5dd` |
| 7 | 1 `GARAGE_MISSION` | 30 `GARAGE_HIDEOUT_TEN` (slot 9) | -978.453979,-861.528992 .. -966.015991,-841.682983 | -975.454956,-841.796570 | `e65c25e4b364d58d6c79645fd5f1abb9950865f279e88a988d16d0d7c848a939` |
| 10 | 1 `GARAGE_MISSION` | 31 `GARAGE_HIDEOUT_ELEVEN` (slot 10) | 295.980042,400.717987 .. 303.997986,410.584015 | 301.501831,402.029327 | `8666f8e682aded056a69f659ea3648fb7d09a9cf47d03e6bbbb0c04d03525457` |
| 11 | 1 `GARAGE_MISSION` | 32 `GARAGE_HIDEOUT_TWELVE` (slot 11) | -853.656982,1303.119019 .. -836.831970,1318.901001 | -844.041992,1305.114014 | `550747f91e31487dac7866cdb6e07c1f8c37747013ef125940bd7371d23aaf45` |
| 12 | 1 `GARAGE_MISSION` | 16 `GARAGE_HIDEOUT_ONE` (slot 0) | -828.659973,1311.499023 .. -817.158997,1320.791016 | -821.312988,1312.927002 | `74990706ed047ac2a91740844ab3cda824dc83518babc0f61adfa5dc2e04a193` |
| 13 | 1 `GARAGE_MISSION` | 17 `GARAGE_HIDEOUT_TWO` (slot 1) | -819.539978,1314.689941 .. -808.090027,1324.010010 | -812.216003,1316.053955 | `fde8671bc5ac924ad7ac8b428ad4e9ee5c9856c4948ad17aa73a2dadcaf01764` |
| 14 | 1 `GARAGE_MISSION` | 18 `GARAGE_HIDEOUT_THREE` (slot 2) | 16.832998,-1490.589966 .. 27.143000,-1483.384033 | 24.787016,-1484.098999 | `6908e9f05aa8ae086ccf2e4f21bbf72f203ea0c2f9c8b0ec64fef092f23d4ef7` |
| 15 | 1 `GARAGE_MISSION` | 24 `GARAGE_HIDEOUT_FOUR` (slot 3) | 450.135986,635.726013 .. 457.976990,641.028992 | 450.136261,638.367676 | `d2ea5a857863bf475c605dc2aebd1be5279376ee0a536542ad9446a7024edcce` |
| 16 | 1 `GARAGE_MISSION` | 25 `GARAGE_HIDEOUT_FIVE` (slot 4) | -991.127014,-821.864990 .. -981.653992,-802.265015 | -988.085693,-821.650879 | `c37b4c7c0fedf268fd7d98b53b6f2cc2341b974e6a29f7c54430005547d645cf` |
| 17 | 1 `GARAGE_MISSION` | 26 `GARAGE_HIDEOUT_SIX` (slot 5) | -1001.888977,-821.864990 .. -992.416016,-802.265015 | -998.851379,-821.650879 | `12bdc5f06173bc091483c02971fbe41c39a7bc5f841317283e12be1fbd349bbd` |
| 18 | 1 `GARAGE_MISSION` | 27 `GARAGE_HIDEOUT_SEVEN` (slot 6) | -1013.244019,-821.864990 .. -1003.770996,-802.265015 | -1010.188171,-821.650879 | `961c20ec3cd4d7e0cfd7da5f3b38e3b3295d30de86bdc9927c0e63fac718bf01` |
| 19 | 1 `GARAGE_MISSION` | 28 `GARAGE_HIDEOUT_EIGHT` (slot 7) | -1024.909058,-821.864990 .. -1015.435974,-802.265015 | -1021.867981,-821.650879 | `a152c1fc3a27ee5db7f7e5f3b225e5e4768848b756ef596fe068b74aa8cfc1e0` |
| 20 | 1 `GARAGE_MISSION` | 29 `GARAGE_HIDEOUT_NINE` (slot 8) | -362.119995,-550.213989 .. -353.119995,-539.484009 | -357.618988,-539.745972 | `f07b2f5494585cbc488ec8c1224ee86f602cd7368442b32415c97920381f7036` |

With the earlier REVC-67/68/71/72 coverage, all 21 indices 0-20 and all 12
hideout types 16, 17, 18, 24, 25, 26, 27, 28, 29, 30, 31, 32 (slots 0-11;
slot 8 exercised by both indices 2 and 20) have now been exercised.

### 4.1 Run identities

All runner outputs report `killed=False exitCode=0`. All logs contain 0
occurrences of the fault markers listed in section 3.1, end with
`WII autotest: 60 s played, quitting` and `Stop ---- Shutdown complete ----`,
and each `glog` sequence shows closed (`state=0`) before the outside foot
samples, open (`state=3`) after the inside foot sample, closed after the
car-exact sample, open after the car-inside sample, and closed with
`stored=4` for the full branch.

| Index | Run | PID / elapsed | Runner output | Log (under `dolphin-profile-revc27/Logs/`) | Bytes / lines / SHA256 |
|---:|---|---|---|---|---|
| 2 | `revc73-wider-idx2` | 35580 / 79.7 s | `revc73-run-wider-idx2.txt` | `dolphin-revc56-revc73-wider-idx2.log` | 1,146,237 / 12,189 / `d8ed575b5147eed0aff5a81ed704111664e3092390d4d1aab9036a9ba1067817` |
| 7 | `revc73-wider-idx7` | 40936 / 136.6 s | `revc73-run-wider-idx7.txt` | `dolphin-revc56-revc73-wider-idx7.log` | 1,177,778 / 12,451 / `841eeb8680fd5b95347a3d1ab23faf23f5571d46b542454186414b5648f07510` |
| 10 | `revc73-wider-idx10` | 23444 / 59.6 s | `revc73-run-wider-idx10.txt` | `dolphin-revc56-revc73-wider-idx10.log` | 1,068,245 / 11,380 / `2a49c66877a2df366d468d4e988aa0cf15118286688887b2e813631dc0ecde72` |
| 11 | `revc73-wider-idx11` | 29200 / 39.1 s | `revc73-run-wider-idx11.txt` | `dolphin-revc56-revc73-wider-idx11.log` | 1,038,956 / 11,078 / `492939137d226911563a915903e31bcfb730f1e33b3ed970ff56f2d057b9aca9` |
| 12 | `revc73-wider-idx12` | 34444 / 43.8 s | `revc73-run-wider-idx12.txt` | `dolphin-revc56-revc73-wider-idx12.log` | 1,052,417 / 11,207 / `af6399d8e2da2d530ca059a3ce03d9c3501e4b910aba03325cadad71b509695e` |
| 13 | `revc73-wider-idx13` | 8536 / 30.2 s | `revc73-run-wider-idx13.txt` | `dolphin-revc56-revc73-wider-idx13.log` | 1,060,567 / 11,301 / `369f2f8ffd86a2e9871a5695b4d8bcd87efedff3a843cbdb985122f2a9bbda4d` |
| 14 | `revc73-wider-idx14` | 41636 / 86 s | `revc73-run-wider-idx14.txt` | `dolphin-revc56-revc73-wider-idx14.log` | 1,075,402 / 11,448 / `9c253be72696baba5114726a252f4fd88aff4f3cffbb816cf6a64c6094cd8b28` |
| 15 | `revc73-wider-idx15` | 26908 / 47.2 s | `revc73-run-wider-idx15.txt` | `dolphin-revc56-revc73-wider-idx15.log` | 1,050,961 / 11,202 / `d71a139a701574637a34d9830028729108c043c30001d3495e56c8940a6cc5f2` |
| 16 | `revc73-wider-idx16` | 26860 / 41.6 s | `revc73-run-wider-idx16.txt` | `dolphin-revc56-revc73-wider-idx16.log` | 1,172,768 / 12,421 / `f0cb5ced1273f8079f45ca30fa47743eb721d33eff15c1ee0f68bd4861c8bc44` |
| 17 | `revc73-wider-idx17` | 34568 / 60.4 s | `revc73-run-wider-idx17.txt` | `dolphin-revc56-revc73-wider-idx17.log` | 1,172,063 / 12,477 / `3f0b6a588dd3468c5999b70c51a830cfc8c4f94f5544ec8f50e0a8040b87a29d` |
| 18 | `revc73-wider-idx18` | 31256 / 38.7 s | `revc73-run-wider-idx18.txt` | `dolphin-revc56-revc73-wider-idx18.log` | 1,141,197 / 12,148 / `8cd5a5abef955512cc0bba64089c3f67809b63b07c1edbc5f273898fae4ce7de` |
| 19 | `revc73-wider-idx19` | 4616 / 38.1 s | `revc73-run-wider-idx19.txt` | `dolphin-revc56-revc73-wider-idx19.log` | 1,173,520 / 12,498 / `bb25e300d8c926dccc4ce254544a7732fbea3466840a342e737deb940c759088` |
| 20 | `revc73-wider-idx20` | 28788 / 68.5 s | `revc73-run-wider-idx20.txt` | `dolphin-revc56-revc73-wider-idx20.log` | 1,046,410 / 11,120 / `0d8664e30351d1adb3cf74c00b739b64503a4a90f8707c7921ee1404554c2ad0` |

### 4.2 Boundary, open, full-branch and message evidence

For every index the foot-outside point is 2.80007 m outside the rectangle
(`distSq` 7.84027338, or 7.84010267 for indices 10 and 15, all strictly
greater than `footRadiusSq=7.83999968`), producing two `strict=0 onFootDoor=0`
samples. The foot-inside point is 2.79 m outside (`distSq` 7.78397751,
7.78414774 or 7.78431797), producing `strict=1 onFootDoor=1` and
`WII hideout: garage type=<type> open foot=1 car=0 stored=0 max=4 state=3`.
The spawned `MI_CHEETAH` at exact 10.0 m has `veh=1 distSq=100 strict=0` at
two samples; at 9.9 m it has `veh=1 distSq=98.0104828` or `98.0098801`
(`strict=1`) and `open foot=0 car=1 stored=0 max=4 state=3`. Seeding 4 stored
cars gives `full branch stored=4 max=4 door=1 nearDoor=1` and `full message
GA_21 stored=4 max=4 door=1 nearDoor=1`; the stored car settles at
`distSq=1` near the door and the `GA_21` message repeats about 18 s later.
Every `hcar` line reports `model=145 seated=1 inVeh=1`.

| Index | Foot outside -> inside `distSq`; foot-open t | Car exact -> inside `distSq`; car-open t | `hcar` position | Full branch / message t; repeat t | Stored-car `distSq` (two full samples) |
|---:|---|---|---|---|---|
| 2 | 7.84027338 -> 7.78397751; 12607 | 100 -> 98.0104828; 18797 | -866.700012,-116.695641 | 22000 / 22000; 40001 | 1, 1 |
| 7 | 7.84027338 -> 7.78397751; 11792 | 100 -> 98.0104828; 17781 | -975.454956,-831.682983 | 20985 / 20985; 38986 | 1, 1 |
| 10 | 7.84010267 -> 7.78414774; 12606 | 100 -> 98.0098801; 18596 | 301.501831,390.717987 | 21799 / 21799; 39800 | 1, 1 |
| 11 | 7.84027338 -> 7.78431797; 12623 | 100 -> 98.0104828; 18613 | -844.041992,1293.119019 | 21816 / 21816; 39817 | 1, 1 |
| 12 | 7.84027338 -> 7.78431797; 12621 | 100 -> 98.0104828; 18611 | -821.312988,1301.499023 | 21814 / 21814; 39815 | 1, 1 |
| 13 | 7.84027338 -> 7.78431797; 12621 | 100 -> 98.0104828; 18611 | -812.216003,1304.689941 | 21814 / 21814; 39815 | 1, 1 |
| 14 | 7.84027338 -> 7.78431797; 12319 | 100 -> 98.0104828; 18325 | 24.787016,-1473.384033 | 21512 / 21512; 39513 | 1, 0.991716444 (car settled to 24.809467,-1482.388184) |
| 15 | 7.84010267 -> 7.78414774; 12320 | 100 -> 98.0098801; 18326 | 440.135986,638.367676 | 21513 / 21513; 39514 | 1, 1 |
| 16 | 7.84027338 -> 7.78397751; 11714 | 100 -> 98.0104828; 17720 | -988.085693,-831.864990 | 20907 / 20907; 38908 | 1, 1 |
| 17 | 7.84027338 -> 7.78397751; 11687 | 100 -> 98.0104828; 17693 | -998.851379,-831.864990 | 20880 / 20880; 38881 | 1, 1 |
| 18 | 7.84027338 -> 7.78397751; 12001 | 100 -> 98.0104828; 17991 | -1010.188171,-831.864990 | 21194 / 21194; 39195 | 1, 1 |
| 19 | 7.84027338 -> 7.78397751; 11661 | 100 -> 98.0104828; 17667 | -1021.867981,-831.864990 | 20854 / 20854; 38855 | 1, 1 |
| 20 | 7.84027338 -> 7.78397751; 12321 | 100 -> 98.0104828; 18327 | -357.618988,-529.484009 | 21514 / 21514; 39515 | 1, 1 |

In index 14 the second full-branch sample's stored car drifted 2.3 cm while
settling (`pos=24.809467,-1482.388184`, `distSq=0.991716444` instead of exact
`1.0`). It is still at the door with `nearDoor=1`, the full-branch log line is
unchanged, and `GA_21` repeats at 39513; this is ordinary car settling, not a
garage-boundary or logic failure. The evidence analyzer therefore accepts the
repeat stored-car distance within `0.05` of the first full sample.

No garage defect was exposed: the additional original type-5/type-1
geometries, all four remaining hideout types (29-32), the already-seen types
16-18 and 24-28, and all twelve safehouse slots behaved consistently on the
release ELF.

## 5. SD restoration and final state

The shared SD `F:/opencode_tmp/reVC-sd-39.img` was restored with PyFatFS
`writebytes` to the uppercase paths `/APPS/REVC/input-script.txt` and
`/APPS/REVC/autotest.txt` from `revc67-sd-orig-input-script.bin` and
`revc67-sd-orig-autotest.bin`, then verified read-only with
`revc72_sdcheck.py`:

```
/APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
/APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process using `dolphin-profile-revc27` remained after the runs
(process count 0). Before committing these docs the worktree had no tracked
modifications and only the pre-existing untracked `build-log.txt` and
`build-wii-release/` entries. The diagnostic source/build, scripts, runner
outputs and logs live only under `C:/Users/sherv/AppData/Local/Temp/opencode/`.

## 6. Not covered

- Hardware-only checks remain blocked: real Wii frame cost, Wiimote speaker,
  VRes/remote reconnection and four physical controllers.
- The property-purchase `CHANGE_GARAGE_TYPE` / full-story `main.scm` path is
  still blocked for the reasons recorded in `REVC-72-CBIKE-GARAGES.md`
  section 5; `gset` writes garage fields directly and does not exercise
  `ChangeGarageType`.
- The 21 free-roam garage indices are now all exercised through the debug
  `gset`/`glog`/`hcar` hooks on the release ELF; they are not exercised
  through natural story/progression ownership, and the hideout types are
  assigned by the debug hook rather than by `main.scm`.
- `CBike` was exercised only through the temporary local diagnostic harness
  under the 60 s free-roam autotest (44 one-second samples over ~43 s per
  run): five models on the airport apron and Sanchez on sand. Stairs, dedicated
  stunt ramps/jump landings, curb drops, water entry, extended soaks and the
  release's normal (non-diagnostic) spawn/cheat surface remain not covered.
  All values stayed finite in these runs; no source fix was needed or made.
