# REVC-90: Wii FileMgr text-mode write failure reporting

Scope: the text-mode counterpart of the REVC-88 binary write fix in
`src/core/FileMgr.cpp`.  `CFileMgr` converts LF to CRLF itself and opens every
file in binary mode underneath.  The text-mode helpers were:

```cpp
static int
myfputc(int c, int fd)
{
	/* translate LF to CRLF */
	if(myfiles[fd].isText && c == 012)
		fputc(015, myfiles[fd].file);
	return fputc(c, myfiles[fd].file);
}
...
	if(myfiles[fd].isText){
		unsigned char *p;
		size_t i;
		int c;

		n *= elt;
		p = (unsigned char*)buf;
		for(i = 0; i < n; i++){
			c = *p++;
			myfputc(c, fd);
			if(feof(myfiles[fd].file))	// is this right?
				break;
		}
		return i / elt;
	}
```

The CR byte of an LF->CRLF expansion ignored its `fputc` result; the text
write loop ignored `myfputc`'s result completely and checked `feof` (which is
a read-side condition) instead of a write failure.  A failed text write was
therefore reported as a full successful write with the full element count, and
the loop kept issuing writes after the first failure.  If the underlying
stdio error indicator was clear (the injected failure case, or an
implementation that only reports the short count), `GetErrorReadWrite` also
stayed clean because the REVC-88 `writeError` flag was only set by the binary
branch.  Text-mode files include the settings write (`gta_vc.set`) and heap
log (`heap.txt`); binary save files use the already-fixed binary path.

**Result: one real FileMgr text-write failure-reporting defect fixed** in
`src/core/FileMgr.cpp`.  `myfputc` now checks the CR `fputc` result and
returns `EOF` if it fails.  The text-mode `myfwrite` loop stops on
`myfputc(...) == EOF`, sets the existing per-slot `writeError` flag when
`i != n`, and returns the completed element count (`i / elt`) instead of
continuing to write.  `myferror` already ORs `writeError`, and `myfopen`
already clears it, so a failed text write is reported through
`GetErrorReadWrite` even when stdio's error indicator stays clear and the next
open starts clean.  Clean text writes still expand LF to CRLF and return the
input element count; the binary path is unchanged.  The fix is commit
`d4b5be51836af1868aeda751fc8a9174563471de` on `coop-debug` (parent
`902ccaa50eee676b847599620918c8f57b1b50f7`).  The extended
`tests/wii_audio_streaming_test.cpp` (349 checks) fails 8 checks against the
pre-fix source and passes 349/349 on the fix; all 25 host test files pass
(`count 25 failed 0`).  The curated mutation audit has 11 mutants: fresh
baseline each, 11/11 killed, 0 survivors, 0 proven equivalents.  The release
was rebuilt from the fix commit and all 13 hidden, muted release gates passed
in one uninterrupted runner invocation on the rebuilt ELF from the same
release build (section 4).  SD was restored and verified before the runs,
after every Dolphin run and finally; the private profile and temp scratch
were removed after extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `902ccaa50eee676b847599620918c8f57b1b50f7` (`docs: record
  REVC-89 Wii save slot probe validation fix, release gates and cleanup
  (REVC-89)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.  `DISPATCH-LEDGER.md` was not edited.
- Previous release was built from the REVC-89 fix commit `bfe807f4`.
- A fresh private profile `dolphin-profile-revc90` was seeded for this unit
  from the retained config/Wii backup (`revc89-profile-config-backup.zip`,
  12,573 B, SHA256
  `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`), and a
  copy was retained as `revc90-profile-config-backup.zip` (12,573 B, same
  SHA256; 42 `Config/` + `Wii/` archive entries).  The private profile
  directory was deleted at cleanup.
- Pre-change 25-file host baseline (`revc90-tests-before.txt`, 5,505 B,
  SHA256 `a994b74ffcd79852910c603e756622d8b7b4b4f3e6a2df924613467fe9f69d6f`,
  identical to the REVC-89 final run): `count 25 failed 0`.

### 1.2 Defect and fix commit

`d4b5be51836af1868aeda751fc8a9174563471de` (on `coop-debug`, parent
`902ccaa50eee676b847599620918c8f57b1b50f7`):

```
fix: report text-mode FileMgr write failures (REVC-90)
```

`git show --numstat`:

```
7   4   src/core/FileMgr.cpp
113 0   tests/wii_audio_streaming_test.cpp
2 files changed, 120 insertions(+), 4 deletions(-)
```

Pre-fix `myfputc` and text branch:

```cpp
static int
myfputc(int c, int fd)
{
	/* translate LF to CRLF */
	if(myfiles[fd].isText && c == 012)
		fputc(015, myfiles[fd].file);
	return fputc(c, myfiles[fd].file);
}
...
	if(myfiles[fd].isText){
		...
		n *= elt;
		p = (unsigned char*)buf;
		for(i = 0; i < n; i++){
			c = *p++;
			myfputc(c, fd);
			if(feof(myfiles[fd].file))	// is this right?
				break;
		}
		return i / elt;
	}
```

The fix changes them to:

```cpp
static int
myfputc(int c, int fd)
{
	/* translate LF to CRLF */
	if(myfiles[fd].isText && c == 012){
		if(fputc(015, myfiles[fd].file) == EOF)
			return EOF;
	}
	return fputc(c, myfiles[fd].file);
}
...
	if(myfiles[fd].isText){
		...
		n *= elt;
		p = (unsigned char*)buf;
		for(i = 0; i < n; i++){
			c = *p++;
			if(myfputc(c, fd) == EOF)
				break;
		}
		if(i != n)
			myfiles[fd].writeError = true;
		return i / elt;
	}
```

Both bytes of an LF->CRLF expansion are checked; a failure on either the CR
or LF byte stops the text write and is tracked by `writeError`.  The binary
`myfwrite` path, `myfread`, `myfgetc`, `myfopen`'s reset, `myferror`'s OR of
`writeError` and the public `CFileMgr` API are unchanged from REVC-88/89.
Other save/audio paths audited and left unchanged: the `PopulateSlotInfo`
invalid-month switch, `ReadInSizeofSaveFileBuffer` read-count reliance,
`MakeValidSaveName`, `GenericSave`'s checksum call-site count, `PCSave`
probe/deletion fixes and all streaming/SFX/decoder code.

This is a host-test, baseline and mutation proven fix, not a claim of real Wii
hardware validation.

### 1.3 Host baseline, fixed test and mutation audit

`tests/wii_audio_streaming_test.cpp` already compiles `FileMgr.cpp` whole
with local `fopen`/`fwrite`/`fread`/`fclose`/`feof`/`ferror` fault-injection
wrappers.  It now also maps `fputc` to `testSaveIoFputc`, which can fail a
configured call by returning `EOF`, optionally with or without setting the
test's `g_saveIoErrorFlag`.  New
`scenario_filemgr_text_write_error_detection` (23 checks):

- clean text write `"A\nB"` (3 elements) returns 3, reports no error, makes
  four underlying `fputc` calls (A, CR, LF, B), closes cleanly and writes
  four bytes `"A\r\nB"` (6 checks including the open check);
- fail the second `fputc` (the CR byte of LF) with `g_saveIoErrorFlag` clear:
  write returns 1, `GetErrorReadWrite` is non-zero, only two `fputc` calls
  occur, close succeeds and the file has one byte (6 checks);
- fail the third `fputc` (the LF byte after a successful CR) with
  `g_saveIoErrorFlag` clear: write returns 1, `GetErrorReadWrite` is non-zero,
  only three `fputc` calls occur, close succeeds and the file has two bytes
  `"A\r"` (6 checks);
- reopen the same path for a clean `"C"` write: returns 1,
  `GetErrorReadWrite` is zero (the remembered text write error was cleared on
  open), close succeeds and the file has one byte (5 checks).

Host results:

- Pre-fix source with the final 349-check test
  (`revc90-newtest-baseline.txt`, 3,430 B, SHA256
  `e7eab69952af6a021e6a1ec7dd8a6e4861cc81132fba534667d5a5c3a8f49302`):
  **349 checks, 8 failures - FAILED**.  Failures: CR-failure write count,
  error state, fputc call count and file length (4); LF-failure write count,
  error state, fputc call count and file length (4).  Clean text write and
  reopen checks passed on both sources.  Build used copies of parent
  `FileMgr.cpp`/`PCSave.cpp` via `WII_FILEMGR_SOURCE`/`WII_PCSAVE_SOURCE`;
  `revc90-baseline-build.sh` (608 B, SHA256
  `59aafc82967def5fd96f0dd903cb5720aff59bfe6559e3b65e5cf67267e5e4d6`).
- Fixed source (`revc90-newtest-fixed.txt`, 2,698 B, SHA256
  `7a281e3b1903703de6fafcf20e09ca1d8dda668a0a57b62b1b27946d57fb3933`):
  **349 checks, 0 failures - all tests passed**.
- All 25 host test files pass via `revc67-tests.sh`, `count 25 failed 0`
  (`revc90-tests-final.txt`, 5,505 B, SHA256
  `32afc878a25eabe755f8e38ace2da165e7b396dc7e836e718ed9feeafe04f7fd`;
  `wii_audio_streaming_test` 349/0).

Mutation audit `revc90-mutate.py` (fresh baseline compile/run for every
mutant in a temporary tree, production/test sources copied and hash-checked
unchanged after the audit):

- 11 mutants, **11 killed, 0 survivors, 0 proven equivalents**:
  `T01_drop_cr_failure_check`, `T02_ignore_fputc_failure`,
  `T03_no_break_on_failure`, `T04_drop_short_write_flag`,
  `T05_flag_clean_writes`, `T06_flag_always_true`,
  `T07_return_full_count`, `T08_keep_feof_break`,
  `T09_cr_failure_returns_zero`, `T10_final_fputc_result_ignored`,
  `T11_no_reset_on_open`.
- Restored production/test hashes: `FileMgr.cpp`
  `e2f56c35cf6634b5f959ebd42efc7dfb97eded5ebc3993525f1a0a83b8506026`,
  `wii_audio_streaming_test.cpp`
  `3b7eb82885d7bd7ba26c0cf02fa0f08e0ea370ed968980003e84b50e20e2e975`;
  unchanged audit sources `PCSave.cpp`
  `285debd2c2fbf3a01b5a78508bdb97e0bf6d9b1245f788af0f27de25c578f3f8`,
  `WiiAudioStreaming.cpp`
  `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` and
  `sampman_wii.cpp`
  `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae`
  matched before and after.
- Evidence: `revc90-mut-results.json` (8,073 B, SHA256
  `7dbaac499e16cf0145e2185b43e25c3aafa3a7d0c2a3624780342a1911f4c540`),
  `revc90-mut.log` (4,030 B, SHA256
  `65059d73c68fb3b3f6e53120b00346e75f7030ec2f6286c1a1ed2c1a6554047e`),
  `revc90-mutate.py` (9,296 B, SHA256
  `3b2e5c3c515459ff6ad1ca9a1a9916613cdc45a0a8b7b652f48d64c9f2f5354e`).
  Every mutant ran a fresh baseline compile/run and required the fixed
  baseline to pass before mutated `FileMgr.cpp` was compiled; all 11 failed
  with clean test `FAIL` output.

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `myfputc` LF->CRLF expansion | Ignored the CR `fputc` result; a failed CR write was invisible to `myfwrite`. | **Fixed** in `d4b5be51`: return `EOF` when CR `fputc` fails. |
| `myfwrite` text branch | Ignored `myfputc` result, checked read-side `feof` instead of write failure, kept writing after failure, returned full count and never set `writeError`. | **Fixed** in `d4b5be51`: break on `myfputc == EOF`, set `writeError` when `i != n`, return completed element count `i / elt`. |
| `myferror` / `myfopen` | REVC-88 `writeError` OR/reset already present. | Audited unchanged; text failure now uses the same flag and reopen reset. |
| Binary `myfwrite` | REVC-88 short-write path unchanged. | Audited unchanged; existing binary tests pass. |
| `PCSave` / `GenericGameStorage` observations | REVC-89 probe fix and earlier observations unchanged (`PopulateSlotInfo` invalid-month switch, `ReadInSizeofSaveFileBuffer`, `MakeValidSaveName`, `GenericSave` checksum call-site count). | Audited unchanged. |

Remaining low-risk observations / limits: real Wii hardware, audible output
and real Wiimote speaker remain unvalidated (Dolphin is hidden and muted);
none of the 13 gameplay gates injects a text-write failure, so the fixed
text-write reporting rests on the 349-check host test, the 8-failure pre-fix
baseline, 11 killed mutants and release compile rather than a gameplay gate;
the host test injects `fputc` returning `EOF` with the error flag clear, while
real libc implementations normally also set the error indicator on `fputc`
failure (the old code still returned the full count and continued writing);
the host test compiles `FileMgr.cpp` directly and uses the PCSave/audio stubs
rather than a full engine build; no direct Dolphin boot of the DOL was
attempted in this unit (section 4.1), so the gameplay gates ran on the ELF
from the same release build; non-Wii save backends and save/replay content
validation beyond the gates remain as previously recorded in REVC-80..89.

## 3. Rebuilt release (from `d4b5be51`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc90-build-release-final.log`: 1,201 B, SHA256
`c42394bc1a65384ecedeb9dc973cbf77177062fa0d2f98762f1b7b0b50e1fb15`.
The configure log shows `Building reVC GIT SHA1:
d4b5be51836af1868aeda751fc8a9174563471de` and `git sha for the banner:
d4b5be51836af1868aeda751fc8a9174563471de`; the build recompiled
`core/FileMgr.o`, `wii-port/wii_game.o` and `extras/GitSHA1.o`, and relinked
the ELF; the DOL artifact was regenerated from that link and its bytes
changed from the REVC-89 build.

- ELF `build-wii-release/src/reVC.elf`: **37,530,636 B**, MD5
  `E536EB4894EC645563DEFB16B00B6F1C`, SHA256
  `8698e2d6fe24676e7fa5248fa1d7f0b6f423fe3a2bd0efbdbbd4cefcec796766`.
- DOL `build-wii-release/src/reVC.dol`: **5,455,312 B**, MD5
  `C145DBC32A78923E4219F765686D0CD2`, SHA256
  `65dcdfef7f2169c3405095fc3f7107d7f0ba496d840615d45927b36ad8ac3f78`.
- Against the REVC-89 release (37,530,676 B ELF / 5,455,312 B DOL): ELF
  **-40 B**, DOL size unchanged, loadable **5,455,040 B** (**+8 B** vs
  5,455,032 B).
- Release gate `revc90-release-gate.txt`: 968 B, SHA256
  `826f08a2f10e178ee3f389180a3594692cffc29046db6bb60c27d6b82914497f`;
  stamp `'Dec 26 2026 18:24:35 UTC'`, git SHA
  `d4b5be51836af1868aeda751fc8a9174563471de`, raw loadable SHA256
  `dfc7643013e1e1ce867b2c09de30551e6e2c666b6a2253bf9f79486352cab4be`,
  normalized loadable SHA256
  `2523226b0412d57e3c5c5547af2c648f6b5d954276d9a90bdd5d21fe51eed344`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 4. Release gates, SD and profile

### 4.1 Harness and profile

A fresh private profile `dolphin-profile-revc90` was seeded from the retained
config/Wii backup (`revc90-profile-config-backup.zip`, byte-identical to the
REVC-89 config backup).  The shared SD baseline was restored through
`revc73-restore-sd.py` and verified with `revc58-check-sd.py` before the runs
(`revc90-sd-pre.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`;
`revc90-sd-before-restore.txt` 408 B SHA256
`a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`;
`revc90-sd-before.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`).

The runner `revc90-run.ps1` (3,606 B, SHA256
`cc68731a98e1b7a9e950d62528d2515f62ce03602cc988ee2946cb649b2cf301`)
ran Dolphin `-b -e <release binary> -u dolphin-profile-revc90` with
`Dolphin.DSP.Backend=No Audio Output`, `Muted=True`, `Volume=0`,
`ConfirmStop=False`, `WiiSDCard=True`, `WiiSDCardEnableFolderSync=False`,
`WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, `WriteLogToFile=True`,
`WiimoteEnableSpeaker=True`, hidden (`-WindowStyle Hidden`), own PID only, a
250 ms visible-window watcher on that PID, fault-marker stop check and the
120 s post-close teardown grace.  The runner `revc90-run-gates.py` (7,445 B,
SHA256 `f93fcbafdd69b36fa80f4514fb9979ddfa1318a8b780f0a60e721469aa6ab48e`)
used the same 13 input pairs as REVC-77..89 and asserts `killed=False`,
`exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and an autotest
line before accepting each gate.  It restored and verified the shared SD
baseline after every gate.

No direct DOL boot was attempted in this unit.  The established hidden muted
route loaded the ELF `build-wii-release/src/reVC.elf` from the same
`d4b5be51` release build; the release gate records both ELF and DOL hashes,
and only the DOL hash is recorded.  All 13 gates below are from that clean
ELF run in one uninterrupted runner invocation, each on its only game run.

### 4.2 Gate outcomes (each gate's only run, no retry)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc90-gate-hd` | `revc64-input-script.txt` `b23831e3.` / `revc64-autotest.txt` `d140d842.` | 190.3 s | 1,498,129 / 16,239 / `c510750c8533d14fad4cf63512291dbe18e50b4a6cbc09424a03dea65a3ab1d9` | 150 s played, quitting; replay save-to-HD/load-from-HD path=sd:/apps/reVC/replay.rep; replay ended frames=474 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 at t=85016 / load valid=1 at t=95009; SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0 |
| `revc90-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac16.` / `revc67-autotest.txt` `e1535c1a.` | 133.6 s | 1,325,680 / 14,256 / `f0c7a59c07927a5a0ff65b6fa08c89e899cc6d90c0836324879c9b663b482467` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc90-gate-hideout4` | `revc67-input-script.txt` `aac6d169.` / `revc67-autotest.txt` `e1535c1a.` | 138.9 s | 1,174,942 / 12,787 / `3f1f593ae32b675a565c8d32a476c02f66c1579262563d667c7aa2e290c2613b` | 120 s played, quitting; garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528; full branch stored=4 max=4 door=1 nearDoor=1 at t=30030; full message GA_21 at t=102035 |
| `revc90-gate-idx0` | `revc68-wider-idx0.txt` `629495cd.` / `revc68-autotest60.txt` `e2111cc5.` | 74.6 s | 1,089,302 / 11,601 / `54c0a61c8e20feb66311f00826a527787e432aad664c187ab8920df8e76c7dd4` | 60 s played, quitting; garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18354; full message GA_21 at t=39558 |
| `revc90-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab50.` / `revc68-autotest60.txt` `e2111cc5.` | 73.9 s | 997,110 / 10,671 / `05b578435495d6797b6ee4c854422329dc3f719bd7aff310630d3fbb8a7ad46d` | 60 s played, quitting; garage type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18799; full message GA_21 at t=40003 |
| `revc90-gate-idx6` | `revc68-wider-idx6.txt` `afe61475.` / `revc68-autotest60.txt` `e2111cc5.` | 77.1 s | 1,080,919 / 11,523 / `5c554e7e3285389044b4741809476fa1f0ca6af8a3c8b341574f46cba05f6d42` | 60 s played, quitting; garage type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18450; full message GA_21 at t=39654 |
| `revc90-gate-koth` | `input-script-koth.txt` `7ea6ace6.` / `revc46-autotest-140.txt` `20ad30b4.` | 155.9 s | 1,695,082 / 18,320 / `b9f1748df0276231e981da6f57eea86e3644a845c6b09649b97438398b5a9880` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc90-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac1.` / `revc46-autotest-200.txt` `3659e0a6.` | 217.0 s | 1,893,238 / 20,578 / `075fe23d8ad5b00a6dc1602e1700bd417b9410eb989f755cd44d94f2f67ec599` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc90-gate-toyrace-driven` | `revc71-rc-drive.txt` `f0926101.` / `revc46-autotest-200.txt` `3659e0a6.` | 231.0 s | 1,875,571 / 20,300 / `1f0ed99482db6228d0cf6e1c1f9bef90d5d84690754afc0e6129a22651fe3585` | 200 s played, quitting; rc race on; to player 3, +$1000; rc race off (over) |
| `revc90-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d0.` / `revc46-autotest-140.txt` `20ad30b4.` | 168.7 s | 1,162,760 / 12,683 / `f561fe1223788ccae998ce7ec3855e77b9a22bb70eac495cbf373a3165076f29` | 140 s played, quitting; dance-off, 65 hits; prompts jump=96 duck=99 nod=101; to player 1, +$1130; off (over) |
| `revc90-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572.` / `revc46-autotest-360.txt` `2d3bd875.` | 387.0 s | 2,956,851 / 32,175 / `2c77860888cce0bf3030c4da54ed0a7d592d5f0e8e2611c6a7a883d802a8c9db` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; run off (delivered); party wall is back |
| `revc90-gate-cnr` | `input-script-cnr-play.txt` `febf15ca.` / `revc46-autotest-100.txt` `6610fac6.` | 117.2 s | 1,085,001 / 11,716 / `220230e38de97ffa912428ec08241ccf1ccf8c16cc023f37efda653d310ce2a1` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc90-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559b.` / `revc46-autotest-200.txt` `3659e0a6.` | 216.7 s | 2,698,109 / 28,969 / `f356bd0076c7dab5dacd1fa3e0cd72ff286e38240afd7d4a1462f18de8733974` | 200 s played, quitting; cop shift on; case open; case lost (leash); cop shift off (siren off); party wall is back; drive geo base=0.870 z=14.596 colz=0.35,1.05,0.39,1.13 nz=-0.56,-0.01,0.00,-0.01 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=119706 |

Total gate elapsed time: **2,181.9 s** on the ELF gate run, one uninterrupted
runner invocation, each gate its only game run.  Every gate was
`killed=False exitCode=0`, had `maxVisibleWindows=0`, `faults=0 shutdown=1`,
contained `WII init: DMAudio done`, both expected `WII autotest:` lines, and
the expected gameplay outcome above; no timeout, hang, teardown stall, retry
or host interruption occurred in the accepted run.  Full input hashes,
runner records and outcome lines are in `revc90-gates-evidence.txt`; per-gate
runner records are in `revc90-run-*.txt`.

### 4.3 Records, SD verification and cleanup

- Runner console `revc90-gates-console.log`: 14,536 B, SHA256
  `105491aec04baa63ac6461d05fe96ad9e1c283f3ba646dd8d48d4939572c0e51`;
  gate summary `revc90-gates-summary.txt`: 6,413 B, SHA256
  `5feee6dcf0c73d3225bae45bf3ada48f85a9f129ef3b641087c2a4b2ded53b35`;
  extracted evidence `revc90-gates-evidence.txt`: 16,830 B, SHA256
  `a5f488910727c8f2ad5085dba65eb4616d249ed52b6c13635b7a3e045f973c98`;
  profile log manifest `revc90-log-manifest.txt`: 1,628 B, SHA256
  `d8514ff77677fccb2b4ce7d347b4aeab18dfdfecbd4b16889a177f42d474e99a`
  (14 files, 23,230,803 B: 13 gate logs 20,532,694 B plus `dolphin.log`
  2,698,109 B, a copy of the last run `copshift`).
- No Dolphin process for this unit remained (no profile/ELF command-line
  match; other lanes' Dolphin processes were not this unit's and were not
  touched).  The private profile `dolphin-profile-revc90` was deleted
  entirely at cleanup (58 files, 163,338,048 bytes including the 14 logs).
  Compact evidence files are listed in `revc90-evidence-manifest.txt`
  (38 files, 3,519 B, SHA256
  `c24cd6248d72349fa3808d2dc6c66e85d8cdf95873c4417ac77a10c7f71931f3`).
- Final SD restore/verify on the shared image `F:/opencode_tmp/reVC-sd-39.img`:
  `revc90-sd-final-restore.txt` 408 B, SHA256
  `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`
  (exit 0); `revc90-sd-verify.txt` 169 B, SHA256
  `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`
  (exit 0): `/APPS/REVC/input-script.txt` 1,088 B
  `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `/APPS/REVC/autotest.txt` 5 B
  `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
  The shared SD image was restored to baseline, not deleted.
- Cleanup record `revc90-cleanup.txt`: 2,371 B, SHA256
  `fecc11aa3746967c4b97f8b566a928799b3f355273c8dc3381f1e46029a91a89`.
  Removed the private profile directory (58 files, 163,338,048 B); temp/
  opencode scratch removed (`revc90-baseline-test/` 1 file 392,513 B,
  `revc90-baseline-src/` 2 files 13,947 B, `revc90-fixed-test/` 1 file
  392,513 B, `revc90-mut/` 77 files 10,097,650 B, two empty build logs,
  three `__pycache__` bytecode files 22,629 B; recorded scratch 10,919,252 B);
  `D:/PortalData/temp` had no `revc90*` entries.  The pre-existing untracked
  `build-log.txt` and `build-wii-release/` were not staged, reverted or
  deleted; `DISPATCH-LEDGER.md` was not edited.
- `RELEASE-IDENTITY.md` and `CHANGELOG.md` (created in REVC-84) are updated
  with the current REVC-90 release identity and entry.

## 5. Cleanup and not covered

Cleanup and final SD/process verification are recorded in section 4.3 and
`revc90-cleanup.txt`; the final SD baseline is verified with exit 0 and no
own Dolphin remains.

Not covered: real Wii hardware, audible output and real Wiimote speaker
(Dolphin is hidden and muted, so no audible, wall-clock audio-render or real
Wiimote speaker claim is made).  The 13 gameplay gates exercise the normal
settings/save writes and probe/quicksave/load path (`hd` logs a successful
`GenericSave`, quicksave and load), but none injects a text-write failure, so
the fixed text-mode reporting rests on the 349-check host test, the 8-failure
pre-fix baseline, the 11 killed mutants and the release compile rather than a
gameplay gate.  The host test injects `fputc` returning `EOF` with the stdio
error indicator clear; real libc `fputc` failures normally also set the
indicator, though the old code still returned the full count and continued
writing.  The host test compiles `FileMgr.cpp` directly with the PCSave/audio
stubs; no direct Dolphin boot of the rebuilt DOL was attempted in this unit
and the accepted 13-gate run used the ELF from the same `d4b5be51` release
build, with both ELF and DOL hashes recorded by the release gate.
`PopulateSlotInfo`'s invalid-month switch, `ReadInSizeofSaveFileBuffer`,
`MakeValidSaveName`, `GenericSave`'s checksum call-site count, `_WIN32`
runtime behavior, non-Wii save backends and save/replay content validation
beyond the gates remain as previously recorded.  ASND IRQ timing versus
`StopVoice`, WAV/ADPCM malformed edge cases, >32 KB IMA blocks, MPEG
decode/seek/close, cache FAT durability and prior REVC-80..89 limits remain
as previously recorded.
