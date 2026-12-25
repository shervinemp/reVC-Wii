# REVC-67: hideout `GS_FULLYCLOSED` runtime validation

Scope: unblock the REVC-66 hideout-garage gap (`src/control/Garages.cpp` hideout
open/full-message branches and `src/control/Garages.cpp`/`Garages.h` stored-car
seeding), add debug-only input-script hooks in `src/wii-port/WiiPad.cpp`, and
validate the hideout `GS_FULLYCLOSED` path in a hidden muted Dolphin run on the
release rebuilt from the committed tree.

**Result: no source defect found. All 22 host tests pass. The rebuilt release
ELF/DOL were rehearsed in the hidden muted Dolphin profile and exercised the
strict on-foot and in-car boundaries (no open at exact equality, open just
inside), the partner on-foot/in-car party paths, and the full-garage GA_21
message branch with 4 stored cars. 0 fault markers; the SD inputs were restored
and verified.**

Code commit: `5f3e60c9237dc2ad412fe2733bfad17d213b7f7f` (`test: add hideout garage
rehearsal hooks and branch logs (REVC-67)`).

## 1. Debug-only hooks and observability added

All hooks run only when the SD `input-script.txt` contains the new step; without
them the script table and normal non-script gameplay are untouched.

| Hook / log | Where | Effect |
|---|---|---|
| `gset <start_ms> <garage> <type> [max_stored] [stored_cars]` | `src/wii-port/WiiPad.cpp` (`SCRIPT_GSET`, `ApplyGarageSet`) | Turns an existing free-roam garage into the given type in `GS_FULLYCLOSED` (door pos 0, deactivated cleared), sets `m_nMaxStoredCars`, and seeds/clears that hideout's four `aCarsInSafeHouses` slots with `CStoredCar::SetModelForDebug(MI_CHEETAH)`. Logs garage index/type/state/max/stored/bounds/door pointers. |
| `glog <start_ms> <garage>` | `src/wii-port/WiiPad.cpp` (`SCRIPT_GLOG`, `ApplyGarageLog`) | One-shot snapshot of type/state/max/stored/bounds/door position, each player's position/in-vehicle flag/rectangle `distSq`, and the strict verdict from `GaragePartyStrictlyWithin` (`strict`, `onFootDoor`). |
| `hcar <start_ms> <player> <x> <y>` | `src/wii-port/WiiPad.cpp` (`SCRIPT_HCAR`, `ApplyHcar`) | Loads `MI_CHEETAH`, spawns it as a static parked car at the exact ground point and seats the player as driver via `WarpPedIntoCar`. The static flag keeps the test car's position exact (a moving car settles a few millimetres and would turn an equality position into a point just inside it). |
| `CStoredCar::SetModelForDebug(int32 model)` | `src/control/Garages.h` | Clears the stored-car fields and sets a non-zero model index so `HasCar()` counts the seeded stored car. |
| `WII hideout: garage type=%d open foot=%d car=%d stored=%d max=%d state=%d at t=%u` | `src/control/Garages.cpp` hideout `GS_FULLYCLOSED` open branch | Logged when `RestoreCarsForThisHideout` succeeds and the garage transitions to `GS_OPENING`. |
| `WII hideout: garage type=%d full branch stored=%d max=%d door=%d nearDoor=%d at t=%u` | `src/control/Garages.cpp` hideout full-garage branch | Edge-logged once per entry into the `!onFootAtDoor && partyVeh != nil && CountCarsInHideoutGarage >= max` branch. |
| `WII hideout: garage type=%d full message GA_21 stored=%d max=%d door=%d nearDoor=%d at t=%u` | `src/control/Garages.cpp` inside the GA_21 help-message block | Logged when the full-garage message is actually shown (same 18 s timer as stock). |

The only `Garages.cpp` gameplay-path change is extracting the existing
`nearDoor` distance into a local used by the same `if` conditions and putting
the existing `RestoreCarsForThisHideout` call in the same `else` path; the
condition values and state transitions are unchanged. The REVC-66 source
invariant test was updated to the new slice marker and pins the new log lines;
a new `tests/wii_garage_hook_test.cpp` pins the three script steps, the
stored-car setter and the static test-car setup.

## 2. Host tests (22: 21 existing plus `wii_garage_hook_test`)

Command:
`C:/devkitPro/msys2/usr/bin/bash.exe /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`
(output in `revc67-tests-output.txt`). All 22 exit 0:

```
wii_arena_clear_test : exit=0 : arena clear tests: all passed
wii_arm_gesture_test : exit=0 : arm gesture tests: all passed
wii_dance_prompt_test : exit=0 : dance prompt tests: all passed
wii_death_arrest_test : exit=0 : death/arrest tests: all passed
wii_garage_hideout_test : exit=0 : garage hideout tests: all passed
wii_garage_hook_test : exit=0 : garage hook tests: all passed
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
count 22 failed 0
```

## 3. Release identity

Built from committed tree `5f3e60c9237dc2ad412fe2733bfad17d213b7f7f` with
`/usr/bin/cmake --build build-wii-release --target reVC -j4` in MSYS bash
(`REVC_WII_MEMSET_GUARD=OFF`, verified in `CMakeCache.txt`). Exact
`revc44-release-gate.py` output:

```
file build-wii-release/src/reVC.elf bytes 37512932
raw sha256 1bfe1f3183b275eb8cbdb533a0bfa6fb244c54f141994822df7d2fc749f68b9c
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4687844 memsz=4687844 flags=5
PT_LOAD[2] off=4704000 vaddr=0x8047c700 filesz=764304 memsz=764304 flags=6
PT_LOAD[3] off=28816 vaddr=0x80537090 filesz=0 memsz=3950816 flags=6
loadable bytes 5452148
raw loadable sha256 cbace5ff9a348f2f5e34ccbb9c43355f9e38a52fe825a41ec2fc127c0b0f0528
stamp 'Dec 25 2026 06:26:37 UTC' git sha '5f3e60c9237dc2ad412fe2733bfad17d213b7f7f'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 06:26:37 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '5f3e60c9237dc2ad412fe2733bfad17d213b7f7f' -> NUL bytes
normalized loadable sha256 7ef16798348d7e954f2e8074b3ca290d6c05e4cc1a28f87e7b6e29febb4f6afe
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

- ELF `build-wii-release/src/reVC.elf`: **37,512,932 bytes**, MD5
  `BA7F1BD8596580D17BE697A965CE626A`, SHA256
  `1bfe1f3183b275eb8cbdb533a0bfa6fb244c54f141994822df7d2fc749f68b9c`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,432 bytes**, MD5
  `3A91A0F5704262B76F9CBFFA6770DCBD`, SHA256
  `8f9f35fd15c056e44b2d0f96bd2dbe3ba59113b73dd4017c41a803d426d189b0`.
- Delta vs REVC-66/65 baseline (ELF 37,484,864 B MD5
  `30BD97EFFE40BA232D1B05590835614E`; DOL 5,447,056 B MD5
  `FCE6F9B25DE6ABEF604749410CDEB95E`): ELF **+28,068 bytes**, DOL
  **+5,376 bytes** (the new script steps and logs).

## 4. Hidden muted Dolphin rehearsal

Private SD config used for the run:
`revc67-input-script.txt` (1,088 B, SHA256
`aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd`) and
`revc67-autotest.txt` `4 120` (5 B, SHA256
`e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac`).

Runner command (copy of `revc56-run.ps1` that also prints the launched PID):

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\sherv\AppData\Local\Temp\opencode\revc67-run.ps1 -Name 'revc67-hideout-final-pid' -MaxSeconds 240 -Elf 'C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf'
```

Runner result lines:

```
pid=40484
name=revc67-hideout-final-pid killed=False exitCode=0 elapsed=113.7s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc67-hideout-final-pid.log bytes=1206240
```

Log: `.../dolphin-profile-revc27/Logs/dolphin-revc56-revc67-hideout-final-pid.log`,
1,206,240 bytes, 13,101 lines, SHA256
`4ab145d9677618b9d996bfabaef37ba90425ea56a99d587b4914e3b3eb6b43c5`.

Fault markers: `Invalid read` 0, `Invalid write` 0, `VK_ERROR_DEVICE_LOST` 0,
`HLE_OS.cpp.*PANIC` 0, `CoreTiming.*assert` 0. The launched Dolphin PID 40484
exited with code 0; no Dolphin process was left running on the profile.

An earlier exploratory run (`revc67-explore1`, pre-final build, exitCode=1 at
t=113614 with 0 fault markers and no shutdown line) stopped early without a
shutdown line; its rerun (`revc67-explore2`, exitCode=0, 0 fault markers)
passed all branches, and the final committed-tree run above is the cited one.

### 4.1 Exact boundary and full-message evidence

Lines are from the final log above. The test converted garage index 4
(bounds `-7.550000,-1261.199951..2.640000,-1253.699951`, door1 at
`-7.804682,-1257.642944`; `gset` line 7744) to `GARAGE_HIDEOUT_ONE` (type 16)
with 0 stored cars, then seeded 4 stored cars for the full branch.

| Case | Log evidence (line: text) | Result |
|---|---|---|
| Player 2 on foot at exactly 2.8 m | 9230 `glog ... state=0 stored=0`; 9234 `glog p2 ... veh=0 pos=5.440000,-1257.449951 distSq=7.83999968`; 9240 `glog strict=0 onFootDoor=0 footRadiusSq=7.83999968 carRadiusSq=100 at t=13511`; 9308/9312/9318 same unchanged at `t=15013` with no `WII hideout` open line between | **does not open**; `distSq == footRadiusSq` is rejected by `<` (stock boundary) |
| Player 2 on foot just inside (2.79 m) | 9357 `step 6 (player 2) warp to 5.4 -1257.4 at t=15513`; 9359 `WII hideout: garage type=16 open foot=1 car=0 stored=0 max=4 state=3 at t=15532`; 9381 `glog ... state=3`; 9385 `glog p2 ... pos=5.430000,-1257.449951 distSq=7.78409863`; 9391 `glog strict=1 onFootDoor=1 ... at t=16514` | **opens** (`GS_OPENING`, state 3) via partner on foot |
| Player 2 on foot at 9.9 m (inside in-car radius only) | 9521 warp; 9577 `glog ... state=0`; 9581 `glog p2 ... veh=0 pos=12.540000,-1257.449951 distSq=98.0099945`; 9587 `strict=0 onFootDoor=0`; 9630/9634/9640 unchanged at `t=22003` | **does not open** on foot, even though 9.9 m < in-car radius |
| Player 2 in car at exactly 10.0 m | 9707 `hcar model=145 pos=12.640000,-1257.449951 seated=1 inVeh=1`; 9740 `glog ... state=0`; 9744 `glog p2 ... veh=1 pos=12.640000,-1257.449951 distSq=100`; 9750 `strict=0 onFootDoor=0 ... carRadiusSq=100 at t=25006`; 9835/9839/9845 unchanged at `t=27008` with no open line | **does not open**; `distSq == carRadiusSq` rejected at equality |
| Player 2 in car just inside (9.9 m) | 9879 `step 18 (player 2) warp to 12.5 -1257.4 at t=27509`; 9881 `WII hideout: garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528`; 9897 `glog ... state=3`; 9901 `glog p2 ... veh=1 pos=12.540000,-1257.449951 distSq=98.0099945`; 9907 `strict=1 onFootDoor=0 ...` | **opens** via partner in car (in-car radius) |
| Full garage with 4 stored cars | 9944 `step 21 gset garage=4 type=16 state=0 max=4 stored=4`; 9948 warp to `-10.0 -1257.6`; 9950 `WII hideout: garage type=16 full branch stored=4 max=4 door=1 nearDoor=1 at t=30030`; 9952 `WII hideout: garage type=16 full message GA_21 stored=4 max=4 door=1 nearDoor=1 at t=30030`; 10026 `glog ... state=0 stored=4 max=4`; 10030 `glog p2 ... veh=1 pos=-10.000000,-1257.642944 distSq=6.0024991`; 10036 `strict=1 onFootDoor=0`; 10279/10283/10289 still `state=0 stored=4` at `t=32513` | **full branch taken, GA_21 message shown, garage stays fully closed** |
| GA_21 repeat timer | 10756 `t=48031`, 11369 `t=66033`, 11934 `t=84034`, 12466 `t=102035` (all `full message GA_21 ... nearDoor=1`) | 18 s message cadence unchanged |

The partner path was driven by player 2 while player 1, 3 and 4 stood at
14–15 m from the garage (on foot, outside both open radii); no other player
satisfied either opening test, so the logged open decisions came from the
partner's own on-foot/in-car radius exactly as stock would test a single player.

## 5. SD restoration and verification

The SD image `F:/opencode_tmp/reVC-sd-39.img` was restored with
`revc45-sd.py put` from `revc67-sd-orig-input-script.bin` and
`revc67-sd-orig-autotest.bin`; `revc58-check-sd.py` verified:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

Both sizes and SHA256 hashes match the required restored inputs.

## 6. Defects and not covered

- **No source defect found** in the hideout `GS_FULLYCLOSED` boundary, metric,
  party or full-message path. The exploratory rehearsal exposed only a
  test-harness issue in `hcar` (a spawned car settled a few millimetres and
  turned the exact 10.0 m boundary into 99.85 m²); fixed in the debug hook by
  making the test car static, after which the exact boundary held at 100 m²
  across frames. No game-code fix was needed.
- Hardware-only checks remain blocked as before: real Wii frame cost, Wiimote
  speaker, VRes/remote reconnection and four physical controllers.
- This run exercised garage index 4 converted from the free-roam script; the
  other 20 free-roam garages and the `main.scm` property-purchase
  `CHANGE_GARAGE_TYPE` path were not re-run (same `CGarage::Update` hideout
  switch and same strict rule).
