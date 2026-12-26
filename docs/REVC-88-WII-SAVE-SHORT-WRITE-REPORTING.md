# REVC-88: Wii save short-write error reporting in FileMgr

Scope: the next save failure-reporting gap left after REVC-86 and REVC-87.
`GenericSave` in `src/save/GenericGameStorage.cpp` writes the trailing
checksum with:

```cpp
CFileMgr::Write(file, (const char *) &CheckSum, sizeof(CheckSum));
if (CFileMgr::GetErrorReadWrite(file)) {
	PcSaveHelper.nErrorCode = SAVESTATUS_ERR_SAVE_WRITE;
	...
	return false;
}
```

It does not inspect the checksum `Write` return count; it relies on
`CFileMgr::GetErrorReadWrite`.  After REVC-86 that helper returns
`myfeof(fd) || myferror(fd)`, and pre-fix `myferror` returned only
`ferror(myfiles[fd].file)`.  The binary `myfwrite` path returned the
`fwrite` item count directly, so a short binary write whose stdio `ferror`
indicator remained clear (for example a partial device/FAT write reported
only through the return count) was invisible to `GetErrorReadWrite`.
`GenericSave` could therefore log `GenericSave OK` and return true while the
checksum was only partly written, leaving a truncated or corrupt save file.

**Result: one real save failure-reporting defect fixed** in
`src/core/FileMgr.cpp`.  `myFILE` now carries a per-slot `writeError` flag,
cleared in `myfopen`; the binary `myfwrite` path records `writeError = true`
whenever `fwrite` returns fewer than `n` items; and `myferror` returns
`ferror(...) || myfiles[fd].writeError`.  A short save write therefore makes
`CFileMgr::GetErrorReadWrite` true even when stdio's own error indicator stays
clear, so `GenericSave` takes its existing failure path
(`SAVESTATUS_ERR_SAVE_WRITE`, close, trace, false).  The fix is commit
`37c17acdfbbaa6b349178d6dd060baadd2006935` on `coop-debug` (parent
`79bde7759512fc2f7e1f9c1bed564dfefae56ff2`).  The extended
`tests/wii_audio_streaming_test.cpp` (304 checks) fails 1 check against the
pre-fix source and passes 304/304 on the fix; all 25 host test files pass
(`count 25 failed 0`).  The curated mutation audit has 10 mutants: fresh
baseline each, 10/10 killed, 0 survivors, 0 proven equivalents.  The release
was rebuilt from the fix commit and all 13 hidden, muted release gates passed
in one uninterrupted runner invocation on the rebuilt ELF from the same
release build (section 4).  SD was restored and verified before the runs,
after every Dolphin run and finally; the private profile and temp scratch
were removed after extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `79bde7759512fc2f7e1f9c1bed564dfefae56ff2` (`docs: record
  REVC-87 Wii save deletion fix, release gates and cleanup (REVC-87)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.  `DISPATCH-LEDGER.md` was not edited.
- Previous release was built from the REVC-87 fix commit `501aee19`.
- A fresh private profile `dolphin-profile-revc88` was seeded for this unit
  from the retained REVC-85 config/Wii backup (`revc85-profile-config-backup.zip`,
  12,573 B, SHA256
  `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`), and a
  copy was retained as `revc88-profile-config-backup.zip` (12,573 B, same
  SHA256; 42 `Config/` + `Wii/` archive entries).  The private profile
  directory was deleted at cleanup.
- Pre-change 25-file host baseline (`revc88-tests-before.txt`, 2,905 B,
  SHA256 `0a3049405d348ddafd7c9edfa9f8ba10fba93f80feaad55c0b49bbeb3d9b015f`,
  identical to the REVC-87 final run): `count 25 failed 0`.

### 1.2 Defect and fix commit

`37c17acdfbbaa6b349178d6dd060baadd2006935` (on `coop-debug`, parent
`79bde7759512fc2f7e1f9c1bed564dfefae56ff2`):

```
fix: remember FileMgr short writes for save error reporting (REVC-88)
```

`git show --numstat`:

```
7   2   src/core/FileMgr.cpp
36  0   tests/wii_audio_streaming_test.cpp
2 files changed, 43 insertions(+), 2 deletions(-)
```

Pre-fix `FileMgr.cpp` relevant paths:

```cpp
struct myFILE
{
	bool isText;
	FILE *file;
};
...
found:
	myfiles[fd].isText = strchr(mode, 'b') == nil;
...
static int
myferror(int fd)
{
	if(fd <= 0 || fd >= NUMFILES || myfiles[fd].file == nil)
		return -1;
	return ferror(myfiles[fd].file);
}
...
static size_t
myfwrite(void *buf, size_t elt, size_t n, int fd)
{
	...
	if(myfiles[fd].isText){
		...
	}
	return fwrite(buf, elt, n, myfiles[fd].file);
}
```

The fix adds a per-slot `writeError` flag:

```cpp
struct myFILE
{
	bool isText;
	bool writeError;
	FILE *file;
};
```

clears it when a slot is opened:

```cpp
found:
	myfiles[fd].isText = strchr(mode, 'b') == nil;
	myfiles[fd].writeError = false;
```

records a short binary write:

```cpp
	size_t written = fwrite(buf, elt, n, myfiles[fd].file);
	if(written != n)
		myfiles[fd].writeError = true;
	return written;
```

and includes it in the error check:

```cpp
	return ferror(myfiles[fd].file) || myfiles[fd].writeError;
```

`written` is the stdio item count, so `written != n` covers every short
binary write (including a zero count) while leaving clean writes unchanged.
`myfopen` resets the flag, so a later open reusing the slot cannot inherit an
old write error.  The text-mode `myfwrite` path is unchanged; save code uses
the binary path.  The caller-side fix in `GenericSave` is not needed because
its existing `GetErrorReadWrite` check now sees the short save/checksum
write; `PcClassSaveRoutine` already checks exact write counts from REVC-86 and
`SaveSlot`/`DeleteSlot` failure reporting from REVC-86/87 is unchanged.
Adjacent save paths audited and left unchanged: `PopulateSlotInfo` header
read handling, `ReadInSizeofSaveFileBuffer`/`ReadDataFromFile` read counts,
`MakeValidSaveName`, and `GenericSave`'s unchecked checksum `Write` return
count (the FileMgr flag now covers its short-write case).

This is a host-test, baseline and mutation proven fix, not a claim of real Wii
hardware validation.

### 1.3 Host baseline, fixed test and mutation audit

`tests/wii_audio_streaming_test.cpp` already compiles `FileMgr.cpp` whole
with local `fopen`/`fwrite`/`fclose`/`feof`/`ferror` wrappers for fault
injection.  The new checks in `scenario_filemgr_read_write_error_detection`
(inside the existing FileMgr scenario, after the REVC-86 error-indicator
cases):

- open `revc87-save-test-short.b`, set the first write to a short write
  (`g_saveIoFailWriteOnCall = 1`, `g_saveIoFailWriteSetsError = false`,
  `g_saveIoFailWriteReturnsFull = false`), and call
  `CFileMgr::Write(fd, "DATA", 4)`; the wrapper writes three items and
  returns 3 while keeping `ferror` clear.  Checks: `wrote == 3`,
  `GetErrorReadWrite(fd) != 0`, and successful close.
- reopen the same path with clean settings and call
  `CFileMgr::Write(fd, "DATA", 4)`; checks: full write returns 4,
  `GetErrorReadWrite(fd) == 0` (the remembered short write was cleared on
  open), and successful close.  Fixtures are removed afterwards.

Host results:

- Pre-fix source with the final 304-check test
  (`revc88-newtest-baseline.txt`, 227 B, SHA256
  `d84c149bbfebcaa894c463f554a0298499b7a86297cee0a9f38fc7448366833f`):
  **304 checks, 1 failure - FAILED**.  Failure: `filemgr: short write
  without ferror was not remembered`.  The short-write count, close, clean
  write and reopen checks passed on both sources.  Build used copies of
  parent `FileMgr.cpp`/`PCSave.cpp` via `WII_FILEMGR_SOURCE`/
  `WII_PCSAVE_SOURCE`; `revc88-baseline-build.sh` (608 B, SHA256
  `fdc72e5a41286dc4fe2d03839b3eb81d4ccd546eb58e38a0eefefe9ac4c8e1a3`).
- Fixed source (`revc88-newtest-fixed.txt`, 138 B, SHA256
  `5a905fcf7929065125e03e7532f4c4c21ecb6e5d5f71b7b606e59e0489f0950f`):
  **304 checks, 0 failures - all tests passed**.
- All 25 host test files pass via `revc67-tests.sh`, `count 25 failed 0`
  (`revc88-tests-final.txt`, 2,905 B, SHA256
  `fbad0333106ec2858da0bec082475a2bb2de04159254d540805e841c26206657`;
  `wii_audio_streaming_test` 304/0).

Mutation audit `revc88-mutate.py` (fresh baseline compile/run for every
mutant in a temporary tree, production/test sources copied and hash-checked
unchanged after the audit):

- 10 mutants, **10 killed, 0 survivors, 0 proven equivalents**:
  `F01_drop_short_write_flag`, `F02_flag_only_zero_write`,
  `F03_flag_clean_writes`, `F04_ignore_write_flag_in_myferror`,
  `F05_and_instead_of_or`, `F06_no_reset_on_open`, `F07_reset_to_true`,
  `F08_drop_ferror`, `F09_myferror_always_zero`,
  `F10_myferror_always_one`.
- Restored production/test hashes: `FileMgr.cpp`
  `35e2ae874d32688cb7483bfc39d9a7c0f94dcac24bb2873d5d562f7fa8bd12b2`,
  `wii_audio_streaming_test.cpp`
  `28fb081356efebde5b7404f37795c106e63bf744faf5175b0fb7b0f8d18a0f11`;
  unchanged audit sources `PCSave.cpp`
  `c734db34c59809ec5d20f3e280f4ca953b52185b549995560bbb170adb7ddc67`,
  `WiiAudioStreaming.cpp`
  `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` and
  `sampman_wii.cpp`
  `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae`
  matched before and after.
- Evidence: `revc88-mut-results.json` (7,036 B, SHA256
  `a89d48bb91ed9644f383301b967da6363e56f115f2b414403c58b67bf2b05c70`),
  `revc88-mut.log` (3,636 B, SHA256
  `f9142d6e7357a43df6377e1fa18f52a552c72536970167aa0b0b9fbe3c5e180b`),
  `revc88-mutate.py` (8,071 B, SHA256
  `7a52ff352095174a1efc9154f3e01b0f15ca931a429daec56efb53c9c339d84d`).
  The audit compiled and ran the fresh fixed baseline for every mutant and
  required failure on each source mutant; the pre-fix 1-failure host result
  is recorded separately above.

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `myfwrite` binary path | Returned `fwrite` item count but did not remember a short write; `GetErrorReadWrite` could remain clean if stdio `ferror` was clear, and `GenericSave` checks only `GetErrorReadWrite` after its checksum `Write`. | **Fixed** in `37c17acd`: added per-slot `writeError`, set on `written != n`, ORed into `myferror`, cleared on `myfopen`. |
| `GenericSave` checksum write | Call site ignores the `Write` return count; relies on `GetErrorReadWrite`. | Audited unchanged; with the FileMgr fix a short binary checksum write now reaches the existing `SAVESTATUS_ERR_SAVE_WRITE` failure path. The call-site return count itself remains unchecked. |
| `PcClassSaveRoutine` / `SaveSlot` / `DeleteSlot` | REVC-86/87 checks unchanged (exact header/data counts, create/close failure and deletion reporting). | Audited unchanged. |
| `myfopen` slot reuse | `myFILE` slots are reused; a stale write flag would poison a later save. | **Fixed** in `37c17acd` by clearing `writeError` on open; host reopen checks cover it. |
| Text-mode `myfwrite` | Separate LF/CRLF path, not used by the binary save format. | Audited unchanged; not covered by the new flag or test. |
| `PopulateSlotInfo` header / `ReadInSizeofSaveFileBuffer` / `MakeValidSaveName` | Earlier low-risk observations remain: header read count/error and uninitialised stack header on failed read, read-count handling, unbounded name formatting. | Audited unchanged; not addressed in this unit. |

Remaining low-risk observations / limits: real Wii hardware, audible output
and real Wiimote speaker remain unvalidated (Dolphin is hidden and muted);
none of the 13 gameplay gates injects a short SD write, so the fixed
short-write reporting rests on the 304-check host test, the 1-failure pre-fix
baseline, 10 killed mutants and release compile rather than a gameplay gate
-- `hd` exercises the normal probe/save/load path only; the host test covers
`CFileMgr` directly rather than compiling and running all of `GenericSave`;
the binary FileMgr path is covered, not text-mode writes; `_WIN32` runtime
behavior is not separately exercised; a direct Dolphin boot of the DOL was
not attempted in this unit (section 4.1), so the gameplay gates ran on the
ELF from the same release build; non-Wii save backends and save/replay
content validation beyond the gates remain as previously recorded in
REVC-80..87.

## 3. Rebuilt release (from `37c17acd`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc88-build-release-final.log`: 1,201 B, SHA256
`62eb934b337b2c58660aca3358a8d58b3205b98c60c694108dca9a021841bf24`.
The configure log shows `Building reVC GIT SHA1:
37c17acdfbbaa6b349178d6dd060baadd2006935` and `git sha for the banner:
37c17acdfbbaa6b349178d6dd060baadd2006935`; the build recompiled
`core/FileMgr.o`, `wii-port/wii_game.o` and `extras/GitSHA1.o`, and relinked
the ELF; the DOL artifact was regenerated from that link and its hash
changed from the REVC-87 build.

- ELF `build-wii-release/src/reVC.elf`: **37,530,396 B**, MD5
  `D69D5378512F6221AABDEA511030FCAB`, SHA256
  `58b109e3bb7dd4c023cd0736bb8e17ba660fbf905476db90fe773ce1318c185b`.
- DOL `build-wii-release/src/reVC.dol`: **5,455,312 B**, MD5
  `8DBDFB54E37C54E256C0682DE1FCE0F0`, SHA256
  `b0023655b64ca50cd0fed2871f73654bdbd501cccb5a0627d6c684b753de7a81`.
- Against the REVC-87 release (37,530,348 B ELF / 5,455,248 B DOL): ELF
  **+48 B**, DOL **+64 B**, loadable **5,455,004 B** (**+32 B** vs
  5,454,972 B).
- Release gate `revc88-release-gate.txt`: 968 B, SHA256
  `b05c42c3f5e487a255abf0fe95f747b1b2dada30d8b8083c18d6200edd306794`;
  stamp `'Dec 26 2026 16:54:02 UTC'`, git SHA
  `37c17acdfbbaa6b349178d6dd060baadd2006935`, raw loadable SHA256
  `50f66a54783db590667ddebd5fdfec62eb2d08c7ba3e8d773e9dc25ea27c991c`,
  normalized loadable SHA256
  `1af6553508a1dfe498354f68a82b62d11fc07405030b48223390edfc8eab7011`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 4. Release gates, SD and profile

### 4.1 Harness and profile

A fresh private profile `dolphin-profile-revc88` was seeded from the retained
REVC-85 config/Wii backup (`revc88-profile-config-backup.zip`).  The shared
SD baseline was restored through `revc73-restore-sd.py` and verified with
`revc58-check-sd.py` before the runs (`revc88-sd-pre.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`;
`revc88-sd-before-restore.txt` 408 B SHA256
`a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`;
`revc88-sd-before.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`).

The runner `revc88-run.ps1` (3,602 B, SHA256
`5d4cc5f6de5655861987e0c89b2ac348718bc95a6ab0c922cbd9ddf986f64d98`)
ran Dolphin `-b -e <release binary> -u dolphin-profile-revc88` with
`Dolphin.DSP.Backend=No Audio Output`, `Muted=True`, `Volume=0`,
`ConfirmStop=False`, `WiiSDCard=True`, `WiiSDCardEnableFolderSync=False`,
`WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, `WriteLogToFile=True`,
`WiimoteEnableSpeaker=True`, hidden (`-WindowStyle Hidden`), own PID only, a
250 ms visible-window watcher on that PID, fault-marker stop check and the
120 s post-close teardown grace.  The runner `revc88-run-gates.py` (7,441 B,
SHA256 `02ceaaa160baf5a97d889a951cb3e230d0e7c1560049222ba5ce0f627ad0d64b`)
used the same 13 input pairs as REVC-77..87 and asserts `killed=False`,
`exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and an autotest
line before accepting each gate.  It restored and verified the shared SD
baseline after every gate.

No direct DOL boot was attempted in this unit.  The established hidden muted
route (used in REVC-77..86 and, after the failed DOL pre-run attempt, in
REVC-87) loaded the ELF `build-wii-release/src/reVC.elf` from the same
`37c17acd` release build; the release gate records both ELF and DOL hashes,
and only the DOL hash is recorded.  All 13 gates below are from that clean
ELF run in one uninterrupted runner invocation, each on its only game run.

### 4.2 Gate outcomes (each gate's only run, no retry)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc88-gate-hd` | `revc64-input-script.txt` `b23831e3.` / `revc64-autotest.txt` `d140d842.` | 169.7 s | 1,472,854 / 16,019 / `a7ae1fabacb45306fe890f4f7180bffc2eb22416b6fb582151f444801ed85b15` | 150 s played, quitting; replay save-to-HD/load-from-HD path=sd:/apps/reVC/replay.rep; replay ended frames=477 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 at t=85016 / load valid=1 at t=95009; SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0 |
| `revc88-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac16.` / `revc67-autotest.txt` `e1535c1a.` | 139.2 s | 1,312,982 / 14,152 / `622fdaf460240ef541e5c412f70bf63afbbb2919e2167738f610bf7e68963efb` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc88-gate-hideout4` | `revc67-input-script.txt` `aac6d169.` / `revc67-autotest.txt` `e1535c1a.` | 140.6 s | 1,222,192 / 13,169 / `9b55a26d5820f28be9d9b8d843f18b87473c10d21b383b8b4bb7577b92198070` | 120 s played, quitting; garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528; full branch stored=4 max=4 door=1 nearDoor=1 at t=30030; full message GA_21 at t=102035 |
| `revc88-gate-idx0` | `revc68-wider-idx0.txt` `629495cd.` / `revc68-autotest60.txt` `e2111cc5.` | 71.4 s | 1,066,876 / 11,402 / `69c338b71b66525b78e44c3448a50a1b6ca4d70dfab56152d6d0aae8719952ee` | 60 s played, quitting; garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18354; full message GA_21 at t=39558 |
| `revc88-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab50.` / `revc68-autotest60.txt` `e2111cc5.` | 72.2 s | 995,988 / 10,662 / `c0b696f5c50bbded2a309e0af7067dbe5aad7d2373deb756d23e6d8db10eecf3` | 60 s played, quitting; garage type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18799; full message GA_21 at t=40003 |
| `revc88-gate-idx6` | `revc68-wider-idx6.txt` `afe61475.` / `revc68-autotest60.txt` `e2111cc5.` | 82.7 s | 1,064,678 / 11,393 / `6f6ff28b4f86562cf8a43be8476567653f45f84343952abb6eabdef5e2ca4381` | 60 s played, quitting; garage type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18451; full message GA_21 at t=39655 |
| `revc88-gate-koth` | `input-script-koth.txt` `7ea6ace6.` / `revc46-autotest-140.txt` `20ad30b4.` | 153.3 s | 1,689,986 / 18,280 / `04885b54ac4f2b8c66caa2124318de6dfd766d43694c711c523a5d447e02e8fb` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc88-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac1.` / `revc46-autotest-200.txt` `3659e0a6.` | 213.6 s | 1,887,306 / 20,508 / `645161a9c12d5130cf8765699ef3c50f7892fd5bbc9c10f38ec5b85b95922432` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc88-gate-toyrace-driven` | `revc71-rc-drive.txt` `f0926101.` / `revc46-autotest-200.txt` `3659e0a6.` | 213.4 s | 1,843,286 / 20,071 / `72ccd95d8afa89b55b27cfd270fbd1f40e16842329c73a9fb67914ff03f4c0f0` | 200 s played, quitting; rc race on; to player 3, +$1000; rc race off (over) |
| `revc88-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d0.` / `revc46-autotest-140.txt` `20ad30b4.` | 161.9 s | 1,141,982 / 12,496 / `0668df78394e7bbb2576692b7f819920690a623211d721bb90c0f8edb82e78c0` | 140 s played, quitting; dance-off, 64 hits; prompts jump=113 duck=95 nod=88; to player 1, +$1128; off (over) |
| `revc88-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572.` / `revc46-autotest-360.txt` `2d3bd875.` | 394.5 s | 2,874,103 / 31,589 / `33e3be760c4fe82164343c1f5c430484ca156e7fdadadd15141470a11744ab09` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; run off (delivered); party wall is back |
| `revc88-gate-cnr` | `input-script-cnr-play.txt` `febf15ca.` / `revc46-autotest-100.txt` `6610fac6.` | 116.8 s | 1,092,768 / 11,773 / `718c5036c4a6221373703edbd149b60e20984f628bb466248888008dd664bb67` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc88-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559b.` / `revc46-autotest-200.txt` `3659e0a6.` | 213.0 s | 2,822,789 / 30,288 / `98b7aa965ffb61e8ceea4177e695034848f6e16930898a853d34d0a04305394e` | 200 s played, quitting; cop shift on; case open; case lost (timeout); cop shift off (session); party wall is back; drive geo base=0.870 z=8.706 colz=-0.35,-0.59,3.86,3.96 nz=-0.15,0.99,0.99,0.99 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=86670 |

Total gate elapsed time: **2,142.3 s** on the ELF gate run, one uninterrupted
runner invocation, each gate its only game run.  Every gate was
`killed=False exitCode=0`, had `maxVisibleWindows=0`, `faults=0 shutdown=1`,
contained `WII init: DMAudio done`, both expected `WII autotest:` lines, and
the expected gameplay outcome above; no timeout, hang, teardown stall, retry
or host interruption occurred in the accepted run.  Full input hashes,
runner records and outcome lines are in `revc88-gates-evidence.txt`; per-gate
runner records are in `revc88-run-*.txt`.

### 4.3 Records, SD verification and cleanup

- Runner console `revc88-gates-console.log`: 14,542 B, SHA256
  `17dc32cfb67f067f4d1f4dc81f6f3273f69f1eb452f85a3d7d2b86c9f8535fd2`;
  gate summary `revc88-gates-summary.txt`: 6,416 B, SHA256
  `f80b0434771fd61770e625c86d0e5110272f93d9af3d900c8ff2b8c654855b46`;
  extracted evidence `revc88-gates-evidence.txt`: 16,822 B, SHA256
  `726413ef6d13fd446935ee73cfcbdad79e504b246288271481c83148855786a2`;
  profile log manifest `revc88-log-manifest.txt`: 1,628 B, SHA256
  `caf005a98e7456f31947ee76d21d5f80ae12ab90f812aaa9215a8f08751ff195`
  (14 files, 23,310,579 B: 13 gate logs 20,487,790 B plus `dolphin.log`
  2,822,789 B, a copy of the last run `copshift`).
- No Dolphin process for this unit remained (own-path process count 0; a
  separate Dolphin process under
  `C:/Users/sherv/Desktop/Projects/Ballanced` was not this unit's and was not
  touched).  The private profile `dolphin-profile-revc88` was deleted
  entirely at cleanup (58 files, 163,407,644 bytes including the 14 logs).
  Compact evidence files are listed in `revc88-evidence-manifest.txt`
  (38 files, 3,517 B, SHA256
  `c55a0c43b9546612d1d06aaa23ca82d0d227f476d84a8b020b905b36e714f477`).
- Final SD restore/verify on the shared image `F:/opencode_tmp/reVC-sd-39.img`:
  `revc88-sd-final-restore.txt` 408 B, SHA256
  `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`
  (exit 0); `revc88-sd-verify.txt` 169 B, SHA256
  `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`
  (exit 0): `/APPS/REVC/input-script.txt` 1,088 B
  `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `/APPS/REVC/autotest.txt` 5 B
  `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
  The shared SD image was restored to baseline, not deleted.
- Cleanup record `revc88-cleanup.txt`: 2,295 B, SHA256
  `d241731d35d8958d211f721436faffb71ec6fe682f1b50c040a41e31a49f468c`.
  Removed the private profile directory (58 files, 163,407,644 B); temp/
  opencode scratch removed (`revc88-baseline-test/` 1 file 381,763 B,
  `revc88-baseline-src/` 2 files 13,611 B, `revc88-fixed-test/` 1 file
  382,275 B, `revc88-mut/` 70 files 8,861,876 B, two empty build logs,
  three `__pycache__` bytecode files 22,639 B; recorded scratch 9,662,164 B);
  `D:/PortalData/temp` had no `revc88*` entries.  The pre-existing untracked
  `build-log.txt` and `build-wii-release/` were not staged, reverted or
  deleted; `DISPATCH-LEDGER.md` was not edited.
- `RELEASE-IDENTITY.md` and `CHANGELOG.md` (created in REVC-84) are updated
  with the current REVC-88 release identity and entry.

## 5. Cleanup and not covered

Cleanup and final SD/process verification are recorded in section 4.3 and
`revc88-cleanup.txt`; the final SD baseline is verified with exit 0 and no
own Dolphin remains.

Not covered: real Wii hardware, audible output and real Wiimote speaker
(Dolphin is hidden and muted, so no audible, wall-clock audio-render or real
Wiimote speaker claim is made).  The 13 gameplay gates exercise the normal
probe/quicksave/load path (`hd` logs a successful `GenericSave`, quicksave
and load), but none injects a short SD write, so the fixed short-write
reporting behavior rests on the 304-check host test, the 1-failure pre-fix
baseline, the 10 killed mutants and the release compile rather than a
gameplay gate.  The host test compiles and exercises `CFileMgr` directly with
fault-injection wrappers; it does not compile and run `GenericSave` whole.
Text-mode short writes are not covered by the new flag; only the binary
save-write path is.  No direct Dolphin boot of the rebuilt DOL was attempted
in this unit; the accepted 13-gate run used the ELF from the same `37c17acd`
release build, with both ELF and DOL hashes recorded by the release gate.
`GenericSave`'s checksum `Write` return count is still not checked at the
call site, although short binary writes now reach its existing
`GetErrorReadWrite` failure path; `PopulateSlotInfo` header read handling,
`ReadInSizeofSaveFileBuffer` read counts and `MakeValidSaveName` remain
unchanged; non-Wii save backends and save/replay content validation beyond
the gates; ASND IRQ timing versus `StopVoice`, WAV/ADPCM malformed edge
cases, >32 KB IMA blocks, MPEG decode/seek/close, cache FAT durability and
prior REVC-80..87 limits remain as previously recorded.
