# REVC-77: vehicle state-transition sweep, natural `ExtinguishCarFire` routes on bikes and boats, and stored-bike bomb restore fix

Scope: continue the REVC-75/76 defect-class sweep across vehicle
state/damage/timer/wreck/explosion/repair transitions for every vehicle class
(car, bike, boat, and the car-derived heli/plane paths); attempt natural
runtime routes that reach `CVehicle::ExtinguishCarFire` on a bike, a boat and
other boat models instead of calling it directly; fix any real defect with
host tests; rebuild the release if source changes; rerun host tests, the
mutation audit and all 13 release gates; verify the SD inputs, clean up and
record the evidence.

**Result: one real release-affecting defect found and fixed; the natural
`ExtinguishCarFire` route was reached at runtime for a bike and four boats;
release rebuilt.** `CStoredCar::StoreCar` saved `m_bombType` for cars and
bikes, but `CStoredCar::RestoreCar` wrote it back only for `IsCar()`. The
bomb shop fits both cars and bikes, so a rigged bike stored in a hideout
garage came back unrigged: pre-fix diagnostic run showed
`store model=191 bomb=1` then `restore model=191 isbike=1 bomb=0 rigger=0`
and probes `alive=1 hp=1000 bomb=0`; on the fixed diagnostic build the same
script shows `restore model=191 isbike=1 bomb=1 rigger=1` and probes
`alive=1 hp=1000 bomb=1`. Fixed in commit
`663ea38c3d78bc99f7d2782e5d537b39669068a9` (4 files, +62/-2) through the
shared rule `GarageStoredCarKeepsBomb(isCar, isBike)` and host pins.

The natural route (player death -> `CGameLogic::Update` WBSTATE_WASTED ->
`CWorld::ClearExcitingStuffFromArea` -> `CWorld::ExtinguishAllCarFiresInArea`
-> `CVehicle::ExtinguishCarFire`) was exercised on a burning PCJ600
(`bIsOnFire=1`, `m_fFireBlowUpTimer=2569`, HP 200) and burning Speeder (182),
Reefer (183), Tropic (184) and Predator (163) (`m_fDamage=2569`, HP
185..200). In every run the respawned mission vehicle survived the clear and
was extinguished: bike `status=4 hp=300 fire=0 ftimer=0`, boats
`hp=300 ftimer=0`, with no `BlowUpCar` and no fault markers. All 23 host
tests pass, 26 of 26 mutants are killed, the rebuilt release passes all 13
release gates, the SD inputs were restored and verified, and all REVC-77
logs were removed after extracting the manifest and evidence below.

## 1. Release identities

### 1.1 Pre-fix release under test (REVC-76 build, unchanged at unit start)

Read at unit start; HEAD was `1a0768fb` (docs-only REVC-76), and the release
tree had been built from fix commit
`5dc93979f9e789aeeccf44ba9a72cfbef4194ce6`:

- ELF `build-wii-release/src/reVC.elf`: **37,517,428 B**, MD5
  `770AAE2254FF93B21B14BD52368D78B1`, SHA256
  `5c78a8b6a0c8a4bc7e7e21c786dc43c3f0602c128e79d94b7925f06da9570897`.
- DOL `build-wii-release/src/reVC.dol`: **5,453,008 B**, MD5
  `312C73CF28774E79B669FE7C1C5558FC`, SHA256
  `1647ed6344203193744bd280d1dfc23760c6e71e21e061c26b2407982c3d7185`.
- Gate `revc76-release-gate.txt`: 1,021 B, SHA256
  `5f72ab98516bbefea3a39c9059e4f188c28b9411e50b6ecc395d231d811647f8`;
  stamp `'Dec 25 2026 15:58:59 UTC'`, git SHA
  `5dc93979f9e789aeeccf44ba9a72cfbef4194ce6`, normalized loadable SHA256
  `cefc9e286895da112fde5040eed79afccd21e50a22b02c85e539cc214e2d51dd`.

### 1.2 Fix commit

`663ea38c3d78bc99f7d2782e5d537b39669068a9` (on `coop-debug`, parent
`1a0768fb`):

```
fix: restore stored bike bombs in hideout garages (REVC-77)
```

`git show --numstat`:

```
3   2   src/control/Garages.cpp
10  0   src/core/GarageParty.h
25  0   tests/wii_garage_metric_test.cpp
24  0   tests/wii_garage_party_test.cpp
4 files changed, 62 insertions(+), 2 deletions(-)
```

### 1.3 Rebuilt release (from committed tree `663ea38c`)

Build command (MSYS bash, `REVC_WII_MEMSET_GUARD=OFF` and
`CMAKE_BUILD_TYPE=Release` in `build-wii-release/CMakeCache.txt`; git SHA in
the build log `663ea38c3d78bc99f7d2782e5d537b39669068a9`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Build log `revc77-build-final.log`: **1,273 B**, SHA256
`c9b53b8792e38051fecd9f098dc487fc9f7aa6e6e2409fa2873b5b9d7c5e26f5`. It
re-ran CMake (`-- Building reVC GIT SHA1:
663ea38c3d78bc99f7d2782e5d537b39669068a9`), rebuilt `GitSHA1.o`,
`wii_game.o`, `Garages.o`, `WiiPad.o` and linked `src/reVC.elf`. The build
directory emits no linker map (`*.map` absent in `build-wii-release`).

- ELF `build-wii-release/src/reVC.elf`: **37,517,772 B**, MD5
  `E9643F48F1E54788F539C404BB7AD434`, SHA256
  `fdcbaf2592d9a73f0049898885e96a9e150edf3353dd5ccd4ac2e9a26da4a1f2`.
- DOL `build-wii-release/src/reVC.dol`: **5,453,008 B**, MD5
  `BB721AAFB6C11A19CEBD6675F6DDFB2B`, SHA256
  `650648890f58ddc0d8515ea65e9c7805d9255b76bae35814ad1b276f5e96be8c`.

Release gate command:

```
python C:\Users\sherv\AppData\Local\Temp\opencode\revc44-release-gate.py C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release
```

Exact output `revc77-release-gate.txt` (1,021 B, SHA256
`5d3f0cdd587eeaa9713a3e0b1fd84c8248f0ed9c50f72d39251dab770e28ddbc`):

```
file C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf bytes 37517772
raw sha256 fdcbaf2592d9a73f0049898885e96a9e150edf3353dd5ccd4ac2e9a26da4a1f2
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4688428 memsz=4688428 flags=5
PT_LOAD[2] off=4704576 vaddr=0x8047c940 filesz=764304 memsz=764304 flags=6
PT_LOAD[3] off=29392 vaddr=0x805372d0 filesz=0 memsz=3950816 flags=6
loadable bytes 5452732
raw loadable sha256 6e85ee1f1ad271bd1eaa381cf5a9c3a820fbfb2a7da059bdaa37c8f332e9f3c4
stamp 'Dec 25 2026 17:23:57 UTC' git sha '663ea38c3d78bc99f7d2782e5d537b39669068a9'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 17:23:57 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '663ea38c3d78bc99f7d2782e5d537b39669068a9' -> NUL bytes
normalized loadable sha256 05917027bd0340cc3b6e1127f07d17490096dd7c26be8caf0c8ccf3c7067b124
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

Against the REVC-76 release: ELF **+344 B**, DOL **+0 B**, loadable **+8 B**
(5,452,732 vs 5,452,724).

## 2. Sweep of vehicle state/damage/timer/wreck/explosion/repair transitions

Every transition was re-read for the REVC-75/76 "handled for one class only /
never reset" pattern, including the co-op paths touched by REVC-52..62:

| Path | Finding | Action |
|---|---|---|
| `CVehicle::ExtinguishCarFire()` (`Vehicle.cpp`) | Car engine status/timer, bike `bIsOnFire`/`m_fFireBlowUpTimer` and boat `m_fDamage` branches from REVC-76 are present and guarded by `IsCar()`/`IsBike()`/`IsBoat()`. Now runtime-exercised through the natural death/respawn route on bike and four boat models (section 3). | Verified; unchanged. |
| `CAutomobile::ProcessControl` / `CBike::ProcessControl` `else` branches | Both reset `m_fFireBlowUpTimer` to 0 outside the burning state. | Reference behaviour; unchanged. |
| `CBike::ProcessControl` burning branch | `bIsOnFire` is only cleared by `Fix()` and `ExtinguishCarFire()`. If health is raised above 250 without either (only script `SET_CAR_HEALTH`; the health cheat heals but the next `ProcessControl` zeroes the timer), `bIsOnFire` stays set; the timer is 0 and re-damage cannot explode early, but `m_pSetOnFireEntity` is not refreshed for the new attacker. No timer/wreck defect; low-impact culprit attribution only. | Examined; left unchanged (no release-affecting state defect). |
| `CBoat::ProcessControl` | REVC-76 reset (`m_fHealth >= 250.0f || STATUS_WRECKED -> m_fDamage = 0`) runs after the status switch; `STATUS_SIMPLE` and far `STATUS_ABANDONED/WRECKED` early-return before it but also never accumulate the timer, and `ExtinguishCarFire` clears `m_fDamage` directly. Burning block only runs within the 200 m camera window and `m_fHealth <= 460`. | Verified; unchanged. |
| `CBike::BlowUpCar` / `CBoat::BlowUpCar` | Both zero `m_nBombTimer` and health/status like the car, but only the car clears `m_bombType = CARBOMB_NONE` (and sets `m_nTimeOfDeath`, `FuckCarCompletely`). No timer/explosion defect observed from the retained bomb type (timer 0 returns early, wreck cannot be entered, hideout restore drops the bomb for non-car before this fix); noted as stock divergence. | Examined; left unchanged. |
| `CVehicle::ProcessDelayedExplosion` | Called from `Automobile`, `Bike` and `Boat` `ProcessControl`; decrements `m_nBombTimer` and calls `BlowUpCar` for all three. The timed-bomb tick sound is gated on `IsCar() && ... m_bombType == CARBOMB_TIMEDACTIVE`, so bike/boat timed bombs tick silently. Audio-only stock divergence. | Examined; left unchanged. |
| `CGarage::Update` respray `GS_CLOSING` / `GS_FULLYCLOSED` | REVC-75/76 car/bike timer clears and `Fix()` calls are present; `GS_FULLYCLOSED` uses `IsCar()`/`IsBike()` guard and car/bike branches. Non-car/non-bike is skipped. | Already fixed; unchanged. |
| `GARAGE_BOMBSHOP` | Fits bombs for `IsCar() || IsBike()` and does not repair or clear fire timers for either class (already runtime-verified in REVC-76: burning bike explodes in the closing shop). | Stock; unchanged. |
| `GARAGE_COLLECTCARS` hand-in | Under `FIX_BUGS` the car-only fields are guarded by `!IsCar() || (...)`; a burning bike handed in is still deleted rather than repaired (REVC-76 note). | Examined; unchanged. |
| `CStoredCar::StoreCar` / `CStoredCar::RestoreCar` (hideout safehouse) | **Defect:** `StoreCar` saved `m_bombType` for both cars and bikes but `RestoreCar` restored it only for `IsCar()`, so a rigged bike lost its bomb across a hideout store/restore. | **Fixed** (section 4). |
| `CGarages::StopCarFromBlowingUp(CAutomobile*)` | Car-only signature/timer clear; no callers in the tree. | Unchanged. |
| `HealthCheat()` (`Pad.cpp`) | Party-wide health (REVC-56); sets vehicle health 1000 and resets engine status/wheel status only for `VEHICLE_TYPE_CAR`. Bikes keep burst wheel status and `bIsOnFire` until next `ProcessControl` zeroes the timer; boats lose `m_fDamage` through the REVC-76 reset. Stock car-only repair shape, no timer/explosion early-blow defect. | Examined; left unchanged. |
| `CGameLogic::Update` death/arrest -> `CWorld::ClearExcitingStuffFromArea` -> `ExtinguishAllCarFiresInArea` -> `ExtinguishCarFire` | Clears within 4000 m after 0x1000 ms wasted/busted; deletable random vehicles are removed first, mission/player-owned vehicles survive and are extinguished. Natural route verified on bike and four boats (section 3). | Verified at runtime; no defect. |
| `CPlayerInfo::MakePlayerSafe(true)` (`PlayerInfo.cpp`) | Extinguishes all car fires in 4000 m via the same `ExtinguishAllCarFiresInArea`; also `gFireManager.ExtinguishPoint` and `SetAllCarsCanBeDamaged(false)`. Mission/cutscene path. | Audited; not runtime-driven (no `main.scm`). |
| Script `COMMAND_SET_ALL_CARS_CAN_BE_DAMAGED` / `COMMAND_SET_CAR_CAN_BE_DAMAGED` (`Script6.cpp`) | Call `ExtinguishAllCarFiresInArea` / `ExtinguishCarFire` directly for the vehicle handle or player position radius. | Audited; not runtime-driven (no `main.scm`). |
| `CFireManager::StartFire` / `StartScriptFire` / `WaterCannon` | Water cannon and `ExtinguishPoint` extinguish the `CFire` visual, not `ExtinguishCarFire`; `StartScriptFire` resets car engine status only (bikes/boats have no engine status). No separate vehicle timer owner. | Audited; unchanged. |
| `CPlayerInfo` upside-down ignition (`PlayerInfo.cpp`) | Car gets engine status 225 and `m_pSetOnFireEntity = nil`; bike/boat health is clamped to 249 and their own `ProcessControl` fire timers start. | Audited; unchanged. |

## 3. Natural `ExtinguishCarFire` route: burning bike and boats

All scripts below are 1,088 B and use the temp diagnostic harness with one
player (`revc75-autotest60.txt`, 5 B, SHA256
`ee917eb54d4332ecef07dfa3d4ccf800e3c1957de9929b259064a08a861b09a8`).
Sequence: warp player to `(-1524,-1135)` at t=2 s and 7 s; spawn the
`MISSION_VEHICLE` bike or boat at `(-1500,-1135)` at t=8.5 s; `down 11000 1`
calls `SetDie()` on player 1; at t=14.5 s apply 800 damage
(`bikedmg`/`boatdmg`) so the vehicle is burning with a live timer; player 1
goes through WBSTATE_WASTED (dead state at ~12.5 s), the 0x1000 ms death
clear fires `CWorld::ClearExcitingStuffFromArea(pPlayerInfo.GetPos(),
4000.0f, true)` at ~17.8 s, which finds the mission vehicle not deletable,
calls `CWorld::ExtinguishAllCarFiresInArea` -> `CVehicle::ExtinguishCarFire`,
and respawns the player at the hospital (hp=100, state=1). No diagnostic op
calls `ExtinguishCarFire` directly in these runs.

| Model | Script (1,088 B, SHA256) | Run / build | Last burning probe | First post-clear probe | BlowUpCar |
|---|---|---|---|---|---:|
| PCJ600 (191) | `revc77-bike-death-extinguish.txt` `4e38dca5ce8dc4a0009e5966c1b4fa8d691ca596c917b3ef4394050e5cca463b` | `revc77-diag-bike-death` (fixed diag, post-fix) | t=17081 `status=0 hp=200 fire=1 ftimer=2569 drv=1` | t=17789 `status=4 hp=300 fire=0 ftimer=0 drv=0` | 0 |
| Speeder (182) | `revc77-boat-death-speeder.txt` `52dfa6cf0956019a6a4e1de7360b59738fb10b93fccd6ee503afafdb5b372c4a` | `revc77-diag-boat-death-speeder` (fixed diag, post-fix) | t=17081 `status=4 hp=185 ftimer=2569 fire=0` | t=17800 `status=4 hp=300 ftimer=0 fire=0` | 0 |
| Reefer (183) | `revc77-boat-death-reefer.txt` `509ff6f8dc7ea4bd2a1fe6844c703ee0b3dc4d27ece2d87e32d754755f592316` | `revc77-diag-boat-death-reefer` (pre-bomb-fix diag) | t=17081 `status=4 hp=194 ftimer=2569 fire=0` | t=17800 `status=4 hp=300 ftimer=0 fire=0` | 0 |
| Tropic (184) | `revc77-boat-death-tropic.txt` `f4e50664952f1ad3209510098be441d31add5472392f1177c6dd2785ee481c87` | `revc77-diag-boat-death-tropic` (pre-bomb-fix diag) | t=17081 `status=4 hp=200 ftimer=2569 fire=0` | t=17810 `status=4 hp=300 ftimer=0 fire=0` | 0 |
| Predator (163) | `revc77-boat-death-predator.txt` `c9989db72b60efe7b35c7d9a7fb420e19f24ed3b6d8cf513d1494981958edfe0` | `revc77-diag-boat-death-predator` (pre-bomb-fix diag) | t=17081 `status=4 hp=200 ftimer=2569 fire=0` | t=17801 `status=4 hp=300 ftimer=0 fire=0` | 0 |

All five runs: `killed=False exitCode=0`, 0 fault markers, one
`Shutdown complete`, `WII autotest: 60 s played, quitting`; the vehicle
stayed `alive=1` through the final probe (`t=54335`/`54502`/`54535`) with
`hp=300`, bike `fire=0 ftimer=0`, boats `ftimer=0`. The bike is unoccupied
after respawn and falls through unloaded airport collision while the player is
at the hospital (streaming, not a vehicle-state change); its final probes
still show `alive=1 status=4 hp=300 fire=0 ftimer=0`. Boats remain at
`(-1500,-1135,~14.3..15.1)` and report `inwater=1` once the streamed world
settles. Reefer/Tropic/Predator were run before the Garages/`GarageParty.h`
stored-bomb fix was synced into the diagnostic source; `ExtinguishCarFire`
and `ClearExcitingStuffFromArea` are identical in both diagnostic builds and
the bike/speeder runs were repeated after the fix on the fixed diagnostic ELF
(37,581,884 B, MD5 `17A13264D6338CD59C3C98FD6954F9CD`, SHA256
`0e0e5761fa38422843f4259823ee82a39bd322f6ac76dae2be91c3536d37996a`).

## 4. Defect found and fixed: rigged bike loses its bomb across hideout store/restore

### 4.1 Pre-fix evidence

Script `revc77-bike-bomb-store.txt` (1,088 B, SHA256
`2f8f651f57c349bdff7bb1bdc4e0d866fa6213ac2903eb491999991a44b5d3d8`):
warps player 1 to `(-115,-974.4)` at t=2 s and 7 s, spawns PCJ600 at
`(-100,-974.4)` at t=8.5 s, kills player 1 at t=11 s to leave the mission bike
unoccupied and stationary in solid ground near the hospital, sets
`bikebomb 18500 1` (`m_bombType = CARBOMB_TIMED`, `m_pBombRigger =
FindPlayerPed()`, logged `bike op: step 4 bomb type=1 rigger=1`), stores at
t=20 s with `bikestore 20000` (`CStoredCar::StoreCar` then remove/delete,
logged `step 5 store model=191 bomb=1 pos=-100.002,-974.388,9.873 status=4`),
and restores at t=22 s with `bikerestore 22000` (`RestoreCar` + `CWorld::Add`,
logged `step 6 restore model=191 isbike=1 bomb=0 rigger=0 pos=-100.002,-974.388,9.873 hp=1000 status=4`).

Pre-fix run (diagnostic build before syncing the fix; summary
`revc77-prefix3-diag-summary.txt`, elapsed 66.3 s, log 1,181,080 B, 12,490
lines, SHA256 `7e54bde060f38a7c2399fdfb89d653bf98ac7b5726350da5abfbd360d0dc816f`,
0 faults, `Shutdown complete`; its log file was later overwritten by the
post-fix run of the same name):

```
WII bike op: step 4 bomb type=1 rigger=1 status=4 at t=18516
WII bike probe: alive=1 model=191 status=4 hp=1000 fire=0 bomb=1 ftimer=0 ... t=18549
WII bike op: step 5 store model=191 bomb=1 pos=-100.002,-974.388,9.873 status=4 at t=20000
WII bike op: step 6 restore model=191 isbike=1 bomb=0 rigger=0 pos=-100.002,-974.388,9.873 hp=1000 status=4 at t=22002
WII bike probe: alive=1 model=191 status=4 hp=1000 fire=0 bomb=0 ftimer=0 ... t=22052
WII bike probe: alive=1 model=191 status=4 hp=1000 fire=0 bomb=0 ftimer=0 ... t=25556
```

`StoreCar` saved `bomb=1`; `RestoreCar` rebuilt a bike with `bomb=0
rigger=0`. (A separate pre-fix airport-coordinate attempt with the same
script timings, `revc77-prefix2-diag-summary.txt`, also logged `store ... bomb=1`
then `restore ... bomb=0 rigger=0`; the bike fell into unloaded collision
there, so the hospital-adjacent coordinates above were used for the clean
pre/post comparison.)

### 4.2 Root cause

- `CStoredCar::StoreCar` (`src/control/Garages.cpp`) saves the bomb when
  `pVehicle->IsCar() || pVehicle->IsBike()`.
- `CStoredCar::RestoreCar` restores the bomb only inside
  `if (pVehicle->IsCar())`, even though its model branch creates a fresh
  `CBike` for bike models and the bomb shop fits bombs for
  `car->IsCar() || car->IsBike()`.
- Hideout garages store bikes through the same `StoreCar`/`RestoreCar` path
  as cars, so the missing bike branch dropped the bomb (and its rigger) on
  every safehouse store/restore.

### 4.3 Fix and host pins

- `src/core/GarageParty.h`: added the plain rule
  `GarageStoredCarKeepsBomb(bool isCar, bool isBike) { return isCar || isBike; }`.
- `src/control/Garages.cpp`: `StoreCar` and `RestoreCar` now both select the
  saved/restored bomb with `GarageStoredCarKeepsBomb(pVehicle->IsCar(),
  pVehicle->IsBike())`; `RestoreCar` writes `m_bombType` and (under
  `FIX_BUGS`, when `m_nCarBombType != CARBOMB_NONE`) sets `m_pBombRigger =
  FindPlayerPed()` for cars and bikes. The original `CAutomobile*` cast is
  kept with its original-behaviour comment.
- `tests/wii_garage_party_test.cpp`: named checks plus an exhaustive 2x2 truth
  table for `GarageStoredCarKeepsBomb`.
- `tests/wii_garage_metric_test.cpp`: source pins for the `StoreCar` and
  `RestoreCar` rule calls, the saved/restored `m_bombType` assignment, the
  `m_pBombRigger` condition/assignment, and the absence of the old
  `if (pVehicle->IsCar())` restore guard.

### 4.4 Post-fix evidence

The fixed worktree `Garages.cpp` and `GarageParty.h` were synced into the
local diagnostic source and rebuilt (`revc77-diag-build-postfix.log`, 406 B,
SHA256 `6bb2b58cdcc11181f22102a8984f4573333759878793bb766ec6ea7c3a0c65f2`).
Same script, run `revc77-diag-bike-bomb-store` on the fixed diagnostic ELF:
`killed=False exitCode=0`, elapsed 90.3 s, log 1,215,117 B, 12,763 lines,
SHA256 `d4d48dc9aa1909ad962029c2bbab237d88a5190a3c338399fc7d87df32b63d69`,
0 fault markers, one `Shutdown complete`, `WII autotest: 60 s played, quitting`.

```
WII bike op: step 4 bomb type=1 rigger=1 status=4 at t=18516
WII bike probe: alive=1 model=191 status=4 hp=1000 fire=0 bomb=1 ftimer=0 ... t=18549
WII bike op: step 5 store model=191 bomb=1 pos=-100.002,-974.388,9.873 status=4 at t=20000
WII bike op: step 6 restore model=191 isbike=1 bomb=1 rigger=1 pos=-100.002,-974.388,9.873 hp=1000 status=4 at t=22002
WII bike probe: alive=1 model=191 status=4 hp=1000 fire=0 bomb=1 ftimer=0 ... t=22052
WII bike probe: alive=1 model=191 status=4 hp=1000 fire=0 bomb=1 ftimer=0 ... t=25556
```

The restored bike keeps `bomb=1 rigger=1` and stays alive stationary at the
stored position (`z=9.873`) through the final probe.

## 5. Host tests and mutation audit

Command:
`C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`

Output `revc77-tests-output.txt`: **2,650 B**, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`
(identical to REVC-70..76 because the changed tests still print only their
pass lines), exit status 0; all 23 test files exit 0, `count 23 failed 0`.
Baseline before the edit (`revc77-tests-baseline.txt`) and post-fix run
(`revc77-tests-fix.txt`) are byte-identical with the same SHA256. No 24th
test file was added.

Mutation audit (`revc77-mutate.py`, temp-only `revc77-mut/results.json`,
log `revc77-mut.log` 4,408 B, SHA256
`ee0b4f73c9d9521ee63201c9b975442fa12fe713ce02445ba1434ebc1774daf9`): **26
mutants, 26 killed, 0 survived** — 12 on the pure
`GarageStoredCarKeepsBomb` rule (car-only, bike-only, AND, always
true/false, negated OR, dropped car/bike, not-car/not-bike, car-not-bike,
not-bike, not-car) and 14 on the `Garages.cpp` pins (each guard narrowed,
swapped or dropped; dropped/changed store assignment; dropped/condition-
inverted restore rigger). A first pass had one survivor
(`G13_restore_rigger_always_skip`, inverting
`if (m_nCarBombType != CARBOMB_NONE)`); the metric test was extended to pin
that condition and the rerun killed all 26.

## 6. Release regression gates on the rebuilt release (`663ea38c`)

All 13 gates ran on the new release ELF
`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`
with `revc77-run-gates.py` (same thirteen input pairs as REVC-76). Every run:
`killed=False exitCode=0`, 0 counts for `Invalid read`, `Invalid write`,
`VK_ERROR_DEVICE_LOST`, `PANIC`, `CoreTiming.*assert` and `-nan`, one
`Shutdown complete`, and the expected `WII autotest: N s played, quitting`.
Inputs were put and confirmed with `revc58-check-sd.py`; logs were removed
after extracting `revc77-log-manifest.txt`.

| Gate run | Inputs (script SHA256 / autotest SHA256) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc77-gate-hd` | `revc64-input-script.txt` `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` / `revc64-autotest.txt` `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` | 183.5 s | 1,484,516 / 16,149 / `fff3ac2252d8eb4656883931b5bfa3f8194394cb92d52daa6a9c71ff886b183d` | HD replay save/load ok=1, 800,008 B, 8 slots, 474 frames; `GenericSave OK totalSize=201728`; quicksave save ok=1 / load valid=1 |
| `revc77-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 104.9 s | 1,372,429 / 14,719 / `08d20ca2aaf11e9fea501b50a4cddd51a73f8c9e566a7f52be228f1601fccc60` | respray on player 2's car; froze player 2's controls; `garage released controls` |
| `revc77-gate-hideout4` | `revc67-input-script.txt` `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 117.6 s | 1,223,823 / 13,242 / `389fc2d090d486191d3904dbe2dc27a141d5d4a182902bfdd9453c306c75039c` | type=16 open foot=1 t=15532 and car=1 t=27528; full branch + GA_21 message stored=4 |
| `revc77-gate-idx0` | `revc68-wider-idx0.txt` `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 52.7 s | 1,105,627 / 11,761 / `324b6672f058d3b6f2ccf989e7c2bb7ec69dbbeb1ceff351cb3bbee6982ce0e7` | type=17 open car=1 t=18354; full branch/message t=39558 |
| `revc77-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 64.8 s | 1,033,206 / 11,009 / `bca422afdf541b84ecd30b7563351b75c7a91158685494ffed21836df66a890a` | type=18 open car=1 t=18799; full branch/message t=40003 |
| `revc77-gate-idx6` | `revc68-wider-idx6.txt` `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 76.4 s | 1,096,957 / 11,687 / `295ffd7d8f47ca210e36b52ecc83247c38e3477ee921c9c0a66f2760c4b40549` | type=25 open car=1 t=18451; full branch/message t=39655 |
| `revc77-gate-koth` | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 98.1 s | 1,725,977 / 18,615 / `b911e0f348238714756dc56ca84050d3b6671ffc2eee652f2635d284cd603feb` | KOTH on at -1524 -1135; player 1 +$1000 (89990 ms held); off (over) |
| `revc77-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 130.9 s | 1,944,259 / 21,068 / `e2a28083c8e41e2de43821d32dd0289e06528bf87f36c49ed30656f15b692e45` | rc race on; off (over) |
| `revc77-gate-toyrace-driven` | `revc71-rc-drive.txt` `f09261019d518741dd850e5a065be1add913d06bd7257b71b7a1d876d1a0fb3c` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 102.1 s | 1,875,679 / 20,371 / `258b77d8e661b6d941b7e61adcd601940986ade8ddd7a330e4a171ca420b645c` | rc race on; to player 3 +$1000; off (over) |
| `revc77-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 95.9 s | 1,182,332 / 12,879 / `c1f8c7a54dc6535f00d532296b15834792a4e314da1fe18a8ef30711b1e91789` | 65 hits; prompts jump=96 duck=98 nod=102; to player 1 +$1130; off (over) |
| `revc77-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc46-autotest-360.txt` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 280.0 s | 2,909,554 / 31,925 / `205a3c43c901e6ffccfc150b1e7991e3ea3fbfda25b9c7171414071bb94954e4` | on; drop 1 4 crates, drop 2 4 crates, drop 3 4 crates; off (delivered) |
| `revc77-gate-cnr` | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `revc46-autotest-100.txt` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | 69.7 s | 1,104,010 / 11,917 / `b59b9478422cc3b24fe6b8e89152e2afc6a61d214f0f471f958c1dcb4983a4e1` | cops & robbers on; case to player 1; case delivered by player 1 |
| `revc77-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 127.9 s | 2,097,694 / 22,529 / `130741b0ec90e16773d2e609cb9fc3abcf8beebd5c4313dbb3a670ccb136663b` | cop shift on; clean spawn `WII drive geo base=0.870 z=15.448 ... t=10591`; case open, case lost (leash); cop shift off (siren off); wall back; 0 `-nan`; takedown catch not asserted by this gate (timing variance noted in REVC-49/71/76) |

Key outcome lines (`revc77-evidence.txt` has the full selection):

```
WII replay: save-to-HD result ok=1 bytes=800008 path=sd:/apps/reVC/replay.rep
WII replay: load-from-HD result ok=1 bytes=800008 slots=8 final=0 path=sd:/apps/reVC/replay.rep
WII replay: ended frames=474 player_peds=4 partner_peds=3
[SAVEDEBUG] GenericSave OK totalSize=201728
WII input: step 19 save quicksave ok=1 at t=85016
WII input: step 20 load quicksave valid=1 at t=95009
WII coop: respray on player 2's car
WII hideout: garage type=16 open foot=1 car=0 stored=0 max=4 state=3 at t=15532
WII hideout: garage type=16 full branch stored=4 max=4 door=1 nearDoor=1 at t=30030
WII hideout: garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18354
WII coop: king of the hill to player 1, +$1000 (89990 ms held)
WII coop: rc race to player 3, +$1000
WII coop: dance-off, 65 hits
WII coop: smuggling run off (delivered)
WII coop: case delivered by player 1
WII coop: cop shift on
WII coop: case open
WII coop: case lost (leash)
WII coop: cop shift off (siren off)
WII coop: the party wall is back
WII drive geo: base=0.870 z=15.448 colz=-15.45,-15.45,-15.45,-15.45 nz=1.00,1.00,1.00,1.00 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=10591
```

## 7. SD restore, cleanup, and not covered

SD `/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` were restored
through PyFatFS (`revc73-restore-sd.py`) and verified read-only
(`revc58-check-sd.py`):

```
/APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
/APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process remained from this unit on `dolphin-profile-revc27` (the
other lane's `F:/opencode_tmp/sorr_n360` emulator was left untouched).
After extracting the manifest/hashes, all 19 `dolphin-revc56-revc77-*.log` files (29,210,453 B total) were removed; `revc77-log-manifest.txt`, `revc77-evidence.txt`, `revc77-mut-results.json`, the runner stdout copies, `revc77-release-gate.txt`, `revc77-build-final.log`, `revc77-tests-*.txt`, `revc77-diag-build-*.log`, `revc77-gates-console.log` and `revc77-cleanup.txt` remain under `C:/Users/sherv/AppData/Local/Temp/opencode/`. The worktree has only the pre-existing untracked
`build-log.txt` and `build-wii-release/` after the fix and docs commits.

Not covered: real Wii hardware (frame cost, audio/speaker, real Wiimotes);
property purchase / `CHANGE_GARAGE_TYPE` / `main.scm` (still blocked);
`CPlayerInfo::MakePlayerSafe(true)` and script
`SET_ALL_CARS_CAN_BE_DAMAGED` / `SET_CAR_CAN_BE_DAMAGED` callers of
`ExtinguishCarFire` (source-audited only, no `main.scm`); the full natural
hideout door open/close sequence with a rigged bike (the diagnostic ops call
the same `CStoredCar::StoreCar`/`RestoreCar` functions the hideout door
flow calls, but not the door state machine itself); heli/plane, crane,
crusher, impound and chop-shop transitions (audited only); boat models other
than Predator (163), Speeder (182), Reefer (183), Tropic (184) (for example
the amphibious Skimmer was not exercised); and multiplayer (2-4 player)
death/respawn natural-route runs (all natural-route runs used one player).
Residual non-release-affecting stock divergences recorded in section 2
(`CBike::ProcessControl` stale `bIsOnFire` after script health raise without
`Fix`/`ExtinguishCarFire`, car-only timed-bomb tick sound, car-only
`HealthCheat` wheel/engine reset, `BlowUpCar` bomb-type clear on cars only)
were left unchanged.
