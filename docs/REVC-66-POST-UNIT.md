# REVC-66: post-unit sweep of REVC-65

Scope: the new pure rule `GaragePartyStrictlyWithin` in `src/core/GarageParty.h`, its
new host test `tests/wii_garage_hideout_test.cpp`, and the changed hideout garage call
sites in `src/control/Garages.cpp` (`PartyGarageVehicles` metric and the strict opening
tests in `GS_FULLYCLOSED`), at coop-debug `319a0a6f` (release built from `f772c771`).

**Result: no source defect found. One host-test gap was closed (slot 4 under the
count clamp), plus one call-site test was added to pin the `Garages.cpp` metric and
strict-opening invariants. All 21 host tests pass. The release ELF/DOL are unchanged
from REVC-65 `f772c771`; a clean hidden muted Dolphin rehearsal passed with 0 fault
markers and the SD inputs were restored and verified. The hideout `GS_FULLYCLOSED`
branch itself is not reachable from the autotest script/directives (precise blocker
and unblock conditions below).**

## 1. Mutation audit: `GaragePartyStrictlyWithin`

Mutants were applied to a temporary copy of `GarageParty.h`
(`C:\Users\sherv\AppData\Local\Temp\opencode\revc66-mut\headers`), one condition
per mutant, scoped to the body of `GaragePartyStrictlyWithin`. The tests were compiled
with `-I <mutants>` placed before `-I src/core` (driver:
`C:\Users\sherv\AppData\Local\Temp\opencode\revc66_mutate.py`, results:
`revc66-mut\results.json`). No mutant touched the repo.

**Totals: 22 single-condition mutants, 16 KILLED, 6 EQUIVALENT (proved), 0 unexplained
survivors.**

A first pass left one non-equivalent survivor, `S08_clamp_3` (`count = 4` -> `count = 3`),
because the test checked slot 2 under clamping but not slot 4. That was a genuine test
gap in the new rule, not a code bug: two cases were added to `wii_garage_hideout_test.cpp`
(slot 4 index 3 present with count 5 and INT_MAX), after which `S08` is KILLED. The
remaining survivors are the six equivalents below, checked exhaustively by
`C:\Users\sherv\AppData\Local\Temp\opencode\revc66_equivalence.py` (0 differences
each).

| # | Mutant | Single-condition change | Result | Failing assertion / proof |
|---:|---|---|---|---|
| 1 | `S01_strict_lt_le` | `if(radiusSq >= 0.0f && members[i].distanceSq < radiusSq)` -> `if(radiusSq >= 0.0f && members[i].distanceSq <= radiusSq)` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict open boundary: strict rule does not open at the on-foot boundary \| FAIL: hideout strict open boundary: strict rule does not open at the in-car boundary \| FAIL: hideou... |
| 2 | `S02_drop_null_guard` | `if(members == 0 \|\| count <= 0)` -> `if(count <= 0)` | KILLED | wii_garage_hideout_test: exit=139 KILLED (no FAIL line; crash/UB): /opt/devkitpro/msys2/usr/bin/bash: line 1: 786265 Segmentation fault         /c/Users/sherv/AppData/Local/Temp/opencode/revc66-mut/bin/S02_drop_null_guard_wii_g... |
| 3 | `S03_drop_count_guard` | `if(members == 0 \|\| count <= 0)` -> `if(members == 0)` | EQUIVALENT (proved) | Equivalent: with a non-null array, `count <= 0` makes the loop run zero times and the function returns false; null with any count still returns false via `members == 0`. Exhaustive counts -100..100 x all 5-slot present masks x distances, plus null: 0 differences. |
| 4 | `S04_count_le_lt` | `if(members == 0 \|\| count <= 0)` -> `if(members == 0 \|\| count < 0)` | EQUIVALENT (proved) | Equivalent: at `count == 0` the loop/mutant both execute zero iterations and return false; negative counts return false either at the guard or after zero iterations; positive counts identical. Exhaustive counts -100..100 x present masks: 0 differences. |
| 5 | `S05_empty_return_true` | `if(members == 0 \|\| count <= 0)<br>return false;` -> `if(members == 0 \|\| count <= 0)<br>return true;` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict array guards: null members \| FAIL: hideout strict array guards: null members with zero count \| FAIL: hideout strict array guards: null members with INT_MAX count \| FA... |
| 6 | `S06_no_clamp` | `if(count > 4)<br>count = 4;<br>for(int i = 0; i < count; i++){` -> `for(int i = 0; i < count; i++){` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict array guards: count clamps to the four player slots \| FAIL: hideout strict array guards: INT_MAX count clamps to the four player slots |
| 7 | `S07_clamp_gt_ge` | `if(count > 4)<br>count = 4;` -> `if(count >= 4)<br>count = 4;` | EQUIVALENT (proved) | Equivalent: for every integer count, `count >= 4 ? 4 : count` equals `count > 4 ? 4 : count` (count 4 maps to 4 either way). Exhaustive counts -100..100 x present masks: 0 differences. |
| 8 | `S08_clamp_3` | `if(count > 4)<br>count = 4;` -> `if(count > 4)<br>count = 3;` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict array guards: count clamps to four and still sees partner 4 \| FAIL: hideout strict array guards: INT_MAX count clamps to four and still sees partner 4 |
| 9 | `S09_clamp_5` | `if(count > 4)<br>count = 4;` -> `if(count > 4)<br>count = 5;` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict array guards: count clamps to the four player slots \| FAIL: hideout strict array guards: INT_MAX count clamps to the four player slots |
| 10 | `S10_loop_le` | `for(int i = 0; i < count; i++){` -> `for(int i = 0; i <= count; i++){` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict open boundary: strict in-car test is not rescued by the on-foot radius \| FAIL: hideout strict radius selection: in a vehicle uses the in-car radius, not the on-foot o... |
| 11 | `S11_loop_skip_last` | `for(int i = 0; i < count; i++){` -> `for(int i = 0; i < count - 1; i++){` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict open boundary: strict rule opens just inside the on-foot radius \| FAIL: hideout strict open boundary: strict rule opens just inside the in-car radius \| FAIL: hideout ... |
| 12 | `S12_drop_present` | `if(!members[i].present \|\| !(members[i].distanceSq >= 0.0f))` -> `if(!(members[i].distanceSq >= 0.0f))` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict party slots: partner 2 at the boundary does not open \| FAIL: hideout strict party slots: nobody present matches nobody \| FAIL: hideout strict array guards: count clam... |
| 13 | `S13_drop_distance_guard` | `if(!members[i].present \|\| !(members[i].distanceSq >= 0.0f))` -> `if(!members[i].present)` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict invalid values: negative and NaN distances are ignored |
| 14 | `S14_distance_ge_gt` | `if(!members[i].present \|\| !(members[i].distanceSq >= 0.0f))` -> `if(!members[i].present \|\| !(members[i].distanceSq > 0.0f))` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict open boundary: strict positive radius matches zero distance \| FAIL: hideout strict invalid values: NaN on-foot radius does not affect an in-car member \| FAIL: hideout... |
| 15 | `S15_distance_nan_passes` | `if(!members[i].present \|\| !(members[i].distanceSq >= 0.0f))` -> `if(!members[i].present \|\| members[i].distanceSq < 0.0f)` | EQUIVALENT (proved) | Equivalent: a NaN distance passes `distanceSq < 0.0f` as false and then fails the strict `distanceSq < radiusSq` comparison for every radius (including NaN/inf); negative distances are still rejected. Exhaustive float grid (-inf..+inf, -0, 0, NaN) for distance and both radii: 0 differences. |
| 16 | `S16_present_inverted` | `if(!members[i].present \|\| !(members[i].distanceSq >= 0.0f))` -> `if(members[i].present \|\| !(members[i].distanceSq >= 0.0f))` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict open boundary: strict rule opens just inside the on-foot radius \| FAIL: hideout strict open boundary: strict rule opens just inside the in-car radius \| FAIL: hideout ... |
| 17 | `S17_swap_radius` | `const float radiusSq = members[i].inVehicle ? inCarRadiusSq : onFootRadiusSq;` -> `const float radiusSq = members[i].inVehicle ? onFootRadiusSq : inCarRadiusSq;` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict open boundary: strict rule opens just inside the on-foot radius \| FAIL: hideout strict open boundary: strict on-foot test is not rescued by the in-car radius \| FAIL: ... |
| 18 | `S18_drop_radius_guard` | `if(radiusSq >= 0.0f && members[i].distanceSq < radiusSq)` -> `if(members[i].distanceSq < radiusSq)` | EQUIVALENT (proved) | Equivalent: with distanceSq >= 0, a negative or NaN radius can never satisfy `distanceSq < radiusSq`; zero radius fails strict `<` for every valid distance. Exhaustive float grid for distance and both radii: 0 differences. |
| 19 | `S19_radius_ge_gt` | `if(radiusSq >= 0.0f && members[i].distanceSq < radiusSq)` -> `if(radiusSq > 0.0f && members[i].distanceSq < radiusSq)` | EQUIVALENT (proved) | Equivalent: `radius >= 0` can be tightened to `radius > 0` because the strict `<` match already rejects radius 0 (and negative/NaN) when distanceSq >= 0. Exhaustive float grid for distance and both radii: 0 differences. |
| 20 | `S20_radius_eq_zero` | `if(radiusSq >= 0.0f && members[i].distanceSq < radiusSq)` -> `if(radiusSq == 0.0f && members[i].distanceSq < radiusSq)` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict open boundary: strict rule opens just inside the on-foot radius \| FAIL: hideout strict open boundary: strict rule opens just inside the in-car radius \| FAIL: hideout ... |
| 21 | `S21_and_to_or` | `if(radiusSq >= 0.0f && members[i].distanceSq < radiusSq)` -> `if(radiusSq >= 0.0f \|\| members[i].distanceSq < radiusSq)` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict open boundary: strict rule does not open at the on-foot boundary \| FAIL: hideout strict open boundary: strict on-foot test is not rescued by the in-car radius \| FAIL:... |
| 22 | `S22_final_return_true` | `if(radiusSq >= 0.0f && members[i].distanceSq < radiusSq)<br>return true;<br>}<br>return false;<br>}` -> `if(radiusSq >= 0.0f && members[i].distanceSq < radiusSq)<br>return true;<br>}<br>return true;<br>}` | KILLED | wii_garage_hideout_test: exit=1 KILLED: FAIL: hideout strict open boundary: strict rule does not open at the on-foot boundary \| FAIL: hideout strict open boundary: strict on-foot test is not rescued by the in-car radius \| FAIL:... |

Witness that `S08` was non-equivalent before the added test: one present on-foot member
at index 3 with count 5, radiusSq 5, distanceSq 4 returns true from the real function and
false from the clamped-to-3 mutant. After the test addition, the mutant fails
`count clamps to four and still sees partner 4` and
`INT_MAX count clamps to four and still sees partner 4`.

## 2. Mutation audit: `Garages.cpp` call sites

`src/control/Garages.cpp` is an engine translation unit and is not compiled by the pure
header host tests, so reverting `PartyGarageVehicles` or the opening tests survived every
header test by construction. To make those call-site mutants killable, REVC-66 adds
`tests/wii_garage_metric_test.cpp`, a host test that pins the exact source invariants
that REVC-65 fixed (and lets a mutant copy be selected with `-DGARAGES_SOURCE=...`):
`PartyGarageVehicles` has no `toDoor` switch and always uses
`CalcDistToGarageRectangleSquared`, `GS_FULLYCLOSED` opens with
`GaragePartyStrictlyWithin` for both the outer and `onFootAtDoor` tests and passes no
extra metric flag to `PartyGarageVehicles`, and `CarAtTheDoor` still uses
`CalcSmallestDistToGarageDoorSquared`. Driver:
`C:\Users\sherv\AppData\Local\Temp\opencode\revc66_callmut.py`, results:
`revc66-callmut\results.json`.

| # | Mutant (`src/control/Garages.cpp`) | Result | Failing assertion |
|---:|---|---|---|
| 1 | `C01_vehicle_revert_door` | KILLED | FAIL: PartyGarageVehicles uses the garage rectangle metric \| FAIL: PartyGarageVehicles does not use the collector door metric |
| 2 | `C02_hideout_outer_inclusive` | KILLED | FAIL: GS_FULLYCLOSED opening has no inclusive rule left |
| 3 | `C03_hideout_onfoot_inclusive` | KILLED | FAIL: GS_FULLYCLOSED onFootAtDoor uses the strict rule \| FAIL: GS_FULLYCLOSED opening has no inclusive rule left |
| 4 | `C04_caratdoor_rectangle` | KILLED | FAIL: CarAtTheDoor uses the collector door metric \| FAIL: CarAtTheDoor does not use the garage rectangle metric |

**Totals: 4 call-site mutants, 4 KILLED, 0 equivalent, 0 survivors.**

Note: this is a source-invariant regression test, not a behavioral substitute for the
pure header tests or the runtime rehearsal; it exists because the call site cannot be
linked into a host executable.

## 3. Host tests (21: the 20 existing plus the new metric test)

Command:
`C:/devkitPro/msys2/usr/bin/bash.exe /c/Users/sherv/AppData/Local/Temp/opencode/revc66-tests.sh`
(output in `revc66-tests-output.txt`). All 21 exit 0:

```
wii_arena_clear_test : exit=0 : arena clear tests: all passed
wii_arm_gesture_test : exit=0 : arm gesture tests: all passed
wii_dance_prompt_test : exit=0 : dance prompt tests: all passed
wii_death_arrest_test : exit=0 : death/arrest tests: all passed
wii_garage_hideout_test : exit=0 : garage hideout tests: all passed
wii_garage_metric_test : exit=0 : garage metric tests: all passed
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
wii_speaker_test : exit=0 : ... wii_speaker: 227 checks, 0 failures - all tests passed
wii_venue_search_test : exit=0 :
count 21 failed 0
```

## 4. Release identity

No `src/` file changed in REVC-66 (only tests and docs), so the release was not rebuilt
and remains the REVC-65 build from `f772c771e01968f99f45fe400149d08d57f3415d`
(`REVC_WII_MEMSET_GUARD=OFF`):

- ELF `build-wii-release/src/reVC.elf`: **37,484,864 bytes**, MD5
  `30BD97EFFE40BA232D1B05590835614E`, SHA256
  `c087fc216aea847b4ff33a08193fc0e9d84740737f8bf3db1f2399ee0701f7f9`.
- DOL `build-wii-release/src/reVC.dol`: **5,447,056 bytes**, MD5
  `FCE6F9B25DE6ABEF604749410CDEB95E`, SHA256
  `259396893465bcfaa6df2bcb0c40ae708ffed7c25e34f68cb65691af8f4cc1ef`.
- Both hashes were re-read on disk at REVC-66 and match the REVC-65 release record
  exactly.

## 5. Runtime evidence and the hideout `GS_FULLYCLOSED` blocker

The autotest path forces `CTheScripts::ScriptToLoad = 1`, which loads
`data/freeroam_miami.scm` instead of `main.scm`. Decoding that compiled script shows
21 `SET_GARAGE` instructions (opcode `0x0219`) with types: 5 `GARAGE_RESPRAY`, 13
`GARAGE_MISSION`, 1 `GARAGE_BOMBSHOP3` (4), 1 `GARAGE_FOR_SCRIPT_TO_OPEN_FOR_CAR` (23)
and 1 `GARAGE_FOR_SCRIPT_TO_OPEN_AND_CLOSE` (19). **None has a hideout type**
(`GARAGE_HIDEOUT_ONE..THREE` = 16..18, `GARAGE_HIDEOUT_FOUR..TWELVE` = 24..32), and the
script contains **zero `CHANGE_GARAGE_TYPE` instructions** (opcode `0x02FA`; the full
`main.scm` has the property-purchase calls that convert the 12 cave garages into
hideout types). The SD `input-script.txt` parser has directives for pad input,
calibrate, seek/seekball/seekrun/seekcase, taps, dancehit, warp, money, down, arrest,
attacks, hurt, cheat, speaker, replay, replaykey, save and load only -- there is no
garage-type, stored-car, max-stored-cars or vehicle-spawn directive. The existing
quicksave on the SD image was produced from the same free-roam script, so it also has
no hideout type.

Therefore in an autotest run `CGarage::Update` never enters the
`GARAGE_HIDEOUT_ONE..GARAGE_HIDEOUT_TWELVE` switch, and the `GS_FULLYCLOSED` opening /
no-room message branch at `Garages.cpp:1265-1300` cannot be reached from the available
SD script/directives. The full-message sub-branch additionally requires
`CountCarsInHideoutGarage >= FindMaxNumStoredCarsForGarage()` (stored cars start at 0
and the cap is 4), with `partyVeh != nil` and no player on foot at the door.

Unblock conditions (any one):
1. add a debug input-script step (or an autotest-listed script) that sets a garage's
   type/state and stored-car count, or ships a test save containing a hideout-type
   garage with 4 stored cars; and
2. make the path observable (a `GARAGE_LOG`/`SYS_Report` line on the
   `GS_FULLYCLOSED` open and `GA_21` message branches), since neither branch currently
   emits a log line the rehearsal could assert on.

As the post-unit regression rehearsal, the rebuilt release ELF was run hidden and muted
in profile `dolphin-profile-revc27` with the garage-driver script
(`revc61-garage-passenger.txt`, 1,088 B, SHA256
`b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6`) and
`autotest.txt` `4 120` (5 B, SHA256
`e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac`):

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\sherv\AppData\Local\Temp\opencode\revc56-run.ps1 -Name 'revc66-post-sweep-garage2' -MaxSeconds 240 -Elf 'C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf'
```

Runner result: `name=revc66-post-sweep-garage2 killed=False exitCode=0 elapsed=66.6s`.
Log:
`C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc66-post-sweep-garage2.log`,
1,364,646 bytes, 13,546 lines, SHA256
`f10a8fafe1572fb697b82d08027cd3846c2d878c520313b8bfa604c9d42988df`.

Key lines:

```
447:03:36:178 Core\Boot\Boot.cpp:546 N[BOOT]: Booting from executable: .../build-wii-release/src/reVC.elf
1245:03:36:967 ... WII autotest: 4 player(s), 120 s of free roam, then quit
6558:03:38:475 ... WII input: base set
6562:03:38:501 ... WII coop: session on
7588:03:39:667 ... WII coop: player 2 in
8790:03:52:327 ... WII coop: respray on player 2's car
8792:03:52:328 ... WII coop: respray froze player 2's controls
10137:03:54:247 ... WII coop: garage released controls
14423:04:33:544 ... WII autotest: 120 s played, quitting
14425:04:33:544 ... WII game boot: exiting
14650:04:34:031 ... Stop ---- Shutdown complete ----
```

Fault markers: `Invalid read` 0, `Invalid write` 0, `VK_ERROR_DEVICE_LOST` 0,
`HLE_OS.cpp.*PANIC` 0, `CoreTiming.*assert` 0. An earlier launch of the same setup was
cut off at 102.7 s game time without a shutdown line (exitCode -1, 0 fault markers) and
was rerun cleanly; the log above is the completed run. No Dolphin process using the
`dolphin-profile-revc27` profile was left running.

The SD image was restored with `revc45-sd.py put` from the saved originals
(`revc61-sd-orig-*.bin`) and verified with `revc58-check-sd.py`:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

## Not covered

- The hideout `GS_FULLYCLOSED` opening and full-message branches remain runtime
  unreachable in autotest (blocker and unblock conditions above); they are covered by
  `wii_garage_hideout_test` for the pure rule and `wii_garage_metric_test` for the call
  site only.
- Hardware-only checks (real Wii frame cost, Wiimote speaker, VRes/remote
  reconnection, four physical controllers) remain blocked as before.
- The previous REVC-65 call-site audit remains the reference for the other 38 call
  sites; this sweep mutated only the newly added rule and the two changed hideout
  invariants.
