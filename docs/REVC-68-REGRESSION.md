# REVC-68: regression and wider-garage validation of the REVC-67 release

Scope: re-run the REVC-64/65/67 scripted co-op rehearsals on the current
REVC-67 release ELF, exercise hideout garages at free-roam indices other than
index 4 with the existing REVC-67 `gset`/`glog`/`hcar` debug hooks, and verify
the release and SD state. No game source was changed.

**Result: no defect found.** The release ELF/DOL are unchanged from REVC-67
(identical sizes, MD5 and SHA256; build stamp/git SHA match `5f3e60c9`), all 22
host tests pass (`count 22 failed 0`), all six cited hidden muted Dolphin
rehearsals exited cleanly with 0 fault markers, and the SD inputs were restored
and verified against the required hashes.

## 1. Release identity re-verified (unchanged from REVC-67)

Built from committed tree `5f3e60c9237dc2ad412fe2733bfad17d213b7f7f`
(REVC_WII_MEMSET_GUARD=OFF). Re-read on disk at REVC-68:

- ELF `build-wii-release/src/reVC.elf`: **37,512,932 bytes**, MD5
  `BA7F1BD8596580D17BE697A965CE626A`, SHA256
  `1bfe1f3183b275eb8cbdb533a0bfa6fb244c54f141994822df7d2fc749f68b9c`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,432 bytes**, MD5
  `3A91A0F5704262B76F9CBFFA6770DCBD`, SHA256
  `8f9f35fd15c056e44b2d0f96bd2dbe3ba59113b73dd4017c41a803d426d189b0`.

Release gate command:

```
python C:\Users\sherv\AppData\Local\Temp\opencode\revc44-release-gate.py C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release
```

Exact output (`revc68-release-gate.txt`):

```
file C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf bytes 37512932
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

## 2. Host tests

Command:
`C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`
(output in `revc68-tests-output.txt`). All 22 exit 0; exact tail:

```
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

## 3. Dolphin rehearsal setup

Hidden muted Dolphin (`D:/Emulators/dolphin-master-2503a-603-x64/Dolphin-x64/Dolphin.exe`),
profile `C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27`,
SD image `F:/opencode_tmp/reVC-sd-39.img`, release ELF
`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`.
Runner: `revc67-run.ps1` (same hidden/muted flags as `revc56-run.ps1`, prints
the launched PID and stops only its own process on timeout/fault). Example:

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\sherv\AppData\Local\Temp\opencode\revc67-run.ps1 -Name '<name>' -MaxSeconds <n> -Elf 'C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf'
```

All cited runs: `killed=False`, `exitCode=0`, 0 fault markers in each log:
`Invalid read` 0, `Invalid write` 0, `VK_ERROR_DEVICE_LOST` 0,
`HLE_OS.cpp.*PANIC` 0 (plain `PANIC` 0), `CoreTiming.*assert` 0. No Dolphin
process using `dolphin-profile-revc27` was left running.

### 3.1 Rehearsal results

| # | Rehearsal | Inputs (1088 B script SHA256 / 5 B autotest SHA256) | Runner lines |
|---|---|---|---|
| 1 | REVC-64 HD replay + co-op quicksave/load | `revc64-input-script.txt` `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` / `revc64-autotest.txt` `4 150` `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` | `pid=49016`; `name=revc68-revc64-hd-quicksave killed=False exitCode=0 elapsed=129.9s`; log `dolphin-revc56-revc68-revc64-hd-quicksave.log` 1,495,474 B, 15,438 lines, SHA256 `b3962fd3c0a23c5e7b4ca9acecee42ae7bfd3b56301320b18c287e0739621542` |
| 2 | REVC-65 Pay'n'Spray respray with partner driver | `revc61-garage-passenger.txt` `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` / `revc67-autotest.txt` `4 120` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | `pid=27276`; `name=revc68-revc65-garage-passenger killed=False exitCode=0 elapsed=100.1s`; log `dolphin-revc56-revc68-revc65-garage-passenger.log` 1,365,991 B, 13,557 lines, SHA256 `4c1a94f5d3922cd6ed7323a48b1c1a112e3cc344a17e7c3d0cd769dacf34fc1f` |
| 3 | REVC-67 hideout index-4 boundary/full | `revc67-input-script.txt` `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` / `revc67-autotest.txt` `4 120` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | `pid=51860`; `name=revc68-revc67-hideout-index4 killed=False exitCode=0 elapsed=117.2s`; log `dolphin-revc56-revc68-revc67-hideout-index4.log` 1,200,828 B, 12,325 lines, SHA256 `4a7044568a41119350f537d6b92c34d0229a911cd885cd023db747d1e2e58c57` |
| 4 | Wider index 0 (type 5 -> hideout type 17) | `revc68-wider-idx0.txt` `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` / `revc68-autotest60.txt` `4 060` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | `pid=51748`; `name=revc68-wider-idx0 killed=False exitCode=0 elapsed=33.5s`; log `dolphin-revc56-revc68-wider-idx0.log` 1,106,520 B, 11,390 lines, SHA256 `2e3927d3356166d88f7118b188efeb2bfa51ee6b20f8c8a6a6cb40f4ef04f97f` |
| 5 | Wider index 3 (type 5 -> hideout type 18) | `revc68-wider-idx3.txt` `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` / `revc68-autotest60.txt` `4 060` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | `pid=41964`; `name=revc68-wider-idx3 killed=False exitCode=0 elapsed=37.2s`; log `dolphin-revc56-revc68-wider-idx3.log` 1,045,146 B, 10,743 lines, SHA256 `157b8a1a88d0e8f08aeef5a7b3b34f9466a5f0f0a562feb27ababefa0fe7f3a0` |
| 6 | Wider index 6 (type 23 -> hideout type 25) | `revc68-wider-idx6.txt` `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` / `revc68-autotest60.txt` `4 060` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | `pid=43280`; `name=revc68-wider-idx6 killed=False exitCode=0 elapsed=38.9s`; log `dolphin-revc56-revc68-wider-idx6.log` 1,099,458 B, 11,267 lines, SHA256 `8257bfc042c40d5ebe585d00869dbd16e01cb14db740107e72fb0cf16c27e6d2` |

Logs are under
`C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/`.

### 3.2 REVC-64 rehearsal key lines (log 1)

```
447 Booting from executable: .../reVC-coop/build-wii-release/src/reVC.elf
1236 WII autotest: 4 player(s), 150 s of free roam, then quit
6524 WII coop: session on
7018 WII coop: partner 2 joined
7022 WII coop: partner 3 joined
7029 WII coop: partner 4 joined
7540 WII coop: player 2 in
7541 WII coop: player 3 in
7542 WII coop: player 4 in
10132 WII input: step 16 replay key F2 down at t=60008
10136 WII replay: save-to-HD attempt path=sd:/apps/reVC/replay.rep
10355 WII replay: save-to-HD result ok=1 bytes=800008 path=sd:/apps/reVC/replay.rep
10512 WII input: step 17 replay key F3 down at t=65013
10516 WII replay: load-from-HD attempt path=sd:/apps/reVC/replay.rep
10616 WII replay: load-from-HD result ok=1 bytes=800008 slots=8 final=0 path=sd:/apps/reVC/replay.rep
10620 WII replay: started mode=1 party_peds=4 partner_peds=3 from_slot=0 record_slot=7 record_offset=54884
11082 WII input: step 18 replay key F1 down at t=73004
11083 WII replay: ended frames=474 player_peds=4 partner_peds=3
11210 WII coop: session on
11211 WII coop: player 2 in
11212 WII coop: player 3 in
11213 WII coop: player 4 in
11833 [SAVEDEBUG] SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0
11894 [SAVEDEBUG] GenericSave OK totalSize=201728
11976 WII input: step 19 save quicksave ok=1 at t=85016
12276 WII input: step 20 load quicksave valid=1 at t=95009
12383 WII game: loading saved game
12385 WII load: shutdown (live world)
13199 WII load: done
13202 WII coop: session on
13203 WII coop: partner 2 joined
13204 WII coop: partner 3 joined
13205 WII coop: partner 4 joined
13206 WII coop: player 2 in
13207 WII coop: player 3 in
13208 WII coop: player 4 in
14005 WII input: step 21 (player 1) at t=105003
14181 WII input: step 22 (player 2) at t=107005
15212 WII autotest: 150 s played, quitting
15429 Stop ---- Shutdown complete ----
```

F2 wrote the 800,008-byte HD replay, F3 loaded all 8 slots, playback ran 474
frames with `party_peds=4 partner_peds=3` and exited on F1; the quicksave saved
all four present players and loaded through the pause-menu path with all
partners rejoining and script input continuing.

### 3.3 REVC-65 rehearsal key lines (log 2)

```
447 Booting from executable: .../build-wii-release/src/reVC.elf
1236 WII autotest: 4 player(s), 120 s of free roam, then quit
7543 WII coop: player 2 in
8508 WII input: step 5 (player 2) warp to -2.5 -1257.4 at t=22000
8630 WII coop: respray on player 2's car
8631 WII coop: respray froze player 2's controls
9984 WII coop: garage released controls
13338 WII autotest: 120 s played, quitting
13548 Stop ---- Shutdown complete ----
```

The garage chose player 2 (the driver) for the respray, froze only player 2's
controls and released them at the end, with no regressions from the REVC-67
hooks/logs.

### 3.4 REVC-67 index-4 rehearsal key lines (log 3)

```
447 Booting from executable: .../build-wii-release/src/reVC.elf
1236 WII autotest: 4 player(s), 120 s of free roam, then quit
7661 WII input: step 0 gset garage=4 type=16 state=0 max=4 stored=0 bounds=-7.550000,-1261.199951..2.640000,-1253.699951 door1=1 door2=0 at t=5003
9085 glog garage=4 type=16 state=0 ... at t=13511
9087 glog p2 present=1 veh=0 pos=5.440000,-1257.449951 distSq=7.83999968
9090 glog strict=0 onFootDoor=0 footRadiusSq=7.83999968 carRadiusSq=100 at t=13511
9156 glog garage=4 type=16 state=0 ... at t=15013
9158 glog p2 ... pos=5.440000,-1257.449951 distSq=7.83999968
9161 glog strict=0 onFootDoor=0 ... at t=15013
9189 WII hideout: garage type=16 open foot=1 car=0 stored=0 max=4 state=3 at t=15532
9209 glog garage=4 type=16 state=3 ... at t=16514
9211 glog p2 ... pos=5.430000,-1257.449951 distSq=7.78409863
9214 glog strict=1 onFootDoor=1 ... at t=16514
9388 glog garage=4 type=16 state=0 ... pos=12.540000,-1257.449951 distSq=98.0099945 at t=20501 (on foot)
9393 glog strict=0 onFootDoor=0 ... at t=20501
9449 gset garage=4 type=16 state=0 max=4 stored=0 at t=23504
9514 glog garage=4 ... state=0 ... at t=25006
9516 glog p2 present=1 veh=1 pos=12.640000,-1257.449951 distSq=100
9519 glog strict=0 onFootDoor=0 ... carRadiusSq=100 at t=25006
9578 glog garage=4 ... state=0 ... at t=27008
9580 glog p2 ... veh=1 pos=12.640000,-1257.449951 distSq=100
9583 glog strict=0 onFootDoor=0 ... at t=27008
9610 WII hideout: garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528
9636 glog garage=4 ... state=3 at t=28509
9638 glog p2 ... pos=12.540000,-1257.449951 distSq=98.0099945
9641 glog strict=1 onFootDoor=0 ... at t=28509
9667 gset garage=4 type=16 state=0 max=4 stored=4 at t=29510
9670 WII hideout: garage type=16 full branch stored=4 max=4 door=1 nearDoor=1 at t=30030
9671 WII hideout: garage type=16 full message GA_21 stored=4 max=4 door=1 nearDoor=1 at t=30030
9726 glog garage=4 ... state=0 stored=4 at t=30511
9728 glog p2 present=1 veh=1 pos=-10.000000,-1257.642944 distSq=6.0024991
9731 glog strict=1 onFootDoor=0 ... at t=30511
9972 glog garage=4 ... state=0 stored=4 at t=32513
9974 glog p2 ... pos=-10.000000,-1257.642944 distSq=6.0024991
9977 glog strict=1 onFootDoor=0 ... at t=32513
10362 WII hideout: garage type=16 full message GA_21 ... at t=48031
10851 WII hideout: garage type=16 full message GA_21 ... at t=66033
11303 WII hideout: garage type=16 full message GA_21 ... at t=84034
11758 WII hideout: garage type=16 full message GA_21 ... at t=102035
12099 WII autotest: 120 s played, quitting
12316 Stop ---- Shutdown complete ----
```

Same boundary/full semantics as REVC-67: on foot exact 2.8 m
(`distSq=7.83999968 == footRadiusSq`) did not open, 2.79 m opened; in-car
exact 10.0 m (`distSq=100 == carRadiusSq`) did not open, 9.9 m opened; 4
stored cars took the full branch and GA_21 message with the garage staying
`GS_FULLYCLOSED` (state 0) and repeat messages every 18,001 ms.

## 4. Wider free-roam garages (indices 0, 3, 6)

The free-roam garage list was verified from
`gamefiles/data/freeroam_miami.scm` (21 `SET_GARAGE` instructions, types
5×5, 1×13, 23×1, 19×1, 4×1). Indices inspected via `gset`/`glog` in the
exploratory run `revc68-wider-explore` (PID 9088, exit 0, 0 faults; log
`dolphin-revc56-revc68-wider-explore.log`, 1,147,762 B, 12,417 lines, SHA256
`9af2d0cd2a37532aefd2bb4d032f70055f53b5845b80c92124b391e306b8f1c7`) all had
`door1=1 door2=0`. Three indices other than 4 were then rehearsed in fresh
sessions (one per index, `revc68-autotest60.txt` `4 060`):

| Index | Original type | Bounds (inf..sup) | Door1 position | Hideout type used | Safe-house slot |
|---|---|---|---|---|---|
| 0 | 5 (`GARAGE_RESPRAY`) | `-914.129028,-1266.900024..-906.299988,-1246.625977` | `-910.001770,-1264.709595` | 17 (`GARAGE_HIDEOUT_TWO`) | 1 |
| 3 | 5 (`GARAGE_RESPRAY`) | `313.899994,427.399994..326.299988,434.500000` | `325.083374,431.136597` | 18 (`GARAGE_HIDEOUT_THREE`) | 2 |
| 6 | 23 (`GARAGE_FOR_SCRIPT_TO_OPEN_FOR_CAR`) | `-853.238037,-1515.899048..-823.447998,-1481.000000` | `-832.980774,-1484.412231` | 25 (`GARAGE_HIDEOUT_FIVE`) | 4 |

Each fresh-session script parks player 1 outside both radii, tests player 2 on
foot at the boundary and just inside it, resets with `gset`, spawns the test car
with `hcar`, tests the exact in-car boundary and just inside it, warps the car
away, seeds 4 stored cars with `gset ... 4 4`, drives back near the door, and
logs twice. Key lines (newline line numbers in each log):

### 4.1 Index 0 (log 4, PID 51748)

```
9480 step 1 gset garage=0 type=17 state=0 max=4 stored=0 bounds=-914.129028,-1266.900024..-906.299988,-1246.625977 door1=1 door2=0 at t=8806
9702 glog p2 present=1 veh=0 pos=-910.214478,-1269.700073 distSq=7.84027338
9705 glog strict=0 onFootDoor=0 footRadiusSq=7.83999968 carRadiusSq=100 at t=10408
9734 glog p2 ... distSq=7.84027338
9737 glog strict=0 ... at t=11209   (no open line; state=0 in both glogs)
9808 WII hideout: garage type=17 open foot=1 car=0 stored=0 max=4 state=3 at t=12164
9867 glog p2 present=1 veh=0 pos=-910.214478,-1269.690063 distSq=7.78431797
9870 glog strict=1 onFootDoor=1 ... at t=13411
10042 step 9 (player 2) hcar model=145 pos=-910.214478,-1276.900024 seated=1 inVeh=1 at t=15814
10060 glog p2 present=1 veh=1 pos=-910.214478,-1276.900024 distSq=100
10063 glog strict=0 onFootDoor=0 ... carRadiusSq=100 at t=16614
10104 glog p2 ... pos=-910.214478,-1276.900024 distSq=100
10107 glog strict=0 ... at t=17416   (no open line; state=0 in both glogs)
10143 WII hideout: garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18354
10176 glog p2 present=1 veh=1 pos=-910.214478,-1276.800049 distSq=98.0104828
10179 glog strict=1 onFootDoor=0 ... at t=19600
10230 step 15 gset garage=0 type=17 state=0 max=4 stored=4 at t=21202
10251 WII hideout: garage type=17 full branch stored=4 max=4 door=1 nearDoor=1 at t=21557
10252 WII hideout: garage type=17 full message GA_21 stored=4 max=4 door=1 nearDoor=1 at t=21557
10261 glog p2 present=1 veh=1 pos=-910.001770,-1267.900024 distSq=1
10264 glog strict=1 onFootDoor=0 ... at t=22804
10298 glog p2 ... pos=-910.001770,-1267.900024 distSq=1 (state=0 stored=4 at t=23604)
10799 WII hideout: garage type=17 full message GA_21 ... at t=39558 (18,001 ms later)
11161 WII autotest: 60 s played, quitting
11381 Stop ---- Shutdown complete ----
```

At this coordinate magnitude the float grid cannot represent exactly 2.8 m on
an axis; the nearest outside foot point is 2.800048 m (`distSq=7.84027338 >
7.83999968`), which stayed closed; 2.79 m (`7.78431797`) opened. The exact
10.0 m car boundary was represented exactly (`distSq=100 == carRadiusSq`) and
stayed closed; 9.9 m opened.

### 4.2 Index 3 (log 5, PID 41964)

```
8461 step 1 gset garage=3 type=18 state=0 max=4 stored=0 bounds=313.899994,427.399994..326.299988,434.500000 door1=1 door2=0 at t=8806
8793 glog p2 present=1 veh=0 pos=329.099976,434.508270 distSq=7.83999968
8796 glog strict=0 onFootDoor=0 footRadiusSq=7.83999968 carRadiusSq=100 at t=10409
8817 glog p2 ... distSq=7.83999968
8820 glog strict=0 ... at t=11209   (no open line; state=0 in both glogs)
8890 WII hideout: garage type=18 open foot=1 car=0 stored=0 max=4 state=3 at t=12609
8920 glog p2 present=1 veh=0 pos=329.089996,430.950012 distSq=7.78414774
8923 glog strict=1 onFootDoor=1 ... at t=13412
9103 step 9 (player 2) hcar model=145 pos=336.299988,430.950012 seated=1 inVeh=1 at t=15813
9130 glog p2 present=1 veh=1 pos=336.299988,430.950012 distSq=100
9133 glog strict=0 onFootDoor=0 ... carRadiusSq=100 at t=16614
9158 glog p2 ... pos=336.299988,430.950012 distSq=100
9161 glog strict=0 ... at t=17416   (no open line; state=0 in both glogs)
9205 WII hideout: garage type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18799
9260 glog p2 present=1 veh=1 pos=336.199982,430.950012 distSq=98.0098801
9263 glog strict=1 onFootDoor=0 ... at t=19600
9326 step 15 gset garage=3 type=18 state=0 max=4 stored=4 at t=21202
9346 WII hideout: garage type=18 full branch stored=4 max=4 door=1 nearDoor=1 at t=22002
9347 WII hideout: garage type=18 full message GA_21 stored=4 max=4 door=1 nearDoor=1 at t=22002
9381 glog p2 present=1 veh=1 pos=327.299988,431.136597 distSq=1
9384 glog strict=1 onFootDoor=0 ... at t=22804
9438 glog p2 ... pos=327.299988,431.136597 distSq=1 (state=0 stored=4 at t=23604)
10062 WII hideout: garage type=18 full message GA_21 ... at t=40003 (18,001 ms later)
10520 WII autotest: 60 s played, quitting
10734 Stop ---- Shutdown complete ----
```

Index 3 pins **exact foot equality**: the corner test point
`(329.099976, 434.508270)` has `distSq=7.83999968` exactly equal to
`footRadiusSq=7.83999968` and `strict=0`, garage state remains 0 across both
glogs, and no open line appears until the 2.79 m inside warp; 2.79 m opens
(`distSq=7.78414774`, `strict=1`). In-car exact 10.0 m (`distSq=100`) stays
closed, 9.9 m opens.

### 4.3 Index 6 (log 6, PID 43280)

```
9335 step 1 gset garage=6 type=25 state=0 max=4 stored=0 bounds=-853.238037,-1515.899048..-823.447998,-1481.000000 door1=1 door2=0 at t=8806
9447 glog p2 present=1 veh=0 pos=-838.343018,-1478.199951 distSq=7.84027338
9450 glog strict=0 onFootDoor=0 footRadiusSq=7.83999968 carRadiusSq=100 at t=10408
9469 glog p2 ... distSq=7.84027338
9472 glog strict=0 ... at t=11209   (no open line; state=0 in both glogs)
9495 WII hideout: garage type=25 open foot=1 car=0 stored=0 max=4 state=3 at t=12261
9526 glog p2 present=1 veh=0 pos=-838.343018,-1478.209961 distSq=7.78431797
9529 glog strict=1 onFootDoor=1 ... at t=13411
9684 step 9 (player 2) hcar model=145 pos=-838.343018,-1471.000000 seated=1 inVeh=1 at t=15813
9712 glog p2 present=1 veh=1 pos=-838.343018,-1471.000000 distSq=100
9715 glog strict=0 onFootDoor=0 ... carRadiusSq=100 at t=16614
9757 glog p2 ... pos=-838.343018,-1471.000000 distSq=100
9760 glog strict=0 ... at t=17418   (no open line; state=0 in both glogs)
9769 WII hideout: garage type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18451
9848 glog p2 present=1 veh=1 pos=-838.343018,-1471.099976 distSq=98.0104828
9851 glog strict=1 onFootDoor=0 ... at t=19600
9906 step 15 gset garage=6 type=25 state=0 max=4 stored=4 at t=21202
9929 WII hideout: garage type=25 full branch stored=4 max=4 door=1 nearDoor=1 at t=21654
9930 WII hideout: garage type=25 full message GA_21 stored=4 max=4 door=1 nearDoor=1 at t=21654
9940 glog p2 present=1 veh=1 pos=-832.980774,-1480.412231 distSq=0.345471859
9943 glog strict=1 onFootDoor=0 ... at t=22804
9977 glog p2 ... pos=-832.980774,-1480.412231 distSq=0.345471859 (state=0 stored=4 at t=23604)
10588 WII hideout: garage type=25 full message GA_21 ... at t=39655 (18,001 ms later)
11020 WII autotest: 60 s played, quitting
11258 Stop ---- Shutdown complete ----
```

Index 6 likewise has the nearest representable outside foot point 2.800048 m
(`7.84027338 > 7.83999968`) staying closed and 2.79 m opening; exact car
10.0 m (`distSq=100`) stays closed and 9.9 m opens; the 4-stored-car branch
logs `full branch ... nearDoor=1` and `full message GA_21 ... nearDoor=1` with
state 0 and stored 4, repeat message 18,001 ms later.

### 4.4 Note on the exploratory combined wider run

An earlier combined single-session wider script (`revc68-wider-garages3`, PID
8952, exit 0, 0 faults; log `dolphin-revc56-revc68-wider-garages3.log`,
1,960,434 B, 21,046 lines, SHA256
`7ede722e186c8a59f808e9b3a5e8b864acc9baddefe599941fc8edebd5218577`) was
discarded as evidence, not because of a game defect: it reset the garage to
4 stored cars while the test car was still inside the open radius (so the
one-shot `full branch` edge log fired with `nearDoor=0` and consumed the edge
before the car reached the door), and its second/third full-branch checks fell
within the shared 18 s `GA_21` message timer. Side-by-side, the same run also
showed co-op's lead-teleport regrouping moving the test car when player 1 was
warped. Re-running each index in a fresh session with the car moved away before
`gset ... 4 4` produced the clean `nearDoor=1`/GA_21 evidence above and
confirmed no defect in the garage code.

## 5. SD restoration and verification

After all runs the original inputs were restored from
`revc67-sd-orig-input-script.bin` and `revc67-sd-orig-autotest.bin` (the
`revc61-sd-orig-*.bin` copies are identical):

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

Both sizes and SHA256 values match the required untouched SD inputs.

## 6. Not covered (hardware blocked)

- Hardware-only checks remain blocked: real Wii frame cost, Wiimote speaker,
  VRes/remote reconnection and four physical controllers.
- Only free-roam garage indices 0, 3 and 6 (plus index 4 in REVC-67) were
  converted in this round; the other 17 free-roam garages and the
  `main.scm` property-purchase `CHANGE_GARAGE_TYPE` path were not re-run
  (same `CGarage::Update` hideout switch and strict rule).
