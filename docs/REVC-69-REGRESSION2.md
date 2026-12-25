# REVC-69: regression sweep of the REVC-68 release, Cop Shift menu launch fix, and final re-verification

Scope: run the 4-player scripted co-op rehearsals on the REVC-68 release ELF,
triage and fix any real defect, rebuild the release from the committed tree,
and re-run the gates on the fixed release. The sweep found **one real defect**:
the Cop Shift menu start launched the cruiser into the sky and killed player 1.
It was fixed in `adf6544d`, covered by a new host test, and the release was
rebuilt and re-rehearsed. This is not a docs-only round.

**Result: one defect found and fixed.** The new release ELF/DOL are
37,515,832 B / 5,452,816 B with new hashes (section 1.2); all 23 host tests
pass (`count 23 failed 0`); the final-release rehearsals (King of the Hill,
toy race, Dance Off, Smuggling Run, Cops & Robbers, Cop Shift) all exited 0
with 0 fault markers; the SD inputs were restored and verified against the
required hashes; no Dolphin process was left running.

## 1. Release identities

### 1.1 Initial release under test (REVC-68, unchanged from REVC-67)

Re-verified before any change with `revc44-release-gate.py`
(`revc69-release-gate.txt`):

- ELF `build-wii-release/src/reVC.elf`: 37,512,932 bytes, MD5
  `BA7F1BD8596580D17BE697A965CE626A`, SHA256
  `1bfe1f3183b275eb8cbdb533a0bfa6fb244c54f141994822df7d2fc749f68b9c`.
- DOL `build-wii-release/src/reVC.dol`: 5,452,432 bytes, MD5
  `3A91A0F5704262B76F9CBFFA6770DCBD`, SHA256
  `8f9f35fd15c056e44b2d0f96bd2dbe3ba59113b73dd4017c41a803d426d189b0`.
- Build stamp `Dec 25 2026 06:26:37 UTC`, git SHA
  `5f3e60c9237dc2ad412fe2733bfad17d213b7f7f` (from the REVC-68 gate).

The pre-fix sweep passed King of the Hill and the toy race; both Cop Shift
runs failed with the cruiser launch described in section 2.

### 1.2 Fixed release (built from committed tree `adf6544d`)

Rebuilt with `revc65-build.sh` (REVC_WII_MEMSET_GUARD=OFF, WII_GAME_BOOT=ON;
build log `revc69-build-final.log`, git SHA in log
`adf6544db583f76f266a212a250bb6b4f05d0be4`). Re-read on disk:

- ELF `build-wii-release/src/reVC.elf`: **37,515,832 bytes**, MD5
  `4C00CA78C7BE343183C1F78AAFE465AA`, SHA256
  `aaf3da4f65158abc15ca118fc77dcfcd13b38e1877ce62bfa1d820ae38eec422`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,816 bytes**, MD5
  `12F6C4C37C35FFA2A88E67CE16C5A82C`, SHA256
  `7b6dd8fa206ebb8dc7482b3d54c2ab4633a4c0e865413eafea06b930cb3052a5`.

Release gate command:

```
python C:\Users\sherv\AppData\Local\Temp\opencode\revc44-release-gate.py C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release
```

Exact output (`revc69-release-gate-fixed.txt`):

```
file C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf bytes 37515832
raw sha256 aaf3da4f65158abc15ca118fc77dcfcd13b38e1877ce62bfa1d820ae38eec422
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4688220 memsz=4688220 flags=5
PT_LOAD[2] off=4704352 vaddr=0x8047c860 filesz=764304 memsz=764304 flags=6
PT_LOAD[3] off=29168 vaddr=0x805371f0 filesz=0 memsz=3950816 flags=6
loadable bytes 5452524
raw loadable sha256 c326fcc151dd0297c98e2d12ad83d1be60a37c554f214efc8add612c73be85a8
stamp 'Dec 25 2026 08:13:38 UTC' git sha 'adf6544db583f76f266a212a250bb6b4f05d0be4'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 08:13:38 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of 'adf6544db583f76f266a212a250bb6b4f05d0be4' -> NUL bytes
normalized loadable sha256 c509fe3da1fa4c59679c151d7b358ef97a52e20b67c56b9ada942abf66dc8124
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

## 2. Defect found and fixed: Cop Shift menu start launched the cruiser

### 2.1 Pre-fix evidence

Both pre-fix Cop Shift runs (`revc69-copshift.log`, `revc69-copshift2.log`,
REVC-68 release, 0 fault markers) started the mode at the airport with all
four players, then:

- First drive frame logged corrupted wheel contact data
  (`WII drive geo: base=0.870 z=15.448 colz=-15.45,-15.45,-15.45,-nan
  nz=0.00,0.00,0.00,-nan`).
- The cruiser climbed to z=38.122 (run 1) / 38.129 (run 2) within the next
  second, then z=83.473 / 103.803, then z=106.749 / 139.998, with the wheel
  contact normals pointing sideways/down (`nz=0.00,-1.00,0.00,-1.00`).
- All three partners were thrown out with `player 2/3/4 out (player 1 was
  moved)`, player 1 went down (`session off: player 1 down`), and the mode
  ended with `cop shift off (no crew)`.

Temporary instrumentation (since fully reverted; logs
`revc69-copshift-framedbg*.log`, `revc69-copshift-diag*.log`) showed the first
`PhysControl` frame after menu seating computed a turn speed of
`-2.998, 18.013, 0` rad/frame from the partners' old (pre-seat) positions.
Wheel contact ratios `1.00/0.07/1.00/0.06` on first contact and suspension
dampening then injected `9.4758` speed on the next frame, launching the car.

### 2.2 Root cause and fix

Menu seating left partners at their old positions. `CVehicle::SetDriver` /
`AddPassenger` fed that lever arm into the unbounded weight-transfer
`ApplyTurnForce`, spinning the parked cruiser at tens of radians per frame;
the first wheel contact converted that spin into a suspension launch.

Fix commit `adf6544db583f76f266a212a250bb6b4f05d0be4` on `coop-debug`
(5 files, 238 insertions, 15 deletions):

- `src/core/SeatTorque.h`: pure `SeatTorqueOffset` rule; rejects ped offsets
  farther than 4 m (beyond any door) or NaN in either component.
- `src/vehicles/Vehicle.cpp`: `SetDriver` and both `AddPassenger` overloads
  skip the seat weight torque when `SeatTorqueOffset` rejects the offset.
- `src/core/CoopModes.cpp`: menu seating clears residual move/turn speed after
  placing the player.
- `src/vehicles/Automobile.cpp`: constructor initializes `m_aWheelColPoints`
  (point, normal, surface/piece, depth) so the first frame never carries
  garbage/NaN contact data.
- `tests/wii_seat_torque_test.cpp`: new host test for the 4 m/NaN rule and
  source pins for the call sites and constructor initialization.

### 2.3 Fix verification

A pre-commit fix build (`revc69-copshift-fixcheck`, PID 37600, 75.4 s, log
2,554,389 B, SHA256 `765324dd975d00d99e14d6bf92587952f6611d4913f2da1e79a805bd2f46d743`)
first showed the spawn staying at the airport and settling on its wheels.

On the final committed-tree release (all repeated Cop Shift runs, section
3.2) the first drive frames log clean contact data and a normal settle:

```
WII coop: cop shift on
WII drive geo: base=0.870 z=15.448 colz=-15.45,-15.45,-15.45,-15.45 nz=1.00,1.00,1.00,1.00 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=10591
WII drive geo: base=0.870 z=14.671 colz=-0.84,-0.84,-0.84,-0.84 nz=1.00,1.00,1.00,1.00 ratio=0.94,0.94,0.94,0.94 spring=0.45 line=0.80 t=11597
WII drive geo: base=0.870 z=14.642 colz=-0.81,-0.81,-0.81,-0.81 nz=1.00,1.00,1.00,1.00 ratio=0.87,0.81,0.94,0.88 spring=0.45 line=0.80 t=13599
```

No final-release log contains `-nan` in `WII drive geo` or
`out (player 1 was moved)`. Player 1 stays in the cruiser, the shift opens
cases, reaches `cop shift off (siren off)` on the horn step, and exits cleanly.

## 3. Host tests

Command:
`C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`
(output in `revc69-tests-output.txt`). All 23 exit 0; exact tail:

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

The new `wii_seat_torque_test` covers offsets up to and at 4 m (accepted),
beyond 4 m (rejected), NaN components (rejected), and pins the call sites in
`Vehicle.cpp`, the menu-seat spin clear in `CoopModes.cpp`, and the
`m_aWheelColPoints` constructor initialization in `Automobile.cpp`.

## 4. Dolphin rehearsals on the fixed release

Hidden muted Dolphin (`D:/Emulators/dolphin-master-2503a-603-x64/Dolphin-x64/Dolphin.exe`),
profile `C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27`,
SD image `F:/opencode_tmp/reVC-sd-39.img`, fixed release ELF
`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`.
Runner: `revc67-run.ps1` (hidden/muted, prints the launched PID and stops
only its own process on timeout/fault).

All cited runs: `killed=False`, `exitCode=0`, 0 fault markers per log
(`Invalid read` 0, `Invalid write` 0, `VK_ERROR_DEVICE_LOST` 0,
`HLE_OS.cpp.*PANIC` 0, plain `PANIC` 0, `CoreTiming.*assert` 0). No Dolphin
process using `dolphin-profile-revc27` was left running.

### 4.1 Main rehearsals

| # | Rehearsal | Inputs (1088 B script SHA256 / 5 B autotest SHA256) | Runner lines |
|---|---|---|---|
| 1 | 4-player King of the Hill (mode 7) | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `revc46-autotest-140.txt` `4 140` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | `pid=31904`; `name=revc69-fixed-koth killed=False exitCode=0 elapsed=45.9s`; log `dolphin-revc56-revc69-fixed-koth.log` 1,719,615 B, 18,564 lines, SHA256 `e1019a80dfe2cbe97071e60eb1c213412ad9051509ce8b3f055e1c2ce797249f` |
| 2 | 4-player toy race (mode 3) | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `4 200` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | `pid=46344`; `name=revc69-fixed-toyrace killed=False exitCode=0 elapsed=66.9s`; log `dolphin-revc56-revc69-fixed-toyrace.log` 1,926,806 B, 20,903 lines, SHA256 `806c3e223e591fb80c72a30812fa7b24a611d2028769c3f23f14394767f0c5ea` |
| 3 | 4-player Dance Off hits (mode 4) | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `revc46-autotest-140.txt` `4 140` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | `pid=26388`; `name=revc69-fixed-danceoff killed=False exitCode=0 elapsed=50.9s`; log `dolphin-revc56-revc69-fixed-danceoff.log` 1,183,902 B, 12,899 lines, SHA256 `2dbdbba01bbf46e4e1d9a0515e5785e70d13987790dd7837e7ae40c572cc8f35` |
| 4 | 4-player Smuggling Run sail (mode 1, 360 s) | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc46-autotest-360.txt` `4 360` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | `pid=38832`; `name=revc69-fixed-smuggling killed=False exitCode=0 elapsed=149s`; log `dolphin-revc56-revc69-fixed-smuggling.log` 2,775,381 B, 30,448 lines, SHA256 `6780788057d675056a1c4006091074b1db2dcddc6e69a5f565906896bff566df` |
| 5 | 4-player Smuggling Run sail (mode 1, 480 s) | same script `c5c9...2fdb` / `revc69-autotest-480.txt` `4 480` `5dd0a20002d860dee42b50948597329450e53474e72efc224a40fe978310e04a` | `pid=49176`; `name=revc69-fixed-smuggling-480 killed=False exitCode=0 elapsed=177.6s`; log `dolphin-revc56-revc69-fixed-smuggling-480.log` 3,143,264 B, 34,801 lines, SHA256 `958eeba308825bbd56ad1f5e0210c261216937dfb7329cbf27b5d29da3c87272` |
| 6 | 4-player Cops & Robbers play (mode 5) | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `revc46-autotest-100.txt` `4 100` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | `pid=43080`; `name=revc69-fixed-cnr-play killed=False exitCode=0 elapsed=40.6s`; log `dolphin-revc56-revc69-fixed-cnr-play.log` 1,100,980 B, 11,892 lines, SHA256 `2f341e08770cdda733263e0a1e1cf61d6298a7822999b1c117c82f5eb13ffac4` |

### 4.2 Cop Shift on the fixed release (mode 0)

| Run | Inputs (script SHA256 / autotest SHA256) | Runner lines | Log (bytes, lines, SHA256) |
|---|---|---|---|
| `fixed-copshift1` | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | `pid=17716`; `exitCode=0 elapsed=74.7s` | 2,289,105 B, 24,583 lines, `9ae06698211e54e999ebe73cb685e8c454f8c417a3793614e0f443fe81694a77` |
| `fixed-copshift2` | same | `pid=45956`; `exitCode=0 elapsed=71.2s` | 2,289,023 B, 24,583 lines, `aee868058996a45c6f8c1284c34812a911b542fbb46646548cac1632bc523310` |
| `fixed-copshift3` | same | `pid=48880`; `exitCode=0 elapsed=67.6s` | 2,289,541 B, 24,585 lines, `e7918f739f2703088f64a8fc8bdf0bdcf71fee7dd658378135e7ef48ac179253` |
| `fixed-copshift-v1` | `revc69-copshift-takedown-v1.txt` `640a8fb8ba2cdaf2f971c1ffb80621d7b727e8d659d284494fe8d3bfe1fb0713` / `revc46-autotest-200.txt` same | `pid=42196`; `exitCode=0 elapsed=84.8s` | 2,607,926 B, 27,964 lines, `1c3c7a2cd902b80fb2f2e31d212357ede26ffcf408dd78e38573af554f79a12f` |
| `fixed-copshift-v2` | `revc69-copshift-takedown-v2.txt` `11f875195a4c99bb16c8f923fa570d830d34e552206ff19de38ad001150846b4` / same | `pid=21044`; `exitCode=0 elapsed=68.3s` | 2,305,129 B, 24,763 lines, `d455a54675ca718853aece1be86d4ff25344253a133ef804ea165520c2568fa3` |
| `fixed-copshift-v3` | `revc69-copshift-takedown-v3.txt` `88987aeda1a6c25845e833f24ca6a36f458a29d34cda07819c6d5186af9cf8c5` / same | `pid=50720`; `exitCode=0 elapsed=69.3s` | 2,199,849 B, 23,647 lines, `05ea9f211243dfae3fa1bf686ea26729d9dd5a96cfb6949367c9c9fea2aafe44` |
| `fixed-copshift-v4` | `revc69-copshift-takedown-v4.txt` `32d4d2ea7bba823d32a5c6f86ac820087c6de0ba1d26a4091a7de39af7a02e8f` / same | `pid=51400`; `exitCode=0 elapsed=62.9s` | 2,096,225 B, 22,555 lines, `dfe69915b5ca9ee610b87c28f72484b5cfc6b71965c6021ea87a927ea316f8f1` |

The v1-v4 scripts differ from the committed takedown script only in the menu
confirm moment (`24500 -> 24600` ms) or the `seekcase` start moment
(`31000 -> 33500` or `42000` ms). All seven final-release runs show the fixed
on-ground spawn, `cop shift on`, `AIRPORT APRON venue at -1524 -1135`,
`lobby armed for mode 0`, `case open`, and `cop shift off (siren off)`; all
have `killed=False` and 0 fault markers.

### 4.3 Key outcome lines

King of the Hill (`fixed-koth`):

```
WII autotest: 4 player(s), 140 s of free roam, then quit
WII coop: menu minigame 7 armed
WII coop: no open ground near THE DOCKS, using the airport
WII coop: lobby armed for mode 7
WII coop: king of the hill on at -1524 -1135
WII coop: the party wall stands aside for the mode
WII coop: player 1 has won 1 mode(s)
WII coop: king of the hill to player 1, +$1000 (89990 ms held)
WII coop: king of the hill off (over)
WII coop: the party wall is back
WII autotest: 140 s played, quitting
Stop ---- Shutdown complete ----
```

Toy race (`fixed-toyrace`):

```
WII coop: menu minigame 3 armed
WII coop: STADIUM CAR PARK venue at -1120 1230
WII coop: lobby armed for mode 3
WII coop: rc race armed (toy model loaded)
WII coop: player 1 seated in rc car
WII coop: player 2 seated in rc car
WII coop: player 3 seated in rc car
WII coop: player 4 seated in rc car
WII coop: the party wall stands aside for the mode
WII coop: rc race on
WII coop: rc race over on time, nobody raced
WII coop: player 1 left rc car
WII coop: player 2 left rc car
WII coop: player 3 left rc car
WII coop: player 4 left rc car
WII coop: rc race off (over)
WII coop: the party wall is back
WII autotest: 200 s played, quitting
```

The `nobody raced` result is unchanged from the pre-fix REVC-68 release
baseline run (`revc69-toyrace.log`, 1,915,947 B, 20,767 lines, SHA256
`c985d8d5537ff5c3d6bf1c54f9988675e58382b51e4705053700ba3b108fbfce`), which
logged the same seated/on/over/left/off sequence.

Dance Off (`fixed-danceoff`):

```
WII coop: menu minigame 4 armed
WII coop: OCEAN BEACH venue at 540 -1400
WII coop: lobby armed for mode 4
WII coop: dance-off on
WII coop: dance-off, 65 hits
WII coop: dance-off prompts jump=96 duck=99 nod=101
WII coop: player 1 has won 1 mode(s)
WII coop: dance-off to player 1, +$1130
WII coop: dance-off off (over)
WII autotest: 140 s played, quitting
Stop ---- Shutdown complete ----
```

Smuggling Run (`fixed-smuggling`, 360 s; the 480 s run has the same drop
sequence and stops at the same point):

```
WII coop: menu minigame 1 armed
WII coop: lobby armed for mode 1
WII coop: smuggling run on
WII coop: drop 1, 4 crates
WII coop: drop 1 at -736 -1022
WII coop: drop pay +$100, money $100 ... $400   (4 pays)
WII coop: drop 1 of 3
WII coop: drop 2, 4 crates
WII coop: drop 2 at -572 -688
WII coop: drop pay +$100, money $500 ... $700   (3 pays)
WII coop: player 3 sank a police boat, +$100
WII coop: player 1 sank a police boat, +$100
WII coop: drop pay +$100, money $1000
WII coop: drop 2 of 3
WII coop: drop 3, 4 crates
WII coop: drop 3 at -169 -657
WII coop: drop pay +$100, money $1100
WII coop: drop pay +$100, money $1200
WII autotest: 360 s / 480 s played, quitting
Stop ---- Shutdown complete ----
```

Neither Smuggling Run clock (360 s or 480 s) reached `drop 3 of 3` or the
`smuggling cache +$300` line; both logged 9 crate pays, two police-boat
sinks, and 0 fault markers.

Cops & Robbers (`fixed-cnr-play`):

```
WII coop: menu minigame 5 armed
WII coop: OCEAN BEACH venue at 540 -1400
WII coop: lobby armed for mode 5
WII coop: cops & robbers on
WII coop: the party wall stands aside for the mode
WII coop: case to player 1
WII coop: case delivered by player 1
WII autotest: 100 s played, quitting
Stop ---- Shutdown complete ----
```

Cop Shift (`fixed-copshift1`; runs 2/3 and v1-v4 differ only in chase
timing/case lines):

```
WII coop: menu minigame 0 armed
WII coop: AIRPORT APRON venue at -1524 -1135
WII coop: lobby armed for mode 0
WII coop: cop shift on
WII coop: case open
WII coop: case lost (timeout)
WII coop: case open
WII coop: case open
WII coop: cop shift off (siren off)
WII autotest: 200 s played, quitting
Stop ---- Shutdown complete ----
```

### 4.4 Cop Shift takedown note

The scripted `seekcase` chase did not complete a takedown on any of the seven
final-release Cop Shift runs. Cases were lost by the 45 s timeout or the 250 m
leash; in `fixed-copshift1` the player got as close as `d=2.9` at t=74055 with
`suspect=0.28`, and at t=75056 was `d=8.6` with `suspect=0.16` (above the
`kStopSpeed` cut of 0.10 game speed = 5 m/s) while the player was stopped
(`speed=0.00`, handbrake held), after which the suspect pulled away to
`d=86.7` by t=77776. A takedown needs the suspect under 5 m/s inside 12 m for
1.2 s (`kStopRange`, `kStopSpeed`, `kStopHoldMs` in `CoopModes.cpp`), which
in the old exploratory debug/guard builds happened only when traffic or
geometry cornered the suspect: `revc69-copshift-guard3.log` logged
`case closed (cornered), streak 1, pay +$100, money $100` and
`WII seek: case p1 caught 1 at t=92320`, and `revc69-copshift-dbg.log` logged
the same at t=63176. Those pre-release exploratory builds also showed the
catch is not deterministic under the scripted chase; the final-release
evidence above confirms the launch defect is gone and the shift opens/loses
cases and stands down cleanly. The law/streets rehearsal requirement is met
end to end on the final release by Cops & Robbers (`case delivered by player
1`) and Smuggling Run (9 crate pays over two drops).

## 5. SD restoration and verification

After all runs the original inputs were restored from
`revc67-sd-orig-input-script.bin` and `revc67-sd-orig-autotest.bin`:

```
python C:\Users\sherv\AppData\Local\Temp\opencode\revc45-sd.py put input-script.txt C:\Users\sherv\AppData\Local\Temp\opencode\revc67-sd-orig-input-script.bin
python C:\Users\sherv\AppData\Local\Temp\opencode\revc45-sd.py put autotest.txt C:\Users\sherv\AppData\Local\Temp\opencode\revc67-sd-orig-autotest.bin
python C:\Users\sherv\AppData\Local\Temp\opencode\revc58-check-sd.py
```

Exact `revc58-check-sd.py` output:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

Both sizes and SHA256 values match the required untouched SD inputs. A final
`Get-Process Dolphin` check returned none.

## 6. Not covered

- Hardware-only checks remain blocked: real Wii frame cost, Wiimote speaker,
  VRes/remote reconnection and four physical controllers.
- A full scripted Cop Shift takedown (`case closed (cornered)` / `pay +$100`)
  was not reproduced on the final release; the launch fix, on-ground spawn,
  case open/lost cycle and siren-off stand-down were verified across seven
  final-release runs, and takedowns were only seen in the older exploratory
  debug/guard builds.
- The toy race rehearsal ran the full seated/on/over/left/off cycle but logged
  `nobody raced` on both the pre-fix and fixed releases; Bloodring derby was
  not run (toy race satisfies the derby-or-toy-race slot).
- Smuggling Run was run for 360 s and 480 s but did not reach `drop 3 of 3`
  or the cache payout before autotest; no fault markers were logged.
- Only the release ELF (with `REVC_WII_MEMSET_GUARD=OFF`) was rehearsed in
  Dolphin; the memset-guard debug build was used only for diagnosis and is not
  a final-release artifact.
