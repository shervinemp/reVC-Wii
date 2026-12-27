# REVC-91: Wii save-slot probe month validation

Scope: `C_PcSave::PopulateSlotInfo` in `src/save/PCSave.cpp`, the save-slot
probe path hardened in REVC-89.  After the exact header read and empty-marker
check, the probe did:

```cpp
} else if (strncmp((char*)&header, TopLineEmptyFile, sizeof(TopLineEmptyFile)-1) != 0) {
	Slots[i] = SLOT_OK;
	memcpy(SlotFileName[i], &header.FileName, sizeof(header.FileName));

	SlotFileName[i][24] = '\0';
}
...
switch (st.wMonth)
{
case 1: month = "JAN"; break;
...
case 12: month = "DEC"; break;
default: assert(0);
}
```

`header.SaveDateTime.wMonth` was never range-checked before the slot was
declared `SLOT_OK`, its name copied and `CheckDataNotCorrupt` called.  A
non-empty save header with month 0 or 13 therefore populated a normal slot;
the switch then hit `assert(0)` (aborting a debug build, or in this Wii
`NDEBUG` release leaving `month` uninitialized and formatting a date from an
undefined pointer) instead of reporting a corrupted slot.

**Result: one real save-slot probe month-handling defect fixed** in
`src/save/PCSave.cpp`.  Non-empty headers with `wMonth < 1 || wMonth > 12`
are now marked `SLOT_CORRUPTED` before the slot name is copied or
`CheckDataNotCorrupt` is called; the explicit empty-file marker keeps its
existing handling.  The switch `default` is also defensive: it marks the slot
corrupted and continues rather than asserting/falling through.  Valid months
1..12 (January through December) and all valid-save behavior are unchanged.
The fix is commit `63b1f5734f4b921e9d099073345c2aacfacb07ac` on `coop-debug`
(parent `0d22e66e0b54b34c05482f88abde038df5315945`).  The extended
`tests/wii_audio_streaming_test.cpp` adds 13 checks (362 total): 6 expected
failures against the exact parent source and 0 failures on the fix; all 25
host test files pass (`count 25 failed 0`).  The curated 10-mutant audit kills
10/10 with 0 survivors and 0 proven equivalents.  The release was rebuilt
from the fix commit and all 13 hidden, muted release gates passed in one
uninterrupted runner invocation on the rebuilt ELF from the same release
build (section 4).  SD was restored and verified before the runs, after every
Dolphin run and finally; the private profile and temp scratch were removed
after extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `0d22e66e0b54b34c05482f88abde038df5315945` (`docs: record
  REVC-90 Wii FileMgr text-write fix, release gates and cleanup (REVC-90)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.  `DISPATCH-LEDGER.md` was not edited.
- Previous release was built from the REVC-90 fix commit `d4b5be51`.
- A fresh private profile `dolphin-profile-revc91` was seeded for this unit
  by extracting `revc91-profile-config-backup.zip` (12,573 B, SHA256
  `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`, a
  byte-identical copy of the retained REVC-90 config/Wii backup).  The
  private profile directory was deleted at cleanup.
- Pre-change 25-file host baseline (`revc91-tests-before.txt`, 5,505 B,
  SHA256 `32afc878a25eabe755f8e38ace2da165e7b396dc7e836e718ed9feeafe04f7fd`,
  identical to the REVC-90 final run): `count 25 failed 0`.

### 1.2 Defect and fix commit

`63b1f5734f4b921e9d099073345c2aacfacb07ac` (on `coop-debug`, parent
`0d22e66e0b54b34c05482f88abde038df5315945`):

```
fix: reject invalid save probe months (REVC-91)
```

`git show --numstat`:

```
11  5   src/save/PCSave.cpp
77  0   tests/wii_audio_streaming_test.cpp
2 files changed, 88 insertions(+), 5 deletions(-)
```

Fix in `C_PcSave::PopulateSlotInfo`:

```cpp
} else if (strncmp((char*)&header, TopLineEmptyFile, sizeof(TopLineEmptyFile)-1) != 0) {
	if (header.SaveDateTime.wMonth < 1 || header.SaveDateTime.wMonth > 12) {
		Slots[i] = SLOT_CORRUPTED;
	} else {
		Slots[i] = SLOT_OK;
		memcpy(SlotFileName[i], &header.FileName, sizeof(header.FileName));

		SlotFileName[i][24] = '\0';
	}
}
...
case 12: month = "DEC"; break;
default:
	Slots[i] = SLOT_CORRUPTED;
	continue;
```

The invalid-month check runs only for non-empty headers, so the explicit
`TopLineEmptyFile` marker still leaves its slot empty as before.  A bad month
is marked corrupted without copying a name or calling `CheckDataNotCorrupt`
or `FixSave`.  Valid months 1..12 set `SLOT_OK` and follow the existing probe,
date formatting and corruption checks.  Other probe/header fields, `PCSave`
deletion behavior, the REVC-90 FileMgr text-write fix, REVC-88 binary write
error reporting and all save/audio/storage code are unchanged.

### 1.3 Host baseline, fixed test and mutation audit

`tests/wii_audio_streaming_test.cpp` adds
`scenario_save_slot_probe_month_validation` (13 checks):

- month 0 non-empty save fixture: fixture write succeeds, slot is
  `SLOT_CORRUPTED`, `SlotFileName` is not populated, and
  `CheckDataNotCorrupt` is not called (4 checks);
- month 13 non-empty save fixture: same four checks (4 checks);
- January (month 1, lower valid bound) fixture: write succeeds, slot is
  `SLOT_OK`, name is copied, `CheckDataNotCorrupt` is called exactly once for
  that slot, and the check slot index matches (5 checks).  The existing
  valid-header scenario uses December (month 12), so the upper valid bound is
  also covered.

Host results:

- Exact parent `src/core/FileMgr.cpp`
  (`e2f56c35cf6634b5f959ebd42efc7dfb97eded5ebc3993525f1a0a83b8506026`,
  7,690 B) and `src/save/PCSave.cpp`
  (`285debd2c2fbf3a01b5a78508bdb97e0bf6d9b1245f788af0f27de25c578f3f8`,
  5,703 B) were extracted with `git show HEAD~1:...` into
  `revc91-baseline-src/` and compiled with the final test through
  `WII_FILEMGR_SOURCE`/`WII_PCSAVE_SOURCE` (`revc91-baseline-build.sh`, 617 B,
  SHA256 `77b511df2deae9b527635f906cbe05b3da61bf07e80c2a0c389d1bcef9e32b8d`;
  build log `revc91-baseline-build.txt`, 540 B, SHA256
  `56327ea94243b1d01fe6d5d2e5e8c9bf5c7c05b5f8e1981632ef62ac5d7a28ba`,
  only the pre-existing `FileMgr.cpp` unused-parameter warning).
- Pre-fix result (`revc91-newtest-baseline.txt`, 4,739 B, SHA256
  `890d1a5093b0c8c5897f435d9625339078ecd9fb304c884931fbe772dbf70536`):
  **362 checks, 6 failures - FAILED**.  Failures: month 0 slot state,
  populated name and `CheckDataNotCorrupt` call count (3); month 13 slot
  state, populated name and `CheckDataNotCorrupt` call count (3).  The three
  fixture-write checks and all four January checks passed on both sources.
- Fixed source (`revc91-newtest-fixed.txt`, 4,258 B, SHA256
  `6261033e0250d235b4f474e78b5ed9608e5c0ad19acd3decc3893448d6d60040`):
  **362 checks, 0 failures - all tests passed**.
- All 25 host test files pass via `revc67-tests.sh`, `count 25 failed 0`
  (`revc91-tests-final.txt`, 7,089 B, SHA256
  `8d3d55bd0d4c7052d142074fc54e49960d29b935c35c83e5db5c75c927b5d724`;
  `wii_audio_streaming_test` 362/0).

Mutation audit `revc91-mutate.py` (fresh baseline compile/run for every
mutant in a temporary tree, production/test sources copied and hash-checked
unchanged after the audit):

- 10 mutants, **10 killed, 0 survivors, 0 proven equivalents**:
  `M01_drop_lower_bound`, `M02_drop_upper_bound`, `M03_reject_january`,
  `M04_reject_december`, `M05_invalid_marked_empty`,
  `M06_invalid_marked_ok`, `M07_skip_month_validation`,
  `M08_valid_marked_corrupted`, `M09_validate_month_before_marker`,
  `M10_accept_month_13`.
- Restored production/test hashes: `PCSave.cpp`
  `8972715d6389cf81b37ddb24c2e0e0c51c36f32036d9027d221a41cdd970e960`;
  `FileMgr.cpp`
  `e2f56c35cf6634b5f959ebd42efc7dfb97eded5ebc3993525f1a0a83b8506026`;
  `wii_audio_streaming_test.cpp`
  `df71a08771b28705cd1a295a5c2ba2a9ebe77fa3aeaa012f689b327a0415ee88`;
  unchanged audit sources `WiiAudioStreaming.cpp`
  `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` and
  `sampman_wii.cpp`
  `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae`
  matched before and after.
- Evidence: `revc91-mut-results.json` (5,149 B, SHA256
  `fc46f9119f6dc066000ec7fed686ac2b4f6898deabe0da95cbdf8b432c2beb51`),
  `revc91-mut.log` (3,421 B, SHA256
  `21f0aa852e836b5add8c78e9b01a9dbe4fdf6c360f47645d4d5a5c90a49d163b`),
  `revc91-mutate.py` (9,434 B, SHA256
  `29b4f46d4ab10200e79169ec8306360d33d83e084853ea1aaf61d5af421ea34b`).
  Every mutant ran a fresh baseline compile/run and required the fixed
  baseline to pass before the mutated `PCSave.cpp` was compiled; all 10
  failed with clean test `FAIL` output.

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `PopulateSlotInfo` month check before slot acceptance | Non-empty save headers with month 0 or 13 were marked `SLOT_OK` with name copied and `CheckDataNotCorrupt` called before the date switch. | **Fixed** in `63b1f573`: reject `wMonth < 1 || wMonth > 12` as `SLOT_CORRUPTED` before name copy/corruption check. |
| `PopulateSlotInfo` month switch default | `default: assert(0)` aborts debug builds and, with `NDEBUG`, falls through with an uninitialized `month` pointer. | **Fixed** in `63b1f573`: mark corrupted and `continue` defensively. |
| Empty save marker | `TopLineEmptyFile` slots must stay empty and not be treated as corrupt-month. | Verified unchanged by the new scenario check and mutant `M09_validate_month_before_marker`. |
| Valid months 1 and 12 | Valid saves must still probe as `SLOT_OK` and preserve date formatting. | Verified by new January checks and existing December valid-header scenario; mutants `M03`/`M04` killed. |
| Other save/probe fields | Day, year, hour, minute, second, file name content and header tail are not range-validated here. | Audited unchanged; still low-risk observations, not changed in this unit. |
| REVC-90/89/88 fixes | FileMgr text/binary write reporting and exact header-read probe remain intact. | Unchanged; all existing host checks pass. |

Remaining low-risk observations / limits: real Wii hardware, audible output
and real Wiimote speaker remain unvalidated (Dolphin is hidden and muted);
none of the 13 gameplay gates injects an invalid save-header month, so the
fixed month probe rests on the 362-check host test, the 6-failure pre-fix
baseline, 10 killed mutants and release compile rather than a gameplay gate;
the host test compiles `FileMgr.cpp`/`PCSave.cpp` with local save/audio stubs
rather than a full engine build; no direct Dolphin boot of the DOL was
attempted in this unit (section 4.1), so the gameplay gates ran on the ELF
from the same release build; only the month field is validated, not other
`SYSTEMTIME` fields or save contents; non-Wii save backends and
save/replay-content validation beyond the gates remain as previously
recorded in REVC-80..90.

## 3. Rebuilt release (from `63b1f573`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc91-build-release-final.log`: 1,200 B, SHA256
`ba6191d0ddb7529525d4dde6b18a5b94e72fa16acf509a8a5a81fdd91b82ba20`.
The configure log shows `Building reVC GIT SHA1:
63b1f5734f4b921e9d099073345c2aacfacb07ac` and `git sha for the banner:
63b1f5734f4b921e9d099073345c2aacfacb07ac`; the build recompiled
`extras/GitSHA1.o`, `save/PCSave.o` and `wii-port/wii_game.o`, and relinked
the ELF; the DOL artifact was regenerated from that link and its bytes
changed from the REVC-90 build.

- ELF `build-wii-release/src/reVC.elf`: **37,530,284 B**, MD5
  `A507F88083D914F7FCFC0C2F095F2334`, SHA256
  `70df714490c1e3c8f603e5c114968f526cca8ace216ab79f7f5c271211871392`.
- DOL `build-wii-release/src/reVC.dol`: **5,455,152 B**, MD5
  `732E087882257051A56010694017FC0E`, SHA256
  `e974a799dd67b932ee4c7d979f44b3ef8dfac9d5c667eca778c7965a8a0d6f43`.
- Against the REVC-90 release (37,530,636 B ELF / 5,455,312 B DOL): ELF
  **-352 B**, DOL **-160 B**, loadable **5,454,884 B** (**-156 B** vs
  5,455,040 B).
- Release gate `revc91-release-gate.txt`: 978 B, SHA256
  `cf94b7cf84b63590552f7e5a51e4e5ef877975397fabccc28a3d8227a23bbd79`;
  stamp `'Dec 26 2026 19:11:58 UTC'`, git SHA
  `63b1f5734f4b921e9d099073345c2aacfacb07ac`, raw loadable SHA256
  `59d36fdf529ce66a0c8a74ade6bc52cf51687902d3524e8d16ceb3cbc1da95df`,
  normalized loadable SHA256
  `b1c31fea42c5a83f4a03c81b8891d479448dfbc5af5ad53b6570fa152404c029`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 4. Release gates, SD and profile

### 4.1 Harness and profile

A fresh private profile `dolphin-profile-revc91` was seeded from
`revc91-profile-config-backup.zip` (12,573 B, SHA256
`3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`).  The
shared SD baseline was restored through `revc73-restore-sd.py` and verified
with `revc58-check-sd.py` before the runs (`revc91-sd-before-restore.txt`,
883 B, SHA256
`1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`;
`revc91-sd-before.txt` and `revc91-sd-pre.txt`, 169 B each, SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`).

The runner `revc91-run.ps1` (3,601 B, SHA256
`50c8d16382d4112ef7615d68681752ec9b7839d0da1cdb1b24081dce5e9bbf85`)
ran Dolphin `-b -e <release binary> -u dolphin-profile-revc91` with
`Dolphin.DSP.Backend=No Audio Output`, `Muted=True`, `Volume=0`,
`ConfirmStop=False`, `WiiSDCard=True`, `WiiSDCardEnableFolderSync=False`,
`WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, `WriteLogToFile=True`,
`WiimoteEnableSpeaker=True`, hidden (`-WindowStyle Hidden`), own PID only, a
250 ms visible-window watcher on that PID, fault-marker stop check and the
120 s post-close teardown grace.  The runner `revc91-run-gates.py` (7,439 B,
SHA256 `9f6cc66c0107ffe5a3ef8aee106b7e24c3ba71b0649cf7bb9f995017bcf73f85`)
used the same 13 input pairs as REVC-77..90 and asserts `killed=False`,
`exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and an autotest
line before accepting each gate.  It restored and verified the shared SD
baseline after every gate.

No direct DOL boot was attempted in this unit.  The established hidden muted
route loaded the ELF `build-wii-release/src/reVC.elf` from the same
`63b1f573` release build as `reVC.dol`; the release gate records a DOL hash,
and only the DOL hash is recorded.  All 13 gates below are from that clean
ELF run in one uninterrupted runner invocation, each on its only game run.

### 4.2 Gate outcomes (each gate's only run, no retry)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc91-gate-hd` | `revc64-input-script.txt` `b23831e3.` / `revc64-autotest.txt` `d140d842.` | 382.3 s | 1,508,164 / 16,321 / `0704c1cfa1223bfbf27a0380f2a66ae208c0929802d61b146a71e9891144add5` | 150 s played, quitting; replay save-to-HD/load-from-HD path=sd:/apps/reVC/replay.rep; replay ended frames=474 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 at t=85016 / load valid=1 at t=95009; SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0 |
| `revc91-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac16.` / `revc67-autotest.txt` `e1535c1a.` | 151.7 s | 1,332,780 / 14,315 / `1112b4ab40bcf63dcc28ff4f83c5b21e867edca70e33da90e3df296fa62ce7bf` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc91-gate-hideout4` | `revc67-input-script.txt` `aac6d169.` / `revc67-autotest.txt` `e1535c1a.` | 151.2 s | 1,201,124 / 13,026 / `3eef89b41afcd2dbd3b76f0e8a1fa624c8cb536383337636bb193c6eb119f769` | 120 s played, quitting; garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528; full branch stored=4 max=4 door=1 nearDoor=1 at t=30030; full message GA_21 at t=102035 |
| `revc91-gate-idx0` | `revc68-wider-idx0.txt` `629495cd.` / `revc68-autotest60.txt` `e2111cc5.` | 188.1 s | 1,082,841 / 11,530 / `8dd604d56a9c028705d955b9276a7fe915c88c1e620959627958824f85dabb5b` | 60 s played, quitting; garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18354; full message GA_21 at t=39558 |
| `revc91-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab50.` / `revc68-autotest60.txt` `e2111cc5.` | 110.2 s | 1,014,480 / 10,803 / `3b89f0c72cbc9d9ffc5dde9fbb9405741d17fd28fafa75d1d5a11ebdbe69ef23` | 60 s played, quitting; garage type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18804; full message GA_21 at t=40008 |
| `revc91-gate-idx6` | `revc68-wider-idx6.txt` `afe61475.` / `revc68-autotest60.txt` `e2111cc5.` | 95.5 s | 1,064,648 / 11,373 / `1ff1757899b25b3e50fd6ab0f7640c04a0fbfe0a3d41060fc454cde5b741b927` | 60 s played, quitting; garage type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18451; full message GA_21 at t=39655 |
| `revc91-gate-koth` | `input-script-koth.txt` `7ea6ace6.` / `revc46-autotest-140.txt` `20ad30b4.` | 192.6 s | 1,748,323 / 18,782 / `85a49ee00a8e0f98df707acaf053054aa43e10f24122c5bba0fb0ba3317dabe6` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc91-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac1.` / `revc46-autotest-200.txt` `3659e0a6.` | 222.2 s | 1,910,810 / 20,762 / `15e068d99bdbb3f06fa97664f81c8c9981992dda89123d11eef6764e44ed369c` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc91-gate-toyrace-driven` | `revc71-rc-drive.txt` `f0926101.` / `revc46-autotest-200.txt` `3659e0a6.` | 217.7 s | 1,786,611 / 19,482 / `403deb2ccdba98f0b68b3f73f4f013e718b89d22f9220b3f8017665237e42d72` | 200 s played, quitting; rc race on; to player 3, +$1000; rc race off (over) |
| `revc91-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d0.` / `revc46-autotest-140.txt` `20ad30b4.` | 157.5 s | 1,139,640 / 12,476 / `85abc953b594485bf23c588d2bf2d2f225287e7fb9bc7467a5abdafbbb8aec38` | 140 s played, quitting; dance-off, 62 hits; prompts jump=87 duck=101 nod=108; to player 1, +$1124; off (over) |
| `revc91-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572.` / `revc46-autotest-360.txt` `2d3bd875.` | 376.5 s | 2,862,738 / 31,466 / `ed981803a4283cfd9e89f640ddc3dcc85aa16221003dd36eec5b82953e9ad3fc` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; run off (delivered); party wall is back |
| `revc91-gate-cnr` | `input-script-cnr-play.txt` `febf15ca.` / `revc46-autotest-100.txt` `6610fac6.` | 123.6 s | 1,106,919 / 11,941 / `a7a41fd804c96fbb2ce5714505156e0679460ee9b8b3556242fd2c40237fcbee` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc91-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559b.` / `revc46-autotest-200.txt` `3659e0a6.` | 218.2 s | 2,202,822 / 23,671 / `896f64c2d00ad8530c9edcecbf82faf65e8994987389594f86f48a0f95c49762` | 200 s played, quitting; cop shift on; case open; case lost (timeout); cop shift off (siren off); party wall is back; drive geo base=0.870 z=14.642 colz=-0.81,-0.81,-0.81,-0.81 nz=1.00,1.00,1.00,1.00 ratio=0.87,0.87,0.88,0.88 spring=0.45 line=0.80 t=176762 |

Total gate elapsed time: **2,587.3 s** on the ELF gate run, one uninterrupted
runner invocation, each gate its only game run.  Every gate was
`killed=False exitCode=0`, had `maxVisibleWindows=0`, `faults=0 shutdown=1`,
contained `WII init: DMAudio done`, both expected `WII autotest:` lines, and
the expected gameplay outcome above; no timeout, hang, teardown stall, retry
or host interruption occurred in the accepted run.  (Host load made this
run slower than REVC-90's 2,181.9 s, but every gate still completed on its
first run.)  Full input hashes, runner records and outcome lines are in
`revc91-gates-evidence.txt`; per-gate runner records are in
`revc91-run-*.txt`.

### 4.3 Records, SD verification and cleanup

- Runner console `revc91-gates-console.log`: 14,552 B, SHA256
  `834b6f824174e6b855d2e5d3a21619bd0e367058812cc4e86f2fb8de973fd5a1`;
  gate summary `revc91-gates-summary.txt`: 6,422 B, SHA256
  `f0af163b6b692dc1e896a66f3b10b0e7079c4e2e0392d838b6a04d99a2143966`;
  extracted evidence `revc91-gates-evidence.txt`: 16,896 B, SHA256
  `82721736e63ef55c5220d74a2509ee5fc58f81c7074b2ee507575dbd19c3a9d7`
  (generated by `revc91-gates-evidence.py`, 4,802 B, SHA256
  `8eb71629d8dc09e5534c90c34ccb6b86f40d30667deaa298a5ed6221b51c4823`);
  profile log manifest `revc91-log-manifest.txt`: 1,629 B, SHA256
  `d6d1e04835f9a1b356795cda4cd7c7282eb37318174cad7d6ad473dc3669da4d`
  (14 files, 22,164,722 B: 13 gate logs 19,961,900 B plus `dolphin.log`
  2,202,822 B, a copy of the last run `copshift`).
- No REVC-91 Dolphin process remained (no Dolphin.exe command line matched
  the REVC-91 profile/ELF; one unrelated Dolphin.exe process from another
  lane was present and was not touched).  The private profile
  `dolphin-profile-revc91` was deleted entirely at cleanup (51 files,
  22,692,751 bytes including the 14 logs).  Compact evidence files are listed
  in `revc91-evidence-manifest.txt` (39 files, 3,614 B, SHA256
  `197e8c006ebf643e993fbe09ff428aaef26ccee17f4d909ffdc610611d348bab`).
- Final SD restore/verify on the shared image `F:/opencode_tmp/reVC-sd-39.img`:
  `revc91-sd-final-restore.txt` 883 B, SHA256
  `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`
  (exit 0); `revc91-sd-verify.txt` 169 B, SHA256
  `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`
  (exit 0): `/APPS/REVC/input-script.txt` 1,088 B
  `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `/APPS/REVC/autotest.txt` 5 B
  `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
  The shared SD image was restored to baseline, not deleted; a final
  post-cleanup `revc58-check-sd.py` also exited 0 with the same hashes.
- Cleanup record `revc91-cleanup.txt`: 2,551 B, SHA256
  `89b9a45d47548ae0eb40c77724c469eb4a5249c35da33361533b4446f6f1d5cd`.
  Removed the private profile directory (51 files, 22,692,751 B); temp/
  opencode scratch removed (`revc91-baseline-test/` 1 file 394,509 B,
  `revc91-baseline-src/` 2 files 13,393 B, `revc91-fixed-test/` 1 file
  394,723 B, `revc91-mut/` 70 files 9,254,288 B, empty
  `revc91-fixed-build.txt`, 0 `revc91-*.pyc`; recorded scratch 10,056,913 B);
  `revc91-baseline-build.txt` (540 B) retained as compact evidence;
  `D:/PortalData/temp` had no `revc91*` entries.  The pre-existing untracked
  `build-log.txt` and `build-wii-release/` were not staged, reverted or
  deleted; `DISPATCH-LEDGER.md` was not edited.
- `RELEASE-IDENTITY.md` and `CHANGELOG.md` (created in REVC-84) are updated
  with the current REVC-91 release identity and entry.

## 5. Cleanup and not covered

Cleanup and final SD/process verification are recorded in section 4.3 and
`revc91-cleanup.txt`; the final SD baseline is verified with exit 0 and no
own Dolphin remains.

Not covered: real Wii hardware, audible output and real Wiimote speaker
(Dolphin is hidden and muted, so no audible, wall-clock audio-render or real
Wiimote speaker claim is made).  The 13 gameplay gates exercise normal save
probing, quicksave/load and coop paths, but none injects a save header with
an invalid month, so the fixed month handling rests on the 362-check host
test, the 6-failure pre-fix baseline, the 10 killed mutants and release
compile rather than a gameplay gate.  The host test compiles
`FileMgr.cpp`/`PCSave.cpp` directly with PCSave/audio stubs; no direct
Dolphin boot of the rebuilt DOL was attempted in this unit and the accepted
13-gate run used the ELF from the same `63b1f573` release build, with both
ELF and DOL hashes recorded by the release gate.  Only the month range is
validated; day/year/time fields, header tail and save contents are not
range-validated by this change.  `ReadInSizeofSaveFileBuffer`,
`MakeValidSaveName`, `GenericSave`'s checksum call-site count, `_WIN32`
runtime behavior, non-Wii save backends and save/replay content validation
beyond the gates remain as previously recorded.  ASND IRQ timing versus
`StopVoice`, WAV/ADPCM malformed edge cases, >32 KB IMA blocks, MPEG
decode/seek/close, cache FAT durability and prior REVC-80..90 limits remain
as previously recorded.
