# REVC-65: call-site audit of the pure party headers

Scope: every call site in `src/` of `PartyPed.h`, `GarageParty.h`, `PartyFight.h`,
`PartyWorld.h`, `PartyVehicle.h` and `PartyReplay.h`, at the start of the unit
(coop-debug `9edaf9b1`).  That is nine translation units and 38 engine call
sites (plus the small party helpers beside them):

- `src/control/Garages.cpp` (`GarageParty.h`)
- `src/control/Replay.cpp` (`PartyReplay.h`)
- `src/core/PlayerInfo.cpp` (`PartyVehicle.h`)
- `src/core/Streaming.cpp` + `src/core/World.cpp` (`PartyWorld.h`)
- `src/peds/CopPed.cpp` (`PartyVehicle.h`)
- `src/peds/PedAI.cpp` (`PartyPed.h`)
- `src/peds/PedFight.cpp` (`PartyFight.h`)
- `src/vehicles/Automobile.cpp` (`PartyVehicle.h`)

Method: each call was checked for (1) the meaning of every flag/length/slot
argument against the pure rule, (2) the player-slot loop and its bounds/count,
(3) the distance/radius boundary against the stock single-player test, and
(4) single-player equivalence (only slot 0 present must behave as the stock
code did).

**Result: two real call-site defects found and fixed, both in
`src/control/Garages.cpp`; one missing pure rule extracted
(`GaragePartyStrictlyWithin` in `src/core/GarageParty.h`) with a new host test
`tests/wii_garage_hideout_test.cpp`.  All 20 host tests pass, the release was
rebuilt, and a hidden muted Dolphin garage rehearsal exited 0 with 0 fault
markers.**

## Findings and fixes

### 1. Hideout `GS_FULLYCLOSED` mixed two distance metrics for the party vehicle

`CGarage::Update` computes the outer opening radius with
`PartyGarageMembers(this, hideoutMembers, false)`, i.e.
`CalcDistToGarageRectangleSquared`, exactly like the stock
`CalcDistToGarageRectangleSquared(FindPlayerCoors())`, and tests the party with
`GaragePartyWithin` (on-foot 2.8 m, in-car 10 m).  The inner "no room" branch
then built `hideoutVehicles` with `PartyGarageVehicles(this, hideoutVehicles,
true)`, which used `CalcSmallestDistToGarageDoorSquared`, and rejected the
nearest vehicle when its **door** distance exceeded 10 m.

A party car inside/at the garage rectangle could therefore pass the outer
rectangle test but have no `partyVeh` in the inner branch.  With a full garage
the `!onFootAtDoor && partyVeh != nil && CountCarsInHideoutGarage >= max`
branch was skipped, and the next `else if (RestoreCarsForThisHideout(...))`
opened the garage instead of showing the "no room" message.  In single-player
the stock code simply tested `FindPlayerVehicle() && CountCarsInHideoutGarage
>= max` once the outer test had passed, so this also changed non-coop
behaviour at that boundary.

Fix (`src/control/Garages.cpp`):

- `PartyGarageVehicles` now always fills the garage-rectangle squared distance
  (the unused `toDoor` boolean was removed), so the member radius test, the
  nearest-vehicle selection and the 10 m filter all use the same metric.
- Both callers (`GS_OPENED` and `GS_FULLYCLOSED`) use the rectangle metric;
  `CarAtTheDoor` still uses the door distance where it is genuinely looking
  for the car at the collector's door.

### 2. Hideout `GS_FULLYCLOSED` opening boundary was inclusive, stock was strict

The stock opening test is
`distance < SQR(DISTANCE_TO_OPEN_HIDEOUT_GARAGE_ON_FOOT) ||
 distance < SQR(DISTANCE_TO_OPEN_HIDEOUT_GARAGE_IN_CAR) && FindPlayerVehicle()`.
REVC-61 replaced it with `GaragePartyWithin`, whose contract is inclusive
(`distanceSq <= radiusSq`) to match the stock closing tests that use
`distance > SQR(radius)`.  At exactly the opening radius the new caller opened
the hideout garage when the stock code did not.

Fix:

- Added `GaragePartyStrictlyWithin` in `src/core/GarageParty.h`: the same
  per-seat radius selection, null/count clamping and negative/NaN distance
  rejection, but the match is `distanceSq < radiusSq` and non-positive radius
  behaviour is preserved (`radiusSq >= 0.0f`; zero radius matches nobody).
- `GS_FULLYCLOSED`'s outer open test and its `onFootAtDoor` test now call
  `GaragePartyStrictlyWithin`.  All closing checks keep `GaragePartyWithin`
  (inclusive), which is exact for the stock `distance > SQR(radius)` tests.
- Added `tests/wii_garage_hideout_test.cpp` covering the inclusive/strict
  contrast at the exact on-foot and in-car boundaries, zero radius, per-seat
  radius selection, absent players/other slots, negative/NaN distances and
  radii, null arrays, negative/INT_MIN/INT_MAX counts and count clamping at 4.

## Per-file call-site audit

Line numbers are the fixed tree (`f772c771`).

| File | Site | Rule / helper | Finding |
|---|---|---|---|
| `Garages.cpp` | `PartyDriverSlotForVehicle` 50-62 (used by `WhichPlayersCar`, `PedInCarToWorkOn`) | `GarageWorkingPlayerSlot` | Correct: present flag for live ped, inVehicle only for `m_pMyVehicle == veh`, isDriver only when `veh->pDriver == ped`; slot array length `NUMPLAYERS`, count 4.  Single-player returns slot 0 for driver or passenger; nil/non-player vehicle falls back to `-1`/`FindPlayerPed()` as before.  No change. |
| `Garages.cpp` | `PartyGaragePlaces` 86-109 → `IsPlayerOutsideGarage` 1563-1568, `IsPlayerEntirelyInsideGarage` 2868-2872 | `GaragePartyOutside/Inside`, `GaragePlayerOutside/Inside` | Correct: compacts only present players (`count <= 4`), in-vehicle uses vehicle outside/inside, on-foot uses ped; absent slots are not passed; vacuous answers match nobody-present guards.  No change. |
| `Garages.cpp` | `PartyGarageMembers` 114-138 → collector 969-976, hideout `GS_OPENED` 1225-1250, `GS_FULLYCLOSED` 1268-1297 | `GaragePartyWithin` / new `GaragePartyStrictlyWithin` | Slot-indexed array, `present=false` for absent slots; `inVehicle` set only with a non-nil vehicle; position matches `FindPlayerCoors` (vehicle position when seated, ped position otherwise); `toCentre` Chebyshev distance matches the stock collector `Abs(x)+Abs(y)` close test.  Hideout opening converted to strict (defect 2); close/force-close/collector remain inclusive and match stock `>`.  No other change. |
| `Garages.cpp` | `PartyGarageVehicles` 143-157 → hideout `GS_OPENED` 1227-1233, `GS_FULLYCLOSED` 1279-1291 | `GarageNearestVehicleSlot` | Defect 1 fixed: all uses now rectangle distance; only present in-vehicle entries set `inVehicle` and `distanceSq`; nearest tie keeps the lower slot; filter rejects vehicles outside the same radius as the member test. |
| `Garages.cpp` | `PartyClearsDoor` 161-175 | `GaragePlayerClearsDoor`, `GaragePartyClearsDoor` | Correct: one bool per slot, absent players false, door pointer nil handled; `onDoor`/jump/fall/!standing match stock.  No change. |
| `Garages.cpp` | `CarAtTheDoor` 1624-1640 | `GarageNearestVehicleSlot` | Correct: builds present/in-vehicle entries with `CalcSmallestDistToGarageDoorSquared`, nearest wins, returned ped is guaranteed present/in-vehicle.  No change. |
| `Garages.cpp` | Respray/bomb-shop pad freeze 482-587, 656-776; `CenterCarInGarage` 2495-2500 | `GarageFrozenPadSlot`, `GarageCentreException` | Correct: `PlayerNumberOfPed(driver)-1` maps slot 0..3 to pad 0/2/3/4, invalid driver falls back to pad 0; working entity wins over player-1 fallback.  No change. |
| `Replay.cpp` | `ProcessPedUpdate` 606, 610; `PlayBackThisFrameInterpolation` 1073, 1085-1096 | `PartyReplayPedTypeIsPlayer` | Correct: 0..3 equals `PEDTYPE_PLAYER1..4`; partner headers build `CPlayerPed`, set their own pedtype and fear flags, refresh move anims and look-around visibility through the rule; non-player pedtypes still build `CCivilianPed`.  Single-player path unchanged.  No change. |
| `PlayerInfo.cpp` | `CPlayerInfo::Process` 441-465 | `PartyUpsideDownCounterStep`, `PartyUpsideDownIgnites` | Correct: `Process` is called only for `Players[PlayerInFocus]` (`World.cpp:2102`, slot 0 kept); the loop covers slots 0..3 once per 32nd frame, uses each slot's own `m_pPed`/vehicle, and passes slot 0..3.  Conditions (`< 0.0f`, `< 0.05f`, car/boat, not in water, `< -0.5f`), reset and `> 6` threshold match stock exactly.  No change. |
| `Streaming.cpp` | `DeleteRwObjectsBehindCameraInSectorList` 3350-3362 | `PartyWorldAnyPlayerOnSurface` | Correct: per-entity `onSurface[NUMPLAYERS]`, nil-ped false, compared against all four players' `m_pCurSurface`; rule count 4 clamps safely.  No change. |
| `World.cpp` | `RemoveEntityInsteadOfProcessingIt` 1545-1558 | `PartyWorldPedIsKept` | Correct: `CCoop::GetPlayerIndex(ent)` maps any player's ped pointer to 0..3; those are detached (`Remove`) rather than deleted; NPC peds (-1) still go to `CPopulation::RemovePed`.  No change. |
| `CopPed.cpp` | `CCopPed::ScanForCrimes` 286-301 | `PartyVehicleAlarmNear` | Correct: all four slots, skips nil/not-in-vehicle/nil vehicle, passes valid slot, `IsCar()`, `IsAlarmOn()`, actual distanceSq and 20.0f; strict `< 400` matches stock `sq(20.0f)`; wanted applied to player 1 and loop breaks.  No change. |
| `PedAI.cpp` | `ReactToPointGun` 2219-2226 | `PartyLeaderIsPlayer` | Correct: `m_leader` non-nil guard; any player leader slot 0..3 returns; NPC leader clears as stock; single-player player 1 identical.  No change. |
| `PedAI.cpp` | `ReactToAttack` 2321-2322 | `PartyLeaderIsPlayer` | Correct: De Morgan equivalent to stock `(!m_leader || FindPlayerPed() != m_leader)` for one player, and now also treats partner leaders as human leaders; attacker must still be a ped.  No change. |
| `PedAI.cpp` | `PartyAttackPlayerSlot` 68-84 + `RegisterThreatWithGangPeds` 5492-5501 | `PartyThreatIgnored`, `PartyLeaderIsPlayer` | Correct: ped attacker uses `IsPlayer()`+slot; vehicle prefers player driver then scans `pPassengers[0..m_nNumMaxPassengers)` (array size 8), matching stock `FindPlayerPed`/`FindPlayerVehicle` for single player and covering partner driver/passenger; argument order matches the rule; `attackerIsPlayerPed` is true only for player peds; leader first.  No change. |
| `PedFight.cpp` | `FightStrike` 2137-2150 | `PartyFightObjectiveMatches` | Correct: objective slot computed from `m_pedInObjective`, candidate from `nearPed`; player objective accepts only that player, NPC/nil objective accepts every candidate as stock.  No change. |
| `PedFight.cpp` | `CollideWithPed` 3517-3521, 3555-3559 | `PartyFightObjectiveMatches`, `PartyFightSamePlayerTarget` | Correct: objective/collider slots map both players; player objective only matches that player, NPC/nil objective keeps stock branch; melee-list cleanup uses objective slot and collider's objective slot (outer branch guarantees same target pointer).  No change. |
| `Automobile.cpp` | `VehicleDamage` 4482-4498 | `PartyLawRamRaisesWanted` | Correct: attacker is a vehicle checked before dereference; slot is player 1's vehicle argument (any seat, matching `FindPlayerVehicle`) or a player driver (matching `PartyVehicleIsParty`'s "partner at the wheel"); flags map to law enforcer, not abandoned, attacker speed >= victim and > 0.1f exactly as stock.  Single-player identical.  No change. |
| `Automobile.cpp` | `ScanForCrimes` 5477-5492 | `PartyVehicleAlarmNear` | Correct: same four-slot loop and 20 m strict rule as `CopPed.cpp`; wanted set on player 1 as stock; break on first match.  No change. |

## Host tests (20: the 19 existing plus the new one)

Command: `C:/devkitPro/msys2/usr/bin/bash.exe /c/Users/sherv/AppData/Local/Temp/opencode/revc65-tests.sh`
(same MSYS loop as REVC-62/63/64, with `-I src/wii-port` for
`wii_memguard_test` and `-I tests/speaker_stub -I src/wii-port -g` for
`wii_speaker_test`).

```
wii_arena_clear_test : exit=0 : arena clear tests: all passed
wii_arm_gesture_test : exit=0 : arm gesture tests: all passed
wii_dance_prompt_test : exit=0 : dance prompt tests: all passed
wii_death_arrest_test : exit=0 : death/arrest tests: all passed
wii_garage_hideout_test : exit=0 : garage hideout tests: all passed
wii_garage_party_test : exit=0 : garage party tests: all passed
wii_memguard_test : exit=0 :
wii_party_fight_test : exit=0 : party fight tests: all passed
wii_party_pad_test : exit=0 : party pad tests: all passed
wii_party_ped_test : exit=0 : party ped tests: all passed
wii_party_replay_test : exit=0 : party replay tests: all passed
wii_party_source_test : exit=0 : party source tests: all passed
wii_party_vehicle_test : exit=0 : party vehicle tests: all passed
wii_pedtype_test : exit=0 : pedtype tests: all passed
wii_pitch_spot_test : exit=0 :
wii_rc_result_test : exit=0 :
wii_run_target_test : exit=0 :
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_speaker_test : exit=0 : scenario clip_lifecycle checks=18 failures=0 | scenario warmup_pending_plays checks=5 failures=0 | scenario priority checks=5 failures=0 | scenario warmup_timeout checks=4 failures=0 | scenario call_basic checks=17 failures=0 | scenario call_resampling checks=12 failures=0 | scenario call_waits_for_ring checks=7 failures=0 | scenario call_consecutive checks=7 failures=0 | scenario ownership checks=11 failures=0 | scenario channel_switch checks=6 failures=0 | scenario state_loss_recovery checks=7 failures=0 | scenario pending_age checks=5 failures=0 | scenario protocol_constants checks=20 failures=0 | scenario warmup_deadline checks=5 failures=0 | scenario powerdown_and_abort checks=14 failures=0 | scenario call_guards checks=28 failures=0 | scenario call_encoding checks=9 failures=0 | scenario call_buffers checks=13 failures=0 | scenario wake_and_modes checks=6 failures=0 | scenario partner_handoff checks=3 failures=0 | scenario priority_refresh checks=4 failures=0 | scenario pending_age_bounds checks=6 failures=0 | scenario state_loss_pending checks=6 failures=0 | scenario linger_after_stream checks=9 failures=0 | wii_speaker: 227 checks, 0 failures - all tests passed
wii_venue_search_test : exit=0 :
count 20 failed 0
```

## Release identity

Built from code commit `f772c771e01968f99f45fe400149d08d57f3415d` with
`/usr/bin/cmake --build build-wii-release --target reVC -j4` in MSYS bash
(configured `REVC_WII_MEMSET_GUARD=OFF`).  Exact
`revc44-release-gate.py` output:

```
file build-wii-release/src/reVC.elf bytes 37484864
raw sha256 c087fc216aea847b4ff33a08193fc0e9d84740737f8bf3db1f2399ee0701f7f9
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4683468 memsz=4683468 flags=5
PT_LOAD[2] off=4699616 vaddr=0x8047b5e0 filesz=763280 memsz=763280 flags=6
PT_LOAD[3] off=23408 vaddr=0x80535b70 filesz=0 memsz=3949760 flags=6
loadable bytes 5446748
raw loadable sha256 d731aec4fc2b474f0e0b9d0b974278b546c542fdcd084a670ed77d5b3a9a0393
stamp 'Dec 25 2026 05:43:45 UTC' git sha 'f772c771e01968f99f45fe400149d08d57f3415d'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 05:43:45 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of 'f772c771e01968f99f45fe400149d08d57f3415d' -> NUL bytes
normalized loadable sha256 ef9fee54530c40dbdec11b3bf0bb3d197c1a8a2582ac14c238b3e642816c3dc3
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

- ELF `build-wii-release/src/reVC.elf`: **37,484,864 bytes**, MD5
  `30BD97EFFE40BA232D1B05590835614E`, SHA256
  `c087fc216aea847b4ff33a08193fc0e9d84740737f8bf3db1f2399ee0701f7f9`.
- DOL `build-wii-release/src/reVC.dol`: **5,447,056 bytes**, MD5
  `FCE6F9B25DE6ABEF604749410CDEB95E`, SHA256
  `259396893465bcfaa6df2bcb0c40ae708ffed7c25e34f68cb65691af8f4cc1ef`.
- Against the REVC-64 baseline (ELF 37,485,240 B MD5
  `8B2BE99ADE547C22BDD47C385320C87D`, DOL 5,447,184 B MD5
  `576DBD3A74D27BAEAEE50E096EBC4A56`): ELF **-376 bytes**, DOL **-128 bytes**.

## Hidden muted Dolphin rehearsal

Code changes affect `CGarage::Update` at runtime, so the rebuilt release ELF
was rehearsed in the hidden muted Dolphin profile `dolphin-profile-revc27`
using the garage-driver script (`revc61-garage-passenger.txt`, 1,088 bytes,
SHA256 `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6`)
and `autotest.txt` `4 120` (5 bytes, SHA256
`e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac`).

Command:

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\sherv\AppData\Local\Temp\opencode\revc56-run.ps1 -Name 'revc65-callsite-garage' -MaxSeconds 240 -Elf 'C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf'
```

Runner result: `name=revc65-callsite-garage killed=False exitCode=0 elapsed=81.8s`.
Log:
`C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc65-callsite-garage.log`,
1,401,221 bytes, 13,850 lines, SHA256
`67C18E21F26C60CF4A145F5676C68B3260D400281BC3426264B285EC5D616195`.

Key lines:

```
449:45:08:875 Core\Boot\Boot.cpp:546 N[BOOT]: Booting from executable: C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
1283:45:10:397 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 4 player(s), 120 s of free roam, then quit
6706:45:14:025 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: base set
6710:45:14:048 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: session on
7779:45:16:430 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
9055:45:29:575 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray on player 2's car
9057:45:29:575 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray froze player 2's controls
10464:45:32:301 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: garage released controls
14720:46:12:473 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 120 s played, quitting
14955:46:13:127 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

Fault markers: `Invalid read` 0, `Invalid write` 0, `VK_ERROR_DEVICE_LOST`
0, `HLE_OS.cpp.*PANIC` 0, `CoreTiming.*assert` 0.  No Dolphin process using
the `dolphin-profile-revc27` profile was left running.

The SD image was restored with `revc45-sd.py put` from the saved originals
(`revc61-sd-orig-*.bin`) and verified with `revc58-check-sd.py`:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

## Not covered by REVC-65

- The rehearsal exercised the Pay'n'Spray garage path (partner driving, player
  1 passenger, controls frozen/released).  No scripted run was added for the
  hideout `GS_FULLYCLOSED` opening boundary or the full-garage "no room"
  message; those fixes are compiled into the release and pinned by
  `wii_garage_hideout_test`, while the surrounding call sites were audited
  statically.
- The previously documented hardware-only checks (real Wii frame cost, Wiimote
  speaker, VRes/remote reconnection, four physical controllers) remain
  uncovered.
- Non-call-site player-1-only reads in these files remain classified as by
  design in REVC-61/62/63 (shared camera/HUD/wallet/wanted/save, mission and
  replay content).
