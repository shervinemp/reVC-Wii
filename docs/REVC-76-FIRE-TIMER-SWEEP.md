# REVC-76: sweep of the REVC-75 burning-vehicle fire-timer defect class, remaining `CBike` garage/gap runs, and `CBoat` fire timer fix

Scope: sweep the REVC-75 defect class (a burning vehicle's fire blow-up
timer surviving a garage/extinguish transition because only one vehicle class
was handled) across every garage path and vehicle class; close the remaining
runtime gaps for burning `CBike`s (other respray garages, other bike models,
bomb shop) on the local diagnostic harness; fix any real analogous defect
with host tests; rebuild the release from the committed fix; rerun the host
tests and release gates, restore the SD inputs and clean up.

**Result: one real analogous release-affecting defect found and fixed; release
rebuilt.** `CVehicle::ExtinguishCarFire` only handled `IsCar()`. A burning
bike kept `bIsOnFire` and `m_fFireBlowUpTimer`; a burning boat kept its fire
blow-up timer `m_fDamage`, which `CBoat::ProcessControl` never reset when the
boat stopped burning (unlike `CAutomobile`/`CBike`, whose `ProcessControl`
`else` branches zero their timer). On the pre-fix diagnostic build a boat
damaged to 185 HP had `m_fDamage=3504`; after `ExtinguishCarFire` healed it
to 300 HP the timer stayed `3504`, and re-damaging it to 150 HP exploded it
at `t=18582`, 1.57 s later instead of after the 5 s burn. Fixed in commit
`5dc93979f9e789aeeccf44ba9a72cfbef4194ce6` (4 files, +97/-0):
`ExtinguishCarFire` now clears the bike fire flag/timer and the boat
`m_fDamage`, and `CBoat::ProcessControl` resets `m_fDamage` outside the
burning state. On the fixed diagnostic build the same scenario shows
`extinguish ... ftimer 3504->0` and the boat explodes at `t=22086`, 5.07 s
after re-damage. The burning-`CBike` garage sweep confirmed the REVC-75 fix
on the Ocean Beach respray, respray index 2 (Faggio 192 and Freeway 193) and
found the bomb shop's explosion expected stock behaviour (it does not repair
and does not clear car or bike fire timers). All 23 host tests pass, 26 of 27
targeted mutants are killed (the survivor is an equivalent mutant), the
rebuilt release passes all 13 release gates, the 280 s soak and boat/bike
runs exit cleanly, the SD inputs were restored and verified, and the 25
REVC-76 logs were removed after extracting the manifest/hashes below.

## 1. Release identities

### 1.1 Pre-fix release under test (REVC-75 build, unchanged at unit start)

Read at unit start; HEAD was `6ee1224a` (docs-only REVC-75), and the release
tree had been built from fix commit
`e87124104b159cd8a577e9f48566875ae26099fe`:

- ELF `build-wii-release/src/reVC.elf`: **37,516,688 B**, MD5
  `33A1D98D1E8F8692C6C42BDED99E8CC2`, SHA256
  `07feedd74304627d8e9326b48414ebd4bd6b56033d30809e1fbfc60bd4768ffc`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,816 B**, MD5
  `ED073CC0C2D470897BB112AF7FE3721C`, SHA256
  `35557471db0d911d625a46de2bb1db74ad6e9cba10ebca83be765b8a0e06428d`.
- Gate `revc75-release-gate.txt`: 1,021 B, SHA256
  `ca0ed4c845a07b98ae4ab128f0d83c444e29d722b3901bd5da07751a9096acdc`;
  stamp `'Dec 25 2026 14:40:13 UTC'`, git SHA
  `e87124104b159cd8a577e9f48566875ae26099fe`, normalized loadable SHA256
  `a3bbe30169afc032c408815ecd2d6c8690422670e258765b6609ccf131fcb631`.

### 1.2 Fix commit

`5dc93979f9e789aeeccf44ba9a72cfbef4194ce6` (on `coop-debug`, parent
`6ee1224a`):

```
fix: clear bike and boat fire timers on extinguish (REVC-76)
```

`git show --numstat`:

```
7   0   src/vehicles/Boat.cpp
10  0   src/vehicles/Vehicle.cpp
68  0   tests/wii_garage_metric_test.cpp
12  0   tests/wii_garage_party_test.cpp
4 files changed, 97 insertions(+)
```

### 1.3 Rebuilt release (from committed tree `5dc93979`)

Build command (MSYS bash, `REVC_WII_MEMSET_GUARD=OFF` as previously
configured, git SHA in the build log
`5dc93979f9e789aeeccf44ba9a72cfbef4194ce6`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Build log `revc76-build-final.log`: **1,272 B**, SHA256
`c638088b105c2032d798348b30bd98599c03c9cfec42d300880a06a7a3371b41`. It
re-ran CMake (`-- Building reVC GIT SHA1:
5dc93979f9e789aeeccf44ba9a72cfbef4194ce6`), rebuilt `GitSHA1.o`,
`wii_game.o`, `Boat.o`, `Vehicle.o` and linked `src/reVC.elf`; the
regenerated `reVC.dol` contains `5dc93979` and not the old `e8712410`.

- ELF `build-wii-release/src/reVC.elf`: **37,517,428 B**, MD5
  `770AAE2254FF93B21B14BD52368D78B1`, SHA256
  `5c78a8b6a0c8a4bc7e7e21c786dc43c3f0602c128e79d94b7925f06da9570897`.
- DOL `build-wii-release/src/reVC.dol`: **5,453,008 B**, MD5
  `312C73CF28774E79B669FE7C1C5558FC`, SHA256
  `1647ed6344203193744bd280d1dfc23760c6e71e21e061c26b2407982c3d7185`.

Release gate command:

```
python C:\Users\sherv\AppData\Local\Temp\opencode\revc44-release-gate.py C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release
```

Exact output `revc76-release-gate.txt` (1,021 B, SHA256
`5f72ab98516bbefea3a39c9059e4f188c28b9411e50b6ecc395d231d811647f8`):

```
file C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf bytes 37517428
raw sha256 5c78a8b6a0c8a4bc7e7e21c786dc43c3f0602c128e79d94b7925f06da9570897
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4688420 memsz=4688420 flags=5
PT_LOAD[2] off=4704576 vaddr=0x8047c940 filesz=764304 memsz=764304 flags=6
PT_LOAD[3] off=29392 vaddr=0x805372d0 filesz=0 memsz=3950816 flags=6
loadable bytes 5452724
raw loadable sha256 18f391dba20c44724d5c1bcd5a2afb8c955e65a3cee6774456c36476d560a961
stamp 'Dec 25 2026 15:58:59 UTC' git sha '5dc93979f9e789aeeccf44ba9a72cfbef4194ce6'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 15:58:59 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '5dc93979f9e789aeeccf44ba9a72cfbef4194ce6' -> NUL bytes
normalized loadable sha256 cefc9e286895da112fde5040eed79afccd21e50a22b02c85e539cc214e2d51dd
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

Against the REVC-75 release: ELF **+740 B**, DOL **+192 B**, loadable
**+192 B** (5,452,724 vs 5,452,532).

## 2. Sweep of the REVC-75 fire-timer defect class

Every path that touches a vehicle's fire blow-up timer was re-read for the
same "cleared for one class only / never reset" pattern:

| Path | Finding | Action |
|---|---|---|
| `CGarage::Update`, `GARAGE_RESPRAY` / `GS_CLOSING` (`Garages.cpp`) | REVC-75 rule `GarageFireTimerOwnerFor(IsCar(), IsBike())` clears the car timer or the bike timer; non-car/non-bike clears nothing. The `IsCar()`/`IsBike()` casts are guarded. | Already fixed in REVC-75; re-verified, unchanged. |
| `GARAGE_RESPRAY` / `GS_FULLYCLOSED` | `car != nil && (car->IsCar() || car->IsBike())`: clears `m_fFireBlowUpTimer` and calls `Fix()` in separate car/bike branches; non-car/non-bike is skipped. | Unchanged; pins extended to cover both clears and both `Fix()` calls. |
| `GARAGE_BOMBSHOP` | Clears no fire timer and does not repair for either cars or bikes; a burning bike reaches 5000 ms and explodes while the shop closes. Stock/expected (same for cars). | No change; runtime run confirms stock explosion. |
| `GARAGE_COLLECTCARS` hand-in condition | Under `FIX_BUGS` the car-only fields are guarded by `!IsCar() || (...)`; the unguarded `CAutomobile*` cast is gone. | Already guarded; unchanged. |
| `CGarages::StopCarFromBlowingUp(CAutomobile*)` | Clears the car timer, raises health and engine status. | No callers in the tree; left as-is (car-only signature). |
| `CVehicle::ExtinguishCarFire()` (`Vehicle.cpp`) | Only `IsCar()` cleared the engine status and car timer. Bikes kept `bIsOnFire` and `m_fFireBlowUpTimer`, boats kept `m_fDamage`. | **Defect fixed** (section 3). |
| `CAutomobile::ProcessControl` / `CBike::ProcessControl` | Both reset their timer in the `else` (not burning) branch. | Reference behaviour; unchanged. |
| `CBoat::ProcessControl` | `m_fDamage` accumulated while `m_fHealth < 250.0f` and was never reset when the boat recovered, was extinguished or wrecked. | **Defect fixed** (section 3). |
| Hideout / garage store-restore | No fire-timer serialization or stale-timer carry-over found in the store/restore paths. | No change. |
| Debug menu `re3.cpp FixCar` | Sets health to 1000, so the next `ProcessControl` resets the timer. | Not release-relevant; no change. |
| `Fire.cpp`, `Script6.cpp`, `PlayerInfo.cpp`, `World.cpp` | Searched for `m_fFireBlowUpTimer` / fire `m_fDamage`; no additional timer owner or clear path. | No change. |

## 3. Defect found and fixed: stale `CBoat` fire timer survives extinguish

### 3.1 Pre-fix evidence (fixed diagnostic build before the REVC-76 source fix)

Run `revc76-boat-extinguish-prefix4` on diagnostic ELF `06F11920` (the
harness with the boat hooks, source at REVC-75 `e8712410`): script
`revc76-boat-extinguish.txt` (1,088 B, SHA256
`c2221831f0b630bb8e8cdaa8c10be51b915349cbf1acb835a2531c3b4898d30a`) spawns
model 182 at `(-1500,-1135,15)` at t=9 s, applies 800 damage at t=12 s,
calls `boatext` (which invokes `ExtinguishCarFire`) at t=15.5 s and applies
150 damage at t=17 s; autotest `revc75-autotest60.txt` (`1 060`). Runner
`killed=False exitCode=0`, elapsed 67.7 s; log
`dolphin-revc56-revc76-boat-extinguish-prefix4.log` 1,210,419 B, 12,833
lines, SHA256 `b56f1548803572dcf423163644f4b3f5792eb1cb4cbbb661cb5cbdc14f1410fb`;
0 fault markers, `Shutdown complete`.

```
WII boat op: step 2 spawn model=182 pos=-1500.000,-1135.000,15.000 hp=1000 ftimer=0 status=4 at t=9006
WII boat op: step 3 dmg 800 hp 985->185 ftimer=0 status=4 at t=12009
WII boat probe: alive=1 model=182 status=4 hp=185 ftimer=3070 fire=0 ... at t=15079
WII boat op: step 4 extinguish hp 185->300 ftimer 3504->3504 fire=0 status=4 at t=15513
WII boat probe: alive=1 model=182 status=4 hp=300 ftimer=3504 fire=0 ... at t=15579
WII boat op: step 5 dmg 150 hp 300->150 ftimer=3504 status=4 at t=17014
WII boat probe: alive=1 model=182 status=4 hp=150 ftimer=3571 fire=0 ... at t=17081
WII boat probe: alive=1 model=182 status=4 hp=150 ftimer=4071 fire=0 ... at t=17581
WII boat probe: alive=1 model=182 status=4 hp=150 ftimer=4572 fire=0 ... at t=18082
WII boat probe: alive=1 model=182 status=5 hp=0 ftimer=5006 fire=0 ... at t=18582
```

`ExtinguishCarFire` healed the boat above the 250 HP fire threshold, but the
stale 3504 ms burn timer remained; re-damage below 250 HP let it reach 5000
ms and blow up in 1.57 s.

### 3.2 Root cause

- `CVehicle::ExtinguishCarFire` (`src/vehicles/Vehicle.cpp`) handled only
  `IsCar()`: engine status drop and `m_fFireBlowUpTimer = 0`. `CBike` has
  its own `bIsOnFire` flag and `m_fFireBlowUpTimer`, and `CBoat` keeps its
  fire blow-up timer in `m_fDamage`. `ExtinguishCarFire` left both stale.
- `CBoat::ProcessControl` (`src/vehicles/Boat.cpp`) incremented `m_fDamage`
  inside `if(m_fHealth < 250.0f)` and called `BlowUpCar` above 5000 ms, but
  had no `else` reset. `CAutomobile::ProcessControl` and
  `CBike::ProcessControl` both reset their timer outside the burning state,
  so cars and bikes recovered automatically while an extinguished/repaired
  boat stayed armed with the old timer.

### 3.3 Fix and host pins

- `src/vehicles/Vehicle.cpp`: added `#include "Boat.h"`; in
  `CVehicle::ExtinguishCarFire` added `else if(IsBike())` to set
  `bike->bIsOnFire = false;` and `bike->m_fFireBlowUpTimer = 0.0f;`, and
  `else if(IsBoat())` to set `((CBoat*)this)->m_fDamage = 0.0f;`. The car
  branch is unchanged.
- `src/vehicles/Boat.cpp`: in `CBoat::ProcessControl`, before the damage
  particle block, added
  `if(m_fHealth >= 250.0f || GetStatus() == STATUS_WRECKED) m_fDamage = 0.0f;`
  so a boat that is healed/extinguished or wrecked cannot carry a timer into
  a later fire (matching the car/bike reset rule).
- `tests/wii_garage_party_test.cpp`: added an exhaustive 2x2 truth table for
  `GarageFireTimerOwnerFor(car, bike)` in addition to the existing four
  named checks.
- `tests/wii_garage_metric_test.cpp`: added source pins for the `GS_CLOSING`
  call passing both car and bike flags, `GS_FULLYCLOSED` clearing and
  repairing both cars and bikes, `ExtinguishCarFire` car/bike/boat branches
  and `Boat.h` include, and `CBoat::ProcessControl` resetting `m_fDamage`
  before the burning block.
- Mutation audit (temp-only `revc76-mutate.py`, results in
  `revc76-mut/results.json`, log `revc76-mut.log`): 27 mutants (15 on the
  pure `GarageFireTimerOwnerFor` rule, 12 source pins in `Garages.cpp`,
  `Vehicle.cpp`, `Boat.cpp`), **26 killed, 1 survivor**. The survivor
  `H09_bike_and_not_car` changes the bike test to `if(isBike && !isCar)`;
  it is equivalent because the preceding `if(isCar) return GARAGE_FIRE_TIMER_CAR;`
  already returns for cars.

## 4. Local-only diagnostic harness and inputs

The harness is outside the worktree and was never copied into the worktree or
SD as a release binary:

- Source: `C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-src/`
  (worktree source plus temporary diagnostic hooks in `WiiPad.cpp` and
  `Bike.cpp`; `Boat.cpp`/`Vehicle.cpp` synced to commit `5dc93979` for the
  post-fix runs).
- Build dir: `C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-build/`.
- Final fixed diagnostic ELF `revc72-diag-build/src/reVC.elf`:
  **37,573,484 B**, MD5 `5C2FC7F109FF8E06AE67527E3DCE5140`, SHA256
  `4642324E6CF125968E2422DC9BD269C7863E8569DDF0EA603A3F29099656DF79`.
  It is not the release ELF.
- Pre-fix boat-hook diagnostic ELF (before syncing the REVC-76 fix):
  **37,572,744 B**, SHA256
  `06F1192014E4A5609B50187E13589787C9E8007A61D91D1AC837FD5C1EEFF83D`.
- Earlier pre-fix `CBike` garage runs (section 5.1/5.2 pre-fix rows) used
  the REVC-75 fixed diagnostic ELF: **37,561,868 B**, SHA256
  `e7037a74dc3c4c4c43dbaf1bf1020d9b7d3cdc7c8030491af3d0fbd54212d87f`.
- REVC-76 temporary hooks: script ops `boat <ms> <player> <x> <y> <z> <yaw>`,
  `boatdmg <ms> <amount>`, `boatext <ms>`, `glog` garage probes and the
  existing `bikedmg` op; a global `CBoat *s_diagBoat`; half-second
  `WII boat probe:` and `WII boat op:` lines; existing `WII bike probe:` /
  `WII bike diag:` lines. No worktree file contains these hooks.

All runs used a fresh hidden/muted Dolphin process (profile
`dolphin-profile-revc27`, own PID only), SD `F:/opencode_tmp/reVC-sd-39.img`,
and runner `revc56-run.ps1` (auto-detects the log name). Inputs were put with
`revc45-sd.py put` and confirmed with `revc58-check-sd.py`.

| Role | File | Bytes | SHA256 |
|---|---|---:|---|
| Faggio into Ocean Beach respray (g4) | `revc76-burngarage-g4-faggio.txt` | 1088 | `5c0e5262028cdbc07e08172c487fef166dbb97dc70e4ffe63f5838964d171cac` |
| Freeway into respray index 2 | `revc76-burngarage-idx2-freeway.txt` | 1088 | `51a2643880c6970f93b0007a8d158f7b49679289924b40ebb6a745ca7e8e3e2f` |
| PCJ600 into bomb shop index 9 | `revc76-burngarage-bombshop.txt` | 1088 | `624ffaf51657fbfafbea24e94a11a4c156d62c6967da493cfd2b1f0b9708afa4` |
| Boat damage/extinguish/re-damage | `revc76-boat-extinguish.txt` | 1088 | `c2221831f0b630bb8e8cdaa8c10be51b915349cbf1acb835a2531c3b4898d30a` |
| 280 s mixed soak (same as REVC-75) | `revc75-cbike-soak280.txt` | 1088 | `4a6d7e443a22b40a6eb189be939f89276d36d1bb6b9bd5799c22d6f7e1925163` |
| 60 s autotest (1 player) | `revc75-autotest60.txt` (`1 060`) | 5 | `ee917eb54d4332ecef07dfa3d4ccf800e3c1957de9929b259064a08a861b09a8` |
| 280 s autotest (4 players) | `revc75-autotest280.txt` (`4 280`) | 5 | `58623a63a31a80474f2ac3c26b50b1facb7298cd4ad1d7c822f6d513418b57b6` |

Discarded boat harness attempts (not release defects): `prefix` spawned the
boat at `(505,-1550,4)` overlapping terrain and logged an Invalid read at
`t≈4 s` (`PC=0x80196ec0`); `prefix2`/`prefix3` moved the player more than the
200 m camera-proximity window away from the boat, so the burning block never
ran and `ftimer` stayed 0. Their logs are listed in the manifest.

## 5. Runtime evidence on the fixed diagnostic harness

### 5.1 Burning CBike into other respray garages (Faggio 192, Freeway 193)

Both runs were made pre-fix (REVC-75 diagnostic ELF `e7037a74`) and post-fix
(final diagnostic ELF `4642324E`); every run `killed=False exitCode=0`,
0 fault markers, one `Shutdown complete`, and no `BlowUpCar` event.

| Run | Log bytes / lines / SHA256 | Key outcome |
|---|---|---|
| `revc76-burngarage-g4-faggio` (pre-fix) | 1,327,005 / 13,880 / `3aa416ab446bd4db4d4ba620da63bbf1b6b47d86c21951c5b67e88d02f3ff1ea` | Faggio (192) damaged 1000->200, warped to Ocean Beach respray; `ftimer=2069` on entering `g4=2`, then `ftimer=0` through closing; `Fix enter ... t=19524`; repaired (`hp=1000 fire=0 ftimer=0 ws=0,0`, money 2000->1900); no explosion. |
| `revc76-diag-burn-g4-faggio` (post-fix) | 1,318,289 / 13,871 / `6c4313167eff0b1d0a3bc90c2f8dc8058eac82cd7b6ed453fdd6cb9fc94a23b8` | Same script, 46.9 s: `g4=2` probes t=15079..17081 all `ftimer=0`; `g4=0` wait probes t=17581..19083 `ftimer=66/567/1067/1568`; `Fix enter model=192 hp=1000 fire=1 ftimer=0 ... t=19524`; probe t=19583 `hp=1000 fire=0 ftimer=0 g4=3/0.12/1 money=1900`; final `g4=4/4.95/1 money=1900`. |
| `revc76-burngarage-idx2-freeway` (pre-fix) | 1,380,876 / 14,526 / `06b4b266dd272c0949ca8964eff9a3b6c904bd79e10116343cdbda5f150279c7` | Freeway (193) into respray index 2 (bounds -886.157,-119.830..-876.700,-108.312): `glog garage=2 type=5` state 2 t=16013, state 0 t=18015, state 3 t=20001, state 4 t=22003; `Fix enter model=193 hp=1000 fire=1 ftimer=0 ... t=19012`; money 1900; no explosion. |
| `revc76-diag-burn-idx2-freeway` (post-fix) | 1,397,451 / 14,716 / `39a3096cbc5068c06aed0b17b0204e5466d758f3a94c672e4c073d8e5cab0ae6` | Same script, 59.5 s: `ftimer=2035` just before the garage, `ftimer=0` at t=15546..18049 while closing/waiting, `glog state=2` t=16013 -> state 0 t=18015 -> state 3 t=20001 -> state 4 t=22003; `Fix enter ... t=19012`; probe t=19050 `hp=1000 fire=0 ftimer=0 ... money=1900`; final `hp=1000 fire=0 ftimer=0 ... money=1900 t=33064`; no `BlowUpCar`. |

Key post-fix lines:

```
WII bike op: step 4 dmg 800 hp 1000->200 status=0 at t=13010
WII bike probe: ... status=0 hp=200 fire=1 ftimer=2069 ... g4=2/4.85/0 money=2000 t=15079
WII bike probe: ... status=0 hp=200 fire=1 ftimer=0 ... g4=2/3.85/0 money=2000 t=15579
WII bike probe: ... status=0 hp=200 fire=1 ftimer=0 ... g4=2/0.84/0 money=2000 t=17081
WII bike diag: Fix enter model=192 hp=1000 fire=1 ftimer=0 ws=0,0 pos=-2.500,-1257.403,10.022 t=19524
WII bike probe: ... status=0 hp=1000 fire=0 ftimer=0 ... g4=3/0.12/1 money=1900 t=19583
WII input: step 6 glog garage=2 type=5 state=2 ... at t=16013
WII input: step 7 glog garage=2 type=5 state=0 ... at t=18015
WII input: step 8 glog garage=2 type=5 state=3 ... at t=20001
WII input: step 9 glog garage=2 type=5 state=4 ... at t=22003
WII bike diag: Fix enter model=193 hp=1000 fire=1 ftimer=0 ws=0,0 pos=-881.400,-113.999,10.597 t=19012
WII bike probe: ... status=0 hp=1000 fire=0 ftimer=0 ... money=1900 t=19050
```

### 5.2 Burning bike into the bomb shop (expected stock explosion)

Run `revc76-diag-burn-bombshop` (post-fix; pre-fix `revc76-burngarage-bombshop`
behaved identically): PCJ600 (191) damaged 1000->200, warped into garage
index 9, type 4 (bounds -1178.292,-1407.282..-1159.338,-1397.813). Both runs
exit 0, 0 faults, `Shutdown complete`. Post-fix log 1,466,871 B, 15,557 lines,
SHA256 `2969bfc613737d1fc21c6ba3bde51083500b8dc57ceba031b8649db75b3f4bd7`
(pre-fix 1,442,187 B, 15,276 lines, SHA256
`3eb6dc208ace162aa1c99f3e3088d7b4eea10579e657b2e70c16aaedb6057cf9`).

```
WII bike op: step 4 dmg 800 hp 1000->200 status=0 at t=13010
WII coop: bomb shop on player 1's car
WII input: step 6 glog garage=9 type=4 state=2 ... at t=16013
WII input: step 7 glog garage=9 type=4 state=2 ... at t=17515
WII bike probe: ... hp=200 fire=1 ftimer=4555 ... t=17565
WII bike diag: BlowUpCar enter model=191 hp=200 status=0 ftimer=5005 drv=1 pax=0 pos=-1165.003,-1402.486,10.855 t=18002
WII bike probe: ... status=5 hp=0 fire=1 ftimer=0 ... t=18082
WII input: step 8 glog garage=9 type=4 state=0 ... at t=19000
WII coop: garage released controls
WII bike probe: ... alive=0 ... t=19583
```

The bomb shop does not repair and, in stock, clears neither car nor bike fire
timers; the bike burning through the closing door is expected. No change.

### 5.3 Boat extinguish/re-ignite: pre-fix vs post-fix

Same script as section 3.1 (`revc76-boat-extinguish.txt`). Post-fix run
`revc76-boat-extinguish-postfix` on diagnostic ELF `4642324E`:
`killed=False exitCode=0`, elapsed 39.9 s (pre-fix 67.7 s); log
`dolphin-revc56-revc76-boat-extinguish-postfix.log` 1,206,542 B, 12,818
lines, SHA256 `30205119cffff84d796a765b6a771c54705d24fdaaa2479654adb0e052dd70f6`;
0 fault markers, `Shutdown complete`.

```
WII boat op: step 2 spawn model=182 pos=-1500.000,-1135.000,15.000 hp=1000 ftimer=0 status=4 at t=9006
WII boat op: step 3 dmg 800 hp 985->185 ftimer=0 status=4 at t=12009
WII boat probe: alive=1 model=182 status=4 hp=185 ftimer=3070 fire=0 ... at t=15079
WII boat op: step 4 extinguish hp 185->300 ftimer 3504->0 fire=0 status=4 at t=15513
WII boat probe: alive=1 model=182 status=4 hp=300 ftimer=0 fire=0 ... at t=15579
WII boat op: step 5 dmg 150 hp 300->150 ftimer=0 status=4 at t=17014
WII boat probe: ... status=4 hp=150 ftimer=67 ... at t=17081
WII boat probe: ... status=4 hp=150 ftimer=567 ... at t=17581
WII boat probe: ... status=4 hp=150 ftimer=1068 ... at t=18082
WII boat probe: ... status=4 hp=150 ftimer=1568 ... at t=18582
WII boat probe: ... status=4 hp=150 ftimer=2069 ... at t=19083
WII boat probe: ... status=5 hp=0 ftimer=0 ... at t=22086
```

`ExtinguishCarFire` now resets `m_fDamage` (`3504->0`), the re-damage starts
the burn timer from zero, and the boat explodes (wrecked, `ftimer=0`) at
`t=22086`, 5.07 s after step 5 at `t=17014`, matching the 5000 ms burn.

### 5.4 280 s mixed soak on the fixed diagnostic ELF

Run `revc76-diag-soak280` with the REVC-75 script (`revc75-cbike-soak280.txt`)
and `revc75-autotest280.txt` (`4 280`): `killed=False exitCode=0`, elapsed
178.7 s; log 2,900,873 B, 30,634 lines, SHA256
`e2ae8eccc8e9d583586392b327406bde5843834dbd5889a10b09a67a53639212`;
0 fault markers, `Shutdown complete`, `WII autotest: 280 s played, quitting`.

- Probes: 548 total, 527 with the bike alive, `t=11359..274639`; all 527
  alive probes `status=0`, `hp=978..1000`, `fire=0`, `ws=0,0`, `water=0`,
  `drv=1`, `pax=0` or `1` (partner riding along); wheel distribution
  `wheels=0 x1, 2 x5, 3 x23, 4 x498`.
- Bounding box of alive probes `x=-1506.155..-1165.011`,
  `y=-1266.255..-922.939`, `z=14.222..18.359`; sampled travel **1,769.23 m**;
  peak speed **0.4624** at `t=138503`.
- Ramp phase (`t<22000`): 22 probes `z=14.222..18.359`, peak speed 0.3600,
  wheels `0 x1, 2 x2, 3 x1, 4 x18`; airborne sample
  `wheels=0 spd=0.3472 pos=-1193.392,-923.356,18.359 up=0.695,0.031,0.719 ... t=15363`.
- Apron phase (`t>=22000`): step 5 `warp to -1495.0 -1215.0 at t=22003`;
  first apron probe `t=22375` at `-1495.000,-1214.987,14.348`, wheels=4;
  505 probes, `x=-1506.155..-1434.304`, `y=-1266.255..-1168.352`, peak speed
  0.4624, wheels `2 x3, 3 x22, 4 x480`.
- `seek`: 194 lines (174 active + 20 `arrived`); **20/20 legs arrived**, no
  catches. `WII drive geo`: 264 lines, `nz=0.925..1.000`, no `-nan`.
- Rider ped probes 548, states `{1,50}`, final
  `WII bike ped: p1 present=1 state=50 inVeh=1 seat=1 hp=100 ... t=274639`.
- Final probe `t=274639`: `alive=1 model=191 status=0 hp=978 fire=0 ftimer=0
  dmg=0 wheels=4 ws=0,0 ... drv=1 pax=1 ... money=0`.
- No `BlowUpCar`, `KnockOffRider`, `BurstTyre` or `Fix` diag events.

## 6. Host tests and mutation audit

Command:
`C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`

Output `revc76-tests-output.txt`: **2,650 B**, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`
(identical text and hash to REVC-70 through REVC-75 because the changed test
files still print only their pass lines), exit status 0; all 23 test files
exit 0, `count 23 failed 0`. Tail:

```
wii_garage_hideout_test : exit=0 : garage hideout tests: all passed
wii_garage_metric_test : exit=0 : garage metric tests: all passed
wii_garage_party_test : exit=0 : garage party tests: all passed
...
wii_seat_torque_test : exit=0 : seat torque tests: all passed
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_speaker_test : exit=0 : ... wii_speaker: 227 checks, 0 failures - all tests passed
wii_venue_search_test : exit=0 :
count 23 failed 0
```

No 24th test file was added. Mutation audit: 27 mutants, 26 killed, 1
equivalent survivor (`H09_bike_and_not_car`), as described in section 3.3.

## 7. Release regression gates on the rebuilt release (`5dc93979`)

All 13 gates ran on the new release ELF
`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`.
Every run: `killed=False exitCode=0`, 0 counts for `Invalid read`,
`Invalid write`, `VK_ERROR_DEVICE_LOST`, `PANIC`, `CoreTiming.*assert`,
`-nan`, one `Shutdown complete`, and the expected
`WII autotest: N s played, quitting`. Inputs were put and confirmed with
`revc58-check-sd.py`; logs removed after manifest extraction
(`revc76-log-manifest.txt`).

| Gate run | Inputs (script SHA256 / autotest SHA256) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc76-gate-hd` | `revc64-input-script.txt` `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` / `revc64-autotest.txt` `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` | 144.7 s | 1,463,409 / 15,908 / `c52a41eb7a62c75e9270c130a307b928cb92beca7ac948d0efcde0bc5000af22` | HD replay save/load ok=1, 800,008 B, 8 slots, 475 frames; `GenericSave OK totalSize=201728`; quicksave save/load ok |
| `revc76-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 146.7 s | 1,371,929 / 14,714 / `6910ed88e7e1d520e72395648e8ab267411592a80e78b468855fb20b5c64c38d` | `respray on player 2's car`; froze player 2; `garage released controls` |
| `revc76-gate-hideout4` | `revc67-input-script.txt` `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` / `revc67-autotest.txt` `e1535c...` | 123.2 s | 1,226,875 / 13,260 / `dc30321b7e3e0aad43175b8ab015b396b1d2f7f2c20fdf549310718324e6f3f1` | type=16 open foot t=15532, car t=27528; full branch/message at t=30030 |
| `revc76-gate-idx0` | `revc68-wider-idx0.txt` `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 96.1 s | 1,102,107 / 11,721 / `ce7b25f6ee6de64a0fb11cd863fdec0c13a47ac71cdc6d12b57dcb29299375ed` | type=17 open foot t=12164, car t=18354; full branch/message t=21557 |
| `revc76-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` / `revc68-autotest60.txt` `e2111c...` | 99 s | 1,035,620 / 11,027 / `49f51616f2d06e963abd24a697a969138782b116c4981e9e2249f9b0057bb8bf` | type=18 open foot t=12609, car t=18799; full branch/message t=22002 |
| `revc76-gate-idx6` | `revc68-wider-idx6.txt` `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` / `revc68-autotest60.txt` `e2111c...` | 64 s | 1,098,448 / 11,699 / `9634ba7cb47314467a699eb1aa78938595a6d401b139391b528fc11c8ae269c5` | type=25 open foot t=12261, car t=18451; full branch/message t=21654 |
| `revc76-gate-koth` | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 71.8 s | 1,740,178 / 18,757 / `f6520ca874fa9b825fc8f1c41e118e8aeb3894c2b91b86b160f58ad754b06542` | KOTH on; player 1 +$1000 (89990 ms held); off (over); wall back |
| `revc76-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 115.7 s | 1,941,454 / 21,042 / `981356c4eafa75bd5a0f126a075d86fd16a30ab853f9d6b5b8c9cd6db726a9b0` | rc race on; over on time, nobody raced (baseline); off; wall back |
| `revc76-gate-toyrace-driven` | `revc71-rc-drive.txt` `f09261019d518741dd850e5a065be1add913d06bd7257b71b7a1d876d1a0fb3c` / `revc46-autotest-200.txt` `3659e0...` | 136.9 s | 1,906,081 / 20,615 / `50fb097d460f213590fd0d7e1f8b63fd5420ce26be2132584e410d626c1461f7` | rc race on; to player 3 +$1000; off (over); wall back |
| `revc76-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `revc46-autotest-140.txt` `20ad30...` | 90.6 s | 1,199,899 / 13,015 / `307671a6d34fd66bfd64a0d6d63d836ae70e88326eb91089a269c7291f62edf8` | dance-off, 64 hits; prompts jump=102 duck=93 nod=101; to player 1 +$1128; off (over) |
| `revc76-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc46-autotest-360.txt` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 220.3 s | 2,908,337 / 31,960 / `471fed8bf03db2a8b81c019bac880684583a1efbbfe57d8098d09d205d4eab8a` | on; drop 1 4 crates, drop 2 4 crates, drop 3 2 crates; off (delivered); wall back |
| `revc76-gate-cnr` | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `revc46-autotest-100.txt` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | 65.8 s | 1,102,660 / 11,908 / `c0852e7ac47d40953e727d2f9649f6afa24076ef642561ef328798268a9babd2` | cops & robbers on; case to player 1; case delivered by player 1 |
| `revc76-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `3659e0...` | 111 s | 2,318,782 / 24,873 / `21ae6b6343610a47ad311b2fd1f728911658a4f63ce2b21a82c0b2954aeb42c4` | clean spawn (`WII drive geo ... z=15.448 ... t=10591`), cop shift on, case open/lost (leash) cycles, step 24 horn -> `cop shift off (siren off)`, wall back; no `-nan`, no `player 1 was moved` |

Cop Shift note: this run did not log a takedown catch; the `seekcase` chase
stalled at `d=115.8` with the suspect stationary (`suspect=0.01`) until the
siren key turned the shift off. That chase variance is pre-existing (REVC-49
and REVC-71 notes record both caught and uncaught runs on identical
scripts); the mode lifecycle, clean on-ground start, siren-off shutdown and
wall restore all completed with no fault markers.

Key outcome lines:

```
revc76-gate-hd:
WII replay: save-to-HD result ok=1 bytes=800008 path=sd:/apps/reVC/replay.rep
WII replay: load-from-HD result ok=1 bytes=800008 slots=8 final=0 path=sd:/apps/reVC/replay.rep
WII replay: ended frames=475 player_peds=4 partner_peds=3
[SAVEDEBUG] GenericSave OK totalSize=201728
WII input: step 19 save quicksave ok=1 at t=85016
WII input: step 20 load quicksave valid=1 at t=95009

revc76-gate-garage:
WII coop: respray on player 2's car
WII coop: respray froze player 2's controls
WII coop: garage released controls

revc76-gate-hideout4:
WII hideout: garage type=16 open foot=1 car=0 stored=0 max=4 state=3 at t=15532
WII hideout: garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528
WII hideout: garage type=16 full branch stored=4 max=4 door=1 nearDoor=1 at t=30030

revc76-gate-koth:
WII coop: king of the hill on at -1524 -1135
WII coop: king of the hill to player 1, +$1000 (89990 ms held)
WII coop: king of the hill off (over)
WII coop: the party wall is back

revc76-gate-toyrace-driven:
WII coop: rc race on
WII coop: rc race to player 3, +$1000
WII coop: rc race off (over)

revc76-gate-danceoff:
WII coop: dance-off, 64 hits
WII coop: dance-off prompts jump=102 duck=93 nod=101
WII coop: dance-off to player 1, +$1128
WII coop: dance-off off (over)

revc76-gate-smuggling:
WII coop: smuggling run on
WII coop: drop 1, 4 crates
WII coop: drop 2, 4 crates
WII coop: drop 3, 2 crates
WII coop: smuggling run off (delivered)
WII coop: the party wall is back

revc76-gate-cnr:
WII coop: cops & robbers on
WII coop: case to player 1
WII coop: case delivered by player 1

revc76-gate-copshift:
WII coop: cop shift on
WII coop: case open
WII coop: case lost (leash)
WII coop: cop shift off (siren off)
WII coop: the party wall is back
WII drive geo: base=0.870 z=15.448 colz=-15.45,-15.45,-15.45,-15.45 nz=1.00,1.00,1.00,1.00 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=10591
```

## 8. SD restore, cleanup, and not covered

SD `/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` were restored
through PyFatFS (`revc73-restore-sd.py`) and verified read-only
(`revc58-check-sd.py`):

```
/APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
/APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process remained on `dolphin-profile-revc27`. After extracting
the manifest/hashes, all 25 `dolphin-revc56-revc76-*.log` files
(37,319,089 B total) were deleted; `revc76-log-manifest.txt`,
`revc76-evidence.txt`, the runner stdout copies `revc76-run-*.txt`,
`revc76-release-gate.txt`, `revc76-build-final.log`,
`revc76-tests-output.txt`, `revc76-gates-summary.txt`,
`revc76-diag-summary.txt`, `revc76-mut/results.json` and `revc76-mut.log`
remain under `C:/Users/sherv/AppData/Local/Temp/opencode/`. The worktree has
only the pre-existing untracked `build-log.txt` and `build-wii-release/`
besides the committed fix and this docs commit.

Not covered: real Wii hardware (frame cost, audio/speaker, real Wiimotes);
property purchase / `CHANGE_GARAGE_TYPE` / `main.scm` (unchanged from
REVC-72/74); arbitrary off-map terrain or routes outside the airport
ramp/apron, Ocean Beach respray, respray index 2 and bomb shop index 9;
`CBoat` models other than the harness model 182 or boat gameplay/cutscene
`ExtinguishCarFire` callers (the boat branch was exercised through the
diagnostic op that calls `ExtinguishCarFire` directly); a runtime
`ExtinguishCarFire` call on a bike (covered by source pins; the garage
`Fix()` and timeout reset are runtime-verified); normal release
`CBike` spawn/cheat surface (the release still has no documented Wii route to
spawn or seat a bike, so `CBike` evidence comes from the temp diagnostic
harness on the fixed source); other garage types with a burning bike; and
cars/other vehicle classes beyond the audited timer paths.
