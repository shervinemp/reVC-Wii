# REVC-86: Wii save failure reporting and FileMgr write-error detection

Scope: the Wii save flow left as an open area after the REVC-80..85 audio-stack
units.  The save UI calls `PcSaveHelper.SaveSlot(slot)` from
`MENUPAGE_SAVING_IN_PROGRESS` in `src/core/Frontend.cpp` and treats a zero
return as success (`if (SaveSlot) { ... SaveFailedText() ... }`).  `SaveSlot`
opens `ValidSaveName` with `CFileMgr::OpenFile(..., "wb")`, runs
`GenericSave(file)` and closes the file; `GenericSave` in
`GenericGameStorage.cpp` writes blocks through
`PcSaveHelper.PcClassSaveRoutine(file, data, size)` and finally writes the
checksum through `CFileMgr::Write` followed by
`CFileMgr::GetErrorReadWrite(file)`.

Three related defects let a failed save be reported as success or skip
cleanup:

1. `CFileMgr::GetErrorReadWrite(fd)` returned only `myfeof(fd)` (the commented
   `ferror` line in `myfeof` was dead code).  `feof` is a read-side indicator:
   a failed `fwrite` sets `ferror`, so write errors -- including the checksum
   write in `GenericSave` and block writes in `PcClassSaveRoutine` -- were
   never reported through `GetErrorReadWrite`.
2. `C_PcSave::SaveSlot` returned `false` (zero) when `OpenFile` failed, and on
   a close failure only set `SAVESTATUS_ERR_SAVE_CLOSE` and returned `0`.
   `false` is indistinguishable from success to the Frontend, so the save
   screen showed success even when the file could not be created or the final
   close failed.  When `GenericSave` returned false, `SaveSlot` returned `2`
   without closing the open handle.
3. `C_PcSave::PcClassSaveRoutine` ignored the `CFileMgr::Write` return counts
   for both the size header and the padded data block and only checked
   `GetErrorReadWrite`, so a short write that did not set `ferror` was
   accepted as a successful block.

**Result: three real save-flow defects fixed** in `src/core/FileMgr.cpp` and
`src/save/PCSave.cpp`.  The fix is commit
`9bf9f9c6f2299836b560c424ad8a555b7e1c6efa` on `coop-debug` (parent
`789915b06d4385b2a769de4ac34938547d95a943`).  `FileMgr.cpp` adds
`myferror(int fd)` and changes `GetErrorReadWrite` to return
`myfeof(fd) || myferror(fd)`, preserving truncated-read EOF detection while
adding write-error detection.  `SaveSlot` now returns `2` on create failure
(with `SAVESTATUS_ERR_SAVE_CREATE`), always closes the file after
`GenericSave`, preserves any error code set by `GenericSave`, returns `2` on
`GenericSave` failure or close failure (with `SAVESTATUS_ERR_SAVE_CLOSE` on a
non-zero close), and returns `0` only when the save and close both succeed.
`PcClassSaveRoutine` checks that the header write returned `sizeof(size)` and
the padded data write returned `align4bytes(size)`, in addition to
`GetErrorReadWrite`, at both stages.  The extended
`tests/wii_audio_streaming_test.cpp` (282 checks) fails 14 checks against the
pre-fix source and passes 282/282 on the fix; all 25 host test files pass
(`count 25 failed 0`).  The curated mutation audit has 21 mutants: fresh
baseline each, 21/21 killed, 0 survivors, 0 proven equivalents.  The release
was rebuilt from the fix commit and all 13 hidden, muted release gates passed
in one uninterrupted runner invocation (section 4).  SD was restored and
verified before the runs, after every Dolphin run and finally; this unit's
profile logs and temp scratch were removed after extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `789915b06d4385b2a769de4ac34938547d95a943` (`docs: record
  REVC-85 Wii music boost volume, release gates and cleanup (REVC-85)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.  `DISPATCH-LEDGER.md` was not edited.
- Previous release was built from the REVC-85 fix commit `004a5715`.
- The shared sandbox profile `dolphin-profile-revc27` was not modified by this
  unit.  A fresh private profile `dolphin-profile-revc86` was seeded from the
  retained REVC-85 config/Wii backup (`revc85-profile-config-backup.zip`,
  12,573 B, SHA256
  `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`), and a
  copy was retained as `revc86-profile-config-backup.zip` (12,573 B, same
  SHA256; `Config/` + `Wii/`).  The gate runner checks the profile
  configuration before every gate and restores it from this backup if needed.
- Pre-change 25-file host baseline (`revc86-tests-before.txt`, 2,830 B,
  SHA256 `56b1142ea40a4b2e1c8c2a61efce6b6957eec50676667f3a88ace212a5675fca`,
  identical to the REVC-85 final run): `count 25 failed 0`.

### 1.2 Defect and fix commit

`9bf9f9c6f2299836b560c424ad8a555b7e1c6efa` (on `coop-debug`, parent
`789915b06d4385b2a769de4ac34938547d95a943`):

```
fix: report Wii save failures and detect FileMgr write errors (REVC-86)
```

`git show --numstat`:

```
11   2   src/core/FileMgr.cpp
15   12  src/save/PCSave.cpp
8    0   tests/audio_stub/Font.h
13   0   tests/audio_stub/Messages.h
13   0   tests/audio_stub/Text.h
538  0   tests/wii_audio_streaming_test.cpp
6 files changed, 598 insertions(+), 14 deletions(-)
```

Pre-fix `FileMgr.cpp` had:

```c
static int
myfeof(int fd)
{
	if(fd <= 0 || fd >= NUMFILES || myfiles[fd].file == nil)
		return -1;
	return feof(myfiles[fd].file);
//	return ferror(myfiles[fd].file);
}

int
CFileMgr::GetErrorReadWrite(int fd)
{
	return myfeof(fd);
}
```

Pre-fix `PCSave.cpp` `SaveSlot` had:

```cpp
	if (file != 0) {
#ifdef MISSION_REPLAY
		if (!IsQuickSave)
#endif
			DoGameSpecificStuffBeforeSave();
		if (GenericSave(file)) {
			if (!!CFileMgr::CloseFile(file))
				nErrorCode = SAVESTATUS_ERR_SAVE_CLOSE;
			return 0;
		}

		return 2;
	}
	PcSaveHelper.nErrorCode = SAVESTATUS_ERR_SAVE_CREATE;
	return false;
```

and `PcClassSaveRoutine` discarded both `CFileMgr::Write(...)` return values.

The fix adds:

- `static int myferror(int fd)` in `FileMgr.cpp` with the same handle/bounds
  check as `myfeof`, returning `ferror(myfiles[fd].file)`.
- `CFileMgr::GetErrorReadWrite(fd)` returns `myfeof(fd) || myferror(fd)`.
  Reads still report a short file through EOF; writes now report a failed
  write through `ferror`.
- `SaveSlot` records `saved = GenericSave(file)` and
  `closeResult = CFileMgr::CloseFile(file)` before branching, returns `2`
  on `!saved` (preserving `GenericSave`'s `nErrorCode`, and closing the file
  in all cases), returns `2` with `SAVESTATUS_ERR_SAVE_CLOSE` when
  `closeResult != 0`, and returns `0` only on complete success.  The
  create-failure path now sets `SAVESTATUS_ERR_SAVE_CREATE` and returns `2`.
- `PcClassSaveRoutine` compares the header write to `sizeof(size)` and the
  data write to `paddedSize` (`align4bytes(size)`), in addition to checking
  `CFileMgr::GetErrorReadWrite(file)`, setting `SAVESTATUS_ERR_SAVE_WRITE`
  and recording `ValidSaveName` on either failure.  The data checksum
  accumulation is unchanged (the loop counter is now `uint32` to match the
  padded size type); a failed data write returns false after recording the
  error code and save name.

The adjacent save/replay paths were audited and left unchanged: `DeleteSlot`,
`PopulateSlotInfo` (header read/corruption marking), `GenericSave`'s block and
padding writes (which go through `PcClassSaveRoutine`), `ReadDataFromFile`/
`ReadInSizeofSaveFileBuffer` (EOF checks), and the Frontend
`if (SaveSlot)`/`SaveFailedText()` mapping on `nErrorCode`.  One low-risk
observation remains: `GenericSave`'s final checksum `CFileMgr::Write` still
checks only `GetErrorReadWrite` and not the byte count; a short checksum write
that leaves `ferror` clear would not be caught there.

This is a host-test, baseline and mutation proven fix, not a claim of real Wii
hardware validation.

### 1.3 Host baseline, fixed test and mutation audit

`tests/wii_audio_streaming_test.cpp` includes `../src/core/FileMgr.cpp` and
`../src/save/PCSave.cpp` whole for the new section with `fopen`/`fwrite`/
`fclose`/`feof`/`ferror` mapped to local wrappers only for those includes (the
macros are undefined immediately afterward, and test helpers use the real
stdio functions).  `WII_FILEMGR_SOURCE`/`WII_PCSAVE_SOURCE` default to those
relative paths and were overridden to compile the baseline against parent
source copies in a temporary directory.  New stub headers
`tests/audio_stub/Font.h`, `Messages.h` and `Text.h` provide the minimal
`PCSave.cpp` surface.  The test supplies the PCSave globals/stubs and a minimal
`SYSTEMTIME`/`eLevelName`/`DeleteFile` surface.

New scenarios:

- `scenario_filemgr_read_write_error_detection`: a 2-byte read into a 4-byte
  buffer still reports `GetErrorReadWrite != 0` (EOF short-read path); a clean
  4-byte write reports no error; a synthetic write failure that sets `ferror`
  is reported by `GetErrorReadWrite`.
- `scenario_pcclass_save_routine_write_checks`: a normal 3-byte block writes 8
  bytes (4-byte size header + 4-byte padded data), checksum `173`, file size
  8; a short header write with `ferror` clear is rejected with
  `SAVESTATUS_ERR_SAVE_WRITE` and records the save name; a short data write
  with `ferror` clear is rejected with the same code; full-count writes with
  the error indicator set on either the header or data write are rejected and
  the test also pins that the failed header write stops the routine before
  the data write (`g_saveIoWriteCalls == failCall`).
- `scenario_save_slot_failure_reporting`: success returns 0,
  `nErrorCode == SAVESTATUS_SUCCESSFUL`, calls `DoGameSpecificStuffBeforeSave`
  and `GenericSave` once, closes once, and writes the stub payload; a missing
  save directory returns non-zero with `SAVESTATUS_ERR_SAVE_CREATE` and no
  `GenericSave`/close; a `GenericSave` failure returns non-zero, preserves
  `SAVESTATUS_ERR_SAVE_WRITE` and closes the handle once; a close failure
  returns non-zero with `SAVESTATUS_ERR_SAVE_CLOSE` after one close.

Host results:

- Pre-fix source with the final 282-check test
  (`revc86-newtest-baseline.txt`, 1,467 B, SHA256
  `efba0965ae1c0ecbca3ea0db8aee1167fe7e7a6f092b3472d3feca32562b6706`):
  **282 checks, 14 failures - FAILED**.  Failures: write error indicator not
  reported (1); short header rejected/code/save-name (3); short data
  rejected/code (2); error indicator on write 1 accepted/code/stop-writes (3);
  error indicator on write 2 accepted/code (2); `SaveSlot` create failure
  returned success (1); `GenericSave` failure left file open (1); close
  failure returned success (1).  The `WII filemgr: open FAILED
  "revc86-save-missing-dir-86/GTAVCsf1.b" errno=2` diagnostic line is the
  expected open-failure witness.  Build record `revc86-baseline-build.sh`
  (607 B, SHA256
  `43a0c81c4cff8986266f10ac98e06e9fef719a1df3e40b10e5cf4e65f61b2175`) and
  `revc86-baseline-build.txt` (190 B, SHA256
  `6fff9d8478ea4c7a6d43acb8845a8d02dbbe116c6948fb75bfe3771860e24b19`).
- Fixed source (`revc86-newtest-fixed.txt`, 138 B, SHA256
  `1f7366532f349205b03a7f8f1057c7c3314c8c4b48e6e2b52eba83bc4a723b1a`):
  **282 checks, 0 failures - all tests passed**.
- All 25 host test files pass via `revc67-tests.sh`, `count 25 failed 0`
  (`revc86-tests-final.txt`, 2,905 B, SHA256
  `1fa70cc86de47d93b1cd78f7aa7787864d4edc58fc96c8e3ec5919bb04c4dc1f`;
  `wii_audio_streaming_test` 282/0).

Mutation audit `revc86-mutate.py` (fresh baseline compile/run for every
mutant in a temporary tree, both changed production sources copied and
hash-checked unchanged after the audit):

- 21 mutants, **21 killed, 0 survivors, 0 proven equivalents**:
  `F01_geterror_feof_only`, `F02_myferror_always_zero`, `F03_drop_feof`,
  `F04_and_instead_of_or`, `F05_myferror_returns_feof`,
  `P01_create_failure_returns_zero`, `P02_create_failure_no_error_code`,
  `P03_generic_failure_return_zero`, `P04_generic_failure_no_close`,
  `P05_success_no_close`, `P06_close_failure_return_zero`,
  `P07_close_failure_no_error_code`, `P08_ignore_close_failure`,
  `R01_drop_header_count_check`, `R02_drop_data_count_check`,
  `R03_drop_header_error_check`, `R04_drop_data_error_check`,
  `R05_header_failure_no_error_code`, `R06_data_failure_no_error_code`,
  `R07_header_failure_no_save_name`, `R08_ignore_padding`.
- Restored production/test hashes: `FileMgr.cpp`
  `d2fdcdb8dd6f05ae07ba01cd28e5dc2da7f4ef8a77672ecf3a4cb83da92692b4`,
  `PCSave.cpp`
  `89d4cf85baa86046d22b3d06e20cb35f54a93122d610e7c3819d78f804fcb5d8`,
  `wii_audio_streaming_test.cpp`
  `04e84a4b479e6e1971405aab44b6de6973cdb5524b68526e7d7743ff6ce22d1c`;
  unchanged audit sources `WiiAudioStreaming.cpp`
  `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` and
  `sampman_wii.cpp`
  `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae`
  matched before and after.
- Evidence: `revc86-mut-results.json` (11,470 B, SHA256
  `9e59db2c7e44f62dafea5e2b1c56bd00f77c0725630b1881c76ec5e6d4833051`),
  `revc86-mut.log` (6,933 B, SHA256
  `e9d2bcdb17042447a9d6bd83febaff4976b26f9c6126aa0eec4b08bccc5bb6f7`),
  `revc86-mutate.py` (11,442 B, SHA256
  `4ff46b2e02c6d2f6207064c4458c542c08b2040caa2a5f96abc0ca09eed2b5ba`).
  The old-source baseline run inside the audit reproduced the 14-failure
  pre-fix result.

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `CFileMgr::GetErrorReadWrite` / `myfeof` / `ferror` | Only `feof` was returned; `ferror` was commented out, so write errors (including save block and checksum writes) were invisible. | **Fixed** in `9bf9f9c6`: added `myferror` and returned `myfeof || myferror`. |
| `C_PcSave::SaveSlot` | Open failure returned `false` (0), close failure returned 0 with only an error code, and `GenericSave` failure returned 2 without closing the handle; Frontend treats 0 as success. | **Fixed** in `9bf9f9c6`: create/GenericSave/close failures return 2, the file is always closed, `GenericSave`'s error code is preserved, close failure sets `SAVESTATUS_ERR_SAVE_CLOSE`. |
| `C_PcSave::PcClassSaveRoutine` | Header and data `CFileMgr::Write` return counts were ignored; only `GetErrorReadWrite` was checked. | **Fixed** in `9bf9f9c6`: exact header/padded-data write counts plus `GetErrorReadWrite` at both stages. |
| `GenericSave` / `PcClassSaveRoutine` callers | Block and padding writes go through `PcClassSaveRoutine`; checksum write uses `GetErrorReadWrite` and now benefits from `ferror`. | Audited; checksum `Write` return count remains checked only through `GetErrorReadWrite` (low-risk observation above). |
| `DeleteSlot` / `PopulateSlotInfo` / load paths / Frontend | Delete ignores `DeleteFile` result; slot probing marks corruption; load checks `GetErrorReadWrite` and read sizes; Frontend maps `SAVESTATUS_ERR_SAVE_*` to `SaveFailedText()`. | Audited unchanged; no new defect in scope. |

Remaining low-risk observations / limits: real Wii hardware, audible output
and real Wiimote speaker remain unvalidated (Dolphin is hidden and muted);
the 13 gameplay gates drive the normal quicksave/load path in `hd`
(`GenericSave OK totalSize=201728`, `save quicksave ok=1`,
`load quicksave valid=1`, `SaveSlot slot=8 ... handle=1 errno=0`) but none
injects a failed SD open/write/close, so the failure-reporting paths rest on
the 282-check host test, 14-failure pre-fix baseline, 21 killed mutants and
release compile rather than a gameplay fault-injection gate; `GenericSave`'s
checksum write count is not separately checked; `DeleteFile` failure is not
reported by `DeleteSlot`; non-Wii save backends (memory card/PC paths) and
save/replay content validation beyond the gates remain as previously recorded
in REVC-80..85.

## 3. Rebuilt release (from `9bf9f9c6`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc86-build-release-final.log`: 1,266 B, SHA256
`84f4368e9a30732d171fc5f43341408237a4be231eb35263c904104dbbce03f9`.
The configure log shows `Building reVC GIT SHA1:
9bf9f9c6f2299836b560c424ad8a555b7e1c6efa` and `git sha for the banner:
9bf9f9c6f2299836b560c424ad8a555b7e1c6efa`; the build recompiled
`save/PCSave.o`, `core/FileMgr.o` and `extras/GitSHA1.o`, relinked the ELF
and regenerated the DOL.

- ELF `build-wii-release/src/reVC.elf`: **37,530,052 B**, MD5
  `6ED5CEC942F5BFA930B6AA96ABB6DA2D`, SHA256
  `ad6ed7764e6bf85dab156265248965e04ac7c5f1704b1603fe10f9138c4ef07f`.
- DOL `build-wii-release/src/reVC.dol`: **5,455,184 B**, MD5
  `73466328C22B000997F832A907C2DAE6`, SHA256
  `cc937aa4e47d0201059ea3ff2c0e7bd52539509eec08ec5bc87df2a839084c5a`.
- Against the REVC-85 release (37,529,212 B ELF / 5,454,800 B DOL): ELF
  **+840 B**, DOL **+384 B**, loadable **5,454,920 B** (**+396 B** vs
  5,454,524 B).
- Release gate `revc86-release-gate.txt`: 968 B, SHA256
  `be9fa280fafb6219c2f75c59631d86eaf69583b5a74e75e7153adb037abe3b2a`;
  stamp `'Dec 26 2026 15:08:46 UTC'`, git SHA
  `9bf9f9c6f2299836b560c424ad8a555b7e1c6efa`, raw loadable SHA256
  `41b41d1ff5b4f774f2b0c969277e7344bcdf939246bd646c26375c1ecc193c37`,
  normalized loadable SHA256
  `f1706dc2423605e293e24c47e7e230f4b9e671a80c475c95decdd90113bae9b4`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 4. Release gates, SD and profile

### 4.1 Harness and profile

All 13 gates ran hidden and muted on the clean rebuilt `9bf9f9c6` ELF with a
fresh private profile copy `dolphin-profile-revc86` (seeded from the retained
REVC-85 config/Wii backup) and runner `revc86-run.ps1` (3,596 B, SHA256
`6dd1066c421b40211d88f9b7e96afda9a5c66069d86ea2de9de0074937d9602e`):
Dolphin `-b -e reVC.elf -u dolphin-profile-revc86` with
`Dolphin.DSP.Backend=No Audio Output`, `Muted=True`, `Volume=0`,
`ConfirmStop=False`, `WiiSDCard=True`, `WiiSDCardEnableFolderSync=False`,
`WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, `WriteLogToFile=True`,
`WiimoteEnableSpeaker=True`, hidden (`-WindowStyle Hidden`), own PID only, a
250 ms visible-window watcher on that PID (`maxVisibleWindows=0` on every
run), fault-marker stop check and the 120 s post-close teardown grace.  The
runner `revc86-run-gates.py` (7,433 B, SHA256
`3029c115299abe76e2d151e11d8d0eb878b24ed059e13d2ccbb1d1eb6cb1eb20`) used
the same 13 input pairs as REVC-77..85 and asserts `killed=False`,
`exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and an autotest
line before accepting each gate.  The profile configuration was checked
before each gate and did not need restoring from
`revc86-profile-config-backup.zip`.  The shared SD baseline was restored
through `revc73-restore-sd.py` and verified with `revc58-check-sd.py` before
the runs (`revc86-sd-pre.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`;
`revc86-sd-before-restore.txt` 408 B SHA256
`a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`;
`revc86-sd-before.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`), after
every run (each console record contains `SD_RESTORED_VERIFIED` with the
expected baseline hashes) and finally.

### 4.2 Gate outcomes (each gate's only run, no retry)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc86-gate-hd` | `revc64-input-script.txt` `b23831e3.` / `revc64-autotest.txt` `d140d842.` | 169.3 s | 1,487,203 / 16,150 / `9d82b9cb0981152be754e656f1c25284b0bf576c186b44761923ed860c6948e4` | 150 s played, quitting; replay save-to-HD/load-from-HD path=sd:/apps/reVC/replay.rep; replay ended frames=474 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 at t=85016 / load valid=1 at t=95009; SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0 |
| `revc86-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac16.` / `revc67-autotest.txt` `e1535c1a.` | 137.3 s | 1,313,590 / 14,159 / `e305a4e56585cb4c27b8ce8ba4bc79dffb3cf4f9838da32c9bc97884a9072d62` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc86-gate-hideout4` | `revc67-input-script.txt` `aac6d169.` / `revc67-autotest.txt` `e1535c1a.` | 132.9 s | 1,172,569 / 12,787 / `0d28dfffa5390906b1f3854fa6c9f8309a29cdf08b1afd7ae1a36a52c8b54e8c` | 120 s played, quitting; garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528; full branch stored=4 max=4 door=1 nearDoor=1 at t=30030; full message GA_21 at t=102035 |
| `revc86-gate-idx0` | `revc68-wider-idx0.txt` `629495cd.` / `revc68-autotest60.txt` `e2111cc5.` | 71.8 s | 1,066,301 / 11,396 / `a93c7b99089ff44a295565520c0e6a5b04c34edbdb4f293a64c6b3ee086925cf` | 60 s played, quitting; garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18354; full message GA_21 at t=39558 |
| `revc86-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab50.` / `revc68-autotest60.txt` `e2111cc5.` | 71.8 s | 994,002 / 10,644 / `0218b60f1a93d29daf6481720a1638780f7eb3bdb808ad93f0e8948c0a1cab88` | 60 s played, quitting; garage type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18799; full message GA_21 at t=40003 |
| `revc86-gate-idx6` | `revc68-wider-idx6.txt` `afe61475.` / `revc68-autotest60.txt` `e2111cc5.` | 71.3 s | 1,065,433 / 11,399 / `2e7df48a22fed08bef8be938c1dddbad27d5eb277f9d932e0f94afcfc0644dac` | 60 s played, quitting; garage type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18451; full message GA_21 at t=39655 |
| `revc86-gate-koth` | `input-script-koth.txt` `7ea6ace6.` / `revc46-autotest-140.txt` `20ad30b4.` | 159.9 s | 1,702,267 / 18,382 / `debb3afbc696fe09a7821c96394cf5b5110c9cfd6737ddbfe4573a402c5d3ed7` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc86-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac1.` / `revc46-autotest-200.txt` `3659e0a6.` | 214.7 s | 1,914,680 / 20,737 / `3a90d29c179a0eaafc8678409a226a8ecb35aae4e33d3883b97421c28f3e8f88` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc86-gate-toyrace-driven` | `revc71-rc-drive.txt` `f0926101.` / `revc46-autotest-200.txt` `3659e0a6.` | 208.8 s | 1,825,781 / 19,893 / `d7e3160e9b975c735314ce13c3d4c268b67707576e5f9fc9dccaf7bc016e3c1a` | 200 s played, quitting; rc race on; to player 3, +$1000; rc race off (over) |
| `revc86-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d0.` / `revc46-autotest-140.txt` `20ad30b4.` | 148.5 s | 1,146,128 / 12,549 / `5caeff1fadf67da863d8a91ddda1c374c9d1b5752316230ae564ea6be2290f25` | 140 s played, quitting; dance-off, 65 hits; prompts jump=96 duck=99 nod=101; to player 1, +$1130; off (over) |
| `revc86-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572.` / `revc46-autotest-360.txt` `2d3bd875.` | 374.4 s | 2,874,058 / 31,551 / `33d6569487e6e895b57640b42c5ba7ad7c1dbd506cfae47c98655a1b224d9872` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; run off (delivered); party wall is back |
| `revc86-gate-cnr` | `input-script-cnr-play.txt` `febf15ca.` / `revc46-autotest-100.txt` `6610fac6.` | 138.8 s | 1,084,270 / 11,707 / `56acb4b41eb5da94617d4e9fbd864e7cb51b55a1069670eeb9a5b91c33b6712d` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc86-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559b.` / `revc46-autotest-200.txt` `3659e0a6.` | 231 s | 2,233,589 / 24,030 / `6586c759eca566f8ef15456638ec9aedfffc2793b293593ba56a710fe920a5ab` | 200 s played, quitting; cop shift on; case open; case lost (timeout); cop shift off (session); party wall is back; drive geo base=0.870 z=5.645 colz=1.77,8.18,1.65,7.64 nz=0.94,1.00,0.94,0.90 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=94680 |

Total gate elapsed time: **2,130.5 s**, one uninterrupted runner invocation,
each gate its only run.  Every gate was `killed=False exitCode=0`, had
`maxVisibleWindows=0`, `faults=0 shutdown=1`, contained
`WII init: DMAudio done`, both expected `WII autotest:` lines, and the
expected gameplay outcome above; no timeout, hang, teardown stall, retry or
host interruption occurred.  Full input hashes, runner records and outcome
lines are in `revc86-gates-evidence.txt`; per-gate runner records are in
`revc86-run-*.txt`.

### 4.3 Records, SD verification and cleanup

- Runner console `revc86-gates-console.log`: 14,534 B, SHA256
  `282b53b97f984dc666bc213adbb443a2246cd5a95247ac0f90db7ffa2d0fd41e`;
  gate summary `revc86-gates-summary.txt`: 6,412 B, SHA256
  `238639b3991bcdba6d5d09768599d2fce7185ef4c56f826af15335a35de19c14`;
  extracted evidence `revc86-gates-evidence.txt`: 16,663 B, SHA256
  `35acc7ce2b2f12c217e628b54306ebfe2dcf5fc2119b94677b20c5b963d6dfee`;
  profile log manifest `revc86-log-manifest.txt`: 1,628 B, SHA256
  `51513c4c658a0e66acead683b37866b9bac6d207b9cae37772a801b38bcd7782`
  (14 files, 22,113,460 B: 13 gate logs 19,879,871 B plus `dolphin.log`
  2,233,589 B, a copy of the last run `copshift`).
- No Dolphin process for this unit remained (own-profile process count 0; a
  separate `Dolphin.exe` under `C:\Users\sherv\Desktop\Projects\Ballanced`
  was not this unit's and was not touched); the profile `Logs` directory is
  empty.  The 14 profile logs were removed after the manifest and extracted
  evidence; all compact evidence files are listed in
  `revc86-evidence-manifest.txt` (39 files, 3,654 B, SHA256
  `d2073463d8516e20f270e9eeec1ceee2cc7758b3cb6a147a20a9ff030db0e830`).
- The profile `Config/` and `Wii/` directories remain in place with the gate
  settings intact (`Dolphin.ini` SD path/card/SI1/WiimoteEnableSpeaker,
  `Logger.ini` WriteToFile, `WiimoteNew.ini` Nunchuk).
- Final SD restore/verify: `revc86-sd-final-restore.txt` 883 B, SHA256
  `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`
  (exit 0); `revc86-sd-verify.txt` 169 B, SHA256
  `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`
  (exit 0): `/APPS/REVC/input-script.txt` 1,088 B
  `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `/APPS/REVC/autotest.txt` 5 B
  `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
- Cleanup record `revc86-cleanup.txt`: 1,929 B, SHA256
  `6ad8f1059be92c094e679bb70cb45cadd5c9708bcae4a3fa53ddfb51a20e3448`.
  Removed 14 profile logs (22,113,460 B); temp/opencode scratch removed
  (`revc86-baseline-test/` 1 file 377,353 B, `revc86-baseline-src/` 2 files
  12,945 B, `revc86-fixed-test/` 1 file 377,403 B, `revc86-mut/` 147 files
  18,338,966 B, one empty build log, plus 3 `__pycache__` bytecode files
  `revc86-gates-evidence.cpython-313.pyc` 7,125 B,
  `revc86-log-manifest.cpython-313.pyc` 1,654 B and
  `revc86-run-gates.cpython-313.pyc` 13,636 B; recorded scratch 19,129,082 B);
  `D:/PortalData/temp` had no `revc86*` entries.  The pre-existing untracked
  `build-log.txt` and `build-wii-release/` were not staged, reverted or
  deleted; `DISPATCH-LEDGER.md` was not edited.
- `RELEASE-IDENTITY.md` and `CHANGELOG.md` (created in REVC-84) are updated
  with the current REVC-86 release identity and entry.

## 5. Cleanup and not covered

Cleanup and final SD/process verification are recorded in section 4.3 and
`revc86-cleanup.txt`; the final SD baseline is verified with exit 0 and no
own Dolphin remains.

Not covered: real Wii hardware, audible output and real Wiimote speaker
(Dolphin is hidden and muted, so no audible, wall-clock audio-render or real
Wiimote speaker claim is made).  The 13 gameplay gates exercise the normal
probe/quicksave/load path (`hd` logs a successful `GenericSave`, quicksave and
load), but none injects a failed SD open, short write, write error or close
failure, so the fixed failure-reporting behavior rests on the 282-check host
test (fault-injection checks), the 14-failure pre-fix
baseline, the 21 killed mutants and the release compile rather than a gameplay
gate.  `GenericSave`'s checksum write return count is not separately checked;
`DeleteSlot` does not report `DeleteFile` failure; `PopulateSlotInfo` header
read handling and non-Wii save backends were not changed; ASND IRQ timing
versus `StopVoice`, WAV/ADPCM malformed edge cases, >32 KB IMA blocks, MPEG
decode/seek/close, cache FAT durability and save/replay content beyond the
gates remain as previously recorded in REVC-80..85.
