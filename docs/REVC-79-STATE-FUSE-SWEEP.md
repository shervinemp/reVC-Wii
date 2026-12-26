# REVC-79: timed-active bomb fuse preservation, remaining RC/heli/3-4P/crane sweep and transient teardown characterization

Scope: finish the REVC-75..78 vehicle state-transition sweep by preserving a
hideout-stored `CARBOMB_TIMEDACTIVE` fuse across `CStoredCar::StoreCar` /
`RestoreCar` (the stock divergence recorded in REVC-78), then exercise the
remaining classes with the local diagnostic harness: RC Baron/Raider/Goblin
(194/195/231), 3- and 4-player natural death/respawn, drivable helis
(Sparrow 199, Hunter 155, Sea Sparrow 177), the crane pickup/rotate/drop
route, and an attempted plane route. Characterize the two transient
Dolphin shutdown-only teardown faults recorded in REVC-78 on a rebuilt
release, run all 13 release gates, verify the SD baseline and clean up this
unit's logs/temp files. No speculative source changes for transient
teardown faults.

**Result: one real release-affecting defect found and fixed; the sweep found
no further release defects.** A timed-active bomb stored in a hideout came
back with `m_nBombTimer = 0`, so `CVehicle::ProcessDelayedExplosion`
returned immediately forever and the armed bomb was a permanent dud. Fixed
in commit `f5440b4e257b0cf2e78ebef6aca5cd43c164de57` by encoding the
remaining countdown in free bits 11..23 of the existing 32-bit
`CStoredCar::m_nFlags` (no layout or save-size change; old saves decode 0)
and rebuilding the blast culprit reference on restore. The pre/post hideout
route shows the pre-fix restore at `bomb=4 timer=0` alive as a dud through
42 s, while the post-fix restore resumes at `timer=3961`, counts down and
explodes by `t=31012` (`status=5 hp=0 bomb=0 rigger=0 timer=0`). RC models
194/195/231, 3P/4P death/respawn, helis 199/155/177 and a full crane
pickup/rotate/drop/collect cycle were exercised without faults; plane models
cannot be validly exercised with the stock data/harness (Skimmer 190 is a
boat model; DeadDodo 181 has no wheel nodes and fails in
`CVehicleModelInfo::GetWheelPosn` when forced as an `CAutomobile`) and no
source change was made. All 23 host test files pass, mutation audit has 36
entries (33 mutants killed, 1 proven-equivalent survivor, 0 unproven), the
release was rebuilt from the fix commit, all 13 release gates ran, SD was
restored/verified and this unit's 30 logs were removed after extracting the
manifest and evidence. All 13 first-pass release gates and 6 extra
garage/toyrace repeats were clean; the two transient shutdown faults
recorded in REVC-78 did not recur on this ELF (section 5).

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree HEAD `79d3d242ed07dbe64c7d7c3cce67603ba2825bdb` (`docs: record
  REVC-78 RC/boat/hideout sweep, fixes and gate retries (REVC-78)`); previous
  release was built from REVC-78 fix commit `1d4722ed`.
- Pre-fix diagnostic ELF `revc79-diag-prefix.elf`: 37,597,588 B, MD5
  `5FD075DB06CBD057579AF005A6A9E2CC` (local temp `revc72-diag-src` tree with
  the new harness ops but the pre-fix `Garages.cpp`/`GarageParty.h`).
- Post-fix diagnostic ELFs:
  - `revc79-diag-postfix.elf`: 37,599,056 B, MD5
    `8031C5CA7B6E8722922A63F1C498B36B` (hideout post, RC models, heli,
    3P/4P death runs).
  - `revc79-diag-postfix-crane.elf`: 37,610,544 B (crane runs).
  - `revc79-diag-postfix-plane.elf`: 37,612,084 B, MD5
    `B3F83CD57528B0D2FE58EC3B0E02F52E` (plane-guard build).

### 1.2 Fix commit

`f5440b4e257b0cf2e78ebef6aca5cd43c164de57` (on `coop-debug`, parent
`79d3d242ed07dbe64c7d7c3cce67603ba2825bdb`):

```
fix: preserve timed-active bomb fuse timer across hideout storage (REVC-79)
```

`git show --numstat`:

```
21   0   src/control/Garages.cpp
33   0   src/core/GarageParty.h
42   0   tests/wii_garage_metric_test.cpp
77   0   tests/wii_garage_party_test.cpp
4 files changed, 173 insertions(+)
```

The fix uses existing 32-bit `CStoredCar::m_nFlags`: bits 0..4 are the five
proof flags, bits 8..10 are the REVC-78 rigger slot, and new bits 11..23
hold the armed timed fuse countdown (shift 11, mask `0x1FFF`, maximum
8191 ms; 0 means none/not timed-active). `GarageStoredCarBombTimerCode`
returns 0 for non-`CARBOMB_TIMEDACTIVE` or non-positive timers, clamps
larger timers to `0x1FFF`; `GarageStoredCarBombTimer` decodes the 13-bit
field as unsigned. `StoreCar` ORs the code into `m_nFlags` inside the
existing non-`CARBOMB_NONE` branch; `RestoreCar` writes the decoded countdown
to `m_nBombTimer` for `CARBOMB_TIMEDACTIVE`, and for a positive countdown
sets `m_pBlowUpEntity` from the restored `m_pBombRigger` (falling back to
`FindPlayerPed()`), registering the reference like `ActivateBomb`.
`VALIDATE_SIZE(CStoredCar, 0x28)` and the save size (7876) are unchanged;
old saves have zero in bits 11..23 and decode as timer 0 (the previous
behaviour). Full rigger identity is still only the player slot (REVC-78
rule); a non-player rigger falls back to player 1 as before.

### 1.3 Rebuilt release (from `f5440b4e`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc79-build-release-final.log`: 1,134 B, SHA256 `1b9dd5e121bbde1dadc1ffdb30313a08ea93d82c21fee9debb3c62471b4f6a5c`

- ELF `build-wii-release/src/reVC.elf`: **37,521,904 B**, MD5
  `1EF3171A5DE530B72CF94DFE68B8821E`, SHA256
  `881fc4be395f8b3428a390e63b5b1f566a1c7e9b291a770b3a10a067300eea54`.
- DOL `build-wii-release/src/reVC.dol`: **5,453,520 B**, MD5
  `3D4B6847BC9CD536FF340A726768BC9C`, SHA256
  `b2fff354b7944edd776969237fb20adca151c1e69daaa55aed205894abba32c1`.
- Against REVC-78 release (`37,520,468 B` ELF / `5,453,328 B` DOL):
  ELF **+1,436 B**, DOL **+192 B**, loadable **+208 B** (5,453,252 vs
  5,453,044).
- Release gate `revc79-release-gate.txt`: 1,021 B, SHA256 `33ca7d1358b0ab7a05fae1e12e34d7f8591dd237f75b4401bbc1c19eddc84595`; stamp `'Dec 25 2026 20:16:16 UTC'`,
  git SHA `f5440b4e257b0cf2e78ebef6aca5cd43c164de57`, raw loadable SHA256
  `37d885d7f03cf30e7058ff7c020a7c899bdc30523b731507197ef8fc17ebd64a`,
  normalized loadable SHA256
  `048ec5eb5e931f8d67c52a0a9d5cd5907fb4df9ff4393c4eba00d335eb4c01c6`,
  `__wrap_ symbols: 0`, no `WII memguard` string.
- The earlier dirty-tree build (same code plus uncommitted tests) had ELF MD5
  `B298AB1BD41FE7C24F25B1B7EBECA296` and was discarded; all gate runs below
  use the clean `f5440b4e` ELF above.

## 2. Sweep of remaining state-transition classes

| Class / path | Finding | Action |
|---|---|---|
| `CStoredCar::StoreCar` / `RestoreCar` timed-active bomb | `StoreCar` saved bomb type and rigger slot but not `m_nBombTimer`, so `RestoreCar` restored `CARBOMB_TIMEDACTIVE` with timer 0. `ProcessDelayedExplosion` returns immediately on 0; the bomb never exploded. | **Fixed** by storing the remaining countdown in free bits 11..23 of `m_nFlags` (13 bits, clamp `0x1FFF`), restoring it and rebuilding/registering `m_pBlowUpEntity` from the restored rigger. |
| `CStoredCar` other bomb/timer states | `CARBOMB_TIMED` (not yet activated), `CARBOMB_ONIGNITION`/`ONIGNITIONACTIVE` and `CARBOMB_REMOTE` detonated via `CWorld::UseDetonator` (`m_bombType = CARBOMB_NONE`, `m_nBombTimer = 500`) have no separately preserved remaining timer; restore leaves timer 0 and rebuilds only type/rigger. `CStoredCar::Clear` only resets model index; `CStoredCar` flag byte proof bits unchanged. | Audited; left unchanged (outside the REVC-79 timed-active fuse fix). |
| `CAutomobile::BlowUpCar` / `CBike::BlowUpCar` / `CBoat::BlowUpCar` | All three already clear `m_nBombTimer = 0`; REVC-78 added `m_bombType = CARBOMB_NONE` and `m_pBombRigger = nil` to all three. Car also releases the focused RC remote at top (REVC-78) and clears fire timers via destruction. | Verified by source pins and runtime heli/RC/3P/4P runs; no change. |
| `CPlayerInfo::BlowUpRCBuggy(bool)` | Releases `CRemote::TakeRemoteControlledCarFromPlayer(actually)` before `m_pRemoteVehicle->BlowUpCar(FindPlayerPed())`; script callers `Script6.cpp:297` (`true`) and `Script7.cpp:352` (`false`) call it. | Audited; no change. |
| `BlowUpCarsCheat` (`Pad.cpp`) | Calls `veh->BlowUpCar(nil)` for every vehicle pool slot, including cars/bikes/boats/RC; inherits the REVC-78/79 clears and remote release. Cheat/menu not runtime-run. | Audited; no change. |
| `CGarages::StopCarFromBlowingUp(CAutomobile*)` | Clears `m_fFireBlowUpTimer`, floors health 300 and engine status 275; no callers in this tree. | Audited; unchanged. |
| `CVehicle::ExtinguishCarFire` + `World::ClearExcitingStuffFromArea` | REVC-76/77 branches clear car `m_fFireBlowUpTimer`, bike `bIsOnFire`/`m_fFireBlowUpTimer`, boat `m_fDamage`, extinguish `m_pCarFire`, floor health for non-wrecks. Natural routes in REVC-76/77/78 covered bikes/boats; no new defect in the 3P/4P route. | Verified; no change. |
| `CCranes` / `GARAGE_CRUSHER` | `CCranes::InitCranes` found 6 cranes; an activated crane (idx 0, model 674 at `-1021.590,-1472.457,22.381`) picked up a static Cheetah, lifted/rotated/lowered it, dropped it and incremented `m_nVehiclesCollected`. The garage `GARAGE_CRUSHER` update branch is an empty `break;` and `CrushedCarId` is never assigned in the tree, so the garage crusher itself has no reachable state transition; no bomb/timer code in `Cranes.cpp`. | Crane pickup/drop/collect runtime-verified; garage crusher remains dead code audited only. |
| Drivable helis (`CAutomobile` appearance paths) | Sparrow 199, Hunter 155 and Sea Sparrow 177 all spawned, armed and damaged; `BlowUpCar` cleared `hp`, `bomb`, `riggerp`, `timer`; seated Sparrow drove 30 s. | Runtime-verified; no change. |
| Plane models / RC aircraft | `MI_SKIMMER=190` is `VEHICLE_TYPE_BOAT` (must use `CBoat`); forcing it into `CAutomobile` logged `app=5` and hit `CVehicleModelInfo::GetWheelPosn` (`Invalid read 0x48 PC 0x801a7cc0`) after wrecking. `MI_DEADDODO=181` reports `plane=1`, but forcing it as `CAutomobile` hit the same `GetWheelPosn` read at `PC 0x801a7d30` on its first update (no wheel nodes); `MI_DODO=-2` is a legacy sentinel. RC Baron 194 / Raider 195 / Goblin 231 (the game's remaining RC aircraft/vehicles) were exercised through `rcgive`/`rcdmg`. | Plane runtime route not validly reachable with stock data/harness; no source change. |
| Remaining RC models | RC Baron 194, RC Raider 195 and RC Goblin 231 spawned via `rcgive`, took `rcdmg 5000`, reached `status=5 hp=0`, entered remote-loss mode (`mode=1 timeLost` set) and were removed (`alive=0`). Together with RC Bandit 171 in REVC-78 all four RC vehicles are covered. | Runtime-verified; no change. |
| 3- and 4-player natural death/respawn | `down 11000 1` put the co-op session off and removed partners; forced `bikedmg 14500 800` burned/wrecked the bike; after respawn the session came back on and partners rejoined (3P and 4P). | Runtime-verified; no change. |
| `CStoredCar` / save size | `VALIDATE_SIZE(CStoredCar, 0x28)` in `Garages.h:107`; fixed save buffer layout `7876` B unchanged; no new fields. | Verified by host source pins / layout check. |

## 3. Runtime routes (diagnostic harness only)

All script inputs are exactly 1,088 B and autotest files exactly 5 B, put
through `revc45-sd.py` and checked with `revc58-check-sd.py`. The harness is
the local temp `revc72-diag-src/src/wii-port/WiiPad.cpp` only; release
source `src/wii-port/WiiPad.cpp` is untouched. Selected exact lines and log
metadata are in `revc79-evidence.txt` (19,195 B, SHA256 `1dbd890312d985202044735a51c178f04fd6f880ef54c67f92b3fd0944eae34a`); the complete
log list/hashes is in `revc79-log-manifest.txt` (5,469 B, SHA256 `af35bae514ecc5cab8fe9a1ef09ca349b3529fb88f4dcbb355edcd6373944d90`).

### 3.1 Hideout timed-active fuse route (pre-fix vs post-fix)

Script `revc79-hideout-timed-bike.txt` (1,088 B, SHA256
`f6672ab53144ae79d87c70e4415e846aa747023c4be8f0f2b87e8a77c711e498`) with
`revc78-autotest2p60.txt` (5 B, SHA256
`b1fcd06952830c8dc268144fec159a539ec8631d4ea5fc91b72cea1bb0bad599`): set
hideout garage 0 (`gset 1500 0 17 4 0`), warp players 1/2 out then inside
the hideout, spawn one PCJ600 191 off-roof at `(-910.2,-1256.7)` with
`bomb=4` (`CARBOMB_TIMEDACTIVE`), rigger player 2, `timer=6000` at t=6.0 s
(`gbike 6000 -910.2 -1256.7 191 4 2 6000`); probe at t=8 s; park both
players at the door t=10.0/10.5 s; warp both far t=14.0/14.2 s; `glog` at
t=13/18 s; probe while stored t=19 s; warp player 1 to the door t=22 s;
probe restore/countdown at t=24.5/26/27.5/29/31/34/38/42 s and `glog` at
45 s.

| Run / ELF | Stored | First restored probe | Countdown / outcome | Log |
|---|---|---|---|---|
| `revc79-diag-hideout-timed-pre` (pre-fix ELF 37,597,588 B) | `glog t=18015 state=0 stored=1`; probe t=19000 `count=0` | t=24505 `slot=22 model=191 status=4 hp=1000 bomb=4 rigger=1 riggerp=2 timer=0 pos=-910.201,-1256.715,11.169` | stays `timer=0`, `status=4 hp=1000 bomb=4` through t=42006: permanent dud | 1,279,448 B, 13,485 lines, SHA256 `41af5e5a19d7c875bf551a452e01de382bb702f8022d6ffceb1f0c8f9883cdff`, 0 faults, shutdown 1, exit 0, elapsed 84.7 s |
| `revc79-diag-hideout-timed-post` (post-fix ELF 37,599,056 B) | `glog t=18015 state=0 stored=1`; probe t=19000 `count=0` | t=24505 `slot=22 model=191 status=4 hp=1000 bomb=4 rigger=1 riggerp=2 timer=3961` | t=26007 `timer=2731`; t=27508 `timer=1499`; t=29010 `timer=268`; t=31012 `status=5 hp=0 bomb=0 rigger=0 timer=0` (exploded); stays wreck through t=42006 | 1,306,170 B, 13,845 lines, SHA256 `a767852c5bff44fa1beb83fd5949895188158294f35b10402bf991d79aad90e4`, 0 faults, shutdown 1, exit 0, elapsed 79 s |

The pre-fix post-restore `glog` at 45009 shows the hideout open and
`stored=0`; the post-fix `bfind` at 31012/34015/38002/42006 confirms the
restored bike was destroyed by its own fuse. The restored rigger is still
`rigger=1 riggerp=2` (player 2).

### 3.2 Remaining RC models (Baron 194, Raider 195, Goblin 231)

Script `revc79-rc-models.txt` (1,088 B, SHA256
`7bd32f23b2ee8bea854f65d2c780c13d866ebe59a8f088a843061bf8d561893d`) with
`revc79-autotest80.txt` (`1 080`, 5 B, SHA256
`e3cf1b3588eeb2969d81d108c10b17e6e30beee12e3833ed34b7638a31f76de7`): warp
player 1 then at t=9/26/43 s `rcgive` model 194/195/231 at `(-100,-974.4)`;
at t=16/33/50 s `rcdmg 5000`. Run `revc79-diag-rc-models` (post-fix ELF):
`rcgive model=194 status=10 hp=1000 remote=1 mode=0` at t=9006;
`rcdmg 5000 hp 1000->0 status=5 remote=1 mode=1 timeLost=16037` at t=16013;
same pattern for 195 (`timeLost=33037`, t=33013) and 231 (`timeLost=50037`,
t=50013); probes show each wreck alive/status 5/hp 0/remote=1 then
`alive=0 model=-1` on removal. Log 1,257,134 B, 13,362 lines, SHA256
`4a4284748326c18598cf991165f46a54c52ec7ffcfb1e9db0542e26f0fce1801`, 0 faults,
shutdown 1, exit 0, elapsed 97.8 s.

### 3.3 3-player and 4-player natural death/respawn

Script `revc78-bike-death-2p.txt` (1,088 B, SHA256
`ccb34267444aeed6b2ea60caf980f53a04e5f8f8fd9980b68388f142c24a2a68`) with
`revc79-autotest3p60.txt` (`3 060`, 5 B, SHA256
`e42cbb57350da02fff210e442f7a8fcc62d5fc6e641d75cb67d74d737d0d1181`) and
`revc75-autotest4p60.txt` (`4 060`, 5 B, SHA256
`e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8`):
warps player 1 to `(-1524,-1135)` at t=2/7 s, spawns PCJ600 191 at
`(-1500,-1135)` at t=8.5 s, `down 11000 1` at t=11 s, then damages the bike
(`bikedmg 14500 800`). Run `revc79-diag-bike-death-3p`: autotest
`3 player(s), 60 s of free roam`; session on, players 2/3 joined; player 2
`in (riding along)`; `down 11000 1` -> session off, players 2/3 out;
`bike op: step 4 dmg 800 hp 1000->200 status=0 at t=14511`; after respawn
`WII coop: session on`, players 2/3 in again; bike burning `hp=200 fire=1
ftimer=...` then `status=4 hp=300 fire=0` at t=17809. Log 1,623,933 B,
17,206 lines, SHA256
`24544ed301e6a4c6c9be25a188519048c71a6e5dec23303bd49e75dd93ba8ba9`, 0
faults, shutdown 1, exit 0, elapsed 38.5 s. Run
`revc79-diag-bike-death-4p`: `4 player(s)`, players 2/3/4 joined, session
off/out on `down`, session on/players 2/3/4 in after respawn; log 1,636,619
B, 17,351 lines, SHA256
`921ec4f73d178777b3875c12aa2fc01745a6a54c1adbdb450e1c422e75b4a9f1`, 0
faults, shutdown 1, exit 0, elapsed 35.3 s.

### 3.4 Drivable helis (Sparrow 199, Hunter 155, Sea Sparrow 177)

Script `revc79-heli-blow.txt` (1,088 B, SHA256
`cb71db4007c6b516387f34ab3314b2b71b5c17312185b9284ef5d9e9d4d5576e`) with
`revc75-autotest60.txt` (5 B, SHA256
`ee917eb54d4332ecef07dfa3d4ccf800e3c1957de9929b259064a08a861b09a8`): at
t=8/20/32 s spawn model 199 `bomb=2 tim=0`, 155 `bomb=4 timer=6000`, 177
`bomb=2 timer=0` (all `app=3` heli, unseated, `status=4`), then at
t=13/25/37 s `rcdmg 5000`. Run `revc79-diag-heli-blow`: each `rcdmg`
logs `hp 1000->0 status=5 bomb=0 riggerp=0 timer=0`; probes transition
`alive=1 model=199 status=4 hp=1000 bomb=2` -> `status=5 hp=0 bomb=0
riggerp=0`, and similarly model 155 (`bomb=4 timer=6000` -> all 0) and 177;
last probe `model=177 status=5 hp=0 bomb=0 riggerp=0 timer=0` at t=54618.
Log 1,258,084 B, 13,295 lines, SHA256
`873a6cf7937489144c9190fe33f6384f1a455eaeb8c23e689cfdb14406c67de6`, 0
faults, shutdown 1, exit 0, elapsed 37.4 s. Script
`revc79-heli-drive.txt` (1,088 B, SHA256
`4a16dd217b5edd3ce95f697368289122a740ffba4dfac0d3c7fe6fbdfca50544`) with
`revc79-autotest30.txt` (`1 030`, 5 B, SHA256
`994b1655e9b3bf3384e05250276a0a967d8ed879cbee31db58da5995cb4b05b6`):
`hspawn 8000 1 -1500 -1135 199 0 1 0` seated player 1 (`app=3`, `status=0`,
`seated=1`) and stayed `alive=1 model=199 status=0 hp=1000` through 30 s.
Log 1,098,666 B, 11,536 lines, SHA256
`bb80b75d466cde28b2db53b8a078396901b77bf428774658e9d5c1b144731fcb`, 0
faults, shutdown 1, exit 0, elapsed 25.9 s.

### 3.5 Crane pickup/rotate/drop/collect route

Script `revc79-crane.txt` (1,088 B, SHA256
`da90613547b1e27f135b6c36946f1672e4e898b686a819eb51a7163534dbfd28`) with
`revc75-autotest60.txt`: `cranetest 5000 145` enumerates 6 cranes and
activates crane idx 0 (model 674, position `-1021.590,-1472.457,22.381`)
with a parked static Cheetah 145 at `(-1011.590,-1472.457)` in its pickup
box. Run `revc79-diag-crane60`: probe states go `state=0 status=1
picked=0` at t=5002 -> `state=1 picked=1` at t=9506 (hook target) ->
`state=3` (height-only lift) t=15012 -> `state=2` (lifting/rotating) t=35032
-> `state=4` (rotating/drop) t=36033 -> `state=5 picked=0 collected=1` at
t=41538 -> `state=0 collected=1` at t=49546; the car stays `alive=1
status=4 hp=1000` and follows the hook down to `car_pos=-1011.590,-1472.458,-0.606`.
Log 1,138,954 B, 11,972 lines, SHA256
`9970ca76aa807106ee14ca696a4831c1a0d73fa406567ab31c5d8abf56030e93`, 0
faults, shutdown 1, exit 0, elapsed 27 s. The shorter 45 s run
`revc79-diag-crane` (`revc79-autotest45.txt`, SHA256
`9c6ef24918618e7439a94d7fbe91030d67b0d21eb13ed54c52938e7e311a20cf`)
reached `state=4` by its end with the same prior states; both are in the
manifest. The garage `GARAGE_CRUSHER` branch remains unreachable dead code
(empty `break;`, `CrushedCarId` never set), so the crusher collection
counter was exercised through `CCranes::ActivateCrane(..., bIsCrusher=true)`
only.

### 3.6 Plane route attempts (not a valid coverage claim)

Script `revc79-plane.txt` (final 1,088 B, SHA256
`23774bdfcaea682915b6400a27c4b0749726f1c2e28be6f4d0c386929695d9a1`) with
`revc79-autotest40.txt` (5 B, SHA256
`f3ed81463375f1e242aa266f7a9744e7a66892b88130690153844babb0361340`):

- `revc79-diag-plane` (earlier script variant, 1,088 B): `hspawn` forced
  `MI_SKIMMER=190` into `new CAutomobile`; log shows `app=5` (NONE: combined
  handling flags), `rcdmg 5000 hp 1000->0 status=5`, then after the wreck
  was processed `Invalid read from 0x00000048, PC = 0x801a7cc0`
  (`CVehicleModelInfo::GetWheelPosn`, `VehicleModelInfo.cpp:745`); Dolphin
  killed at 32.5 s (`killed=True`), log 1,052,803 B, SHA256
  `cdacc6d6b47b1045f5b3d6392d698442fb6e4af25b27fa9ab3f145d5a46a3935`.
  `MI_SKIMMER` is `VEHICLE_TYPE_BOAT` (source `CModelInfo::IsBoatModel`);
  forcing it as `CAutomobile` was harness misuse.
- `revc79-diag-plane2` (guard build with
  `CModelInfo::IsBoatModel/IsBikeModel/IsCarModel/IsHeliModel/IsPlaneModel`
  logging): model 190 logged `boat=1 ... skipped boat model` at t=8008;
  model 181 logged `boat=0 bike=0 car=0 heli=0 plane=1` at t=10010, then
  immediately `Invalid read from 0x00000048, PC = 0x801a7d30`
  (`CVehicleModelInfo::GetWheelPosn`, `VehicleModelInfo.cpp:745`); killed
  at 26.4 s, log 978,665 B, SHA256
  `04b257c1961b4a6d025f89fe377e933a6e9ad836f2cb2d2979ea8d79f36de05d`.
  `MI_DODO=-2` is the legacy sentinel; `MI_DEADDODO=181` has no wheel nodes
  for `CAutomobile` updates, so it cannot be validly exercised with `hspawn`.
- No source change was made for these stock model/harness mismatches.
  RC Baron 194 (the game's RC aircraft) is covered in section 3.2; real
  helis are covered in section 3.4.

## 4. Host tests and mutation audit

Host command:

```
C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh
```

`revc79-tests-fix3.txt`: **2,650 B**, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`,
exit 0, `count 23 failed 0` (same 23 test files; new assertions were appended
to existing `tests/wii_garage_party_test.cpp` and
`tests/wii_garage_metric_test.cpp`). Timer assertions cover encode/decode
round-trips for 1 ms / armed 7000 ms / arbitrary values, clamp to 8191,
non-timed/inactive/negative/zero timers encode 0, proof and rigger bits do
not disturb decoding, bits above the field do not leak through the mask,
and sign bit handling.

Mutation audit `revc79-mutate.py` (fresh baseline, all 34 mutants):

- **36 entries: 2 baselines passed, 34 mutants - 33 killed, 1 proven
  equivalent, 0 unproven survivors.**
- 15 `GarageParty.h` bomb-timer header mutants: 14 killed; 1 equivalent
  (`N13_decode_signed_shift`: changing `uflags` to signed only
  sign-extends shifted bits 13..31 when the source flag is negative, while
  the `& 0x1FFF` mask keeps only shifted bits 0..12, i.e. original bits
  11..23; every 32-bit input decodes identically).
- 19 `Garages.cpp` source-pin mutants: 19 killed. The first run exposed 3
  weak source pins: `S06_store_or_equals_dropped` (`m_nFlags =` instead of
  `|=`), `S16_restore_culprit_fallback_only` (initializing culprit to nil
  instead of `m_pBombRigger`) and `S17_restore_drop_fallback` (dropping
  `culprit = FindPlayerPed()`); the metric test was strengthened with pins
  for OR-ing after the rigger code, the restored rigger initializer, and
  the fallback/assignment order, after which all 19 are killed.
- Results `revc79-mut-results.json: 12,385 B, SHA256 `c74e7c3d385cba1ca8fa0a3691bd969fd30df853214e10690438f9d45ca4532e`; log `revc79-mut.log`:
  6,440 B, SHA256 `1c12647b35840012f09398b0822e41d9d9030be86b895d873e0d9e752b3952df`. Early exploratory run output was overwritten by the final
  fresh-baseline run.

## 5. Release regression gates and transient teardown characterization

All 13 gates ran on the clean rebuilt `f5440b4e` ELF
(`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`)
with `revc79-run-gates.py` and the same thirteen input pairs as REVC-77/78.
**All 13 passed on the first pass**: every run reached its expected autotest
quit and gameplay outcome, `killed=False exitCode=0`, 0 fault markers
(`Invalid read`, `Invalid write`, `VK_ERROR_DEVICE_LOST`, `PANIC`,
`CoreTiming.*assert`, `-nan`), one `Shutdown complete`. No transient
shutdown-only teardown fault occurred in this first pass
(`revc79-gates-summary.txt` 6,026 B, SHA256
`b2428dcdefab5a33b39c670b58a35eabe9aedfde6e791b2d3fbd766712cfdc98`).

| Gate run | Inputs (script SHA256 / autotest SHA256) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc79-gate-hd` | `revc64-input-script.txt` `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` / `revc64-autotest.txt` `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` | 154.9 s | 1,492,212 / 16,148 / `d39aab4b24af94374dbe337e9713332e315fcf4f1f8b864679d30139808af5e5` | 4 player(s), 150 s; replay save/load ok=1 800,008 B 8 slots, frames=477 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave save ok=1 / load valid=1 |
| `revc79-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 100.1 s | 1,382,698 / 14,801 / `1056a053556b4221f15ab925bba9953c061c15536781c61a6e27a28e537fb71f` | 4 player(s), 120 s; respray on player 2's car; froze player 2's controls; garage released controls |
| `revc79-gate-hideout4` | `revc67-input-script.txt` `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 128.4 s | 1,217,411 / 13,189 / `40842dbb30e9fc1fe4a182e3c25a2409fa104eacd19a5eb187eaa4f7028268b9` | type=16 open foot=0 car=1 t=27528; full branch stored=4 t=30030; full message GA_21 t=102035 |
| `revc79-gate-idx0` | `revc68-wider-idx0.txt` `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 89.3 s | 1,176,287 / 12,347 / `eded06db1b1a2e06893bdf6a06bc747ff7cc1a40162c0d2dab3ed1f9d7122e3a` | 4 player(s), 60 s; type=17 open car=1 t=18354; full message t=39558 |
| `revc79-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 63.4 s | 1,032,969 / 11,005 / `a4ef48cc8d72f08bede379afb63b65b27cff0f4cda20bb3f2aa4b83ecb6eb651` | type=18 open car=1 t=18799; full message t=40003 |
| `revc79-gate-idx6` | `revc68-wider-idx6.txt` `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 70 s | 1,105,982 / 11,768 / `21353b51161bbe5f07dca6d0bedc1556fc1d688cb976dd7f4d8394a96061b11e` | type=25 open car=1 t=18451; full message t=39655 |
| `revc79-gate-koth` | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 97 s | 1,730,810 / 18,653 / `687926aff37737cfec3e620bed8500e723c14d46717656aa8b9006afff794d4c` | KOTH on at -1524 -1135; player 1 +$1000 (89990 ms held); off (over) |
| `revc79-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 153.3 s | 1,926,097 / 20,859 / `35b6cd1746979c610a4ac4a979fc37de4a5a8784ab0fedae2e1188302ee3ca21` | 4 player(s), 200 s; rc race on; rc race off (over) |
| `revc79-gate-toyrace-driven` | `revc71-rc-drive.txt` `f09261019d518741dd850e5a065be1add913d06bd7257b71b7a1d876d1a0fb3c` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 131.5 s | 1,890,073 / 20,524 / `a541a7701122b09bcf60ff8dc083308c30c873865d24631b65854853f6ab83ae` | 4 player(s), 200 s; rc race on; to player 3 +$1000; off (over) |
| `revc79-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 117.8 s | 1,179,543 / 12,851 / `e1096405d61df981839b27f1a47b02013bfd752f010c6ac935089221bc88902a` | 4 player(s), 140 s; 65 hits; prompts jump=102 duck=93 nod=101; to player 1 +$1130; off (over) |
| `revc79-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc46-autotest-360.txt` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 285.7 s | 2,879,978 / 31,626 / `d82fb6b2402dd28b5ff711bab32fa2cd99531e1899aadd6065e834b066c4e956` | 4 player(s), 360 s; on; drops 1/2/3 4 crates each; off (delivered); party wall back |
| `revc79-gate-cnr` | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `revc46-autotest-100.txt` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | 132.4 s | 1,110,749 / 11,967 / `3ebca7d4f272fe8e3edac447698e76dd978359f858505884cb45a904128cd42d` | 4 player(s), 100 s; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc79-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 109.2 s | 2,132,903 / 22,912 / `a108bb3568ce0f1422fa96d93f2e270a95f85015011e3ce4238e70b3c08fa059` | 4 player(s), 200 s; cop shift on; clean spawn `WII drive geo: base=0.870 z=14.642 ... t=176762`; case open; case lost (leash); cop shift off (siren off); party wall back |

Because REVC-78's first pass had hit two isolated shutdown-only library
faults (`garage` `Invalid write 0x10 PC=0x8045ee74 memset+0xbc`, `toyrace`
`Invalid read 0x2e0 PC=0x803ba8f8 KThrQueueBlock thread.c:250`), this unit
also ran three extra repeats of each of those two gates on the same clean
`f5440b4e` ELF (`revc79-repeat-gates.py garage:3 toyrace:3`; summary
`revc79-gates-repeat-summary.txt`, console `revc79-gates-repeat-console.log`,
all logs in `revc79-log-manifest.txt`):

| Repeat run | Log bytes / lines / SHA256 | Elapsed | Result |
|---|---|---:|---|
| `revc79-gate-garage-rep1` | 1,367,213 / 14,679 / `d641aa00dee1674d17b9b62b1b7f2e94a486a0800fa591ef0d89843171db643d` | 91.9 s | exit 0, 0 faults, shutdown 1 |
| `revc79-gate-garage-rep2` | 1,361,129 / 14,631 / `75f69a8eeeb49741421d59c3c9947496a879d785d4b2d2144222a1555293ef4a` | 87.3 s | exit 0, 0 faults, shutdown 1 |
| `revc79-gate-garage-rep3` | 1,361,626 / 14,635 / `90f5fd03173466f9a65d0455ef9b3cad556b867bc45820a820034e22ea665b1c` | 93.3 s | exit 0, 0 faults, shutdown 1 |
| `revc79-gate-toyrace-rep1` | 1,946,519 / 21,089 / `ce8004d4a00853a78b39ee3b805641000816cc202e8b92506ba539b807a2e6ea` | 182.4 s | exit 0, 0 faults, shutdown 1 |
| `revc79-gate-toyrace-rep2` | 1,947,365 / 21,103 / `4df9f2876b8cab38b6f7a2357da52d0b85c9216c466180a608dd8d409212d732` | 147 s | exit 0, 0 faults, shutdown 1 |
| `revc79-gate-toyrace-rep3` | 1,938,091 / 21,023 / `1c4914de20b89638541836daedb6c29177131fba387650508d4e368d3f839f1e` | 130.6 s | exit 0, 0 faults, shutdown 1 |

All six repeats reached the expected autotest quit (`120 s`/`200 s played,
quitting) with the expected garage respray/controls-release and RC race
on/off gameplay lines (`revc79-gates-repeat-summary.txt` 2,899 B, SHA256
`bdfe43d3a23d87f114a6180ff3c4c5880a5bae3896dccbd734606ca854d56435`;
console `revc79-gates-repeat-console.log` 5,253 B, SHA256
`f6ecfe7016552d711ac76e5eaef53aba419fe8cee8e1cb214bca0d3409139e82`).
Gate evidence lines are in `revc79-gates-evidence.txt` (9,361 B, SHA256
`3981b5ea2a4e1e03b07a085d9c44bc73aa4c1470af725c5060f94caffeaf6c5f`).

The earlier historical profile logs still on disk (other lanes, read-only
grep) contained none of those two PC patterns, so the characterization is
limited to: N78 saw each once on its first pass, immediate same-ELF N78
reruns were clean, and on N79 the first pass plus three repeats of each
were clean. No engine source change was made for them; no recurrence
occurred to resolve further.

## 6. SD restore, cleanup and not covered

SD `/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` were restored
through `revc73-restore-sd.py` after the last gate/diagnostic run and
verified read-only with `revc58-check-sd.py`:

```
verify /APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
verify /APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process remained for this unit on `dolphin-profile-revc27` (the
only Dolphin processes seen were other lanes': Ballanced/Tekken
`tkdr-check-a.dol` and `n871_dolphin`/`tstacer`, none using this profile).
All 30 `dolphin-revc56-revc79-*.log` files (43,868,162 B) were removed after
extracting `revc79-log-manifest.txt`, `revc79-evidence.txt` and
`revc79-gates-evidence.txt`, together with the four temporary
`revc79-diag-*.elf` copies (150,419,272 B) and the `revc79-mut/` temp
directory (`revc79-cleanup.txt`, 805 B, SHA256
`7d9031ce4481c029d06b030719344d01475dbd5a8108629404e2afca4717d3ae`). The
runner/evidence/manifest scripts, `revc79-evidence.txt`,
`revc79-gates-evidence.txt`, `revc79-log-manifest.txt`, mutation results,
release gate, build log and cleanup note remain under
`C:/Users/sherv/AppData/Local/Temp/opencode/`.

Not covered: real Wii hardware (frame cost/audio/Wiimotes); property
purchase / `CHANGE_GARAGE_TYPE` / `main.scm`; script/cheat and
`MakePlayerSafe(true)` callers; runtime plane models (no valid plane model
in this tree: Skimmer 190 is boat, DeadDodo 181 fails in
`GetWheelPosn`, `MI_DODO=-2` sentinel; RC Baron 194 covered as aircraft);
runtime garage `GARAGE_CRUSHER` (empty branch/`CrushedCarId` never assigned,
audited only; crane pickup/drop/collection exercised directly); stored
timers for `CARBOMB_TIMED`/`CARBOMB_ONIGNITION*`/detonated remote bombs
(`m_bombType = CARBOMB_NONE`, 500 ms timer); non-player rigger identity
(only player slot 0..3 preserved, same as REVC-78); save-file round-trip
testing with an old save (old saves decode timer 0 by bit layout/unit tests);
real Wii hardware transient teardown faults (observed only in Dolphin
shutdown on N78 and characterized here on the N79 ELF without a source
change).
