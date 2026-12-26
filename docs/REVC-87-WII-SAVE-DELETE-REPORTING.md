# REVC-87: Wii save deletion failure reporting

Scope: the remaining save-flow defect left after REVC-86.  In
`src/core/Frontend.cpp`, `MENUPAGE_DELETING_IN_PROGRESS` calls
`PcSaveHelper.DeleteSlot(m_nCurrSaveSlot)` and treats a true return as
success:

```cpp
if (PcSaveHelper.DeleteSlot(m_nCurrSaveSlot)) {
	PcSaveHelper.PopulateSlotInfo();
	SlotPopulated = true;
}
if (SlotPopulated) {
	SwitchToNewScreen(MENUPAGE_DELETE_SUCCESSFUL);
} else {
	SwitchToNewScreen(MENUPAGE_SAVE_CUSTOM_WARNING);
	strncpy(aScreens[m_nCurrScreen].m_ScreenName, "FES_DEL", 8);
	strncpy(aScreens[m_nCurrScreen].m_aEntries[0].m_EntryName, "FES_DEE", 8);
}
```

`C_PcSave::DeleteSlot` in `src/save/PCSave.cpp` called
`DeleteFile(FileName);`, ignored its result, cleared `SlotSaveDate[slot]`,
and returned `true` unconditionally.  On Wii `DeleteFile` is `unlink` via
`crossplatform.h` and returns `0` on success / `-1` on failure; on Windows it
is the WinAPI `DeleteFile` returning non-zero on success / zero on failure.
A failed save deletion -- for example an emulated SD FAT error or a file that
could no longer be removed -- was therefore reported to the player as
`MENUPAGE_DELETE_SUCCESSFUL`, the slot's cached date was cleared, and the
save file remained on the SD card.  The player could see a "deleted" slot
still present after the list was repopulated, or see success while nothing
was removed.

**Result: one real save-flow defect fixed** in `src/save/PCSave.cpp`.
`DeleteSaveFile(name)` normalises the two platform return conventions
(`_WIN32`: `DeleteFile(name) != 0`; POSIX/Wii: `DeleteFile(name) == 0`).
`DeleteSlot` now calls it, and on failure sets
`PcSaveHelper.nErrorCode = SAVESTATUS_DELETEFAILED8` (the existing unused
delete-failure status value in `PCSave.h`) and returns `false` without
clearing `SlotSaveDate`; on success it clears the date and returns `true` as
before.  The fix is commit
`501aee19acfdbe49fd39b040b49cc6bbb31bffdf` on `coop-debug` (parent
`d6f891e044d18478bee4b78d0f5bddb8295673d9`).  The extended
`tests/wii_audio_streaming_test.cpp` (296 checks) fails 3 checks against the
pre-fix source and passes 296/296 on the fix; all 25 host test files pass
(`count 25 failed 0`).  The curated mutation audit has 12 mutants: fresh
baseline each, 12/12 killed, 0 survivors, 0 proven equivalents.  The release
was rebuilt from the fix commit and all 13 hidden, muted release gates passed
in one uninterrupted runner invocation on the rebuilt ELF (section 4; a
direct Dolphin boot of the DOL timed out before game start and is recorded
as a failed pre-run attempt, not a gate result).  SD was restored and
verified before the runs, after every Dolphin run and finally; the private
profile and temp scratch were removed after extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `d6f891e044d18478bee4b78d0f5bddb8295673d9` (`docs: record
  REVC-86 Wii save failure fix, release gates and cleanup (REVC-86)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.  `DISPATCH-LEDGER.md` was not edited.
- Previous release was built from the REVC-86 fix commit `9bf9f9c6`.
- A fresh private profile `dolphin-profile-revc87` was seeded for this unit
  from the retained REVC-85 config/Wii backup (`revc85-profile-config-backup.zip`,
  12,573 B, SHA256
  `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`), and a
  copy was retained as `revc87-profile-config-backup.zip` (12,573 B, same
  SHA256; `Config/` + `Wii/`).  The private profile directory was deleted at
  cleanup.
- Pre-change 25-file host baseline (`revc87-tests-before.txt`, 2,905 B,
  SHA256 `1fa70cc86de47d93b1cd78f7aa7787864d4edc58fc96c8e3ec5919bb04c4dc1f`,
  identical to the REVC-86 final run): `count 25 failed 0`.

### 1.2 Defect and fix commit

`501aee19acfdbe49fd39b040b49cc6bbb31bffdf` (on `coop-debug`, parent
`d6f891e044d18478bee4b78d0f5bddb8295673d9`):

```
fix: report Wii save deletion failures (REVC-87)
```

`git show --numstat`:

```
14   1   src/save/PCSave.cpp
81   3   tests/wii_audio_streaming_test.cpp
2 files changed, 95 insertions(+), 4 deletions(-)
```

Pre-fix `PCSave.cpp` `DeleteSlot`:

```cpp
bool
C_PcSave::DeleteSlot(int32 slot)
{
#ifdef FIX_BUGS
	char FileName[MAX_PATH];
#else
	char FileName[200];
#endif

	PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
	sprintf(FileName, "%s%i.b", DefaultPCSaveFileName, slot + 1);
	DeleteFile(FileName);
	SlotSaveDate[slot][0] = '\0';
	return true;
}
```

The fix adds:

```cpp
static bool
DeleteSaveFile(const char *name)
{
#ifdef _WIN32
	return DeleteFile(name) != 0;
#else
	return DeleteFile(name) == 0;
#endif
}
```

and changes `DeleteSlot` to:

```cpp
	PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
	sprintf(FileName, "%s%i.b", DefaultPCSaveFileName, slot + 1);
	if (!DeleteSaveFile(FileName)) {
		PcSaveHelper.nErrorCode = SAVESTATUS_DELETEFAILED8;
		return false;
	}
	SlotSaveDate[slot][0] = '\0';
	return true;
```

`PCSave.h` is unchanged; `SAVESTATUS_DELETEFAILED8` is the existing unused
delete-failure enum value.  The Frontend already handles a false return by
showing `MENUPAGE_SAVE_CUSTOM_WARNING` with `FES_DEL`/`FES_DEE`, so no
Frontend change was needed.  The adjacent save paths audited in REVC-86 were
left unchanged (`SaveSlot`, `PcClassSaveRoutine`, `PopulateSlotInfo`,
`GenericSave`, `ReadDataFromFile`/`ReadInSizeofSaveFileBuffer`).  The
`_WIN32` branch of `DeleteSaveFile` matches the WinAPI `DeleteFile` BOOL
convention but was not executed by the POSIX-style host test; the Wii/POSIX
branch is the one built into the release and covered by the host test.

This is a host-test, baseline and mutation proven fix, not a claim of real Wii
hardware validation.

### 1.3 Host baseline, fixed test and mutation audit

`tests/wii_audio_streaming_test.cpp` previously stubbed
`DeleteFile` as a void helper calling `remove`.  It now returns `int` like
`unlink`, records the call count and path, and can simulate failure:

```cpp
static int
DeleteFile(const char *path)
{
	g_saveDeleteCalls++;
	...
	if(g_saveDeleteFail)
		return -1;
	return remove(path);
}
```

New `scenario_save_slot_deletion_reporting`:

- success: creates `revc87-save-delete-GTAVCsf1.b`, sets
  `SlotSaveDate[0]` to `L"X"` and a non-success error code, calls
  `DeleteSlot(0)`; checks true return, `SAVESTATUS_SUCCESSFUL`,
  exactly one `DeleteFile` call with the exact path, slot date cleared and
  the file gone.
- failure: creates the fixture again, sets `g_saveDeleteFail = true` and
  `SlotSaveDate[0]` to `L"Y"`, calls `DeleteSlot(0)`; checks false return,
  `SAVESTATUS_DELETEFAILED8`, one `DeleteFile` call with the exact path,
  slot date unchanged, and the fixture still present.  The wrapper is reset
  and the fixture removed afterward.

Host results:

- Pre-fix source with the final 296-check test
  (`revc87-newtest-baseline.txt`, 400 B, SHA256
  `a7b7dd23320c7ebd7fd5af53ace402cccfd14448ce9c24b0ed5203d51b95f918`):
  **296 checks, 3 failures - FAILED**.  Failures: `delete slot: failed
  delete returned success`, `delete slot: failure code=0 want
  delete-failed`, `delete slot: failed delete cleared slot date`.  The
  success-path checks passed on both sources.  Build script
  `revc87-baseline-build.sh` (608 B, SHA256
  `29579836a766f93205172157c4bf70f358b098ba25d3580027fe7386d8cfc985`).
- Fixed source (`revc87-newtest-fixed.txt`, 138 B, SHA256
  `dd6c9dd2b7972cfeb00af9514f0217db302d304a3bc652d0f59c97966f9fb258`):
  **296 checks, 0 failures - all tests passed**.
- All 25 host test files pass via `revc67-tests.sh`, `count 25 failed 0`
  (`revc87-tests-final.txt`, 2,905 B, SHA256
  `0a3049405d348ddafd7c9edfa9f8ba10fba93f80feaad55c0b49bbeb3d9b015f`;
  `wii_audio_streaming_test` 296/0).

Mutation audit `revc87-mutate.py` (fresh baseline compile/run for every
mutant in a temporary tree, production/test sources copied and hash-checked
unchanged after the audit):

- 12 mutants, **12 killed, 0 survivors, 0 proven equivalents**:
  `D01_ignore_delete_result`, `D02_invert_delete_check`,
  `D03_failure_returns_true`, `D04_failure_wrong_error_code`,
  `D05_failure_no_error_code`, `D06_clear_date_before_delete`,
  `D07_success_no_clear_date`, `D08_success_returns_false`,
  `D09_helper_always_true`, `D10_helper_always_false`,
  `D11_helper_inverted`, `D12_wrong_slot_number`.
- Restored production/test hashes: `PCSave.cpp`
  `c734db34c59809ec5d20f3e280f4ca953b52185b549995560bbb170adb7ddc67`,
  `wii_audio_streaming_test.cpp`
  `4ff065bb103dcd60643a9520c4bf8503d54fb12612434a955a4f66792761a710`;
  unchanged audit sources `FileMgr.cpp`
  `d2fdcdb8dd6f05ae07ba01cd28e5dc2da7f4ef8a77672ecf3a4cb83da92692b4`,
  `WiiAudioStreaming.cpp`
  `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` and
  `sampman_wii.cpp`
  `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae`
  matched before and after.
- Evidence: `revc87-mut-results.json` (8,015 B, SHA256
  `3eb9e8beb13bf1abf49e0fda0f1e49c4a5354918a1f7ccdacde4d5b97669840e`),
  `revc87-mut.log` (4,058 B, SHA256
  `ea60af9458ff91a1bb48017973a47437841c55038421f997aebd378426c6e6d4`),
  `revc87-mutate.py` (8,633 B, SHA256
  `b01927c9f9b5ac52dd20dfd835b7c96531c104f6ae8da7fe38bb6b8f89cbc01d`).
  The old-source baseline inside the audit reproduced the 3-failure pre-fix
  result.

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `C_PcSave::DeleteSlot` | Ignored `DeleteFile` result, cleared `SlotSaveDate` and returned true; Frontend showed `MENUPAGE_DELETE_SUCCESSFUL` even when deletion failed and the file remained. | **Fixed** in `501aee19`: added portable `DeleteSaveFile`, on failure set `SAVESTATUS_DELETEFAILED8` and return false without clearing the date; success still clears date and returns true. |
| `Frontend.cpp` `MENUPAGE_DELETING_IN_PROGRESS` | Already branches on `DeleteSlot` false to `MENUPAGE_SAVE_CUSTOM_WARNING` with `FES_DEL`/`FES_DEE`. | Audited unchanged; now reachable on a real deletion failure. |
| `PCSave::SaveSlot` / `PcClassSaveRoutine` / `GenericSave` | REVC-86 fixes unchanged; checksum write count remains a separate low-risk observation. | Audited unchanged. |
| `DeleteFile` platform mapping | `crossplatform.h` maps to `unlink` (0 success, -1 failure) on Wii/POSIX and WinAPI `DeleteFile` (non-zero success) on Windows. | **Fixed** in `501aee19` with `DeleteSaveFile` normalising both conventions; host test executes POSIX branch (Windows branch not runtime-tested). |
| `PopulateSlotInfo` / `DeleteSlot` slot state | On failure `SlotSaveDate` is preserved and the file stays; Frontend warning path does not call `PopulateSlotInfo`, so the cached slot remains consistent with the file. On success Frontend repopulates slots. | Audited; no further change needed. |

Remaining low-risk observations / limits: real Wii hardware, audible output
and real Wiimote speaker remain unvalidated (Dolphin is hidden and muted);
none of the 13 gameplay gates deletes a save, so a real failed deletion is
not exercised by a gameplay gate -- `hd` exercises the normal probe/save/load
path only, and the deletion failure behavior rests on the 296-check host
test, 3-failure pre-fix baseline, 12 killed mutants and release compile;
`GenericSave`'s checksum `Write` return count is still not separately
checked; `_WIN32` `DeleteFile` branch is not runtime-tested; non-Wii save
backends and save/replay content validation beyond the gates remain as
previously recorded in REVC-80..86; a direct Dolphin boot of the DOL timed
out before game start (section 4), so the gameplay gates ran on the ELF from
the same release build.

## 3. Rebuilt release (from `501aee19`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc87-build-release-final.log`: 1,200 B, SHA256
`61dc2e00787068dbe4451806a253d6e551b72dfef3f76cbf75da402eaa2d89ea`.
The configure log shows `Building reVC GIT SHA1:
501aee19acfdbe49fd39b040b49cc6bbb31bffdf` and `git sha for the banner:
501aee19acfdbe49fd39b040b49cc6bbb31bffdf`; the build recompiled
`save/PCSave.o`, `wii-port/wii_game.o` and `extras/GitSHA1.o`, relinked the
ELF and regenerated the DOL.

- ELF `build-wii-release/src/reVC.elf`: **37,530,348 B**, MD5
  `BB0F303A51C448C9A2A66DF2E289BA39`, SHA256
  `724afdc329d6facdc0fa41d92c50279709c628096f3d79b3d3fb3bcf98d59ba5`.
- DOL `build-wii-release/src/reVC.dol`: **5,455,248 B**, MD5
  `B0336401700C5707310000CA4B0B9DDC`, SHA256
  `eb9237491877d2dde21886d54437bcd8f46141d23b8e72378c59462edb97d97d`.
- Against the REVC-86 release (37,530,052 B ELF / 5,455,184 B DOL): ELF
  **+296 B**, DOL **+64 B**, loadable **5,454,972 B** (**+52 B** vs
  5,454,920 B).
- Release gate `revc87-release-gate.txt`: 968 B, SHA256
  `973755838baf52574d443b06f7de8165b2fa9b16dfb759beb4f6e6663976db65`;
  stamp `'Dec 26 2026 15:53:52 UTC'`, git SHA
  `501aee19acfdbe49fd39b040b49cc6bbb31bffdf`, raw loadable SHA256
  `ec9a98a12b26841518036155ee63f7f2980a3bc9b318451f4f126dc13a5154df`,
  normalized loadable SHA256
  `fd67a24e1d8024012a4a72610e3ed805030bed37028e357dfbff6a47ad178d2b`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 4. Release gates, SD and profile

### 4.1 Harness, DOL boot attempt and profile

A fresh private profile `dolphin-profile-revc87` was seeded from the retained
REVC-85 config/Wii backup (`revc87-profile-config-backup.zip`).  The shared
SD baseline was restored through `revc73-restore-sd.py` and verified with
`revc58-check-sd.py` before the runs (`revc87-sd-pre.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`;
`revc87-sd-before-restore.txt` 408 B SHA256
`a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`;
`revc87-sd-before.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`).

The runner `revc87-run.ps1` (3,600 B, SHA256
`a1fee0d511100eee3e2df1d554480073b9bd31c40b69fa116bfd75de54b1b6c6`)
ran Dolphin `-b -e <release binary> -u dolphin-profile-revc87` with
`Dolphin.DSP.Backend=No Audio Output`, `Muted=True`, `Volume=0`,
`ConfirmStop=False`, `WiiSDCard=True`, `WiiSDCardEnableFolderSync=False`,
`WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, `WriteLogToFile=True`,
`WiimoteEnableSpeaker=True`, hidden (`-WindowStyle Hidden`), own PID only, a
250 ms visible-window watcher on that PID, fault-marker stop check and the
120 s post-close teardown grace.  The runner
`revc87-run-gates.py` (7,439 B, SHA256
`2bf5c49e4bba7f3ab25ec19e94aeddb151609a6b13acec69d023200fc8cbc191`)
used the same 13 input pairs as REVC-77..86 and asserts `killed=False`,
`exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and an autotest
line before accepting each gate.

Direct DOL boot attempt (not a game run, not accepted as a gate): the first
invocation configured `revc87-run-gates.py` with the rebuilt
`build-wii-release/src/reVC.dol` as the Dolphin `-e` target.  Dolphin logged
`DolReader` warnings, emitted no game output, stayed alive with
`maxVisibleWindows=1`, and was killed by the 600 s timeout
(`killed=True`, `exitCode=` empty).  Its log
`revc87-dol-boot-hd.log` (2,560 B, SHA256
`6aa15f534998acd39d2f40e7d7d16e6868d7aff9c11f779743d9f09873df97a4`),
runner record `revc87-dol-boot-hd.txt` (229 B, SHA256
`3a1ddfa463c66b2e59c9fbc2057a2300586137c7c9956c54d760baefc676fe07`)
and explanation `revc87-dol-boot-note.txt` (876 B, SHA256
`3f232f2b3502f7626a3cb0fde9778e818d343a49122d26e18c9e2fb0a9e5225e`)
are retained.  SD was restored/verified before resuming
(`revc87-sd-resume-restore.txt` 883 B SHA256
`1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`;
`revc87-sd-resume-check.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`).
The established hidden muted route (used in REVC-77..86) then loaded the
ELF `build-wii-release/src/reVC.elf` from the same `501aee19` release build;
the release gate records both ELF and DOL hashes.  All 13 gates below are
from that clean ELF run, each on its only game run.

### 4.2 Gate outcomes (each gate's only run, no retry)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc87-gate-hd` | `revc64-input-script.txt` `b23831e3.` / `revc64-autotest.txt` `d140d842.` | 165.9 s | 1,483,119 / 16,096 / `d425d2a5d985b3a0b1460de8e34f913212b6e314a97012c9724ed14c0379db71` | 150 s played, quitting; replay save-to-HD/load-from-HD path=sd:/apps/reVC/replay.rep; replay ended frames=477 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 at t=85016 / load valid=1 at t=95009; SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0 |
| `revc87-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac16.` / `revc67-autotest.txt` `e1535c1a.` | 171.2 s | 1,327,745 / 14,274 / `120aef1255c20ad4737a3930256a83ee96262afbbbf34ccf51e38216416517ed` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc87-gate-hideout4` | `revc67-input-script.txt` `aac6d169.` / `revc67-autotest.txt` `e1535c1a.` | 179.6 s | 1,239,982 / 13,336 / `9902806854c009beb6dad6621920876bd91f9e5761f59e0cb204f65f3b498330` | 120 s played, quitting; garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528; full branch stored=4 max=4 door=1 nearDoor=1 at t=30030; full message GA_21 at t=102035 |
| `revc87-gate-idx0` | `revc68-wider-idx0.txt` `629495cd.` / `revc68-autotest60.txt` `e2111cc5.` | 74.2 s | 1,068,994 / 11,419 / `a460f2f1fdd70c4f293a8a3fb72689973b24eb685749af2c6bcd41444fc5a44a` | 60 s played, quitting; garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18354; full message GA_21 at t=39558 |
| `revc87-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab50.` / `revc68-autotest60.txt` `e2111cc5.` | 88.3 s | 999,362 / 10,689 / `fdda49516dd0f4d7ab5210515e17f71ddf08f2132ab5b151a4be1b7d6aec028b` | 60 s played, quitting; garage type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18799; full message GA_21 at t=40003 |
| `revc87-gate-idx6` | `revc68-wider-idx6.txt` `afe61475.` / `revc68-autotest60.txt` `e2111cc5.` | 122.7 s | 1,115,391 / 11,799 / `ebbc695281f271bac46aeb200543f6ea79f623405167ef6bb5ada2a8c9770177` | 60 s played, quitting; garage type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18450; full message GA_21 at t=39654 |
| `revc87-gate-koth` | `input-script-koth.txt` `7ea6ace6.` / `revc46-autotest-140.txt` `20ad30b4.` | 171.7 s | 1,720,846 / 18,531 / `1fd40b35a4c6089d6637657dbe171e376f08a4b4efc047a4eaeb811b7c772b16` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc87-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac1.` / `revc46-autotest-200.txt` `3659e0a6.` | 221.8 s | 1,908,335 / 20,686 / `de5aa0b9f0c8c6aaff149e6fc1a63ed4fe411b6027bab392d619d67d77d6b4e7` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc87-gate-toyrace-driven` | `revc71-rc-drive.txt` `f0926101.` / `revc46-autotest-200.txt` `3659e0a6.` | 216 s | 1,854,379 / 20,126 / `e4b3ec1088b1f959a48c09530c29f636394a59f1422acf96b1a5b96fa31678ff` | 200 s played, quitting; rc race on; to player 3, +$1000; rc race off (over) |
| `revc87-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d0.` / `revc46-autotest-140.txt` `20ad30b4.` | 155.4 s | 1,166,310 / 12,710 / `d7849cc1679cf7218c1b717ae4b91589ddacdd778faea176428c05203d48258b` | 140 s played, quitting; dance-off, 65 hits; prompts jump=96 duck=99 nod=101; to player 1, +$1130; off (over) |
| `revc87-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572.` / `revc46-autotest-360.txt` `2d3bd875.` | 386.6 s | 2,871,309 / 31,529 / `e870fce2a3c574ad3a4a98f40877fdd2c1725b5dd3a2ed735d0b1cd7985d557c` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; run off (delivered); party wall is back |
| `revc87-gate-cnr` | `input-script-cnr-play.txt` `febf15ca.` / `revc46-autotest-100.txt` `6610fac6.` | 113.3 s | 1,082,780 / 11,693 / `d8e7eb96b6be985550bc86df4ec4da399b6da48aa514da61d9423077919bb176` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc87-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559b.` / `revc46-autotest-200.txt` `3659e0a6.` | 219.5 s | 2,207,695 / 23,822 / `dedfd1e59f77dde0ab35035b3290cc0180a3940346334cc664a59915beb5bc08` | 200 s played, quitting; cop shift on; case open; case lost (timeout); cop shift off (session); party wall is back; drive geo base=0.870 z=5.645 colz=1.77,8.18,1.65,7.64 nz=0.94,1.00,0.94,0.90 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=94680 |

Total gate elapsed time: **2,286.2 s** on the ELF gate run, one uninterrupted
runner invocation, each gate its only game run.  Every gate was
`killed=False exitCode=0`, had `maxVisibleWindows=0`, `faults=0 shutdown=1`,
contained `WII init: DMAudio done`, both expected `WII autotest:` lines, and
the expected gameplay outcome above; no timeout, hang, teardown stall, retry
or host interruption occurred in the accepted run.  Full input hashes,
runner records and outcome lines are in `revc87-gates-evidence.txt`; per-gate
runner records are in `revc87-run-*.txt`.

### 4.3 Records, SD verification and cleanup

- Runner console `revc87-gates-console.log`: 14,542 B, SHA256
  `e3687399a856843c85060dcd5ce37b0943551a339e362d62689e5c96c43471bd`;
  gate summary `revc87-gates-summary.txt`: 6,416 B, SHA256
  `1f01baa9365f2b50d415de14796da6e19bb738f0ca1f7acb2dcfc7ba167868ed`;
  extracted evidence `revc87-gates-evidence.txt`: 16,838 B, SHA256
  `cd0d828e0f5325f0b151109bd1e70b4fc1dc96f21df401eeeb051f1a6294f8cb`;
  profile log manifest `revc87-log-manifest.txt`: 1,628 B, SHA256
  `10c9c9d578c33e1321dac6a81f0611e2ff58cd411e9403dec674878a0be73103`
  (14 files, 22,253,942 B: 13 gate logs 20,020,247 B plus `dolphin.log`
  2,207,695 B, a copy of the last run `copshift`).
- No Dolphin process for this unit remained (own-path process count 0;
  separate Dolphin processes under `D:/PortalData/burnout3-Wii` or
  `C:/Users/sherv/Desktop/Projects/Ballanced` were not this unit's and were
  not touched).  The private profile `dolphin-profile-revc87` was deleted
  entirely at cleanup (58 files, 162,361,187 bytes including the 14 logs).
  Compact evidence files are listed in `revc87-evidence-manifest.txt`
  (43 files, 4,033 B, SHA256
  `85a278ba84e947f9005227e9e8590d09b213595ac16dd8dbed0aa3fa3af2c060`).
- Final SD restore/verify on the shared image `F:/opencode_tmp/reVC-sd-39.img`:
  `revc87-sd-final-restore.txt` 883 B, SHA256
  `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`
  (exit 0); `revc87-sd-verify.txt` 169 B, SHA256
  `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`
  (exit 0): `/APPS/REVC/input-script.txt` 1,088 B
  `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `/APPS/REVC/autotest.txt` 5 B
  `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
  The shared SD image was restored to baseline, not deleted.
- Cleanup record `revc87-cleanup.txt`: 2,708 B, SHA256
  `afa2148b2b28d5c4e805cf802f61da178ccc54590dffe0e84ff407cafd4c31ef`.
  Removed the private profile directory (58 files, 162,361,187 B); temp/
  opencode scratch removed (`revc87-baseline-test/` 1 file 380,168 B,
  `revc87-baseline-src/` 2 files 13,375 B, `revc87-fixed-test/` 1 file
  380,227 B, `revc87-mut/` 84 files 10,569,694 B, two empty build logs,
  three `__pycache__` bytecode files 22,415 B; recorded scratch 11,365,879 B);
  `D:/PortalData/temp` had no `revc87*` entries.  The pre-existing untracked
  `build-log.txt` and `build-wii-release/` were not staged, reverted or
  deleted; `DISPATCH-LEDGER.md` was not edited.
- `RELEASE-IDENTITY.md` and `CHANGELOG.md` (created in REVC-84) are updated
  with the current REVC-87 release identity and entry.

## 5. Cleanup and not covered

Cleanup and final SD/process verification are recorded in section 4.3 and
`revc87-cleanup.txt`; the final SD baseline is verified with exit 0 and no
own Dolphin remains.

Not covered: real Wii hardware, audible output and real Wiimote speaker
(Dolphin is hidden and muted, so no audible, wall-clock audio-render or real
Wiimote speaker claim is made).  The 13 gameplay gates exercise the normal
probe/quicksave/load path (`hd` logs a successful `GenericSave`, quicksave
and load), but none deletes a save slot or injects a failed deletion, so the
fixed deletion failure-reporting behavior rests on the 296-check host test,
the 3-failure pre-fix baseline, the 12 killed mutants and the release compile
rather than a gameplay gate.  The direct Dolphin boot of the rebuilt DOL
timed out before game start; the accepted 13-gate run used the ELF from the
same `501aee19` release build, with both ELF and DOL hashes recorded by the
release gate.  The `_WIN32` `DeleteFile` return-convention branch is not
runtime-tested by the host test; `GenericSave`'s checksum write return count
is still not separately checked; non-Wii save backends and save/replay
content validation beyond the gates; ASND IRQ timing versus `StopVoice`,
WAV/ADPCM malformed edge cases, >32 KB IMA blocks, MPEG decode/seek/close,
cache FAT durability and prior REVC-80..86 limits remain as previously
recorded.
