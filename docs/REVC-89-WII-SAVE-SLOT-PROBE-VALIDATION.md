# REVC-89: Wii save slot probe header validation

Scope: the next save-slot defect left after REVC-86..88.  In
`src/save/PCSave.cpp`, `C_PcSave::PopulateSlotInfo` probes every slot file and
read its header into an uninitialized local stack struct:

```cpp
struct {
	int size;
	wchar FileName[24];
	SYSTEMTIME SaveDateTime;
} header;
...
if (file != 0) {
	CFileMgr::Read(file, (char*)&header, sizeof(header));
	if (strncmp((char*)&header, TopLineEmptyFile, sizeof(TopLineEmptyFile)-1) != 0) {
		Slots[i] = SLOT_OK;
		memcpy(SlotFileName[i], &header.FileName, sizeof(header.FileName));

		SlotFileName[i][24] = '\0';
	}
	CFileMgr::CloseFile(file);
}
```

The `CFileMgr::Read` return count and `GetErrorReadWrite` result were both
ignored, and `header` was never initialized.  A truncated save file, a short
read, or a read error therefore left the struct partly or wholly uninitialized,
while any prefix that did not equal `TopLineEmptyFile` marked the slot
`SLOT_OK`, copied an uninitialized `FileName`, and allowed the later
`SaveDateTime`/month parsing and `CheckDataNotCorrupt` call to use undefined
stack data.  On the host test's configurable `CheckDataNotCorrupt` stub this
was directly observable: a truncated header, a short read with EOF/error clear
and a full header read with the FileMgr error indicator set were all accepted
as `SLOT_OK` and called `CheckDataNotCorrupt`; with real save data a corrupt
header could also reach the month switch with an invalid month (`assert(0)` in
debug or an uninitialized `month` pointer in release).

**Result: one real save-slot probe defect fixed** in
`src/save/PCSave.cpp`.  `PopulateSlotInfo` now zero-initializes `header`,
captures the `CFileMgr::Read` result, and requires both an exact
`sizeof(header)` read and a clean `CFileMgr::GetErrorReadWrite(file)` before
treating the file as a candidate save.  A short read or read error marks that
slot `SLOT_CORRUPTED` without copying a name or calling
`CheckDataNotCorrupt`; a complete header whose prefix is not the empty-file
marker still becomes `SLOT_OK` as before, and the explicit
`TopLineEmptyFile` marker stays `SLOT_EMPTY`.  The fix is commit
`bfe807f4b3b4afcefc9c23a5899079ccc2385d2d` on `coop-debug` (parent
`53fc8d9f8d0d6d53a6fbd4fe5c9cf2dae3663a24`).  The extended
`tests/wii_audio_streaming_test.cpp` (326 checks) fails 9 checks against the
pre-fix source and passes 326/326 on the fix; all 25 host test files pass
(`count 25 failed 0`).  The curated mutation audit has 12 mutants: fresh
baseline each, 12/12 killed, 0 survivors, 0 proven equivalents.  The release
was rebuilt from the fix commit and all 13 hidden, muted release gates passed
in one uninterrupted runner invocation on the rebuilt ELF from the same
release build (section 4).  SD was restored and verified before the runs,
after every Dolphin run and finally; the private profile and temp scratch
were removed after extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `53fc8d9f8d0d6d53a6fbd4fe5c9cf2dae3663a24` (`docs: record
  REVC-88 Wii save short-write fix, release gates and cleanup (REVC-88)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.  `DISPATCH-LEDGER.md` was not edited.
- Previous release was built from the REVC-88 fix commit `37c17acd`.
- A fresh private profile `dolphin-profile-revc89` was seeded for this unit
  from the retained config/Wii backup (`revc88-profile-config-backup.zip`,
  12,573 B, SHA256
  `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`), and a
  copy was retained as `revc89-profile-config-backup.zip` (12,573 B, same
  SHA256; 42 `Config/` + `Wii/` archive entries).  The private profile
  directory was deleted at cleanup.
- Pre-change 25-file host baseline (`revc89-tests-before.txt`, 2,905 B,
  SHA256 `fbad0333106ec2858da0bec082475a2bb2de04159254d540805e841c26206657`,
  identical to the REVC-88 final run): `count 25 failed 0`.

### 1.2 Defect and fix commit

`bfe807f4b3b4afcefc9c23a5899079ccc2385d2d` (on `coop-debug`, parent
`53fc8d9f8d0d6d53a6fbd4fe5c9cf2dae3663a24`):

```
fix: validate save slot probe headers (REVC-89)
```

`git show --numstat`:

```
5   2   src/save/PCSave.cpp
207 2   tests/wii_audio_streaming_test.cpp
2 files changed, 212 insertions(+), 4 deletions(-)
```

Pre-fix `PopulateSlotInfo` probe block:

```cpp
if (file != 0) {
	CFileMgr::Read(file, (char*)&header, sizeof(header));
	if (strncmp((char*)&header, TopLineEmptyFile, sizeof(TopLineEmptyFile)-1) != 0) {
		Slots[i] = SLOT_OK;
		memcpy(SlotFileName[i], &header.FileName, sizeof(header.FileName));
		
		SlotFileName[i][24] = '\0';
	}
	CFileMgr::CloseFile(file);
}
```

The fix changes it to:

```cpp
if (file != 0) {
	memset(&header, 0, sizeof(header));
	size_t headerRead = CFileMgr::Read(file, (char*)&header, sizeof(header));
	if (headerRead != sizeof(header) || CFileMgr::GetErrorReadWrite(file)) {
		Slots[i] = SLOT_CORRUPTED;
	} else if (strncmp((char*)&header, TopLineEmptyFile, sizeof(TopLineEmptyFile)-1) != 0) {
		Slots[i] = SLOT_OK;
		memcpy(SlotFileName[i], &header.FileName, sizeof(header.FileName));
		
		SlotFileName[i][24] = '\0';
	}
	CFileMgr::CloseFile(file);
}
```

`headerRead` is checked against the exact requested size, so a short read is
rejected even when the streams' EOF/error indicators remain clear.  The
existing REVC-86 `GetErrorReadWrite` helper adds the EOF/ferror checks (and
the REVC-88 remember-write-error flag); its result is required to be clean
as well.  A failed probe marks the slot `SLOT_CORRUPTED` (the same state the
old code reached for corrupt save content) and leaves the initialized empty
`SlotFileName`/`SlotSaveDate` untouched; it does not call
`CheckDataNotCorrupt`.  Valid headers still copy the slot name and proceed,
and a full header matching `TopLineEmptyFile` remains `SLOT_EMPTY`.

`PCSave.h`, `FileMgr.cpp`, `GenericGameStorage.*`, `SaveSlot`,
`PcClassSaveRoutine`, `DeleteSlot` and the Frontend are unchanged.  Adjacent
save paths audited and left unchanged: the `PopulateSlotInfo` month switch
still asserts on a full header whose month is outside 1..12 and leaves
`month` unassigned in `NDEBUG` builds; `ReadInSizeofSaveFileBuffer` still
relies on `GetErrorReadWrite` rather than checking its `Read` count;
`MakeValidSaveName`/`savename` formatting and `CheckDataNotCorrupt`'s own
read loop are unchanged.

This is a host-test, baseline and mutation proven fix, not a claim of real Wii
hardware validation.

### 1.3 Host baseline, fixed test and mutation audit

`tests/wii_audio_streaming_test.cpp` compiles `PCSave.cpp` whole with local
PCSave/link stubs; `CheckDataNotCorrupt` is now configurable per slot
(`g_saveCheckCorruptMask`) and records call count, last slot and last path.
Inside the FileMgr include wrappers, `fread` now maps to
`testSaveIoFread`, which can return a requested count minus one while leaving
EOF/error clear (the partial bytes are read from the fixture so the header
prefix remains valid).  New `scenario_save_slot_probe_header_validation`
covers, in separate `PopulateSlotInfo` calls:

- valid full header at slot 7: fixture created, slot becomes `SLOT_OK`,
  `SlotFileName[7]` matches the fixture name, and `CheckDataNotCorrupt` is
  called exactly once with slot 7 and the exact path (6 checks including
  fixture creation);
- truncated header file (`sizeof(header)-1` bytes) at slot 0: rejected as
  `SLOT_CORRUPTED`, slot name remains empty, and `CheckDataNotCorrupt` is not
  called (4 checks);
- injected short read whose EOF/error indicators stay clear at slot 3:
  rejected as `SLOT_CORRUPTED`, slot name remains empty, and
  `CheckDataNotCorrupt` is not called (4 checks);
- full header with `g_saveIoErrorFlag = true` at slot 1: rejected as
  `SLOT_CORRUPTED`, slot name remains empty, and `CheckDataNotCorrupt` is not
  called (4 checks);
- full `TopLineEmptyFile` marker at slot 2: remains `SLOT_EMPTY`, slot name
  remains empty, and `CheckDataNotCorrupt` is not called (4 checks).

Host results:

- Pre-fix source with the final 326-check test
  (`revc89-newtest-baseline.txt`, 3,558 B, SHA256
  `6f3ac95a25ab24e06a7c89b169dba2995b86ecf68d86423cdfdd67d5ee50e4ef`):
  **326 checks, 9 failures - FAILED**.  The failures are the three rejection
  groups: short header slot/name/calls (3), injected short read slot/name/calls
  (3) and read-error header slot/name/calls (3).  The valid-header, fixture
  creation and empty-marker checks passed on both sources.  Build used copies
  of parent `FileMgr.cpp`/`PCSave.cpp` via `WII_FILEMGR_SOURCE`/
  `WII_PCSAVE_SOURCE`; `revc89-baseline-build.sh` (608 B, SHA256
  `e811e3a4005a79de605514e215731b106a83299e9cd152a3897f65e35f260a41`).
- Fixed source (`revc89-newtest-fixed.txt`, 2,698 B, SHA256
  `b1c70e6c9ec513bb24bdb752220696538ca3acd193f40be242442d7a5d687fdb`):
  **326 checks, 0 failures - all tests passed**.
- All 25 host test files pass via `revc67-tests.sh`, `count 25 failed 0`
  (`revc89-tests-final.txt`, 5,505 B, SHA256
  `a994b74ffcd79852910c603e756622d8b7b4b4f3e6a2df924613467fe9f69d6f`;
  `wii_audio_streaming_test` 326/0).

Mutation audit `revc89-mutate.py` (fresh baseline compile/run for every
mutant in a temporary tree, production/test sources copied and hash-checked
unchanged after the audit):

- 12 mutants, **12 killed, 0 survivors, 0 proven equivalents**:

| Mutant | Mutation | Result |
|---|---|---|
| `P01_drop_read_count` | probe condition only checks `GetErrorReadWrite` | killed by injected short read |
| `P02_drop_error_check` | probe condition only checks `headerRead` | killed by read-error indicator |
| `P03_accept_short_read` | condition accepts `headerRead <= sizeof(header)` | killed by injected short read |
| `P04_and_instead_of_or` | uses `&&` instead of `\|\|` | killed by injected short read/read error |
| `P05_invalid_not_marked` | failed probe leaves slot state unset | killed by all three rejection groups |
| `P06_invalid_marked_ok` | failed probe sets `SLOT_OK` | killed by all three rejection groups |
| `P07_drop_marker_check` | accepts the empty-file marker as a save | killed by empty-marker checks |
| `P08_invert_marker_check` | accepts only the empty-file marker | killed by valid-header and marker checks |
| `P09_drop_name_copy` | does not copy `FileName` for valid header | killed by valid-header name check |
| `P10_copy_name_before_validation` | copies `FileName` before read validation | killed by rejection name checks |
| `P11_wrong_read_size` | requests `sizeof(header) - 1` bytes | killed by valid-header checks |
| `P12_valid_not_marked_ok` | omits `SLOT_OK` on the valid branch | killed by valid-header checks |

- Restored production/test hashes: `PCSave.cpp`
  `285debd2c2fbf3a01b5a78508bdb97e0bf6d9b1245f788af0f27de25c578f3f8`,
  `wii_audio_streaming_test.cpp`
  `73880bfe8d63446a083c7ce4845345e3d6662130bf84c5926b150b04472f4bfe`;
  unchanged audit sources `FileMgr.cpp`
  `35e2ae874d32688cb7483bfc39d9a7c0f94dcac24bb2873d5d562f7fa8bd12b2`,
  `WiiAudioStreaming.cpp`
  `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` and
  `sampman_wii.cpp`
  `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae`
  matched before and after.
- Evidence: `revc89-mut-results.json` (7,411 B, SHA256
  `21e016e88960b36e58fd2f8e0e0f301478e03f2932f44a9c38439d2dbe946a95`),
  `revc89-mut.log` (4,302 B, SHA256
  `f541546ab025cfc3e96fb3fff2ea7702069ddf85f9c12dabefe9c39fc778dd16`),
  `revc89-mutate.py` (9,905 B, SHA256
  `4032bb5affa21dfab144e836fc0ab6dedec33c29cc609dbe7055fd6398ae29ef`).
  Every mutant ran a fresh baseline compile/run and required the fixed
  baseline to pass before the mutated `PCSave.cpp` was compiled; all 12
  failed with clean test `FAIL` output (no assertion abort or build failure).

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `PopulateSlotInfo` header read | Ignored `CFileMgr::Read` count and `GetErrorReadWrite`, and read into an uninitialized stack `header`; truncated/short/error headers could be treated as `SLOT_OK` with garbage name/date data. | **Fixed** in `bfe807f4`: zero-initialize header, require exact `sizeof(header)` read and clean `GetErrorReadWrite`, otherwise mark `SLOT_CORRUPTED` and skip name copy/`CheckDataNotCorrupt`. |
| `PopulateSlotInfo` valid/empty paths | Valid full header accepted and name copied; `TopLineEmptyFile` marker left `SLOT_EMPTY`. | Preserved; covered by valid-header and empty-marker test cases. |
| `PopulateSlotInfo` month switch | A full header with month outside 1..12 hits `assert(0)` and leaves `month` uninitialized in `NDEBUG` builds. | Audited unchanged; separate malformed-content observation. |
| `ReadInSizeofSaveFileBuffer` | Still ignores the `Read` return count and relies on `GetErrorReadWrite`; REVC-86 helper catches short/EOF and error writes. | Audited unchanged. |
| `MakeValidSaveName` / `savename` / `CheckDataNotCorrupt` | Existing formatting/read-loop behavior unchanged from REVC-86..88. | Audited unchanged. |
| `SaveSlot` / `PcClassSaveRoutine` / `DeleteSlot` | REVC-86..88 fixes unchanged. | Audited unchanged. |

Remaining low-risk observations / limits: real Wii hardware, audible output
and real Wiimote speaker remain unvalidated (Dolphin is hidden and muted);
none of the 13 gameplay gates injects a corrupt/truncated slot header, so the
fixed probe behavior rests on the 326-check host test, the 9-failure pre-fix
baseline, 12 killed mutants and release compile rather than a gameplay gate
-- `hd` exercises the normal probe/quicksave/load path only; the host test
uses the configurable `CheckDataNotCorrupt` stub rather than the full
`GenericGameStorage` implementation; no direct Dolphin boot of the DOL was
attempted in this unit (section 4.1), so the gameplay gates ran on the ELF
from the same release build; non-Wii save backends and save/replay content
validation beyond the gates remain as previously recorded in REVC-80..88.

## 3. Rebuilt release (from `bfe807f4`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc89-build-release-final.log`: 1,200 B, SHA256
`e9db578f80889369fac96afe75a815f9a96e7325fe64521e1332cf6a4f5ce9fb`.
The configure log shows `Building reVC GIT SHA1:
bfe807f4b3b4afcefc9c23a5899079ccc2385d2d` and `git sha for the banner:
bfe807f4b3b4afcefc9c23a5899079ccc2385d2d`; the build recompiled
`save/PCSave.o`, `wii-port/wii_game.o` and `extras/GitSHA1.o`, and relinked
the ELF; the DOL artifact was regenerated from that link and its bytes
changed from the REVC-88 build.

- ELF `build-wii-release/src/reVC.elf`: **37,530,676 B**, MD5
  `8DF67C25E0FF28431081B13B25177C5D`, SHA256
  `c25f198d49acb344370eaae78bee80a6abc193fc4a2b5fe8ac40527fc01faa30`.
- DOL `build-wii-release/src/reVC.dol`: **5,455,312 B**, MD5
  `25FB767241154FE04E60CC16BDB27E4E`, SHA256
  `a83817f4ca090d45785b8c12c925a497497bfc815b6cee243eb34b5bf52a4087`.
- Against the REVC-88 release (37,530,396 B ELF / 5,455,312 B DOL): ELF
  **+280 B**, DOL size unchanged, loadable **5,455,032 B** (**+28 B** vs
  5,455,004 B).
- Release gate `revc89-release-gate.txt`: 968 B, SHA256
  `7d2d23f530cf64645d8bacc68e21cfc0c2e54cfbe5e0b08849138c912944f10c`;
  stamp `'Dec 26 2026 17:41:17 UTC'`, git SHA
  `bfe807f4b3b4afcefc9c23a5899079ccc2385d2d`, raw loadable SHA256
  `d62677f97950750798c3160f87ffa200327a6fd24e5c68b49140710935c2dbc3`,
  normalized loadable SHA256
  `9672bbf35ef55256a29a9435f4695cf44368a79fec739a3c48d41bc461841725`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 4. Release gates, SD and profile

### 4.1 Harness and profile

A fresh private profile `dolphin-profile-revc89` was seeded from the retained
config/Wii backup (`revc89-profile-config-backup.zip`, byte-identical to the
REVC-88 config backup).  The shared SD baseline was restored through
`revc73-restore-sd.py` and verified with `revc58-check-sd.py` before the runs
(`revc89-sd-pre.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`;
`revc89-sd-before-restore.txt` 408 B SHA256
`a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`;
`revc89-sd-before.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`).

The runner `revc89-run.ps1` (3,604 B, SHA256
`a7589121850449e42697f5c814c6b4bdcd5864e04933f1a980bfd3989e47dd2f`)
ran Dolphin `-b -e <release binary> -u dolphin-profile-revc89` with
`Dolphin.DSP.Backend=No Audio Output`, `Muted=True`, `Volume=0`,
`ConfirmStop=False`, `WiiSDCard=True`, `WiiSDCardEnableFolderSync=False`,
`WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, `WriteLogToFile=True`,
`WiimoteEnableSpeaker=True`, hidden (`-WindowStyle Hidden`), own PID only, a
250 ms visible-window watcher on that PID, fault-marker stop check and the
120 s post-close teardown grace.  The runner `revc89-run-gates.py` (7,443 B,
SHA256 `895810412df76b269b33f55d16d558be22b9da3c998fea237c0b471c957516ba`)
used the same 13 input pairs as REVC-77..88 and asserts `killed=False`,
`exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and an autotest
line before accepting each gate.  It restored and verified the shared SD
baseline after every gate.

No direct DOL boot was attempted in this unit.  The established hidden muted
route loaded the ELF `build-wii-release/src/reVC.elf` from the same
`bfe807f4` release build; the release gate records both ELF and DOL hashes,
and only the DOL hash is recorded.  All 13 gates below are from that clean
ELF run in one uninterrupted runner invocation, each on its only game run.

### 4.2 Gate outcomes (each gate's only run, no retry)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc89-gate-hd` | `revc64-input-script.txt` `b23831e3.` / `revc64-autotest.txt` `d140d842.` | 184.8 s | 1,484,102 / 16,128 / `232e31e707bd4b63c6606f69c2fb7b6db3e841ac7860a996a3d395db90655e22` | 150 s played, quitting; replay save-to-HD/load-from-HD path=sd:/apps/reVC/replay.rep; replay ended frames=477 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 at t=85016 / load valid=1 at t=95009; SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0 |
| `revc89-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac16.` / `revc67-autotest.txt` `e1535c1a.` | 170.8 s | 1,331,999 / 14,305 / `5c2e484e9b30c585fe991373240816407eca0aad53c71304ba43b07cabcab1dd` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc89-gate-hideout4` | `revc67-input-script.txt` `aac6d169.` / `revc67-autotest.txt` `e1535c1a.` | 132.6 s | 1,170,914 / 12,757 / `45de82dc960d52beba205f136e03457c0ed3ce59e953b2b8abf838a2acbf6a77` | 120 s played, quitting; garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528; full branch stored=4 max=4 door=1 nearDoor=1 at t=30030; full message GA_21 at t=102035 |
| `revc89-gate-idx0` | `revc68-wider-idx0.txt` `629495cd.` / `revc68-autotest60.txt` `e2111cc5.` | 73.1 s | 1,079,336 / 11,529 / `d15afcb18e9ce47f69f161b2632f70d62c0d3452b81d48fd235c183cf994dc9a` | 60 s played, quitting; garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18354; full message GA_21 at t=39558 |
| `revc89-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab50.` / `revc68-autotest60.txt` `e2111cc5.` | 77.6 s | 1,003,155 / 10,718 / `d3382908ed8957a7901b3aae6e813770b2fb328a3b5072cf78b743b095ae759f` | 60 s played, quitting; garage type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18799; full message GA_21 at t=40003 |
| `revc89-gate-idx6` | `revc68-wider-idx6.txt` `afe61475.` / `revc68-autotest60.txt` `e2111cc5.` | 79.6 s | 1,090,134 / 11,597 / `6c5fec94db4978c5ec58bc76d116c41a9e6501384290d87df1335ee2c6183233` | 60 s played, quitting; garage type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18450; full message GA_21 at t=39654 |
| `revc89-gate-koth` | `input-script-koth.txt` `7ea6ace6.` / `revc46-autotest-140.txt` `20ad30b4.` | 169.4 s | 1,695,688 / 18,327 / `4915c26cac3dd6acb10561d9aeaf96e26661b62087c5c8bf4b83f0fa5335b861` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc89-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac1.` / `revc46-autotest-200.txt` `3659e0a6.` | 218.7 s | 1,913,702 / 20,734 / `65c70942f7298838db00ee05c8006a30626218b27dcba3ef49c88d51e3852cf9` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc89-gate-toyrace-driven` | `revc71-rc-drive.txt` `f0926101.` / `revc46-autotest-200.txt` `3659e0a6.` | 230.1 s | 1,840,151 / 19,996 / `316e793af651a9f6e887263179fe87ca1e6ef3a3fce9ebfbc0c625bdac258741` | 200 s played, quitting; rc race on; to player 3, +$1000; rc race off (over) |
| `revc89-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d0.` / `revc46-autotest-140.txt` `20ad30b4.` | 149.4 s | 1,148,115 / 12,567 / `d7bff544f342ab32f7fa195562aebe02442d7aa7ab75bc5ed0918958318586d3` | 140 s played, quitting; dance-off, 65 hits; prompts jump=96 duck=99 nod=101; to player 1, +$1130; off (over) |
| `revc89-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572.` / `revc46-autotest-360.txt` `2d3bd875.` | 371.0 s | 2,823,220 / 31,135 / `7b0dbcba1445baf76a8644e1822e728c9ea96adbabf4383c33617029b57d5228` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; run off (delivered); party wall is back |
| `revc89-gate-cnr` | `input-script-cnr-play.txt` `febf15ca.` / `revc46-autotest-100.txt` `6610fac6.` | 116.7 s | 1,088,381 / 11,743 / `ceb32ecc2033cbe8614347cf203c0d5e4ce6117b86babca8c49e08ebfbc0c061` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc89-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559b.` / `revc46-autotest-200.txt` `3659e0a6.` | 213.8 s | 2,055,574 / 22,116 / `1f68d14d167d23b9e0848e0ee76a884f03dd5fc5737a886d415b699a3f1e3f10` | 200 s played, quitting; cop shift on; case open; case lost (timeout); cop shift off (siren off); party wall is back; drive geo base=0.870 z=14.644 colz=-0.82,-0.82,-0.82,-0.82 nz=1.00,1.00,1.00,1.00 ratio=0.88,0.88,0.88,0.88 spring=0.45 line=0.80 t=176763 |

Total gate elapsed time: **2,187.6 s** on the ELF gate run, one uninterrupted
runner invocation, each gate its only game run.  Every gate was
`killed=False exitCode=0`, had `maxVisibleWindows=0`, `faults=0 shutdown=1`,
contained `WII init: DMAudio done`, both expected `WII autotest:` lines, and
the expected gameplay outcome above; no timeout, hang, teardown stall, retry
or host interruption occurred in the accepted run.  Full input hashes,
runner records and outcome lines are in `revc89-gates-evidence.txt`; per-gate
runner records are in `revc89-run-*.txt`.

### 4.3 Records, SD verification and cleanup

- Runner console `revc89-gates-console.log`: 14,546 B, SHA256
  `36e3c7ad58e9e7a0a8fea8181a2ec1814ebd138baaa6481b3a33544946a17909`;
  gate summary `revc89-gates-summary.txt`: 6,419 B, SHA256
  `ca2e532c0489bf20de6672f6467f8255dbf93061b690507814ce8f3247f20d16`;
  extracted evidence `revc89-gates-evidence.txt`: 16,830 B, SHA256
  `3071704fd61a2cc91486dc5eb5dd8eaec675a7c512c8120594accd7592bddde8`;
  profile log manifest `revc89-log-manifest.txt`: 1,629 B, SHA256
  `30dad159e447e7c20349776a7dbb01b12420917847fa2ef13e5004a2fbbf068f`
  (14 files, 21,780,045 B: 13 gate logs 19,724,471 B plus `dolphin.log`
  2,055,574 B, a copy of the last run `copshift`).
- No Dolphin process for this unit remained (own-path process count 0;
  separate Dolphin processes under
  `C:/Users/sherv/Desktop/Projects/Ballanced` were not this unit's and were
  not touched).  The private profile `dolphin-profile-revc89` was deleted
  entirely at cleanup (58 files, 161,876,474 bytes including the 14 logs).
  Compact evidence files are listed in `revc89-evidence-manifest.txt`
  (38 files, 3,519 B, SHA256
  `a08d42279f1ea0f42f755f60ed17ac025043438ded9f0ffa074c8ffc126585bc`).
- Final SD restore/verify on the shared image `F:/opencode_tmp/reVC-sd-39.img`:
  `revc89-sd-final-restore.txt` 408 B, SHA256
  `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`
  (exit 0); `revc89-sd-verify.txt` 169 B, SHA256
  `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`
  (exit 0): `/APPS/REVC/input-script.txt` 1,088 B
  `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `/APPS/REVC/autotest.txt` 5 B
  `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
  The shared SD image was restored to baseline, not deleted.
- Cleanup record `revc89-cleanup.txt`: 2,379 B, SHA256
  `9b21cbb934f4e9807b4fde0b946bb12fa0577195e7a80686afff0b5bc7b8a5b4`.
  Removed the private profile directory (58 files, 161,876,474 B); temp/
  opencode scratch removed (`revc89-baseline-test/` 1 file 387,611 B,
  `revc89-baseline-src/` 2 files 13,771 B, `revc89-fixed-test/` 1 file
  387,611 B, `revc89-mut/` 84 files 10,850,819 B, two empty build logs,
  three `__pycache__` bytecode files 22,620 B; recorded scratch 11,662,432 B);
  `D:/PortalData/temp` had no `revc89*` entries.  The pre-existing untracked
  `build-log.txt` and `build-wii-release/` were not staged, reverted or
  deleted; `DISPATCH-LEDGER.md` was not edited.
- `RELEASE-IDENTITY.md` and `CHANGELOG.md` (created in REVC-84) are updated
  with the current REVC-89 release identity and entry.

## 5. Cleanup and not covered

Cleanup and final SD/process verification are recorded in section 4.3 and
`revc89-cleanup.txt`; the final SD baseline is verified with exit 0 and no
own Dolphin remains.

Not covered: real Wii hardware, audible output and real Wiimote speaker
(Dolphin is hidden and muted, so no audible, wall-clock audio-render or real
Wiimote speaker claim is made).  The 13 gameplay gates exercise the normal
probe/quicksave/load path (`hd` logs a successful `GenericSave`, quicksave
and load), but none injects a corrupt/truncated save-slot header, so the
fixed probe validation rests on the 326-check host test, the 9-failure
pre-fix baseline, the 12 killed mutants and the release compile rather than a
gameplay gate.  The host test uses the configurable `CheckDataNotCorrupt`
stub rather than compiling and running the full `GenericGameStorage.cpp`, and
no direct Dolphin boot of the rebuilt DOL was attempted in this unit; the
accepted 13-gate run used the ELF from the same `bfe807f4` release build,
with both ELF and DOL hashes recorded by the release gate.  The
`PopulateSlotInfo` month switch still asserts on a full-header invalid month
(and leaves `month` uninitialized in `NDEBUG` builds); `ReadInSizeofSaveFileBuffer`
still does not check its `Read` return count directly; `MakeValidSaveName`,
`GenericSave` checksum call-site count, text-mode FileMgr writes, `_WIN32`
runtime behavior, non-Wii save backends and save/replay content validation
beyond the gates remain as previously recorded.  ASND IRQ timing versus
`StopVoice`, WAV/ADPCM malformed edge cases, >32 KB IMA blocks, MPEG
decode/seek/close, cache FAT durability and prior REVC-80..88 limits remain
as previously recorded.
