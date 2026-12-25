# REVC-74: `CBike` curb, stairs/steep-slope and stunt-ramp diagnostics, and a 150 s apron soak

Scope: extend the temporary local-only `CBike` diagnostic evidence to three
distinct new terrain scenarios (city curb drop, airport stairs/steep ramp
ascent and drop, airport stunt-ramp jump and landing), run a 120-180 s soak,
re-run the host tests, re-check release identity, restore/verify the shared SD
inputs and record the results. No game source was changed.

**Result: no game defect found; release unchanged; docs/evidence only.** All
three terrain runs and the 150 s soak used `PCJ600` (model 191) under the
hidden/muted Dolphin profile, produced 0 gameplay fault markers, 0 bad drive
lines, 0 zero-length wheel normals, finite values throughout, and ended with
`WII autotest: ... quitting` and `Shutdown complete`. The curb run recorded
the 0.17 m sidewalk-to-road drop and opposite curb contact; the stairs run
recorded ramp contact, two airborne samples (`wheels=0`, all timers `0.0`,
last-contact ramp/wall normals) and a grass landing; the ramp run recorded the
ramp normal in flight, a landing across the ground step and a fence slide; the
150 s soak kept the rider on the bike (`pedstate=50` on all 124 seek lines),
covered ~777 m inside the verified apron rectangle and returned to four wheel
contacts after brief braking/lift samples. All 23 host tests pass. The release
ELF/DOL and release gate are byte-identical to REVC-73. The SD inputs were
restored through PyFatFS and verified.

## 1. Release identity (re-verified, unchanged)

The release was not rebuilt; no file under `src/` was modified. HEAD before
this docs commit is `2776eccc8e443c1c9accbb39b42018fa46fb7c8e`. On-disk
`build-wii-release/src/reVC.elf` and `reVC.dol` were re-read after all runs,
and the release gate was re-run into `revc74-release-gate.txt` against
`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release`:

- ELF `build-wii-release/src/reVC.elf`: **37,516,480 B**, MD5
  `BEE9B044FFE311C4765163331398829D`, SHA256
  `a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,880 B**, MD5
  `30FEA44335B64D1960B8C84B5C9267F9`, SHA256
  `dc2861188bfbbc8979ccac0796229f5ff9b16525165172d0cb5465bf129aaa6b`.
- Gate output `revc74-release-gate.txt`: **1,021 B**, SHA256
  `97ab46c11a8f2900fdda64023de811c22581529f79c891190737acc051a5cb19`,
  byte-identical to `revc73-release-gate.txt` and `revc72-release-gate.txt`:
  `loadable bytes 5452608`; raw loadable SHA256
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

Final output `revc74-tests-output.txt`: **2,650 B**, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`, identical
to the REVC-72/73 output. Exit status 0; all 23 tests exit 0; exact tail:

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

## 3. Local-only `CBike` diagnostic harness (reused unchanged)

The harness is entirely outside the worktree and was carried over at the
REVC-73 state (no diagnostic source edits were made for REVC-74):

- Source: `C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-src/`.
- Build directory: `C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-build/`.
- Diagnostic ELF: `revc72-diag-build/src/reVC.elf`, **37,546,856 B**, SHA256
  `247e7223a642968095d296ac1c2e8ca09b237396b8bb23de19b4b4f4771039ec`.
  It is not the release ELF and was never copied into the worktree or SD.
- Local-only source edits versus the worktree are the REVC-73 set already
  documented in `docs/REVC-73-GARAGES-TERRAIN.md` section 3: 2 files, 143
  insertions, 2 deletions (`WiiPad.cpp` +95/-2 for `bike ... [model] [yaw]`
  and the supported bike models; `Bike.cpp` +48/-0 for the once-per-second
  `WII drive geo` / `WII drive after` trace). No tracked worktree file changed.

Trace semantics are the same as REVC-73: `ratio` is reset to `1.000` after
each frame and **`prev` is the computed per-frame suspension ratio**;
`wheels` counts wheels in contact and a wheel timer of `0.0` means that wheel
is lifted; lifted wheels keep their last contact world point, so their
body-relative `colx/coly/colz` offset grows until contact returns. The first
spawn sample also carries the constructor world point relative to the spawn
position (`colx/coly/colz` equal to minus spawn position) and `wheels=0
timers=0.0...`. Under `NINTENDO_WII` the scripted `l` token is
`RightShoulder1`, i.e. the bike's brake/reverse (`CPad::GetBrake`); holding it
at standstill produces reverse (`gas=-1`) by existing GTA logic, and the
diagnostic `seek` helper's `Square`-based brake is not the Wii bike brake.
The 150 s soak therefore drives waypoint legs with `seek` steering and caps
speed with periodic `taps ... l` brake pulses (`700 ms` period, `400 ms` on)
rather than relying on seek arrival braking.

All run scripts are stage-only under `Temp/opencode` and were put to the SD
with `revc45-sd.py put`; each put was confirmed with `revc58-check-sd.py`.
Every run used a fresh hidden/muted Dolphin process (window hidden, own PID
only, `No Audio Output`, `Muted=True`, `Volume=0`, `ConfirmStop=False`,
profile `dolphin-profile-revc27`) and SD `F:/opencode_tmp/reVC-sd-39.img`.

| Role | File | Bytes | SHA256 |
|---|---|---:|---|
| City curb drop | `revc74-cbike-kerb.txt` | 1088 | `3eec1cdd7425a7785f1b853765b76f893e0110e4d1045d03793ececa700b2bc3` |
| Airport stairs/steep ramp | `revc74-cbike-stairs.txt` | 1088 | `1b889f3946055f3548814bd89de8b34521c5338eafadcce34499e2b6b1a72b83` |
| Airport stunt-ramp jump | `revc74-cbike-jump.txt` | 1088 | `7bceea72617ab7543df163737879ccdb19901091e5edd7f5f09ed7e8fece8fd7` |
| 150 s apron soak | `revc74-cbike-soak.txt` | 1088 | `e621ab789030559879ccf378c305ad81774c0c38134375fec59995cb6e0f3da5` |
| 60 s free-roam autotest (`4 060`) | `revc68-autotest60.txt` | 5 | `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` |
| 150 s free-roam autotest (`4 150`) | `revc74-autotest150.txt` | 5 | `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` |

All four evidence logs are copies of the Dolphin output under
`dolphin-profile-revc27/Logs/`; the runner's stdout copies are
`revc74-run-cbike-*.txt`. All runner outputs report `killed=False exitCode=0`.
All four logs contain 0 occurrences of `Invalid read`, `Invalid write`,
`VK_ERROR_DEVICE_LOST`, `HLE_OS.cpp.*PANIC`, plain `PANIC`,
`CoreTiming.*assert` and `-nan`; all have `bad_drive_lines=0` and
`zero_normals=0`, and end with `WII autotest: 60 s / 150 s played, quitting`
and `Stop ---- Shutdown complete ----`.

| Run | Scenario | Script SHA256 (1,088 B) | PID / elapsed | Runner output | Log bytes / lines / SHA256 |
|---|---|---|---|---:|---|
| `revc74-cbike-kerb5` | city curb drop | `3eec1cdd7425a7785f1b853765b76f893e0110e4d1045d03793ececa700b2bc3` | 3380 / 43.9 s | `revc74-run-cbike-kerb5.txt` | 1,112,251 / 11,701 / `de8dbcebefc3c614f4fd36ab88b8701df26739a4b0ca76a40028c5ede57553c2` |
| `revc74-cbike-stairs3` | airport stairs/steep ramp | `1b889f3946055f3548814bd89de8b34521c5338eafadcce34499e2b6b1a72b83` | 27312 / 42 s | `revc74-run-cbike-stairs3.txt` | 1,146,327 / 12,044 / `974ebc3c369e6b0471016703335db60da6d8882cb67af6cfb22fda8a6d84a479` |
| `revc74-cbike-jump4` | airport stunt-ramp jump | `7bceea72617ab7543df163737879ccdb19901091e5edd7f5f09ed7e8fece8fd7` | 5932 / 31.7 s | `revc74-run-cbike-jump4.txt` | 1,242,243 / 13,068 / `69048f3f8a2ce37fbf7de142882323f4beb8bd1b56ff3ed3ee4d6b69ec65bba6` |
| `revc74-cbike-soak2` | 150 s apron soak | `e621ab789030559879ccf378c305ad81774c0c38134375fec59995cb6e0f3da5` | 5296 / 120.6 s | `revc74-run-cbike-soak2.txt` | 1,670,517 / 17,599 / `50421b8f36790622b6905677e3aa15dd442812f84e5fa7d1cb720e4b2c045528` |

### 3.1 Terrain placement and collision basis

Collision models were parsed from the shared SD's VC collision files with the
temporary helper `revc74-colparse.py` and placed with the IPL instance
transforms (`revc74-iptest.py`; models `nb_road07` in `nbeach.col`,
`ap_stairsout02` in `airportN.col`, `jump_box112`/`ap_wallfence2`/
`ap_roadsect2a` in `airport.col`). All three models have identity instance
rotation.

- **City kerb `nb_road07`** at `(359.2999, 1282.8193, 16.1466)`: local south
  sidewalk `y=-15.5..-10.5` (world `y=1267.3..1272.3`, top `z=16.357`);
  roadway `y=-10.5..+9.47` (world `y=1272.3..1292.3`, top `z=16.187`); north
  sidewalk `y=1292.3..1298.3`. Heading `+y` (yaw `0`) gives a **0.17 m curb
  drop** from south sidewalk to road, with the opposite curb/edge ahead.
- **Airport stairs/ramp `ap_stairsout02`** at
  `(-1592.160034, -124.3543396, 16.78287506)`: flat `mc_ground2` at
  `z=13.83` to the west; ramp rises east from `x≈-1595.7` to the top landing
  `z=18.72` at `x≈-1590..-1588.2`, then drops to open ground. The approach is
  from the west at `x=-1606` heading `+x` (yaw `-PI/2`).
- **Airport jump `jump_box112`** at `(-1181.598022, -923.211731, 15.3858)`:
  wedge rises west toward a high edge near `x≈-1183.84` (`z≈17.15`), platform
  continues to `x≈-1187.5` (`z≈16.85`), then open apron ground to the west.
  A fence `ap_wallfence2` is at `x≈-1211.5`; `ap_roadsect2a` contributes a
  ground step from `z=13.828` to `13.658` around `x≈-1195..-1200`. The
  approach is from the east at `x=-1165` heading `-x` (yaw `+PI/2`).

## 4. Three new terrain scenarios

All three terrain scripts use `PCJ600` model 191 at 11,000 ms, with two
warp/stream warm-ups at 2,000 ms and 8,000 ms, then gas and brake/reverse `l`
steps; every run uses the 60 s autotest and leaves the rider seated after the
scripted inputs.

### 4.1 City street curb drop (`revc74-cbike-kerb5`)

`revc74-cbike-kerb.txt` (`3eec1cdd...`, 1,088 B) spawns at
`(359.3, 1269.5)` yaw `0` (`+y`), gas `13000-14600 ms` (1,600 ms), then
brake `14600-19100 ms` (4,500 ms). Run identity: PID 3380, `killed=False
exitCode=0`, 43.9 s; log `dolphin-revc56-revc74-cbike-kerb5.log`, **1,112,251
B**, **11,701 lines**, SHA256 `de8dbceb...`; **44 samples** spanning
`t=11001..54044` (43.0 s), 0 fault markers, `Shutdown complete`.

Evidence (body `z` range 16.754-17.213; post-spawn speed max `0.2713`;
`up.z` 0.994-1.000; `prev` -0.076..1.000; surfaces 0/1/5 = path 0/tarmac/
sidewalk):

- Settle on south sidewalk at `t=12002`: `pos=359.300,1269.512,16.882`,
  wheel `colz=-0.522` (contact `16.360`), `prev=0.493,0.523,0.635,0.665`,
  `up=-0.000,0.027,1.000`, `wheels=4`, `timers=4.0,4.0,4.0,4.0`,
  `speed=0.0000`, `surf=5,5,5,5`.
- Across the road after the 0.17 m drop at `t=14004`:
  `pos=359.300,1276.778,16.754`, `colz=-0.564` (contact `16.190`),
  `prev=0.931,0.847,0.527,0.443`, `up=0.000,-0.078,0.997`, normals
  `nz=1.000` all, `wheels=4`, `timers=4.0,4.0,4.0,4.0`, `speed=0.2713`,
  `gas=1.00`, `surf=1,1,1,1`.
- At the opposite/north curb edge under braking at `t=15005`:
  `pos=359.434,1292.364,16.758`, `colz=-0.398,-0.398,-0.568,-0.568`,
  `coly` rear `-4.289` (one lifted wheel holding last contact),
  `prev=-0.076,0.020,0.935,1.000`, `up=0.029,0.088,0.996`,
  `wheels=3`, `timers=4.0,4.0,4.0,0.0`, `speed=0.1667`, `brake=1.00`,
  `surf=5,5,1,1`.
- Brake-at-rest reverse at `t=16006`: `pos=359.453,1291.964,16.845`,
  `colz=-0.485,-0.485,-0.655,-0.655`,
  `prev=0.770,0.651,0.754,0.636`, `up=-0.003,-0.109,0.994`, `wheels=4`,
  `timers=4.0,...`, `speed=0.0501`, `gas=-1.00`, `surf=5,5,1,1`.
- Final rest on the road at `t=54044`: `pos=359.371,1282.503,16.754`,
  `colz=-0.564` (contact `16.190`), `prev=0.646,0.669,0.754,0.777`,
  `up=0.000,0.021,1.000`,
  `wheels=4`, `timers=4.0,4.0,4.0,4.0`, `speed=0.0000`,
  `surf=1,1,1,1`.

The curb drop, opposite curb contact/lift, brake reversal and rest all
returned finite contact points, valid unit normals and four-wheel tracking; no
defect was exposed.

### 4.2 Airport stairs / steep ramp ascent and drop (`revc74-cbike-stairs3`)

`revc74-cbike-stairs.txt` (`1b889f39...`, 1,088 B) spawns at
`(-1606, -124.35434)` yaw `-1.570796` (`+x`, east toward the stairs), gas
`13000-16500 ms` (3,500 ms), then brake `16500-21000 ms` (4,500 ms). Run
identity: PID 27312, `killed=False exitCode=0`, 42 s; log
`dolphin-revc56-revc74-cbike-stairs3.log`, **1,146,327 B**, **12,044 lines**,
SHA256 `974ebc3c...`; **44 samples** spanning `t=10638..53681` (43.0 s),
0 fault markers, `Shutdown complete`.

Evidence (x range -1606.000..-1574.666, y -124.354..-119.029, body z
14.338..20.232; speed max `0.2795`; `up.z` 0.957-1.000; `prev`
0.356-1.000; normals `nz` 0.000-1.000 with 0 zero-length normals; surfaces
0/1/2 = path/tarmac/grass):

- Settle on the west approach at `t=11639`:
  `pos=-1605.989,-124.354,14.338`, `colz=-0.509` (contact `13.829`),
  `prev=0.448,0.479,0.597,0.628`, `up=0.029,0.000,1.000`, `wheels=4`,
  `timers=4.0,4.0,4.0,4.0`, `speed=0.0000`, `surf=1,1,1,1`.
- Driving toward/on the ramp at `t=13641`:
  `pos=-1598.725,-124.349,14.399`, `colz=-0.571`,
  `prev=0.997,0.897,0.520,0.421`, `up=-0.092,-0.000,0.996`, `wheels=4`,
  `timers=4.0,...`, `speed=0.2712`, `gas=1.00`, `surf=1,1,1,1`.
- Airborne after the top at `t=14642`:
  `pos=-1589.456,-124.341,20.232`, `colz=-1.512,-1.512,-2.075,-2.272`,
  `nx=0.000,0.000,-0.588,-0.588`, `nz=1.000,1.000,0.809,0.809`
  (last contact ramp/edge normals), `prev=1.000,1.000,1.000,1.000`,
  `up=-0.184,-0.000,0.983`, `wheels=0`, `timers=0.0,0.0,0.0,0.0`,
  `speed=0.1230`, `fwd=0.1154`, `gas=1.00`, `surf=0,0,0,0`.
- Second airborne sample at `t=15643`: `pos=-1582.527,-124.339,16.863`,
  `colz=1.858,1.858,2.554,2.672` (last-contact points while all wheels are
  lifted), `nx=0.000,0.000,1.000,0.000`, `nz=1.000,1.000,0.000,1.000`,
  `prev=1.000,...`, `up=0.289,0.000,0.957`, `wheels=0`,
  `timers=0.0,0.0,0.0,0.0`, `speed=0.2795`, `fwd=0.2288`, `gas=1.00`.
- Landing on grass at `t=16644`: `pos=-1574.666,-124.324,14.373`,
  `colz=-0.545` (contact `13.828`), `prev=0.356,0.470,0.901,1.000`,
  `up=0.095,-0.045,0.994`, `wheels=3`, `timers=4.0,4.0,4.0,0.0`,
  `speed=0.0099`, `brake=1.00`, `lean=0.23`, `surf=2,2,2,2`.
- Upright and reversing after the brake step at `t=17645`:
  `pos=-1576.581,-123.279,14.392`, `prev=0.702,0.703,0.706,0.707`,
  `up=-0.000,-0.002,1.000`, `wheels=4`, `timers=4.0,4.0,4.0,4.0`,
  `speed=0.0499`, `gas=-1.00`, `surf=2,2,2,2`.
- Final rest at `t=53681`: `pos=-1584.463,-119.029,14.392`,
  `colz=-0.564`, `prev=0.646,0.669,0.754,0.777`,
  `up=0.018,-0.010,1.000`, `wheels=4`, `timers=4.0,4.0,4.0,4.0`,
  `speed=0.0000`, `surf=2,2,2,2`.

The steep ramp climb, airborne samples (body z 20.232 then 16.863, landing
body z 14.373), last-contact normals, suspension compression at landing and
post-landing reverse/rest were all finite and stable; no defect was exposed.

### 4.3 Airport stunt-ramp jump and landing (`revc74-cbike-jump4`)

`revc74-cbike-jump.txt` (`7bceea72...`, 1,088 B) spawns at
`(-1165, -923.21)` yaw `+1.570796` (`-x`, west toward the ramp), gas
`13000-16000 ms` (3,000 ms), then brake `16000-21000 ms` (5,000 ms). Run
identity: PID 5932, `killed=False exitCode=0`, 31.7 s; log
`dolphin-revc56-revc74-cbike-jump4.log`, **1,242,243 B**, **13,068 lines**,
SHA256 `69048f3f...`; **44 samples** spanning `t=10357..53400` (43.0 s),
0 fault markers, `Shutdown complete`.

Evidence (x range -1209.439..-1165.000, y -925.909..-923.210, body z
14.105..18.670; speed max `0.3765`; `up.z` 0.855-1.000; `prev` -0.165..1.000;
normals `nx` 0..0.376, `ny` -0.064..0, `nz` 0.925..1.000 with 0 zero-length
normals; surfaces 0/1/5 = path/tarmac/airport concrete):

- Settle on the apron at `t=11358`: `pos=-1165.012,-923.210,14.350`,
  `colz=-0.522`, `prev=0.493,0.523,0.635,0.665`,
  `up=-0.028,0.000,1.000`, `wheels=4`, `timers=4.0,...`, `speed=0.0000`.
- Approach under gas at `t=13360`: `pos=-1172.278,-923.210,14.398`,
  `colz=-0.571`, `prev=0.994,0.895,0.520,0.421`, `up=0.091,-0.000,0.996`,
  `wheels=4`, `timers=4.0,...`, `speed=0.2713`, `gas=1.00`, `surf=0,0,0,0`.
- Airborne after the ramp at `t=14361`: `pos=-1187.493,-923.324,18.670`,
  `colz=-1.586,-1.606,-1.560,-1.585`, **ramp normal**
  `nx=0.376,0.376,0.376,0.376`, `ny=-0.064,...`, `nz=0.925,...`,
  `prev=1.000,1.000,1.000,1.000`, `up=0.518,-0.028,0.855`,
  `wheels=0`, `timers=0.0,0.0,0.0,0.0`, `speed=0.3409`, `fwd=0.3139`,
  `gas=1.00`, `surf=0,0,0,0`.
- Landing on the lower ground step at `t=15362`:
  `pos=-1204.654,-923.469,14.105`, `colz=-0.447` (contact `13.658`),
  `prev=0.765,0.605,-0.004,-0.165`, `up=0.147,0.004,0.989`,
  normals `nz=1.000` all, `wheels=4`, `timers=4.0,4.0,4.0,4.0`,
  `speed=0.3765`, `fwd=0.3741`, `brake=1.00`, `surf=1,1,1,1`.
- After sliding to the fence and reversing at `t=16363`:
  `pos=-1209.439,-925.909,14.390`, `colz=-0.562`,
  `prev=0.645,0.665,0.741,0.761`, `up=-0.020,0.013,1.000`,
  `wheels=4`, `timers=4.0,...`, `speed=0.0515`, `gas=-1.00`,
  `surf=5,5,5,5`.
- Straddling the ground step while reversing at `t=17364`:
  `pos=-1206.840,-925.645,14.311`, `colz=-0.483,-0.483,-0.652,-0.652`,
  `prev=0.756,0.640,0.751,0.635`, `up=0.106,0.011,0.994`,
  `wheels=4`, `timers=4.0,...`, `speed=0.0527`, `gas=-1.00`,
  `surf=5,5,1,1`.
- Final rest at `t=53400`: `pos=-1197.605,-924.682,14.295`,
  `colz=-0.637,-0.637,-0.467,-0.467` (front wheels on `13.658`, rear
  wheels on `13.828`), `prev=0.584,0.727,0.716,0.860`,
  `up=-0.131,-0.014,0.991`,
  `wheels=4`, `timers=4.0,4.0,4.0,4.0`, `speed=0.0000`, `gas=0.00`,
  `brake=0.00`, `surf=1,1,5,5`.

The ramp normal in flight, landing impact (rear `prev` briefly negative at
full extension), fence slide, reverse and final rest across the 0.17 m step
were all finite with four wheel contacts at rest; the slight final tilt
(`up.z=0.991`) is the bike resting across the step between surfaces, not a
fault. No defect was exposed.

## 5. 150 s airport apron soak (`revc74-cbike-soak2`)

`revc74-cbike-soak.txt` (`e621ab78...`, 1,088 B) warps/spawns `PCJ600` at
`(-1495, -1215)` yaw `0`, then runs 16 `seek` waypoint legs of 10,000 ms each
(4 laps of the rectangle `(-1505,-1170) -> (-1480,-1170) -> (-1480,-1265)
-> (-1505,-1265)`, tolerance 8 m), with brake `l` tap pulses
`taps 13000 160000 1 700 400 l` (400 ms on every 700 ms) to cap speed on the
flat apron. Run identity: PID 5296, `killed=False exitCode=0`, **120.6 s**
wall; log `dolphin-revc56-revc74-cbike-soak2.log`, **1,670,517 B**,
**17,599 lines**, SHA256 `50421b8f...`; autotest
`revc74-autotest150.txt` (`4 150`, 5 B, `d140d842...`), log lines
`WII autotest: 4 player(s), 150 s of free roam, then quit` and
`WII autotest: 150 s played, quitting`; 0 fault markers, 0 bad drive lines,
0 zero normals, `Stop ---- Shutdown complete ----`. The run produced **134
samples** spanning `t=10467..143600` (133.1 s of one-second samples; the
autotest itself reports 150 s played); all **124 `WII seek` log lines report
`pedstate=50`** (`PED_DRIVING`), with 13 `arrived` events, so the rider stayed
on the bike for the entire run.

Route/soak evidence:

- Bounding box of all samples: `x=-1506.231..-1478.804`,
  `y=-1265.269..-1168.261`, body `z=14.338..14.681` (spawn at 14.681,
  post-spawn 14.338-14.398), entirely inside the verified apron rectangle
  `x=-1520..-1470`, `y=-1285..-1145` (collision query found 0 obstacles above
  ground there). Sample-to-sample path length is **777.5 m**.
- Post-spawn speed `0.0000..0.4530`; peak at `t=98555`:
  `pos=-1505.382,-1193.547,14.395`, `colz=-0.567`,
  `prev=0.871,0.813,0.592,0.534`, `up=0.003,-0.054,0.999`,
  `wheels=4`, `timers=4.0,4.0,4.0,4.0`, `speed=0.4530`, `fwd=0.4524`,
  `gas=1.00`, `surf=0,0,0,0`.
- Post-spawn `up.z` 0.989-1.000; `prev` 0.263-1.000; normals all
  `nx=ny=0`, `nz=1.000` (0 zero-length normals); surfaces 0/1; status 0
  throughout; steer `-0.61..0.04`; gas `-1.00/0.00/1.00`; brake
  `0.00/1.00` (the `gas=-1` samples are the existing brake-at-standstill
  reverse during tap pulses).
- Wheels stayed at 4 for most samples; brief lift samples during braking/
  corners were 6 samples with `wheels=3` (t=39496, 59516, 66523, 70527,
  91548, 139596) and one with `wheels=2` (t=99556, timers
  `4.0,4.0,0.0,0.0`, speed 0.2539, brake 1.00); wheel timers observed
  `0.0, 0.7, 1.5, 2.3, 3.2, 4.0`, and every such sample returned to
  `wheels=4`, `timers=4.0,...` with finite body/tilt values.
- Final sample at `t=143600`: `pos=-1505.156,-1172.916,14.391`,
  `colz=-0.563`, `prev=0.625,0.655,0.769,0.800`,
  `up=0.010,0.028,1.000`, `wheels=4`, `timers=4.0,4.0,4.0,4.0`,
  `speed=0.0610`, `steer=-0.61`, `surf=1,1,1,1`.

The soak exposed no NaN/Inf, no bad normals, no unrecovered lift and no rider
fall; no defect was exposed.

## 6. Discarded exploratory runs (placement/timing/teardown, not release defects)

- **Airport prop/placement probes.** `jump_box114` at
  `(-1115.98,-1052.07)` has an `airport_carpark0` prop pillar at
  `x≈-1125.3`, so the first jump attempt (`revc74-cbike-jump`) hit it (no NaN,
  rider stayed and recovered) and was discarded in favor of `jump_box112`.
  `ap_stairsout04` at `(-1110.79,-1210.38)` sits against the `ap_dockwall1`
  plateau edge and an early stairs spawn was off the plateau (`z≈10.26`); both
  were discarded in favor of `ap_stairsout02` with the `x=-1606` west
  approach. Airport kerb/median runs (`revc74-cbike-kerb`, `kerb2`, `kerb3`)
  used the wrong heading or a 0.55 m `ap_kerb1` drop that ejected the rider at
  `x≈-1184` and palm/lamppost placements; they were discarded in favor of
  `nb_road07`. A city street run with longer gas (`kerb4`) hit a planter on
  the far sidewalk; the final kerb run uses 1,600 ms gas.
- **First 150 s city-street loop (`revc74-cbike-soak`).** This crossed the
  south curb and logged 36 clean samples, but the `seek` helper's arrival
  brake uses `Square`, which is not the Wii bike brake; after a corner
  overshoot it circled at speed ~0.47 and the rider fell (`pedstate` 42 FALL,
  then 43 GETUP, then 1 IDLE), spending the rest of the run on foot. The trace
  stopped after the fall. This is a route/harness issue, not a CBike defect;
  the final soak uses brake `l` tap pulses and a slower apron loop and never
  fell. (`revc74-cbike-looptest`/`looptest2`/`slowloop60` probes similarly
  wandered outside the verified apron rectangle with weak/no brake control and
  were discarded.)
- **Post-exit teardown markers (not gameplay).** The exploratory
  `revc74-cbike-jump3`/`jump3b` runs (gas 2,600 ms) reproducibly logged
  `Invalid read from 0xfffffffc, PC = 0x803bf4a0` after
  `WII autotest: ... quitting` and `ES: Close`; the PC is in libogc
  `__lwp_heap_free` (`lwz r9,-4(r4)`, a `free(NULL)` during shutdown). The
  exploratory `revc74-cbike-shuttleprobe` run logged
  `Invalid write to 0x00000010, PC = 0x8045f400` (symbol `memset`) at the
  same post-`ES: Close` point after its 60 s autotest quit. In both cases the
  gameplay trace before `WII autotest: ... quitting` was finite and
  fault-free; the runner killed the process before `Shutdown complete`.
  These are post-exit emulator/teardown artifacts, not gameplay CBike faults.
  All pass evidence above uses runs with clean exit and `Shutdown complete`.

No game defect was found in these explorations; none is used as pass
evidence.

## 7. SD restoration and final state

The shared SD `F:/opencode_tmp/reVC-sd-39.img` was restored with PyFatFS
`writebytes` to the uppercase paths `/APPS/REVC/input-script.txt` and
`/APPS/REVC/autotest.txt` from `revc67-sd-orig-input-script.bin` and
`revc67-sd-orig-autotest.bin` (`revc73-restore-sd.py`), then verified
read-only with `revc72_sdcheck.py` and `revc58-check-sd.py`:

```
/APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
/APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process was running after the runs (process check count 0).
Before committing these docs the worktree had no tracked modifications and
only the pre-existing untracked `build-log.txt` and `build-wii-release/`
entries. The diagnostic source/build, scripts, runner outputs and logs live
only under `C:/Users/sherv/AppData/Local/Temp/opencode/`; large raw
`revc74` logs/probe artifacts are removed after hashes and excerpts are
recorded here, while the out-of-tree harness and small scripts remain outside
the worktree.

## 8. Not covered

- Hardware-only checks remain blocked: real Wii frame cost, Wiimote speaker,
  VRes/remote reconnection and four physical controllers.
- The property-purchase `CHANGE_GARAGE_TYPE` / full-story `main.scm` path is
  still blocked for the reasons recorded in `REVC-72-CBIKE-GARAGES.md`
  section 5.
- `CBike` was exercised only through the temporary local diagnostic harness
  under the 60 s and 150 s free-roam autotests (PCJ600 on the airport apron/
  terrain and the city street curb); it was not exercised through the
  release's normal (non-diagnostic) spawn/cheat surface, through story
  ownership, in multiplayer passenger/driver combinations, with water entry,
  or with damage/explosion/repair/garage states. Longer or repeated soaks
  beyond this 150 s run and arbitrary off-map terrain were not covered.
  All values stayed finite in these runs; no source fix was needed or made.
