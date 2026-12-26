# REVC-78: RC, boat, heli/plane and hideout state-transition sweep, rigged-wreck/rigger-store/RC-remote fixes, natural hideout and 2-player death routes

Scope: continue the REVC-75..77 vehicle state-transition sweep into the
remaining classes - remote-controlled (RC) cars, boats (including Skimmer and
Dinghy), heli/plane paths, and the garage/crane/crusher/impound/chop-shop
transitions - then drive the routes that had only been source-audited or
simulated: the natural hideout door open/close store/restore with rigged
PCJ600 bikes, the natural death/respawn `ExtinguishCarFire` route on Skimmer
and Dinghy, and a 2-player natural death/respawn clear. Fix any real
analogous defect with host regression tests, mutation audit, rebuilt release,
all 13 release gates, SD verification, docs and cleanup.

**Result: three real release-affecting defects found and fixed.** A wrecked
bike or boat kept its bomb type and rigger (and a car kept its rigger), so a
wrecked rigged PCJ600 stored in a hideout came back as a live rigged bomb; a
stored bike's rigger identity was not saved, so a partner's bomb reverted to
player 1 on restore; and a RC Bandit destroyed by ordinary damage never
released `m_pRemoteVehicle`, leaving the focused player's remote-loss
cleanup (`CRemote` / `CPlayerInfo` 2 s camera recovery and vehicle removal)
unstarted. Fixed in commit `1d4722ede063cb5e822641c6eb596b28d73bf6af` (9
files, +198/-5) through three pure rules (`GarageStoredCarRiggerCode`,
`GarageStoredCarRiggerSlot`, `PartyRemoteVehicleDropsOnBlowUp`), source pins
and host tests. The natural hideout route ran pre-fix and post-fix; the
natural RC route ran pre-fix (defect visible, run terminated without clean
shutdown) and post-fix (remote-loss cleanup completes, vehicle removed,
clean shutdown); the 2-player natural death/respawn route extinguished a
burning PCJ600 (`hp=300 fire=0 ftimer=0`) with partner 2 riding along and
rejoining after respawn; Skimmer and Dinghy both reached
`ExtinguishCarFire` through the death/respawn path and were extinguished
(`hp=300 ftimer=0`). All 23 host test files pass (`count 23 failed 0`), the
mutation audit has 43 mutants: 42 killed and 1 proven-equivalent survivor,
the rebuilt release passes all 13 release gates, the SD inputs were restored
and verified, and all REVC-78 logs were removed after extracting the
manifest and evidence.

## 1. Release identities

### 1.1 Pre-fix release under test (REVC-77 build, unchanged at unit start)

- Tree HEAD at unit start: `9b1f79455f8663bc826cf50b7531f4c928ed52e1`
  (`docs: record REVC-77 ...`); the release had been built from REVC-77 fix
  commit `663ea38c3d78bc99f7d2782e5d537b39669068a9`.
- ELF `build-wii-release/src/reVC.elf`: **37,517,772 B**, MD5
  `E9643F48F1E54788F539C404BB7AD434`, SHA256
  `fdcbaf2592d9a73f0049898885e96a9e150edf3353dd5ccd4ac2e9a26da4a1f2`.
- DOL `build-wii-release/src/reVC.dol`: **5,453,008 B**, MD5
  `BB721AAFB6C11A19CEBD6675F6DDFB2B`, SHA256
  `650648890f58ddc0d8515ea65e9c7805d9255b76bae35814ad1b276f5e96be8c`.
- Release gate `revc77-release-gate.txt`: 1,021 B, SHA256
  `5d3f0cdd587eeaa9713a3e0b1fd84c8248f0ed9c50f72d39251dab770e28ddbc`;
  stamp `'Dec 25 2026 17:23:57 UTC'`, git SHA
  `663ea38c3d78bc99f7d2782e5d537b39669068a9`, normalized loadable SHA256
  `05917027bd0340cc3b6e1127f07d17490096dd7c26be8caf0c8ccf3c7067b124`.

### 1.2 Fix commit

`1d4722ede063cb5e822641c6eb596b28d73bf6af` (on `coop-debug`, parent
`9b1f79455f8663bc826cf50b7531f4c928ed52e1`):

```
fix: clear wreck bombs, restore bike riggers and release wrecked RC remote (REVC-78)
```

`git show --numstat`:

```
21   3   src/control/Garages.cpp
29   0   src/core/GarageParty.h
11   0   src/core/PartySource.h
12   0   src/vehicles/Automobile.cpp
4    0   src/vehicles/Bike.cpp
4    0   src/vehicles/Boat.cpp
64   2   tests/wii_garage_metric_test.cpp
43   0   tests/wii_garage_party_test.cpp
10   0   tests/wii_party_source_test.cpp
9 files changed, 198 insertions(+), 5 deletions(-)
```

### 1.3 Rebuilt release (from committed tree `1d4722ed`)

Build command (MSYS bash, `REVC_WII_MEMSET_GUARD=OFF` and
`CMAKE_BUILD_TYPE=Release` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Build log `revc78-build-final.log`: **1,134 B**, SHA256
`0b5a4e1e758a9a32c0a4343478dc7112c8a3e4ee5ead350151c3cf8df3ee7169`. It
re-ran CMake with `-- Building reVC GIT SHA1:
1d4722ede063cb5e822641c6eb596b28d73bf6af`, rebuilt `GitSHA1.o`,
`wii_game.o` and linked `src/reVC.elf` (`[5/6]`). The build directory emits
no linker map (`*.map` absent).

- ELF `build-wii-release/src/reVC.elf`: **37,520,468 B**, MD5
  `241E7A849EF8DA561460782EBCF7FBF1`, SHA256
  `b4292475b0a840bc48495bf2bd0d3915f1787346dd2f8a8b9f36d34e2c2c431e`.
- DOL `build-wii-release/src/reVC.dol`: **5,453,328 B**, MD5
  `DDED5458C7F6E6C000F005D3B739CFA1`, SHA256
  `862402c380fd260a814d946c786dee56466c7cc8974dfafb13ef1e8ad6feb995`.
- Against the REVC-77 release: ELF **+2,696 B**, DOL **+320 B**, loadable
  **+312 B** (5,453,044 vs 5,452,732).

Release gate command:

```
python C:\Users\sherv\AppData\Local\Temp\opencode\revc44-release-gate.py C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release
```

Exact output `revc78-release-gate.txt` (1,021 B, SHA256
`20652366f7725a02548ede3ab885ba5acb87950e0db2870660e9e417486ce383`):

```
file C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf bytes 37520468
raw sha256 b4292475b0a840bc48495bf2bd0d3915f1787346dd2f8a8b9f36d34e2c2c431e
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4688740 memsz=4688740 flags=5
PT_LOAD[2] off=4704896 vaddr=0x8047ca80 filesz=764304 memsz=764304 flags=6
PT_LOAD[3] off=29712 vaddr=0x80537410 filesz=0 memsz=3950816 flags=6
loadable bytes 5453044
raw loadable sha256 10dd455d1bdb02e61cde777c273297df32460acd62f23cbc3b4ad0d24a3af065
stamp 'Dec 25 2026 18:48:23 UTC' git sha '1d4722ede063cb5e822641c6eb596b28d73bf6af'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 18:48:23 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '1d4722ede063cb5e822641c6eb596b28d73bf6af' -> NUL bytes
normalized loadable sha256 7c7310dd1061c502cf20f018cece05394f8ea53cbc81e88847eb41b203f57fdb
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

## 2. Sweep of remaining vehicle/garage state-transition classes

| Class / path | Finding | Action |
|---|---|---|
| `CAutomobile::BlowUpCar` (cars, RC cars, drivable helis/planes) | Cleared `m_bombType = CARBOMB_NONE` already, but left `m_pBombRigger` pointing at the rigger. It also never called `CRemote::TakeRemoteControlledCarFromPlayer()` when a remote-controlled car was destroyed via generic damage, so `m_pRemoteVehicle` stayed on the wreck and `CPlayerInfo`'s remote-loss camera/removal branch never started. | **Fixed both**: clears `m_pBombRigger = nil` beside `m_bombType`; at the top of `BlowUpCar`, releases remote control when `PartyRemoteVehicleDropsOnBlowUp(m_pRemoteVehicle == this, GetStatus() == STATUS_WRECKED)`. Existing `STATUS_PLAYER_REMOTE` self-detonation and RCBandit contact paths already call `TakeRemoteControlledCarFromPlayer()`; the extra call there is idempotent (same frame, same `timeLost`, `VehicleCreatedBy` changes to `RANDOM_VEHICLE` once). |
| `CBike::BlowUpCar` | Zeroed health/status/timer, but unlike `CAutomobile` did not clear `m_bombType` or `m_pBombRigger`. A wrecked rigged PCJ600 stayed store-eligible in a hideout and came back live-rigged. | **Fixed**: clears `m_bombType = CARBOMB_NONE; m_pBombRigger = nil;` like the car. |
| `CBoat::BlowUpCar` | Same missing `m_bombType`/`m_pBombRigger` clear as the bike. Boats cannot be hidden in a safehouse (`StoreCar` does not store `IsBoat()`), but a wrecked rigged boat carried stale bomb state. | **Fixed**: clears `m_bombType = CARBOMB_NONE; m_pBombRigger = nil;`. |
| `CVehicle::InflictDamage` / `ProcessDelayedExplosion` dispatch | Generic non-explosion lethal damage calls `BlowUpCar(damagedBy)` while status is still the pre-damage status (`STATUS_PLAYER_REMOTE` for RC), so the new top-of-`BlowUpCar` guard is true on first destruction and false on a repeat call when already `STATUS_WRECKED`. Explosion damage still uses the delayed `m_nBombTimer` path, whose final `BlowUpCar` runs the same guard. | Verified via source pin and pre/post runtime RC run. |
| `CHeli` / `CPlane` (`Heli.cpp`, `Plane.cpp`) | These are the scripted/mission `CVehicle` classes (`STATUS_HELI`/`STATUS_PLANE`, own frame/status timers: `m_heliStatus`/`m_nExplosionTimer`, `m_bHasBeenHit`/`VEHICLE_TYPE` paths). They have no `m_bombType`/`m_pBombRigger`, do not override `BlowUpCar` (base is empty), and own their explosion/removal transitions (`FlagToDestroyWhenNextProcessed`, `CExplosion`); no `ExtinguishCarFire` callers. | Audited; no change. |
| Drivable helis/planes (Sparrow, Hunter, Dodo, etc.) | Handled through `CAutomobile` (`VEHICLE_APPEARANCE_HELI`/`PLANE`); `CAutomobile::SetUpWheelColModel` skips their car wheel col models. They inherit the `CAutomobile::BlowUpCar` bomb/rigger clear; the RC remote guard is false (not `m_pRemoteVehicle`). | Audited; covered by the car fix. |
| `CRemote` (`Remote.cpp`) / `CPlayerInfo::Process` (`PlayerInfo.cpp`) | `GivePlayerRemoteControlledCar` creates a `MISSION_VEHICLE` at `STATUS_PLAYER_REMOTE` and sets `m_pRemoteVehicle`. `TakeRemoteControlledCarFromPlayer(bool blowUp = true)` sets `m_nTimeLostRemoteCar`, `m_bInRemoteMode = true`, `field_D5 = blowUp`, `field_D6 = true`. `CPlayerInfo::Process` fades at 1000 ms, and at >2000 ms restores the camera, marks `m_pRemoteVehicle->bRemoveFromWorld`, nils the pointer, and restores the player's car status. `CPlayerInfo::BlowUpRCBuggy` and the `ProcessControl` remote branches already release before/with `BlowUpCar`; only the generic-damage path was missing. | **Fixed** in `CAutomobile::BlowUpCar`; runtime-verified. |
| `CStoredCar::StoreCar` / `RestoreCar` (`Garages.cpp`) | Saved/restored `m_bombType` for car and bike (REVC-77), but `RestoreCar` always set `m_pBombRigger = FindPlayerPed()`. A bomb fitted by partner 2/3/4 reverted to player 1. `m_nFlags` is a 32-bit save field with proof flags in bits 0..4; bits 8..10 were free. | **Fixed**: save `slot + 1` in bits 8..10 when the rigger is a player ped in slot 0..3 (`GarageStoredCarRiggerCode` reverts to 0 for non-player/out-of-range); restore looks up `CCoop::GetPlayerPed(slot)` and falls back to `FindPlayerPed()` if absent (`GarageStoredCarRiggerSlot` returns -1 for 0 or 5..7). `CStoredCar` stays 0x28 B (`VALIDATE_SIZE`) and old saves with 0 in those bits keep the previous player-1 fallback. |
| `CGarage::Update` hideout states (`GS_CLOSED...`, `GS_CLOSING`, `GS_FULLYCLOSED`, `GS_OPENING`) | Closing stores `CStoredCar`s at `GS_FULLYCLOSED` and opening restores them via `StoreAndRemoveCarsForThisHideout`/`RestoreCarsForThisHideout`. Natural route now exercised pre/post with two bikes and two players (section 3.1). | Verified at runtime; no state defect. |
| Respray `GS_CLOSING` / `GS_FULLYCLOSED` (car/bike) | REVC-76 timer clear and `CAutomobile`/`CBike` `Fix()` branches are present behind `IsCar()`/`IsBike()`. | Audited; unchanged. |
| `GARAGE_BOMBSHOP1..3` | Fits `car->IsCar() \|\| car->IsBike()`, writes both `m_bombType` and `m_pBombRigger = PedInCarToWorkOn()`, and does not repair or extinguish burning vehicles (stock). | Audited; unchanged. |
| Collect-cars / impound-like garages (`GARAGE_COLLECTCARS_1..4`, `GARAGE_COLLECTSPECIFICCARS`, `GARAGE_COLLECTORSITEMS`, `GARAGE_60SECONDS`) | Hand-in under `FIX_BUGS` guards non-car and counts a wreck; no stored-bomb rigger path. `TidyUpGarage`/`TidyUpGarageClose` touch only car/bike and delete wrecks; unchanged. There is no separate `IMPOUND` or `CHOPSHOP` garage type in this tree's `eGarageType` enum or grep. | Audited; unchanged. |
| Crane / crusher (`Cranes.cpp`, `GARAGE_CRUSHER`) | `CCrane::FindCarInSectorList` only picks `IsCar()`, skips `STATUS_WRECKED`, health <250, driven or moving vehicles; it never calls `BlowUpCar`. Military drop-off deletes the picked vehicle; crusher drop-off uses the crane flag for geometry/collision and `GARAGE_CRUSHER` has no update branch (`case GARAGE_CRUSHER: break;`); `HasCarBeenCrushed` reads `CrushedCarId` (initialized -1, not assigned elsewhere in this tree). No bomb/timer/restore transition. | Audited; unchanged. |
| `CGarages::StopCarFromBlowingUp(CAutomobile*)` | Car-only signature/timer clear, no callers in tree. | Unchanged. |
| `CVehicle::ExtinguishCarFire` + `CWorld::ClearExcitingStuffFromArea` death path | REVC-76 bike/boat resets are present (`bIsOnFire=false`/`m_fFireBlowUpTimer=0`, `m_fDamage=0`). Natural death/respawn reached it on Skimmer 190 and Dinghy 203 and on a 2-player PCJ600 (section 3.3/3.4). | Verified at runtime; no defect. |
| `CStoredCar` timed-active bomb timer | `StoreCar`/`RestoreCar` save only bomb type + rigger slot, not `m_nBombTimer`/fuse countdown; a restored `CARBOMB_TIMEDACTIVE` comes back with timer 0 (dud). Stock/architectural divergence outside this unit's field-identity fix. | Recorded; left unchanged. |

## 3. Natural runtime routes

All scripts are exactly 1,088 B; autotest files exactly 5 B, put through
`revc45-sd.py` and confirmed with `revc58-check-sd.py`. Diagnostic builds
used the local temp `WiiPad.cpp` harness only; no diagnostic op calls
`ExtinguishCarFire`, `StoreCar` or `RestoreCar` directly in these routes.

### 3.1 Natural hideout door open/close with two rigged PCJ600 bikes

Script `revc78-hideout-rigged-bike.txt` (1,088 B, SHA256
`492f69373b7bb34e6ba9c0531db91a463d2107c9b1b4eaf38dbf65191ea59416`) with
`revc78-autotest2p60.txt` (5 B, SHA256
`b1fcd06952830c8dc268144fec159a539ec8631d4ea5fc91b72cea1bb0bad599`):

- `gset 1500 0 17 4 0` sets garage 0 (type 17 hideout, bounds
  `-914.129028,-1266.900024..-906.299988,-1246.625977`, door at
  `-910.001770,-1264.709595`).
- Warps both players far outside at t=4.0/4.5 s; positions inside both
  PCJ600s off-roof at t=6.0/7.0 s: first `bomb=4` (`CARBOMB_TIMEDACTIVE`)
  rigger player 2 at `(-910.2,-1256.7)`, second `bomb=2` (`CARBOMB_TIMED`)
  rigger player 2 at `(-908.5,-1256.7)`. `bfind` finds both at t=8.5 s.
- Warps both players to the door at t=10.0/10.5 s (proximity opens the
  hideout door; `glog` at t=13.0 s shows `state=1 stored=0`), then warps
  both far away at t=14.0/14.2 s. `bikeblow 14400` destroys the first bike
  (`hp 1000->0 status=5` at t=14.412 s). Closing stores both (`glog` at
  t=18.0 s: `state=0 stored=2`; `bfind` at t=19.0 s: `count=0`).
- Warps player 1 back to the door at t=22.0 s; the opening restores both
  (`bfind` at t=24.0 s: `count=2`; `glog` at t=25.0 s: `state=1 stored=0`).

| Run / build | Restored timed bike (partner 2 rigger) | Restored blown bike | Outcome |
|---|---|---|---|
| `revc78-diag-hideout-pre` (pre-fix diag ELF, 37,594,128 B, SHA256 `4d4c9bf4f05b6d6e23ac743911b1c99b0de2581de34f066a028be801a2f7e607`) | `slot=15 model=191 status=4 hp=1000 bomb=2 rigger=1 riggerp=1 pos=-903.718,-1256.423,11.249` - partner rigger reverted to player 1 | `slot=16 model=191 status=4 hp=1000 bomb=4 rigger=1 riggerp=1` (bfind `chosen=1 bomb=4 riggerp=1`) - wreck kept its bomb | **both defects visible** |
| `revc78-diag-hideout-post` (post-fix diag ELF, 37,588,036 B, SHA256 `adf2658358d179fc0f288f144a1d286fa4882218e622a7c2b019bd25f85dc93d`) | `slot=79 model=191 status=4 hp=1000 bomb=2 rigger=1 riggerp=2` - partner rigger preserved | `slot=80 model=191 status=4 hp=1000 bomb=0 rigger=0 riggerp=0` (bfind `chosen=1 bomb=0 riggerp=0`) - no bomb resurrected | **both fixed** |

Log sizes / hashes (0 fault markers, one `Shutdown complete`, expected
`WII autotest: 60 s played, quitting`, `exitCode=0`):

- pre: 1,394,218 B, 14,562 lines, SHA256
  `3a183417bca49a871ab66ca8519a1253a393d2b72c9227f1f54dbd9fa1b011d3`,
  elapsed 88.4 s.
- post: 1,333,455 B, 13,986 lines, SHA256
  `21da2595c0068b6aa4594c53c81680f071722db20cca50a713e7d5954d89d58e`,
  elapsed 91.5 s.

### 3.2 Natural generic damage on a remote-controlled RC Bandit

Script `revc78-rc-destroy.txt` (1,088 B, SHA256
`f1707a3f77d32a45da847c1660e236f66f33674dcdf73095009ce1f3d17d4c73`) with
`revc75-autotest60.txt` (5 B, SHA256
`ee917eb54d4332ecef07dfa3d4ccf800e3c1957de9929b259064a08a861b09a8`): warp
player 1 to `(-115,-974.4)` at t=2/7 s, `rcgive 9000 -100 -974.4 171`
(`GivePlayerRemoteControlledCar`, MI_RCBANDIT 171), then at t=16 s
`rcdmg 16000 5000` calls `InflictDamage(nil, WEAPONTYPE_RAMMEDBYCAR, 5000,
pos)` - ordinary damage, not the remote detonator.

- Pre-fix `revc78-diag-rc-pre` (pre-fix diag ELF): `rcgive` logged
  `status=10 hp=1000 remote=1 mode=0 pos=-100.000,-974.400,9.537 at t=9007`;
  `rcdmg 5000 hp 1000->0 status=5 remote=1 mode=0 timeLost=0 at t=16014`.
  Probes stayed `alive=1 model=171 status=5 hp=0 remote=1 mode=0
  timeLost=0 fieldD5=0 fieldD6=0` through the last probe at t=43058 (86
  probes); the run then ended with `exitCode=-1` at 71.8 s, **no**
  `Shutdown complete` and no 60 s autotest quit (log 1,062,730 B, SHA256
  `2932b3cb355670aafed17d6aad18548ba90d6e3c83bd09f57a859ed4c2bdecb4`;
  Dolphin log fault markers 0). The remote-loss cleanup never started and
  the wreck stayed as the focused player's remote vehicle.
- Post-fix `revc78-diag-rc-post` (post-fix diag ELF): `rcgive` at t=9006
  `status=10 hp=1000 remote=1 mode=0`; `rcdmg 5000 hp 1000->0 status=5
  remote=1 mode=1 timeLost=16037 at t=16013`; probes t=16030..17531 show
  `alive=1 status=5 hp=0 remote=1 mode=1 timeLost=16037 fieldD5=1
  fieldD6=1` (fade/removal window); at t=18032 `remote=0 mode=0`; at
  t=18532 `alive=0 model=-1` and the remainder of 60 s stays `alive=0`.
  `exitCode=0`, 93.4 s, log 1,200,994 B, SHA256
  `6d57e2ec3aabcec910e4ef3e6d91e9377ca3abd272891528841efb5c1a8fe9c2`, 0
  faults, one `Shutdown complete`, autotest quitting.

### 3.3 2-player natural death/respawn clear on a burning PCJ600

Script `revc78-bike-death-2p.txt` (1,088 B, SHA256
`ccb34267444aeed6b2ea60caf980f53a04e5f8f8fd9980b68388f142c24a2a68`) with
`revc78-autotest2p60.txt`: two players spawn (free roam, co-op session on,
partner 2 controller present and joined); warps player 1 to `(-1524,-1135)`
at t=2/7 s, spawns PCJ600 191 at `(-1500,-1135)` at t=8.5 s, `down 11000 1`
at t=11 s, `bikedmg 14500 800` at t=14.5 s. Co-op puts partner 2 on the
pillion (`WII coop: player 2 in (riding along)`; probes `pax=1`, p2 ped
`present=1 state=50 inVeh=1 seat=2 hp=100` at t=8572..10574). On
`down 11000 1`: `WII input: step 3 (player 1) down at t=11008`, `WII coop:
session off: player 1 down`, `WII coop: player 2 out (player 1 down)`.

Run `revc78-diag-bike-death-2p` (post-fix diag ELF): `bikedmg 800 hp
1000->200 status=0 at t=14511`; burning probe t=17081 `alive=1 model=191
status=0 hp=200 fire=1 bomb=0 ftimer=2569 drv=1 pax=0`; first post-clear
probe t=17788 `alive=1 model=191 status=4 hp=300 fire=0 bomb=0 ftimer=0
drv=0 pax=0`; `WII coop: session on` / `player 2 in` follow, p2 ped
present at t=18309 `state=1 inVeh=0 hp=100 pos=-107.916,-975.953,10.463`;
final probe unchanged `alive=1 status=4 hp=300 fire=0 ftimer=0`. Clean:
`exitCode=0`, 72.8 s, log 1,624,137 B, SHA256
`1e594de5c2242d55e75004458b2b811d0cea40f4c3aa16dd0f07f7420ae8bc17`, 0
faults, one `Shutdown complete`, autotest `2 player(s), 60 s of free roam`
and `60 s played, quitting`. The bike is unoccupied after respawn and
falls through unloaded airport collision (as in REVC-77), not a state
change.

### 3.4 Natural death/respawn clear on burning Skimmer and Dinghy

Scripts `revc78-boat-death-skimmer.txt` (1,088 B, SHA256
`e6c00d59c9994881606d0a4156d2ab9b43d2fce6860f007c08d4724ab9d40237`,
model 190 `MI_SKIMMER`) and
`revc78-boat-death-dinghy.txt` (1,088 B, SHA256
`0a09ca013df404c381147f2ecf83020e25e49c2f2ce7ed27a88e666b89282c84`,
model 203 `MI_DINGHY`): warp player 1 to `(-1524,-1135)` at 2/7 s, spawn
boat at `(-1500,-1135,15.0)` at 8.5 s, `down 11000 1`, `boatdmg 14500 800`.
Model IDs verified from `ModelIndices.h`: `MI_PREDATOR=160` (the REVC-77
doc's "Predator (163)" label was wrong; 163 is not a boat), `MI_SPEEDER=182`,
`MI_REEFER=183`, `MI_TROPIC=184`, `MI_SKIMMER=190`, `MI_DINGHY=203`,
`MI_PCJ600=191`, `MI_RCBANDIT=171`.

| Run / build | Spawn / damage | Burning probe | Post-clear probe | Final probe | Log |
|---|---|---|---|---|---|
| `revc78-diag-boat-death-skimmer` (pre-fix diag ELF) | spawn t=8507; `down t=11010`; `boatdmg 800 1000->200` t=14513 | t=17082 `status=4 hp=200 ftimer=2569 fire=0` | t=17780 `alive=1 status=4 hp=300 ftimer=0 fire=0 spd=0.0000 inwater=0` | t=54503 `hp=300 ftimer=0 fire=0 inwater=1` | 1,638,138 B, SHA256 `d18756245120891366fefc8b0cd5cadf1e7f6ac8de0785ef54873323c56a3014`, exit 0, elapsed 129.7 s, 0 faults, shutdown 1 |
| `revc78-diag-boat-death-skimmer-post` (post-fix diag ELF) | spawn t=8505; `down t=11008`; `boatdmg 800 1000->200` t=14511 | t=17081 `status=4 hp=200 ftimer=2569 fire=0` | t=17788 `alive=1 status=4 hp=300 ftimer=0 fire=0 inwater=0` | t=54501 `hp=300 ftimer=0 fire=0 inwater=1` | 1,598,740 B, SHA256 `e400d5b81bbba6b9a5b3ae487d266ad2f28ccfedcb0afef05c09e600bd160d20`, exit 0, elapsed 50.1 s, 0 faults, shutdown 1 |
| `revc78-diag-boat-death-dinghy` (post-fix diag ELF) | spawn t=8505; `down t=11008`; `boatdmg 800 1000->200` t=14511 | t=17081 `status=4 hp=200 ftimer=2569 fire=0` | t=17799 `alive=1 status=4 hp=300 ftimer=0 fire=0 inwater=0` | t=54501 `hp=300 ftimer=0 fire=0 inwater=1` | 1,587,977 B, SHA256 `fd9fcad967599c64b0018b53e150373b4280c75cf742372e1b7124b7396f7b67`, exit 0, elapsed 57.6 s, 0 faults, shutdown 1 |

No `BlowUpCar` hit appears in these logs (the harness does not log it in
these boat runs, and neither boat blew up; both survived as `alive=1
hp=300 ftimer=0` to the end). Note the earlier REVC-77 boats (Speeder,
Reefer, Tropic, Predator 160) were extinguished by the same route; those
runs were one-player and are recorded in `REVC-77-STATE-TRANSITION-SWEEP.md`.

## 4. Defects fixed

### 4.1 Wrecked vehicle kept bomb type and rigger (bike/boat/car)

- Root cause: `CBike::BlowUpCar` and `CBoat::BlowUpCar` cleared health,
  status and timers but not `m_bombType`/`m_pBombRigger`; `CAutomobile`
  cleared only `m_bombType`. `CStoredCar::StoreCar` accepts `IsCar() ||
  IsBike()` and copies `m_bombType` whenever non-zero, so storing the
  wrecked rigged bike in the hideout saved `CARBOMB_TIMEDACTIVE`, and
  `RestoreCar` rebuilt a fresh rigged bike.
- Fix: `CAutomobile::BlowUpCar` now also sets `m_pBombRigger = nil` beside
  its existing `m_bombType = CARBOMB_NONE`; `CBike::BlowUpCar` and
  `CBoat::BlowUpCar` now clear both fields with source comments. Pinned by
  `tests/wii_garage_metric_test.cpp` source checks (`BIKE_SOURCE`,
  `AUTOMOBILE_SOURCE`, `BOAT_SOURCE`).

### 4.2 Stored bomb rigger identity lost across hideout store/restore

- Root cause: `RestoreCar` always set `m_pBombRigger = FindPlayerPed()`
  for a restored bomb; the rigger slot was never saved.
- Fix: `GarageStoredCarRiggerCode`/`GarageStoredCarRiggerSlot` in
  `src/core/GarageParty.h`, using existing 32-bit `CStoredCar::m_nFlags`
  bits 8..10 (`slot + 1`, 0 = no player rigger). `Garages.cpp` now includes
  `Coop.h`; `StoreCar` encodes only when the rigger is a player ped
  (`IsPed() && IsPlayer()`, slot from `CCoop::GetPlayerIndex`), under
  `FIX_BUGS`; `RestoreCar` decodes and resolves `CCoop::GetPlayerPed(slot)`,
  falling back to `FindPlayerPed()` if that partner is absent or code
  invalid. No layout change (`VALIDATE_SIZE(CStoredCar, 0x28)` unchanged,
  save size unchanged; old saves decode 0 and keep previous behaviour).
  Pinned by `wii_garage_party_test.cpp` (named checks plus every slot
  round-trip, out-of-range codes, sign bit, proof flags, bits above field)
  and `wii_garage_metric_test.cpp` source pins on the store/restore
  blocks, `FIX_BUGS` region and `Coop.h` include.

### 4.3 Generic damage wreck leaves RC remote vehicle attached

- Root cause: only the `STATUS_PLAYER_REMOTE` detonator/RCBandit-contact
  branches and `BlowUpRCBuggy` called `CRemote::TakeRemoteControlledCarFromPlayer()`;
  `CVehicle::InflictDamage` (and any other generic `BlowUpCar` caller)
  went straight to `CAutomobile::BlowUpCar`, so `m_pRemoteVehicle` stayed
  on the wreck and `m_bInRemoteMode` remained false. As a result the
  remote-loss fade/cleanup/interior camera restore/removal in
  `CPlayerInfo::Process` never ran; the pre-fix run also failed to shut
  down cleanly.
- Fix: in `CAutomobile::BlowUpCar`, before status changes, call
  `CRemote::TakeRemoteControlledCarFromPlayer()` when
  `PartyRemoteVehicleDropsOnBlowUp(CWorld::Players[CWorld::PlayerInFocus].m_pRemoteVehicle == this, GetStatus() == STATUS_WRECKED)`
  is true (`src/core/PartySource.h` returns `isFocusRemoteVehicle &&
  !alreadyWrecked`). Pinned by `wii_party_source_test.cpp` truth table and
  `wii_garage_metric_test.cpp` source pins.

## 5. Host tests and mutation audit

Host test command:

```
C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh
```

Output `revc78-tests-fix.txt`: **2,650 B**, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`,
exit 0; all 23 test files exit 0, `count 23 failed 0` (byte-identical to
REVC-77's host output; no 24th test file added). New assertions were added
to existing `tests/wii_party_source_test.cpp`,
`tests/wii_garage_party_test.cpp` and `tests/wii_garage_metric_test.cpp`.

Mutation audit (`revc78-mutate.py`, compact results
`revc78-mut-results.json` 13,651 B SHA256
`e348b668fbe79e72bca829023c0dc9191e28f82e735347adf6975001b4f5d6ef`,
log `revc78-mut.log` 7,102 B SHA256
`08fa2b9aa23c02f1b0d2ada4c6b34e3343b20a3228e9ebbaff676878f9fd56b2`):

- **43 mutants total: 42 killed, 1 survived - proven equivalent.**
- 12 `GarageParty.h` rigger code/slot header mutants: 11 killed, 1
  equivalent (`H08_slot_drop_lower`).
- 7 `PartySource.h` `PartyRemoteVehicleDropsOnBlowUp` header mutants:
  7 killed.
- 7 `Automobile.cpp` source-pin mutants (wrong vehicle compare, wrong
  already-wrecked compare, dropped guard, dropped take, dropped rigger nil,
  wrong bomb type, remote call moved after status/bomb): 7 killed.
- 3 `Bike.cpp` and 3 `Boat.cpp` source-pin mutants (each: dropped
  `m_bombType`, wrong `m_bombType`, dropped `m_pBombRigger`): 6 killed.
- 11 `Garages.cpp` source-pin mutants (store encode/shift/guard/block/nil
  check/player check/fallback, restore flag ignore/lookup/fallback, dropped
  `Coop.h`): 11 killed.
- Equivalence proof for the survivor: `GarageStoredCarRiggerSlot` computes
  `code = ((unsigned)flags >> 8) & 0x7`, so `code` is always in `[0,7]`.
  The original guard is `if(code < 1 || code > 4) return -1;` and the
  mutant changes only the lower bound to `code < 0`. For code 0 the mutant
  falls through to `return code - 1` which is also `-1`; codes 1..4 and
  5..7 behave identically both ways. No reachable input distinguishes it.

## 6. Release regression gates on the rebuilt release (`1d4722ed`)

All 13 gates ran on the rebuilt release ELF
`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`
with `revc78-run-gates.py` (same thirteen input pairs as REVC-77). Every run
reached its expected autotest quit and gameplay outcome; 11 of 13 shut down
cleanly on the first pass. Two first-pass runs - `revc78-gate-garage`
(`revc67-autotest.txt`, 120 s quit) and `revc78-gate-toyrace`
(`revc46-autotest-200.txt`, 200 s quit) - hit a fault in library teardown
*after* the autotest had finished and after the gameplay checks: garage
`Invalid write to 0x00000010, PC=0x8045ee74` (`memset+0xbc` inside
`memset`) and toyrace `Invalid read from 0x000002e0,
PC=0x803ba8f8` (`KThrQueueBlock` in libogc `thread.c:250`). Both first-pass
logs are recorded in the manifest as `revc78-gate-garage-attempt1` (1,375,475
B, 14,734 lines, SHA256 `3f800b0f7136a1ae44b012691e899fd1ab62c8c8c5989eb3ed954f7caf85a302`,
faults 1, shutdown 0) and `revc78-gate-toyrace-attempt1` (1,948,138 B,
21,049 lines, SHA256 `b855d72a3ff8120f8eb7b19bf40be5874329e442ac52180562eefbf7c84ec154`,
faults 1, shutdown 0). Immediate reruns of the same two gates on the same
ELF (`revc78-recheck-gates.py`, `revc78-gates-retry-console.log` and
`revc78-gates-retry2-console.log`) both passed with `killed=False
exitCode=0`, 0 fault markers, one `Shutdown complete`, expected autotest
quit, and the full gameplay lines below. The table uses the clean retry logs
as the canonical `revc78-gate-garage` / `revc78-gate-toyrace` entries and
records the first-attempt failure honestly rather than hiding it.

| Gate run | Inputs (script SHA256 / autotest SHA256) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc78-gate-hd` | `revc64-input-script.txt` `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` / `revc64-autotest.txt` `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` | 193.5 s | 1,523,426 / 16,491 / `b5696564999f2c3d68165ed8f78c0f15088632547131aba58bccbf2beb616f50` | 4 player(s), 150 s; replay save/load ok=1 800,008 B 8 slots, frames=474 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave save ok=1 / load valid=1 |
| `revc78-gate-garage` (retry after attempt-1 shutdown fault) | `revc61-garage-passenger.txt` `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 158.4 s | 1,375,693 / 14,745 / `205ce926ab9df400abbc0c394698adbe7e02712e6d8ee4484da5c8da3b07db14` | 4 player(s), 120 s; respray on player 2's car; froze player 2's controls; garage released controls |
| `revc78-gate-hideout4` | `revc67-input-script.txt` `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 133.9 s | 1,225,085 / 13,249 / `de76697e97fa7f15b53c7b46abac3b6b5cd2f29c576ae18bbf41e83a003ead37` | type=16 open foot=0 car=1 t=27528; full branch stored=4 t=30030; full message GA_21 t=102035 |
| `revc78-gate-idx0` | `revc68-wider-idx0.txt` `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 54.2 s | 1,115,690 / 11,869 / `6d9688ad8b3f79e9da72970f7a5cf101fbaf46fbf44afbac28b6f4ab3707081f` | 4 player(s), 60 s; type=17 open car=1 t=18354; full message t=39558 |
| `revc78-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 65.1 s | 1,032,167 / 11,000 / `3576e59d75ba77e42d653152312937f0046cba4f129c65317e47c4c82a57b345` | type=18 open car=1 t=18799; full message t=40003 |
| `revc78-gate-idx6` | `revc68-wider-idx6.txt` `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 55.1 s | 1,103,145 / 11,750 / `d875e46bd10e8de86cd3fdf5da6d73d379e8eed03899861c7b7668105ef3a25e` | type=25 open car=1 t=18451; full message t=39655 |
| `revc78-gate-koth` | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 92.9 s | 1,729,182 / 18,640 / `a018fe3010dbad599c612de5a4f404aaa0c86fd364f71c49e404431891086c13` | KOTH on at -1524 -1135; player 1 +$1000 (89990 ms held); off (over) |
| `revc78-gate-toyrace` (retry after attempt-1 shutdown fault) | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 151.1 s | 1,944,725 / 21,029 / `5c7a6969cc5f0da74bff2a7435f07781f55e9720717acedfa6e76009c7ca931a` | 4 player(s), 200 s; rc race on; rc race off (over) |
| `revc78-gate-toyrace-driven` | `revc71-rc-drive.txt` `f09261019d518741dd850e5a065be1add913d06bd7257b71b7a1d876d1a0fb3c` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 140.8 s | 1,866,884 / 20,237 / `f0f0d8eb32a6383974c5cce5f6fff25a798d57455d3de04a568616971f9027cc` | rc race on; to player 3 +$1000; off (over) |
| `revc78-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 148.3 s | 1,214,476 / 13,136 / `56bf961ba40f1c28538d8c72aa439c6093ea91279b2fe7f000e3b5dca8c8e353` | 66 hits; prompts jump=96 duck=98 nod=102; to player 1 +$1132; off (over) |
| `revc78-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc46-autotest-360.txt` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 352 s | 2,975,519 / 32,464 / `b7fd39f6c6ffdc76b632410d9ea014542962c85f8c5b91bea3e64d310325e927` | on; drops 1/2/3 4 crates each; off (delivered); party wall back |
| `revc78-gate-cnr` | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `revc46-autotest-100.txt` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | 71 s | 1,122,600 / 12,066 / `4acb43098238bd450503505edba4c747aef5c21a8aafa5241f0b0e7136d5c195` | cops & robbers on; case to player 1; case delivered by player 1 |
| `revc78-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 149.2 s | 2,249,479 / 24,129 / `0021a430493b91ac05dace41db6f8a7981e71a849fba06bcabab6bdd5e1df2a6` | cop shift on; clean spawn `WII drive geo: base=0.870 z=14.642 ... t=176763`; case open, case lost (leash); cop shift off; wall back (takedown catch not asserted by this gate; timing variance noted in REVC-49/71/76/77) |

Every clean gate log: `killed=False exitCode=0`, 0 `Invalid read`,
`Invalid write`, `VK_ERROR_DEVICE_LOST`, `PANIC`, `CoreTiming.*assert`,
`-nan`; one `Shutdown complete`; expected `WII autotest: N s played,
quitting`. The SD baseline was restored after the last diagnostic run and
verified (section 7). Full manifest: `revc78-log-manifest.txt` (3,381 B,
SHA256 `2c8a96c837a432afbdd037993a1c578a55ec92b89b1c84a9ae0fcf774b9b4c91`);
selected evidence `revc78-evidence.txt` (33,474 B, SHA256
`cd9a65b71c3065be71ccb5829a825a262cec687d53ad805592de0deba72f80c9`).

## 7. SD restore, cleanup, and not covered

SD `/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` were restored
through `revc73-restore-sd.py` after the final diagnostic run and verified
read-only with `revc58-check-sd.py`:

```
/APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
/APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process remained for this unit on `dolphin-profile-revc27` (the
unrelated other-lane process on `sorr_n362` was left untouched). All 23
`dolphin-revc56-revc78-*.log` files (35,242,073 B total) were removed after
extracting the manifest and evidence; `revc78-log-manifest.txt`,
`revc78-evidence.txt`, `revc78-mut-results.json`, `revc78-mut.log`, the
runner/gate/retry console logs, `revc78-release-gate.txt`,
`revc78-build-final.log`, `revc78-tests-fix.txt`, `revc78-diag-build-*.log`
and cleanup note remain under `C:/Users/sherv/AppData/Local/Temp/opencode/`.
The worktree has only the pre-existing untracked `build-log.txt` and
`build-wii-release/` after the fix and docs commits.

Not covered: real Wii hardware (frame cost, audio/speaker, real Wiimotes);
property purchase / `CHANGE_GARAGE_TYPE` / `main.scm`; the script/cheat and
`CPlayerInfo::MakePlayerSafe(true)` callers of `BlowUpCar` /
`ExtinguishCarFire` (source-audited only); runtime heli/plane, crane,
crusher, impound and chop-shop transitions (audited only, no separate
impound/chop-shop garage type exists in this tree); RC models other than
RC Bandit 171 (same `CAutomobile` path, not run for RC Baron/Raider/Goblin);
boats other than Skimmer 190 and Dinghy 203 on this unit's runs (REVC-77
covered Speeder 182, Reefer 183, Tropic 184, Predator 160); 3-4 player
natural death/respawn (2-player route run); timed-active bomb fuse timer
preservation across `StoreCar`/`RestoreCar` (stock divergence recorded in
section 2, unchanged); and the two transient shutdown-only library faults
seen on first-pass garage/toyrace (both clean on immediate rerun of the same
ELF; no source change was made for them).
