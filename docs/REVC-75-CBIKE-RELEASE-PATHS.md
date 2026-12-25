# REVC-75: `CBike` release paths - water, damage/fire/explosion, respray/repair, multiplayer pillion and 280 s mixed soak

Scope: cover the documented `CBike` release-path gaps on the current release:
water entry, damage accumulation through fire, explosion and wreck, Pay'n'Spray
respray/repair with burst tyres and damage, a burning bike entering the
respray garage, multiplayer pillion/driver damage and explosion, and a
240-300 s mixed fresh-process soak; then re-verify host tests, release
identity, SD inputs and cleanup. The diagnostic hooks are local-only and live
outside the worktree; the release itself was to be left alone unless a real
defect turned up.

**Result: one real release-affecting defect found and fixed; release
rebuilt.** A burning `CBike` (health below 250) entering the Ocean Beach
Pay'n'Spray exploded while the door was closing, before `GS_FULLYCLOSED`
could repair it, killing the rider and leaving the bike wrecked (`BlowUpCar`
at `ftimer=5005`, pre-fix `revc75-cbike-burngarage.log`). `GS_CLOSING`
cleared `m_fFireBlowUpTimer` only for `IsCar()` under `FIX_BUGS`; it never
cleared the bike's own timer. Fixed in commit
`e87124104b159cd8a577e9f48566875ae26099fe` (4 files, +64/-2) with pure-rule
and source-pin host checks in the existing garage tests. The release was
rebuilt from that committed tree; the new ELF/DOL and release gate are in
section 1.3. On the fixed diagnostic build the same burning-bike run now
keeps the fire timer at 0 while closing, repairs the bike at the end of the
wait (`hp=1000 status=0 fire=0 ws=0,0`, rider alive) and completes with no
fault markers. All 23 host tests pass, all 13 release regression gates pass
on the rebuilt ELF, and the 280 s soak, water, damage, garage, burn-garage
and multiplayer scenarios all exited cleanly. The SD inputs were restored and
verified; no Dolphin process remained; the 29 large REVC-75 logs were removed
after extracting the manifest/hashes below.

## 1. Release identities

### 1.1 Pre-fix release under test (REVC-70 build, unchanged through REVC-74)

Read before any change; HEAD was `974dc605` (docs-only since
`78418affea10203d5cb9c67054882c4b559ce931`):

- ELF `build-wii-release/src/reVC.elf`: **37,516,480 B**, MD5
  `BEE9B044FFE311C4765163331398829D`, SHA256
  `a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,880 B**, MD5
  `30FEA44335B64D1960B8C84B5C9267F9`, SHA256
  `dc2861188bfbbc8979ccac0796229f5ff9b16525165172d0cb5465bf129aaa6b`.
- Gate `revc74-release-gate.txt`: 1,021 B, SHA256
  `97ab46c11a8f2900fdda64023de811c22581529f79c891190737acc051a5cb19`;
  stamp `'Dec 25 2026 08:51:32 UTC'`, git SHA
  `78418affea10203d5cb9c67054882c4b559ce931`, normalized loadable SHA256
  `1d0465722cd99cac81e5fa70b7e3b0c6cd22226d99587b017de4b4d5b250f50a`.

### 1.2 Fix commit

`e87124104b159cd8a577e9f48566875ae26099fe` (on the active unit branch
`coop-debug`, parent `974dc605`):

```
fix: clear the CBike fire timer while the respray garage closes (REVC-75)
```

`git show --numstat`:

```
15  2   src/control/Garages.cpp
23  0   src/core/GarageParty.h
14  0   tests/wii_garage_metric_test.cpp
12  0   tests/wii_garage_party_test.cpp
4 files changed, 64 insertions(+), 2 deletions(-)
```

### 1.3 Rebuilt release (from committed tree `e8712410`)

Build command (MSYS bash, `REVC_WII_MEMSET_GUARD=OFF` as previously
configured, git SHA in the build log
`e87124104b159cd8a577e9f48566875ae26099fe`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Build log `revc75-build-final.log`: **1,273 B**, SHA256
`099ec2c4681267da7d0f4c7bb9f310bbdd480e7cac944c5ea03df900ce771bb0`.
It re-ran CMake (`-- Building reVC GIT SHA1:
e87124104b159cd8a577e9f48566875ae26099fe`), rebuilt `GitSHA1.o`, `wii_game.o`,
`Garages.o`, `WiiPad.o` and linked `src/reVC.elf`.

- ELF `build-wii-release/src/reVC.elf`: **37,516,688 B**, MD5
  `33A1D98D1E8F8692C6C42BDED99E8CC2`, SHA256
  `07feedd74304627d8e9326b48414ebd4bd6b56033d30809e1fbfc60bd4768ffc`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,816 B**, MD5
  `ED073CC0C2D470897BB112AF7FE3721C`, SHA256
  `35557471db0d911d625a46de2bb1db74ad6e9cba10ebca83be765b8a0e06428d`.

Release gate command:

```
python C:\Users\sherv\AppData\Local\Temp\opencode\revc44-release-gate.py C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release
```

Exact output `revc75-release-gate.txt` (1,021 B, SHA256
`ca0ed4c845a07b98ae4ab128f0d83c444e29d722b3901bd5da07751a9096acdc`):

```
file C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf bytes 37516688
raw sha256 07feedd74304627d8e9326b48414ebd4bd6b56033d30809e1fbfc60bd4768ffc
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4688228 memsz=4688228 flags=5
PT_LOAD[2] off=4704384 vaddr=0x8047c880 filesz=764304 memsz=764304 flags=6
PT_LOAD[3] off=29200 vaddr=0x80537210 filesz=0 memsz=3950816 flags=6
loadable bytes 5452532
raw loadable sha256 5db593e36032851afc65c231f2976184f48e9bd0281a03708632f8429075478a
stamp 'Dec 25 2026 14:40:13 UTC' git sha 'e87124104b159cd8a577e9f48566875ae26099fe'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 14:40:13 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of 'e87124104b159cd8a577e9f48566875ae26099fe' -> NUL bytes
normalized loadable sha256 a3bbe30169afc032c408815ecd2d6c8690422670e258765b6609ccf131fcb631
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

Against the pre-fix release: ELF **+208 B**, DOL **-64 B**, loadable **-76 B**
(5,452,532 vs 5,452,608).

## 2. Defect found and fixed: burning CBike explodes in the respray garage

### 2.1 Pre-fix evidence (on the pre-fix release source, diagnostic build)

Run `revc75-cbike-burngarage`: script `revc75-cbike-burngarage.txt` (1,088 B,
SHA256 `07ce56806323303a0f728d5cd38578bc130ea02ddb20b68e6a10025188414d9e`)
damages the parked PCJ600 from 1000 to 200 HP at t=13 s, then warps the
seated rider+bike into the Ocean Beach Pay'n'Spray at t=15 s. PID 35936,
elapsed 50.6 s, `killed=False exitCode=0`; log
`dolphin-revc56-revc75-cbike-burngarage.log` 1,360,548 B, 14,406 lines,
SHA256 `ac8409bcf7b35d7ae04a192400c380bf3972d421c77b2a06a4c6fd3a8cca6f1b`;
0 fault markers, `Shutdown complete`.

```
WII bike op: step 4 dmg 800 hp 1000->200 status=0 at t=13010
WII input: step 5 (player 1) warp to -2.5 -1257.4 at t=15012
WII coop: respray on player 1's car
WII coop: respray froze player 1's controls
WII bike probe: alive=1 model=191 status=0 hp=200 fire=1 ftimer=2035 ... g4=2/4.91/0 money=2000 t=15046
WII bike probe: alive=1 model=191 status=0 hp=200 fire=1 ftimer=3036 ... g4=2/2.91/0 money=2000 t=16047
WII bike probe: alive=1 model=191 status=0 hp=200 fire=1 ftimer=4538 ... g4=0/0.00/0 money=2000 t=17548
WII bike diag: BlowUpCar enter model=191 hp=200 status=0 ftimer=5005 drv=1 pax=0 pos=-2.500,-1257.389,9.985 t=18022
WII bike probe: alive=1 model=191 status=5 hp=0 fire=1 ftimer=0 ... g4=0/0.00/0 money=2000 t=18049
WII bike ped: p1 present=1 state=55 inVeh=1 seat=1 hp=0 arm=0 water=0 pos=-2.576,-1257.747,10.760 t=18049
WII coop: garage released controls
WII bike probe: alive=1 model=191 status=5 hp=0 fire=1 ftimer=0 ... g4=3/0.06/1 money=2000 t=19550
...
WII bike ped: p1 present=1 state=1 inVeh=0 seat=0 hp=100 ... pos=-108.300,-974.400,10.463 t=23554
```

`g4=state/door/resprayHappened`; state 2 is `GS_CLOSING`, state 0 is
`GS_FULLYCLOSED`, state 3 is `GS_OPENING`. The fire timer accumulated through
the closing and the 2 s respray wait, hit 5005 ms inside the garage, blew up
the bike and killed player 1 (state 55). At `GS_FULLYCLOSED` the garage
marked `resprayHappened=1` and charged $100, but the bike stayed wrecked
(`status=5 hp=0`) and was gone after the rider respawned at the hospital
(`alive=0`, `money=1900` at t=24055).

### 2.2 Root cause

`CGarage::Update`, `GARAGE_RESPRAY` / `GS_CLOSING` in `src/control/Garages.cpp`
kept the working vehicle from burning up during the door-close and respray
wait by zeroing `m_fFireBlowUpTimer`. Under `FIX_BUGS` (defined in
`src/core/config.h`) the check was `CarToWorkOn() && CarToWorkOn()->IsCar()`,
so only `CAutomobile` had its timer cleared; the original unguarded cast to
`CAutomobile*` for a `CBike` was undefined behaviour because `CBike` keeps its
own `m_fFireBlowUpTimer`. `GS_FULLYCLOSED` clears the bike timer and calls
`CBike::Fix()` only after `TIME_TO_RESPRAY` (~2 s), by which time a burning
bike's timer has already passed the 5000 ms `BlowUpCar` threshold (the door
close alone takes ~3 s of game time).

### 2.3 Fix and host pins

- `src/core/GarageParty.h`: pure `GarageFireTimerOwnerFor(bool isCar, bool
  isBike)` returning `GARAGE_FIRE_TIMER_NONE`, `GARAGE_FIRE_TIMER_CAR` or
  `GARAGE_FIRE_TIMER_BIKE` (car wins if both flags are set), with the reason
  documented next to it.
- `src/control/Garages.cpp` (`GS_CLOSING`): under `FIX_BUGS` the working
  vehicle is read once and the switch clears
  `((CAutomobile*)working)->m_fFireBlowUpTimer = 0.0f` for a car and
  `((CBike*)working)->m_fFireBlowUpTimer = 0.0f` for a bike; non-car/non-bike
  vehicles clear nothing. The non-`FIX_BUGS` branch is unchanged.
- `tests/wii_garage_party_test.cpp`: four checks for car, bike, neither, and
  both flags.
- `tests/wii_garage_metric_test.cpp`: three source pins on `Garages.cpp`
  (`GarageFireTimerOwnerFor` used in the respray state machine, the car clear
  line present, the bike clear line present).

### 2.4 Post-fix verification

Run `revc75-cbike-burngarage-fixed` on the fixed diagnostic build (same script
as 2.1): PID 22760, elapsed 47.4 s, `killed=False exitCode=0`; log
`dolphin-revc56-revc75-cbike-burngarage-fixed.log` 1,331,659 B, 14,016 lines,
SHA256 `b82cd6f1598c3d01336b289f169eacff61f46879580ff107bda2f296e6e5e5fe`;
0 fault markers, `Shutdown complete`.

```
WII bike op: step 4 dmg 800 hp 1000->200 status=0 at t=13010
WII coop: respray on player 1's car
WII coop: respray froze player 1's controls
WII bike probe: ... hp=200 fire=1 ftimer=2035 ... g4=2/4.91/0 money=2000 t=15046
WII bike probe: ... hp=200 fire=1 ftimer=0 ... g4=2/0.91/0 money=2000 t=17048
WII bike probe: ... hp=200 fire=1 ftimer=533 ... g4=0/0.00/0 money=2000 t=18049
WII bike probe: ... hp=200 fire=1 ftimer=1534 ... g4=0/0.00/0 money=2000 t=19050
WII coop: garage released controls
WII bike diag: Fix enter model=191 hp=1000 fire=1 ftimer=0 ws=0,0 pos=-2.500,-1257.389,9.985 t=19524
WII bike probe: alive=1 model=191 status=0 hp=1000 fire=0 ftimer=0 dmg=0 wheels=4 ws=0,0 ... drv=1 ... g4=3/0.06/1 money=1900 t=19550
WII bike ped: p1 present=1 state=50 inVeh=1 seat=1 hp=100 ... t=19550
WII bike probe: ... status=0 hp=1000 fire=0 ... ws=0,0 ... g4=4/4.95/1 money=1900 t=22553
WII bike ped: p1 present=1 state=50 inVeh=1 seat=1 hp=100 ... t=22553
WII bike probe: ... status=0 hp=984 fire=0 ftimer=0 ... ws=0,0 ... g4=4/4.95/1 money=1900 t=54585
```

No `BlowUpCar`, `KnockOffRider` or `BurstTyre` diag event appears in the run.
The timer stays at 0 on every `GS_CLOSING` probe, rises only to ~1.5 s during
the `GS_FULLYCLOSED` wait, and is reset by the `Fix()` as the bike is repaired
and the rider stays seated (state 50, hp 100 at the final probe). The bike
ends at `hp=984` after a small later nudge inside the garage but remains
alive, unfired and ridden; the rider remains alive.

## 3. Host tests

Command:
`C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`

Output `revc75-tests-output.txt`: **2,650 B**, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`
(identical text/hash to REVC-70 through REVC-74), exit status 0; all 23 tests
exit 0, `count 23 failed 0`. Tail:

```
wii_garage_hideout_test : exit=0 : garage hideout tests: all passed
wii_garage_metric_test : exit=0 : garage metric tests: all passed
wii_garage_party_test : exit=0 : garage party tests: all passed
...
wii_pitch_spot_test : exit=0 :
wii_rc_result_test : exit=0 :
wii_run_target_test : exit=0 :
wii_seat_torque_test : exit=0 : seat torque tests: all passed
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_speaker_test : exit=0 : ... wii_speaker: 227 checks, 0 failures - all tests passed
wii_venue_search_test : exit=0 :
count 23 failed 0
```

## 4. Local-only CBike diagnostic harness and inputs

The harness is outside the worktree and was never copied into the worktree or
SD as a release binary:

- Source: `C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-src/`
  (worktree source plus temporary diagnostic edits in `WiiPad.cpp` and
  `Bike.cpp`, and the same `Garages.cpp`/`GarageParty.h` fix as commit
  `e8712410` for the post-fix runs).
- Build dir: `C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-build/`.
- Fixed diagnostic ELF `revc72-diag-build/src/reVC.elf`: **37,561,868 B**,
  SHA256 `e7037a74dc3c4c4c43dbaf1bf1020d9b7d3cdc7c8030491af3d0fbd54212d87f`.
  It is not the release ELF. The pre-fix diagnostic build (used for the
  pre-fix `revc75-cbike-burngarage` run in section 2.1) was the same harness
  without the garage fix.
- Temporary hooks: script ops `bikedmg <ms> <amount>`, `bikeburst <ms>
  <wheel>`, `bikeblow <ms>`, `bikefix <ms>`, `bikehit <ms> <impulse>`; a
  global `CBike *s_diagBike`; half-second `WII bike probe:` / `WII bike ped:`
  lines; `WII bike diag:` edge logs in `ProcessBuoyancy`, `BlowUpCar`,
  `BurstTyre`, `KnockOffRider` and `Fix`. No worktree file
  contains these hooks.

All runs used a fresh hidden/muted Dolphin process
(`D:/Emulators/dolphin-master-2503a-603-x64/Dolphin-x64/Dolphin.exe`,
profile `dolphin-profile-revc27`, `No Audio Output`, `Muted=True`,
`Volume=0`, `ConfirmStop=False`, own PID only), SD
`F:/opencode_tmp/reVC-sd-39.img`, and runner `revc67-run.ps1`. Inputs were
put with `revc45-sd.py put` and confirmed with `revc58-check-sd.py`.

| Role | File | Bytes | SHA256 |
|---|---|---:|---|
| Water entry script | `revc75-cbike-water.txt` | 1088 | `f56f74107738da3530aab281eeae6cd0ffe68cd5a57b82088188274d1d111a72` |
| Damage/fire/explosion script | `revc75-cbike-damage.txt` | 1088 | `a77f0f1c30ed2bd0ca7cb966f7a576a9eb88a38afb2c18014afe6e616f8f8090` |
| Garage respray/repair script | `revc75-cbike-garage.txt` | 1088 | `c97b1de03174adb2a43275fb30d2f4a94bb5f815bb991109635e12f378384d43` |
| Burning garage script | `revc75-cbike-burngarage.txt` | 1088 | `07ce56806323303a0f728d5cd38578bc130ea02ddb20b68e6a10025188414d9e` |
| Multiplayer pillion script | `revc75-cbike-mp.txt` | 1088 | `de11e341e3eec8decd59171e87e826be04876a00fd7e69ffdd20b23d15bf5c20` |
| 280 s mixed soak script | `revc75-cbike-soak280.txt` | 1088 | `4a6d7e443a22b40a6eb189be939f89276d36d1bb6b9bd5799c22d6f7e1925163` |
| 60 s autotest (1 player) | `revc75-autotest60.txt` (`1 060`) | 5 | `ee917eb54d4332ecef07dfa3d4ccf800e3c1957de9929b259064a08a861b09a8` |
| 60 s autotest (4 players) | `revc75-autotest4p60.txt` (`4 060`) | 5 | `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` |
| 280 s autotest (4 players) | `revc75-autotest280.txt` (`4 280`) | 5 | `58623a63a31a80474f2ac3c26b50b1facb7298cd4ad1d7c822f6d513418b57b6` |

Discarded harness attempts (kept out of the evidence; listed for
completeness):

- The first damage and garage scripts put the timestamp before the keyword
  (`18000 bikedmg 100`); the parser loaded only the initial steps and no
  damage/burst ops ran. Regenerated with keyword-first lines; superseded by
  `damage3` / `garage4`.
- `revc75-cbike-garage2` added an experimental quicksave/load after warping
  the rider out; that harness warp leaves the stale ped vehicle pointer, so
  the quick-save saved both the ped-as-occupant and the free bike and the
  load showed two bikes. It was a warp/save artifact, not a release defect;
  the final garage script has no save/load.
- `revc75-cbike-garage3` drove forward after the respray into the garage
  interior; the rider fell off (`KnockOffRider weapon=39`) at low speed. The
  final `garage4` stops input after the respray warp.
- The first two soak attempts were dropped: `soak270` had `22000 warp` /
  `32000 warp` in the wrong token order, so both phase warps never fired and
  the rider fell during the intended kerb gas at the airport. `soak270b`
  fixed the order but teleported the occupied bike from the airport to the
  raised city sidewalk at `(359.3,1269.5)` before that collision streamed in;
  ground Z fell back to the airport height, the bike spawned below the
  sidewalk and fell to `z=-92` before the apron warp. Both were harness warp
  artifacts, not gameplay runs. The final `soak280` stays inside the loaded
  airport zone (ramp jump then apron laps) and is the sole cited soak.

## 5. CBike scenario evidence (fixed diagnostic ELF `e7037a74`)

All six cited runs use the fixed diagnostic ELF, `killed=False exitCode=0`,
0 counts for `Invalid read`, `Invalid write`, `VK_ERROR_DEVICE_LOST`, `PANIC`,
`CoreTiming.*assert`, `-nan`, and one `Shutdown complete`. All logs are
`dolphin-revc56-<run>.log` under `dolphin-profile-revc27/Logs` (removed after
extraction; bytes/lines/SHA256 recorded here and in
`revc75-log-manifest.txt`).

| Run | Scenario | Runner | PID / elapsed | Log bytes / lines / SHA256 |
|---|---|---|---:|---|
| `revc75-cbike-water2` | water entry, 1 player 60 s | `revc75-run-cbike-water2.txt` | 25548 / 36.2 s | 1,177,308 / 12,458 / `8eedb8232e104c816cd2958d19eb7831a987fb9bada4fe1cd65955ef8df1fe9e` |
| `revc75-cbike-damage3` | damage/fire/explosion/wreck, 1 player 60 s | `revc75-run-cbike-damage3.txt` | 43644 / 31.3 s | 1,639,386 / 17,312 / `61e9b096e559674f9df2915bcd7214811918ca56aced0e773f567f4506291f10` |
| `revc75-cbike-garage4` | burst tyres + damage -> respray/repair, 1 player 60 s | `revc75-run-cbike-garage4.txt` | 15564 / 38.6 s | 1,280,913 / 13,487 / `15da673a2252a175990506d68d6a912c933adb9957adc793e8fbd1575d2ec28d` |
| `revc75-cbike-burngarage-fixed` | burning bike -> respray (post-fix), 1 player 60 s | `revc75-run-cbike-burngarage-fixed.txt` | 22760 / 47.4 s | 1,331,659 / 14,016 / `b82cd6f1598c3d01336b289f169eacff61f46879580ff107bda2f296e6e5e5fe` |
| `revc75-cbike-mp` | 4-player pillion -> fire/explosion, 60 s | `revc75-run-cbike-mp.txt` | 3364 / 40.3 s | 1,593,613 / 16,816 / `bdb2c5f56afdfbf619f13b8711c2e64fe7893c0205a3f8f8bdbc3946f8e55625` |
| `revc75-cbike-soak280` | 4-player ramp + apron soak, 280 s | `revc75-run-cbike-soak280.txt` | 35640 / 150.2 s | 2,797,795 / 29,518 / `448e4f43a085e37373230813f9871e092cafa3bb5798aef1b1d614b71c1b94dc` |

### 5.1 Water entry (`revc75-cbike-water2`, PCJ600 model 191)

Rider spawns on the beach at `(480,-1550)` heading `-pi/2` (east) and rides
into the sea. Buoyancy transitions touch -> inwater -> drown, the driver's
health drains through drowning, the rider is knocked off with
`WEAPONTYPE_DROWNING` (43), drowns in the water and respawns at the hospital;
the submerged bike stays alive and abandoned. No crash, assert or defect.

```
WII input: step 2 (player 1) bike model=191 yaw=-1.571 pos=480.000000,-1550.000000,8.998934 ... seated=1 inVeh=1 status=0 ... t=11008
WII bike diag: buoy touch=1 inwater=0 drown=0 ratio=0.002 hp=1000 status=0 speed=0.300 pos=491.876,-1550.129,6.689 ... drv=1 php=100 ... t=14318
WII bike diag: buoy touch=1 inwater=1 drown=1 ratio=0.743 hp=1000 status=0 speed=0.265 pos=497.668,-1550.213,5.776 ... drv=1 php=100 ... t=14702
WII bike ped: p1 present=1 state=50 inVeh=1 seat=1 hp=94 arm=0 water=1 pos=501.100,-1550.338,5.778 t=15046
WII bike ped: p1 present=1 state=50 inVeh=1 seat=1 hp=28 arm=0 water=1 pos=515.161,-1551.878,3.588 t=19066
WII bike ped: p1 present=1 state=50 inVeh=1 seat=1 hp=19 ... t=19567
WII bike ped: p1 present=1 state=50 inVeh=1 seat=1 hp=11 ... t=20067
WII bike ped: p1 present=1 state=50 inVeh=1 seat=1 hp=3 ... t=20568
WII bike diag: KnockOffRider player=1 weapon=43 dir=0 getback=0 speed=0.016 hp=0 pedpos=519.160,-1552.569,3.508 model=191 t=20725
WII bike ped: p1 present=1 state=54 inVeh=0 seat=0 hp=0 arm=0 water=1 pos=519.171,-1552.572,3.964 t=21068
WII bike ped: p1 present=1 state=55 inVeh=0 seat=0 hp=0 arm=0 water=1 pos=519.172,-1552.572,6.153 t=25072
WII bike probe: alive=1 model=191 status=4 hp=1000 fire=0 ftimer=0 ... water=1 drown=1 touch=1 spd=0.0000 pos=519.348,-1552.635,2.937 ... drv=0 ... t=26073
WII bike ped: p1 present=1 state=1 inVeh=0 seat=0 hp=100 arm=0 water=0 pos=-108.300,-974.400,10.463 t=26073
WII bike probe: ... status=4 hp=1000 ... water=1 drown=1 touch=1 ... pos=519.348,-1552.635,2.937 ... t=54602
```

The rider stayed `state=50` (driving) while drowning until hp reached 0;
`status=4` is `STATUS_ABANDONED`; at the end the rider is on foot at the
hospital and the bike is still submerged at `(519.348,-1552.635,2.937)`.

### 5.2 Damage, fire, explosion and wreck (`revc75-cbike-damage3`)

Stationary PCJ600 on the airport apron; nine `bikedmg` steps take health from
1000 to 190 in 10-20 HP increments. At health below 250 the bike catches fire,
`m_fFireBlowUpTimer` counts to 5005 ms and it explodes; the bike becomes
`status=5` (`STATUS_WRECKED`) with 0 HP, the rider is killed (state 55), the
wreck settles back on the ground with zero speed and all timers 4.0. Expected
fire/explosion path, no defect.

```
WII bike op: step 5 dmg 100 hp 1000->900 status=0 at t=18015
WII bike op: step 6 dmg 150 hp 900->750 status=0 at t=19000
WII bike op: step 7 dmg 150 hp 750->600 status=0 at t=20001
WII bike op: step 8 dmg 100 hp 600->500 status=0 at t=21002
WII bike op: step 9 dmg 100 hp 500->400 status=0 at t=22003
WII bike op: step 10 dmg 60 hp 400->340 status=0 at t=23004
WII bike op: step 11 dmg 40 hp 340->300 status=0 at t=24005
WII bike op: step 12 dmg 60 hp 300->240 status=0 at t=25006
WII bike op: step 13 dmg 50 hp 240->190 status=0 at t=26007
WII bike probe: ... hp=190 fire=1 ftimer=1085 ... t=26090
WII bike probe: ... hp=190 fire=1 ftimer=2586 ... t=27592
WII bike probe: ... hp=190 fire=1 ftimer=4088 ... t=29093
WII bike probe: ... hp=190 fire=1 ftimer=4588 ... t=29594
WII bike diag: BlowUpCar enter model=191 hp=190 status=0 ftimer=5005 drv=1 pax=0 pos=-1523.785,-1142.807,14.392 t=29639
WII drive after: bike=1 model=191 speed=0.1085 ... turn=0.0195 status=5 wheels=4 timers=3.2,2.3,2.3,2.3 ... t=29673
WII bike probe: ... status=5 hp=0 fire=1 ftimer=0 ... wheels=1 ... t=30094
WII bike ped: p1 present=1 state=55 inVeh=1 seat=1 hp=0 ... t=30094
WII drive after: bike=1 model=191 speed=0.0000 ... status=5 wheels=4 timers=4.0,4.0,4.0,4.0 ... t=30674
WII bike probe: ... status=5 hp=0 fire=1 ftimer=0 ... t=31095
```

### 5.3 Garage respray/repair (`revc75-cbike-garage4`)

Roadside PCJ600 at `(-15,-1257.4)`: both tyres are burst (`ws=1,1`) and
damage takes health to 500; the rider is warped into the Ocean Beach
Pay'n'Spray. The garage runs `GS_OPENED -> GS_CLOSING -> GS_FULLYCLOSED ->
GS_OPENING -> GS_OPENEDCONTAINSCAR`; `Fix()` restores health to 1000 and
clears burst tyres (`ws=1,1 -> 0,0`), the rider stays aboard, $100 is charged
(`money 2000 -> 1900`), `resprayHappened=1`, and the repaired bike/rider
persist to the final probe (`t=54585`). No defect.

```
WII bike op: step 4 burst wheel=0 ws=1,0 status=0 at t=12010
WII bike op: step 5 burst wheel=1 ws=1,1 status=0 at t=12510
WII bike op: step 6 dmg 500 hp 1000->500 status=0 at t=13010
WII input: step 7 (player 1) warp to -2.5 -1257.4 at t=16013
WII coop: respray on player 1's car
WII coop: respray froze player 1's controls
WII bike probe: ... status=0 hp=500 fire=0 ... ws=1,1 ... g4=2/2.91/0 money=2000 t=17048
WII bike probe: ... status=0 hp=500 fire=0 ... ws=1,1 ... g4=0/0.00/0 money=2000 t=20051
WII coop: garage released controls
WII bike diag: Fix enter model=191 hp=1000 fire=0 ftimer=0 ws=1,1 pos=-2.500,-1257.388,9.885 t=20525
WII bike probe: ... status=0 hp=1000 fire=0 ftimer=0 ... ws=0,0 ... drv=1 ... g4=3/0.93/1 money=1900 t=21052
WII bike probe: ... status=0 hp=1000 ... ws=0,0 ... drv=1 ... g4=4/4.95/1 money=1900 t=54585
WII bike ped: p1 present=1 state=50 inVeh=1 seat=1 hp=100 ... t=54585
```

(The `Fix enter` line is logged on entry to `CBike::Fix`, before it resets
the wheel status; the following probe shows `ws=0,0`.)

### 5.4 Burning bike into the garage

Covered in section 2: pre-fix explosion (`revc75-cbike-burngarage`, SHA256
`ac8409bc...`) and post-fix repair (`revc75-cbike-burngarage-fixed`, SHA256
`b82cd6f1...`).

### 5.5 Multiplayer pillion + explosion (`revc75-cbike-mp`, 4 players)

Four-player co-op session on the airport apron. Player 1 spawns and rides the
PCJ600; partner 2 enters as pillion (`player 2 in (riding along)`, `pax=1`,
`seat=2`, `state=50`). Two `bikedmg` ops take health 1000 -> 400 -> 150 at
t=23/24 s; the burning bike explodes with the passenger still aboard
(`BlowUpCar ... ftimer=5005 drv=1 pax=1`). The explosion kills player 1
(state 55), removes the passenger (`player 2 out (player 1 down)`, p2
`present=0`), turns the bike wrecked (`status=5 hp=0 pax=0`), then the co-op
session respawns all four players at the hospital with the party rejoined.
Expected multiplayer path, no defect.

```
WII autotest: 4 player(s), 60 s of free roam, then quit
WII coop: player 2 in (riding along)
WII bike probe: ... status=0 hp=1000 ... pax=1 ... drv=1 ... t=15596
WII bike op: step 5 dmg 600 hp 1000->400 status=0 at t=23004
WII bike op: step 6 dmg 250 hp 400->150 status=0 at t=24005
WII bike probe: ... hp=150 fire=1 ftimer=3103 ... drv=1 pax=1 ... t=27108
WII bike probe: ... hp=150 fire=1 ftimer=4605 ... pax=1 ... t=28609
WII bike ped: p2 present=1 state=50 inVeh=1 seat=2 hp=100 ... pos=-1523.833,-1235.686,15.001 t=27108
WII bike diag: BlowUpCar enter model=191 hp=150 status=0 ftimer=5005 drv=1 pax=1 pos=-1523.951,-1236.512,14.392 t=28638
WII coop: session off: player 1 down
WII coop: player 2 out (player 1 down)
WII bike probe: ... status=5 hp=0 fire=1 ... pax=0 ... t=29110
WII bike ped: p1 present=1 state=55 inVeh=1 seat=1 hp=0 ... t=29110
WII bike ped: p2 present=0 state=-1 ... t=29110
...
WII coop: session on / player 2 in / player 3 in / player 4 in
WII bike ped: p1 present=1 state=1 inVeh=0 seat=0 hp=100 ... pos=-108.300,-974.400,10.463 t=40004
```

(Partner 3 went down/respawned earlier in the run, before the bike damage;
the party rejoined and the bike explosion then killed player 1 and dropped
partner 2.)

### 5.6 280 s mixed soak (`revc75-cbike-soak280`, 4 players, PCJ600)

Script: airport `jump_box112` ramp approach at `(-1165,-923.21)` yaw `+pi/2`
with 3 s gas and 5 s brake; warp to the airport apron `(-1495,-1215)` at
t=22 s; five laps of the apron rectangle
`(-1505,-1170)/(-1480,-1170)/(-1480,-1265)/(-1505,-1265)` (20 `seek` legs of
10 s each, a 4 s stop after each lap) with `taps 23000 280000 1 700 400 l`
brake pulses; `revc75-autotest280.txt` (`4 280`). Wall elapsed 150.2 s (the
emulator ran ahead of real time on this process; game clock/autotest is
280 s; REVC-74's 150 s autotest also completed in ~120.6 s wall).

- Probes: 548 total, 527 with the bike alive, `t=11359..274639`.
- Overall alive-probe values: `status=0` for all 527; `hp=978..1000`;
  `fire=0`, `ws=0,0`, `water=0`, `drv=1`; `pax=0` or `1` (partner riding
  along); rider `pedstate=50` on all 527 alive probes (the 21 earlier ped
  probes are pre-spawn `state=1`).
- Bounding box of all alive probes:
  `x=-1506.155..-1165.011, y=-1266.053..-922.939, z=14.222..18.359`;
  sampled path travel **1,768.70 m**; peak speed **0.4613** at t=182547.
- Ramp phase (t=13-22 s): 18 probes, `z` from 14.222 up to 18.359, peak speed
  0.3600, wheels distribution `4x14, 3x1, 2x2, 0x1` (one airborne sample):
  `WII bike probe: ... status=0 hp=1000 fire=0 ... wheels=0 ws=0,0 ...
  spd=0.3472 pos=-1193.392,-923.356,18.359 up=0.695,0.031,0.719 drv=1 pax=1
  ... t=15363`; landing back at ground level with wheels 4.
- Warp and apron phase: step 5 `warp to -1495.0 -1215.0 at t=22003`; first
  apron probe `t=22375` is already at `-1495.000,-1214.987,14.348` with
  wheels=4 and speed 0; 501 apron probes cover
  `x=-1506.155..-1434.332, y=-1266.053..-1168.410`, peak speed 0.4613,
  wheels `4x475, 3x24, 2x2` (brief braking/cornering lift, all recovered).
  The last probe `t=274639` is at `-1434.332,-1266.053,14.391`, wheels=4,
  `hp=978 status=0 fire=0 ws=0,0 drv=1 pax=1`.
- `seek`: 194 lines = 174 active lines (all `pedstate=50`, `status=0`,
  `z=14.39-14.40`, `ground=13.83`) + 20 `arrived` lines; **20/20 legs
  arrived** (first `arrived d=8.0 at t=28860`, last `arrived d=8.0 at
  t=233915`).
- `WII drive geo`: 264 lines, model 191 only; `z=14.105..18.670`,
  `up.z=0.855..1.000` (ramp contact), minimum `nz=0.925` on the ramp, no
  negative/zero/NaN normals; no `-nan` anywhere.
- Diag events: none (no `KnockOffRider`, `BlowUpCar`, `BurstTyre`, `Fix`).
- Ending: `WII autotest: 280 s played, quitting`, `Shutdown complete`, 0
  fault markers.

## 6. Release regression gates on the rebuilt release (`e8712410`)

All 13 gates ran on the new release ELF
`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`
under the same hidden/muted profile and runner. Every run:
`killed=False exitCode=0`, 0 counts for `Invalid read`, `Invalid write`,
`VK_ERROR_DEVICE_LOST`, `PANIC`, `CoreTiming.*assert`, `-nan`, one
`Shutdown complete`, and the expected `WII autotest: N s played, quitting`.
Inputs were put and confirmed with `revc58-check-sd.py`; logs removed after
manifest extraction (`revc75-log-manifest.txt`).

| Gate run | Inputs (script SHA256 / autotest SHA256) | PID / elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---|---:|---|
| `revc75-gate-hd` | `revc64-input-script.txt` `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` / `revc64-autotest.txt` `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` | 44296 / 98.6 s | 1,486,591 / 16,173 / `a514e395c0804a0a8e6beb1ba46a7bb872cd4ead065a3e89703b867bc01f95b8` | HD replay save/load 800,008 B, 8 slots, 474 frames; `GenericSave OK totalSize=201728`; quicksave save/load ok; all 4 players rejoined |
| `revc75-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 27768 / 73.1 s | 1,371,404 / 14,719 / `c052410eb24eeeb0e907dc000490e20896df4429ac6369f76793966e39d86705` | `respray on player 2's car`; froze player 2; `garage released controls` |
| `revc75-gate-hideout4` | `revc67-input-script.txt` `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` / `revc67-autotest.txt` `e1535c...` | 4424 / 145.1 s | 1,213,444 / 13,168 / `455a85cae03e9a40fe90d5a89ffbaab1f29f2e0697736bf59e952017c47d46f7` | type=16 open foot t=15532, car t=27528; full branch/message at t=30030 |
| `revc75-gate-idx0` | `revc68-wider-idx0.txt` `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` / `revc68-autotest60.txt` `e2111c...` | 39080 / 65.6 s | 1,123,336 / 11,947 / `df372614a62580a88e1e7eadb95fa039bee1b9df31a1af7ae57fef1070e3ccbc` | type=17 open foot t=12164; full branch/message t=21557 |
| `revc75-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` / `revc68-autotest60.txt` `e2111c...` | 23168 / 60.2 s | 1,032,219 / 10,999 / `b7d6c771a3ec0d1f062059aa0f2475c5d1b42eee46758de8363ddd359a458951` | type=18 open foot t=12609; full branch/message t=22002 |
| `revc75-gate-idx6` | `revc68-wider-idx6.txt` `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` / `revc68-autotest60.txt` `e2111c...` | 33804 / 46.7 s | 1,104,243 / 11,758 / `0916ba0030628d05552f9724be79611d14d3c3a12308572c0c1fa44783f62ef1` | type=25 open foot t=12260; full branch/message t=21653 |
| `revc75-gate-koth` | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 19520 / 78.6 s | 1,726,555 / 18,619 / `46522bc481e36189283cfe31811f3412e276346dcb7777c6ad812d99027ef414` | KOTH on; player 1 +$1000 (89990 ms held); off (over); party wall back |
| `revc75-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 24152 / 146.9 s | 1,920,246 / 20,817 / `a72482d9adb68d59c3a30dee170bae550b90603e189b54b44e28ed32e486dced` | rc race on; over on time, nobody raced (same as baseline); off; wall back |
| `revc75-gate-toyrace-driven` | `revc71-rc-drive.txt` `f09261019d518741dd850e5a065be1add913d06bd7257b71b7a1d876d1a0fb3c` / `revc46-autotest-200.txt` `3659e0...` | 35912 / 134.5 s | 1,931,227 / 20,817 / `c3ece06f2b3ec6a79e084cc057cbcef40c648df0fec4866a822ab9d3f1c7aa37` | rc race on; `rc race to player 3, +$1000`; off; wall back |
| `revc75-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `revc46-autotest-140.txt` `20ad30...` | 23860 / 92.0 s | 1,178,757 / 12,844 / `b7fae7cfff6752ecc71e3ebbce107e1d3be0fd06ac2548626af9b8fc0d99c90c` | dance-off, 65 hits; prompts jump=102 duck=93 nod=101; to player 1 +$1130; off (over) |
| `revc75-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc46-autotest-360.txt` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 29528 / 277.9 s | 2,975,380 / 32,602 / `a7d5b05f561229a98476d2ac59e6418a0ed01e9674aa4991afdda0eaa89ce43e` | smuggling run on; drop 1, 4 crates; crates loaded/unloaded; off (delivered); wall back |
| `revc75-gate-cnr` | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `revc46-autotest-100.txt` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | 10736 / 95.3 s | 1,100,999 / 11,890 / `d6d9866e074a48d1b25d809e857e9670ceb4bf659344828e65f811bdd263b0de` | cops & robbers on; case to player 1; case delivered by player 1 |
| `revc75-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `3659e0...` | 16420 / 139.2 s | 2,237,451 / 24,105 / `85135ad8b14e09d4c56db282faa092509c681948397392161ba60aa6942a0816` | cop shift on; case open; timeout; session off player 1 down; cop shift off (session); session on; wall back; clean on-ground spawn, no `-nan`, no `player 1 was moved` |

Key outcome lines from the rebuilt-release gates:

```
revc75-gate-hd:
WII replay: save-to-HD result ok=1 bytes=800008 path=sd:/apps/reVC/replay.rep
WII replay: load-from-HD result ok=1 bytes=800008 slots=8 final=0 path=sd:/apps/reVC/replay.rep
WII replay: ended frames=474 player_peds=4 partner_peds=3
[SAVEDEBUG] GenericSave OK totalSize=201728
WII input: step 19 save quicksave ok=1 at t=85016
WII input: step 20 load quicksave valid=1 at t=95009

revc75-gate-garage:
WII coop: respray on player 2's car
WII coop: respray froze player 2's controls
WII coop: garage released controls

revc75-gate-hideout4:
WII hideout: garage type=16 open foot=1 car=0 stored=0 max=4 state=3 at t=15532
WII hideout: garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528
WII hideout: garage type=16 full branch stored=4 max=4 door=1 nearDoor=1 at t=30030

revc75-gate-koth:
WII coop: king of the hill on at -1524 -1135
WII coop: king of the hill to player 1, +$1000 (89990 ms held)
WII coop: king of the hill off (over)

revc75-gate-toyrace-driven:
WII coop: rc race on
WII coop: rc race to player 3, +$1000
WII coop: rc race off (over)

revc75-gate-danceoff:
WII coop: dance-off, 65 hits
WII coop: dance-off prompts jump=102 duck=93 nod=101
WII coop: dance-off to player 1, +$1130
WII coop: dance-off off (over)

revc75-gate-smuggling:
WII coop: smuggling run on
WII coop: drop 1, 4 crates
WII coop: smuggling run off (delivered)
WII coop: the party wall is back

revc75-gate-cnr:
WII coop: cops & robbers on
WII coop: case to player 1
WII coop: case delivered by player 1

revc75-gate-copshift:
WII coop: cop shift on
WII coop: case open
WII coop: case lost (timeout)
WII coop: session off: player 1 down
WII coop: cop shift off (session)
WII coop: the party wall is back
WII drive geo: base=0.870 z=15.448 colz=-15.45,-15.45,-15.45,-15.45 nz=1.00,1.00,1.00,1.00 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=10592
```

## 7. SD restore, cleanup, and not covered

SD `/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` were restored
through PyFatFS (`revc73-restore-sd.py`) and verified read-only
(`revc72_sdcheck.py` and `revc58-check-sd.py`):

```
/APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
/APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process remained on `dolphin-profile-revc27`. After extracting the
log manifest/hashes, all 29 `dolphin-revc56-revc75-*.log` files were deleted
(46,648,477 B total); the small runner stdout copies `revc75-run-*.txt`,
`revc75-release-gate.txt`, `revc75-build-final.log`,
`revc75-tests-output.txt`, `revc75-log-manifest.txt` and
`revc75-evidence.txt` remain under `C:/Users/sherv/AppData/Local/Temp/opencode/`.
The worktree has only the pre-existing untracked `build-log.txt` and
`build-wii-release/` besides the committed source fix and this docs commit.

Not covered: real Wii hardware (frame cost, audio/speaker, real Wiimotes);
property purchase / `CHANGE_GARAGE_TYPE` / `main.scm` (unchanged from
REVC-72/74); arbitrary off-map terrain or routes outside the airport
ramp/apron, Ocean Beach Pay'n'Spray and the beach water entry used here;
`CBike` models other than PCJ600 (model 191) in REVC-75 (REVC-73 covered
Faggio, Freeway, PizzaBoy and Sanchez on the apron); normal release
spawn/cheat surface for `CBike` (the release has no documented Wii route to
spawn or seat a bike, so `CBike` path evidence still comes from the temp
diagnostic harness, now on the fixed source); and non-respray garage types /
other Pay'n'Spray indices with a burning bike.
