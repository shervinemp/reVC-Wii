# REVC-84: Wii audio length-cache atomic write, validation and release gates

Scope: the remaining cache-write observation left open by the REVC-80
audio-stack audit (`docs/REVC-80-WII-AUDIO-STACK-AUDIT.md`) and carried in the
REVC-82/83 limits: `WiiAudioStreaming::WriteLengthCache` in
`src/audio/WiiAudioStreaming.cpp`.

Pre-fix `WriteLengthCache` opened the final cache path directly with
`fcaseopen(WiiUserCachePath(LengthCacheFilename), "wb")`, so the `"wb"` open
truncated an existing valid `audio/wii_sound.cache` before any new bytes were
known to be writable.  It checked only the five `fwrite` returns, called
`fclose(file)` without checking its result, did not `fflush` or `fsync` the
file before closing, published directly to the final path with no temporary
file or rename, and set `m_lengthCacheWritten = true` whenever the `fwrite`
calls succeeded even if `fclose` failed.  A short write, flush/close failure or
power loss during the write could therefore destroy or leave a torn version of
the previously valid cache; REVC-82's checksum detects a torn file on the next
boot and rescans, but the old valid cache was already lost.  A checked close
failure was also misreported as a successful cache write.

**Result: one real cache-write defect fixed** in
`src/audio/WiiAudioStreaming.cpp`.  `WriteLengthCache` now derives a temporary
path by appending `.tmp` to the single `WiiUserCachePath(...)` result in a
local buffer (the helper uses a static `char path[192]`, so it is called only
once), rejects an overlong path, opens the temporary path `"wb"`, checks all
five writes, then requires `fflush(file) == 0`, `fsync(fileno(file)) == 0`, a
zero `fclose` result and a zero `rename(tempPath, finalPath)` result in that
order before setting `m_lengthCacheWritten = true` and logging success.  Any
failure removes the temporary file, leaves the existing final cache
byte-for-byte untouched, reports failure and does not mark the cache written.
The public header/API is unchanged.  The fix is commit
`fa03323eff2757defbc44c4f597a473c1020a065` on `coop-debug` (parent
`f97d0c4100b0296ccf9b8fc7d3c7b7b03d8da2c9`).  The extended
`tests/wii_audio_streaming_test.cpp` fails 22 checks against the pre-fix
source and passes 188/188 on the fix; all 25 host test files pass
(`count 25 failed 0`).  The curated mutation audit has 16 mutants: fresh
baseline each, 16/16 killed, 0 survivors, 0 proven equivalents.  The release
was rebuilt from the fix commit and all 13 hidden, muted release gates passed
(section 4).  SD was restored and verified before the runs, after every
Dolphin run and finally; this unit's profile logs and temp scratch were
removed after extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `f97d0c4100b0296ccf9b8fc7d3c7b7b03d8da2c9` (`docs: record
  REVC-83 Wii IMA decoder fix, release gates and cleanup (REVC-83)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.
- Previous release was built from the REVC-83 fix commit `4bcf136e`.
- The sandbox profile `dolphin-profile-revc27` was backed up before any
  Dolphin run as `revc84-profile-config-backup.zip` (12,560 B, SHA256
  `307fb2b58a62432a1e148df25e253807f7ce5e27326dcc4468f6481a1c9a35ad`;
  `Config/` + `Wii/`).  The gate runner checks the profile configuration
  before every gate and restores it from this backup if an external cleanup
  resets it.
- Baseline host test run before any source/test edit:
  `revc84-tests-before.txt` (2,830 B, SHA256
  `5187abcc7ac9337430ab163e30179bd363f3e44a6cbe9b4ebfbb135a40eb39a3`) -
  all 25 host test files passed, `count 25 failed 0` (identical to the
  REVC-83 final run).

### 1.2 Defect and fix commit

`fa03323eff2757defbc44c4f597a473c1020a065` (on `coop-debug`, parent
`f97d0c4100b0296ccf9b8fc7d3c7b7b03d8da2c9`):

```
fix: publish Wii audio length cache atomically after sync (REVC-84)
```

`git show --numstat`:

```
24   3   src/audio/WiiAudioStreaming.cpp
347  4   tests/wii_audio_streaming_test.cpp
2 files changed, 371 insertions(+), 7 deletions(-)
```

Pre-fix `WiiAudioStreaming::WriteLengthCache` (from
`f97d0c4100b0296ccf9b8fc7d3c7b7b03d8da2c9`):

```cpp
FILE *file = fcaseopen(WiiUserCachePath(LengthCacheFilename), "wb");
...
bool written =
    fwrite(LengthCacheMagic, 1, sizeof(LengthCacheMagic), file) ==
        sizeof(LengthCacheMagic) &&
    fwrite(&LengthCacheVersion, sizeof(LengthCacheVersion), 1, file) == 1 &&
    fwrite(&count, sizeof(count), 1, file) == 1 &&
    fwrite(m_lengths, sizeof(m_lengths[0]), count, file) == count &&
    fwrite(&checksum, sizeof(checksum), 1, file) == 1;
fclose(file);
if(written){
    m_lengthCacheWritten = true;
    ...
}else
    wiiLog("[WII][AUDIO][STREAMING] length cache write failed\n");
```

Why this is a real defect:

- Opening the final path `"wb"` truncates any existing valid cache immediately.
  A failing write (for example a full or failing SD card) leaves a truncated
  or partially written final file; the previous valid cache cannot be
  recovered.  REVC-82's checksum only detects the damaged file on the next
  boot and forces a decoder rescan; it does not preserve the old cache.
- `fclose` is unchecked.  If the `fwrite` calls all report success but the
  close/flush fails, the code still sets `m_lengthCacheWritten = true` and logs
  that the cache was written, and the final file may be incomplete or empty.
- There is no `fflush`/`fsync` before close and no temporary-file rename, so
  the final path can be observed partially written or survive a power loss as
  a torn cache, and buffered data is not forced to the SD card before the
  write is reported as published.
- `WiiUserCachePath` returns a pointer to a static `char path[192]`; deriving
  a temporary path must not call it twice and overwrite the first result.  The
  fix calls it once into `finalPath` and builds the temporary path in a local
  `char tempPath[256]` with `snprintf`, rejecting a truncated/overlong path
  before opening anything.

Fixed `WriteLengthCache` (in `fa03323e`):

```cpp
const char *finalPath = WiiUserCachePath(LengthCacheFilename);
char tempPath[256];
int tempLength = snprintf(tempPath, sizeof(tempPath), "%s%s", finalPath,
                          LengthCacheTempSuffix);
if(tempLength < 0 || (size_t)tempLength >= sizeof(tempPath)){
    wiiLog("[WII][AUDIO][STREAMING] length cache path too long\n");
    return;
}
FILE *file = fcaseopen(tempPath, "wb");
...
if(written)
    written = fflush(file) == 0 && fsync(fileno(file)) == 0;
if(fclose(file) != 0)
    written = false;
if(written && rename(tempPath, finalPath) != 0)
    written = false;
if(written){
    m_lengthCacheWritten = true;
    WII_AUDIO_TRACE_LOG("[WII][AUDIO][STREAMING] wrote length cache tracks=%u\n",
           count);
}else{
    remove(tempPath);
    wiiLog("[WII][AUDIO][STREAMING] length cache write failed\n");
}
```

The source includes `<unistd.h>` and, for strict-ANSI host builds where
`fileno` is hidden by `<stdio.h>`, declares `extern "C" int fileno(FILE *);`.
`fsync` is already used by production `WiiTrace.cpp`/`wii_game.cpp`; host
MinGW `rename` replaces an existing target, and Wii libfat provides
`f_rename`/`f_sync` through the same POSIX calls.  On success the temporary
path is gone and the final cache is complete; on failure the temporary path is
removed (the existing final file is untouched) and `m_lengthCacheWritten`
remains false.  The write remains one-shot as before: a failed publication is
not retried later in the same session (all lengths are already resolved), but
a preserved valid cache is loaded on the next boot and a missing/invalid cache
is rescanned and rewritten there.

### 1.3 Host baseline, fixed test and mutation audit

`tests/wii_audio_streaming_test.cpp` now maps the production source's
`fopen`/`fwrite`/`fflush`/`fsync`/`fclose`/`rename`/`remove` calls to local
fault-injection wrappers only for the `#include WII_AUDIO_STREAMING_SOURCE`
block, then undefines the macros; all test helpers use the real stdio
functions.  The cache tests use temporary
`revc84-test.wii_sound.cache`/`.tmp` files under the working directory and
remove them at the end of each scenario.

- Pre-fix source with the final 188-check test
  (`revc84-newtest-baseline.txt`, 2,480 B, SHA256
  `982ad3977a5bf4f80d19e1794e8925093a549cbb50accadd83bb0cd420dd25fa`):
  **186 checks, 22 failures - FAILED**.  (Two fixed-path checks are
  conditional on the rename call actually being observed, so the pre-fix
  binary reports 186 executed checks.)  The failures are: atomic-publish
  `fflush calls=0 want 1`, `fsync calls=0 want 1`, `rename calls=0 want 1`,
  write did not target the temporary path, write targeted the final path
  directly, and temporary cache remained after rename; for each of
  `fwrite-fail`, `fflush-fail`, `fsync-fail`, `fclose-fail`, `rename-fail`,
  the failed write changed the existing sentinel cache bytes (4912 or 4916 B
  instead of 27 B), did not target the temporary path and targeted the final
  path directly; plus `rename-fail: rename calls=0 want 1`.
- Fixed source (`revc84-newtest-fixed.txt`, 64 B, SHA256
  `80fcf46333508ce8a498738f2a001e80597cc99e432297fb3cd63c8cc214c478`):
  **188 checks, 0 failures - all tests passed**.
- The test covers: a successful write with a pre-existing stale `.tmp` file
  (replaced, not appended), exactly 5 `fwrite`, 1 `fflush`, 1 `fsync`, 2
  `fclose` (one load attempt + one close) and 1 `rename` from the temporary
  path to the final path, temporary file removed after publication, and a
  reload with 0 decoder creates returning the first/last cached lengths; and
  failure injection for a partial 5th `fwrite`, `fflush`, `fsync`, `fclose`
  and `rename` failures, each preserving the 27-byte sentinel cache
  byte-for-byte, leaving no temporary file, never writing the final path
  directly, returning the resolved lengths and leaving 0 live decoders.
- All 25 host test files pass via `revc67-tests.sh`, `count 25 failed 0`
  (`revc84-tests-final.txt`, 2,830 B, SHA256
  `bb1d38cb64057631d6d3453bb4b71a689450de906da894c657d5f1e195639284`;
  `wii_audio_streaming_test` 188/0).  The pre-change baseline is
  `revc84-tests-before.txt` (2,830 B, SHA256
  `5187abcc7ac9337430ab163e30179bd363f3e44a6cbe9b4ebfbb135a40eb39a3`).

Mutation audit `revc84-mutate.py` (fresh baseline compile/run for every
mutant, source/test restored byte-for-byte and hash-checked):

- 16 mutants, **16 killed, 0 survivors, 0 proven equivalents**:
  `M01_open_final_path`, `M02_empty_temp_suffix`, `M03_skip_fflush`,
  `M04_ignore_fflush_result`, `M05_skip_fsync`, `M06_ignore_fsync_result`,
  `M07_ignore_fclose_result`, `M08_drop_rename`, `M09_ignore_rename_result`,
  `M10_drop_remove_temp`, `M11_remove_final_on_failure`,
  `M12_rename_temp_to_itself`, `M13_publish_before_sync`,
  `M14_drop_checksum_fwrite`, `M15_temp_open_append`, `M16_drop_fclose`.
- Restored source SHA256
  `e9a16329cf81a03166d35a6642bbeab0cfd3b5acd4d472d2552bd73b5bc46ab8`,
  test SHA256
  `4e50ae39f697ce8bb7bbc4ac735bd023bb4bb367b4041f9f11ccde18976d7e97`.
- Evidence: `revc84-mut-results.json` (11,573 B, SHA256
  `96bc139fdb5026ea5a42753c40e9f4b477764e398358644490ddc2828b960fdc`),
  `revc84-mut.log` (4,511 B, SHA256
  `e1f61baaba45a2a22d29b7628eac60a1b2e6b1d0000190d7ac96c64e0e94ac74`),
  `revc84-mutate.py` (9,515 B, SHA256
  `6669a7c867a3479e74385418e4ba4e3140318771408b567b562fe7fbc9ff17f0`).

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `WriteLengthCache` final-path open | `fcaseopen(final, "wb")` truncated an existing valid cache before the new file was complete. | **Fixed** in `fa03323e`: write `final + ".tmp"`, publish only by `rename` after all checks succeed. |
| `WriteLengthCache` write completion | Only the five `fwrite` returns were checked; `fclose` was ignored and there was no `fflush`/`fsync`. A close failure still set `m_lengthCacheWritten` and logged success. | **Fixed** in `fa03323e`: check `fflush`, `fsync(fileno(...))`, `fclose` and `rename`; mark written/log success only after publication; on failure remove temp and log failure. |
| `WriteLengthCache` path buffer | `WiiUserCachePath` uses one static `char path[192]`; calling it twice for final and temp paths would alias. | **Fixed** in `fa03323e`: call once into `finalPath`, build `tempPath[256]` with `snprintf`, reject overlong paths before open. |
| `WriteLengthCache` failure cleanup | Pre-fix failure left the truncated final path and no temp cleanup; post-fix failure preserves the existing cache and removes the temp. | **Fixed** in `fa03323e`; a failed publish is not retried until the next boot (one-shot behavior unchanged). |
| `LoadLengthCache` / cache format | REVC-82 version-2 magic/count/FNV-1a checksum and transactional local-array load are unchanged and still reject legacy/torn/corrupt caches. | Audited unchanged; no new defect. |
| Cache writer callers / `WiiUserCachePath` | `Initialise`/`GetLength` call `WriteLengthCache` only after all lengths resolve; one-shot failure semantics unchanged. | Audited unchanged. |
| Other audio paths | `WiiAudioDecoder`, `WiiAudioStream`, `WiiSfxCache`, `WiiSpeaker`, `sampman_wii`, preload loop fix (REVC-81) and IMA ADPCM large-block/scratch fixes (REVC-83) are unchanged by this unit. | Audited unchanged; no new defect in scope. |

Remaining low-risk observations not changed: real Wii hardware/audible
output/Wiimote speaker validation; ASND callback/thread IRQ timing versus
`StopVoice` on hardware; malformed WAV with an invalid format after a valid
ADPCM `fmt ` still rejected (now without leaking scratch); MPEG decode/seek/
close not newly exercised; a failed cache publication is not retried in the
same session; FAT directory durability of the rename itself is not separately
fsynced (libfat has no directory-fsync operation used here).

## 3. Rebuilt release (from `fa03323e`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc84-build-release-final.log`: 1,212 B, SHA256
`f14af8d4f3cf34ddbb5765ee5f55feec41e87d45ceedf9db15e34318b91cf30b`.
The configure log shows `Building reVC GIT SHA1:
fa03323eff2757defbc44c4f597a473c1020a065`; the build recompiled
`audio/WiiAudioStreaming.o`, `wii-port/wii_game.o` and `extras/GitSHA1.o`,
relinked the ELF and regenerated the DOL.

- ELF `build-wii-release/src/reVC.elf`: **37,525,080 B**, MD5
  `57F8A78B974466ED23BA79766E4AE4F8`, SHA256
  `f977718f597d35f2154ce21e16475b2d002cdd75b93f99506dfa8968c129fc93`.
- DOL `build-wii-release/src/reVC.dol`: **5,454,288 B**, MD5
  `3E47994257EE16AE27358907FBD3E309`, SHA256
  `7e9c663bf8c1dd98612a833c9d5b1266c5b2afc76e4f2ef2d1a83f6e2611f281`.
- Against the REVC-83 release (37,524,376 B ELF / 5,454,032 B DOL): ELF
  **+704 B**, DOL **+256 B**, loadable **5,454,000 B** (**+236 B** vs
  5,453,764 B).
- Release gate `revc84-release-gate.txt`: 968 B, SHA256
  `a1b8e2a95ad8d37955fe41b756263dff8abf05a803973e60d74c195de51dead1`;
  stamp `'Dec 26 2026 13:14:41 UTC'`, git SHA
  `fa03323eff2757defbc44c4f597a473c1020a065`, raw loadable SHA256
  `d3a2b26dcce53cb3ada9da9fee83eb31a5905d5bf32ebb10d0f310cde3ff3f0c`,
  normalized loadable SHA256
  `4c10eb4f7fafeb5b9b18d2c77fe8676892a49bc2c723aa9370defa6c995c0d8b`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 4. Release gates, SD and profile

### 4.1 Harness and profile

All 13 gates ran hidden and muted on the clean rebuilt `fa03323e` ELF with the
established harness (`revc84-run.ps1`, identical content to `revc83-run.ps1`):
Dolphin `-b -e reVC.elf -u dolphin-profile-revc27` with
`Dolphin.DSP.Backend=No Audio Output`, `Muted=True`, `Volume=0`,
`WiiSDCard=True`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`,
`WriteLogToFile=True`, `WiimoteEnableSpeaker=True`, hidden
(`-WindowStyle Hidden`), and the 120 s post-close teardown grace.  The runner
`revc84-run-gates.py` used the same 13 input pairs as REVC-77..83; the profile
configuration was checked before each gate and did not need restoring from
`revc84-profile-config-backup.zip` (12,560 B, SHA256
`307fb2b58a62432a1e148df25e253807f7ce5e27326dcc4468f6481a1c9a35ad`).  The
shared SD baseline was restored through `revc73-restore-sd.py` and verified
with `revc58-check-sd.py` before the runs
(`revc84-sd-before-restore.txt`, 883 B, SHA256
`1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`;
`revc84-sd-before.txt`, 169 B, SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`) and
after every run (each gate's console record contains
`SD_RESTORED_VERIFIED` with the expected baseline hashes).

### 4.2 Gate outcomes (each gate's only run, first batch, no retry)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc84-gate-hd` | `revc64-input-script.txt` `b23831e3…` / `revc64-autotest.txt` `d140d842…` | 166.2 s | 1,484,663 / 16,122 / `2949e58a3859dd6ad6d7b88df59bfa07a7cf98df0b3b568aa8e6d0bb30b20048` | 150 s played, quitting; replay save-to-HD/load-from-HD path=sd:/apps/reVC/replay.rep; replay ended frames=474 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 at t=85016 / load valid=1 at t=95009 |
| `revc84-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac16…` / `revc67-autotest.txt` `e1535c1a…` | 148.0 s | 1,318,326 / 14,197 / `e018345d5ed6f416a675c29a5599c45ce25a5bbfc1f9b94512931ed92c6ec9b6` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc84-gate-hideout4` | `revc67-input-script.txt` `aac6d169…` / `revc67-autotest.txt` `e1535c1a…` | 149.0 s | 1,166,939 / 12,709 / `0d4a5c52158b9a69fbbb90fd702b2bf3f23456cf5975917bc705f7300b8b46d8` | 120 s played, quitting; garage type=16 open foot=0 car=1 stored=0 max=4 state=3 t=27528; full branch stored=4 max=4 door=1 nearDoor=1 t=30030; full message GA_21 t=102035 |
| `revc84-gate-idx0` | `revc68-wider-idx0.txt` `629495cd…` / `revc68-autotest60.txt` `e2111cc5…` | 85.5 s | 1,081,965 / 11,522 / `66fad37a0eff9897b9acb05c4bc43a763bf9eef02d7269e94511fd5d51037231` | 60 s played, quitting; garage type=17 open t=18354; full message GA_21 t=39558 |
| `revc84-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab50…` / `revc68-autotest60.txt` `e2111cc5…` | 79.5 s | 1,037,384 / 10,992 / `0b591e394f7ffed08e3f22c27fb1751d04aa259578ca82b9cb5294eb6e72919d` | 60 s played, quitting; garage type=18 open t=18799; full message GA_21 t=40003 |
| `revc84-gate-idx6` | `revc68-wider-idx6.txt` `afe61475…` / `revc68-autotest60.txt` `e2111cc5…` | 76.8 s | 1,067,413 / 11,415 / `c064c9a95a06927d28fafb03cf69b5f190326647425dbd14ce64d8be403cee70` | 60 s played, quitting; garage type=25 open t=18451; full message GA_21 t=39655 |
| `revc84-gate-koth` | `input-script-koth.txt` `7ea6ace6…` / `revc46-autotest-140.txt` `20ad30b4…` | 153.4 s | 1,702,779 / 18,407 / `029217b7167b199cfb0ebdfa078bc56bcd9cc54e68663f1174bc8ed1799699f0` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc84-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac1…` / `revc46-autotest-200.txt` `3659e0a6…` | 215.3 s | 1,891,583 / 20,559 / `aff3bfda2060d5f2e99f031f240d4e9964b8751c3c64ccda22ea4142281919ec` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc84-gate-toyrace-driven` | `revc71-rc-drive.txt` `f0926101…` / `revc46-autotest-200.txt` `3659e0a6…` | 227.4 s | 1,821,737 / 19,847 / `30d62cabeaa5ac52c4848fd4fadcbd98a27f58663dc13f3403ea46017d36e565` | 200 s played, quitting; rc race on; to player 3, +$1000; rc race off (over) |
| `revc84-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d0…` / `revc46-autotest-140.txt` `20ad30b4…` | 153.9 s | 1,136,718 / 12,446 / `9baea65aad0b0e368a596cf0429bcfae475eac42fc697e1e1b8d76b10e52a445` | 140 s played, quitting; dance-off prompts jump=113 duck=95 nod=88; to player 1, +$1128; off (over) |
| `revc84-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572…` / `revc46-autotest-360.txt` `2d3bd875…` | 406.7 s | 2,849,602 / 31,393 / `ef9684a0a1605e51e19c5977affd2fa3f43d399099cae3734bfd0c1bbb8bbd5e` | 360 s played, quitting; smuggling run on; drop 1/2/3, 4 crates; run off (delivered); party wall is back |
| `revc84-gate-cnr` | `input-script-cnr-play.txt` `febf15ca…` / `revc46-autotest-100.txt` `6610fac6…` | 119.2 s | 1,065,509 / 11,554 / `9d2edadf45f798923d26181fa9abf339c9f2102cc685c6a7edad1ae5d82cf0ac` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc84-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559b…` / `revc46-autotest-200.txt` `3659e0a6…` | 224.5 s | 2,299,788 / 24,804 / `eeb97afe073b918a5497a28f4761dabc8e21ceab0e6cfcd46cabc37efe028bac` | 200 s played, quitting; cop shift on; case open; case lost (timeout); cop shift off (session); party wall is back; drive geo base=0.870 z=5.480 colz=8.35,8.35,1.71,1.71 nz=1.00,1.00,1.00,-0.00 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=94680 |

Total gate elapsed time: **2,205.4 s** (all 13 gates in one uninterrupted
runner invocation).  Every gate was `killed=False exitCode=0`, had
`faults=0 shutdown=1`, contained `WII init: DMAudio done`, both expected
`WII autotest:` lines, and the expected gameplay outcome above; no timeout,
hang, teardown stall or retry occurred.  Full input hashes and outcome lines
are in `revc84-gates-evidence.txt`; per-gate runner records are in
`revc84-run-<gate>.txt` and `revc84-gates-console.log`.

### 4.3 Records, SD verification and cleanup

- Runner console `revc84-gates-console.log`: 13,776 B, SHA256
  `72ca3927e1413b95558aae192f0eaf39fcf6e3fe5c06768bac47ad7dad3d11ea`;
  machine-readable summary `revc84-gates-summary.txt`: 6,027 B, SHA256
  `a495f101489dac1bb084ef207c5b6d4ba33345970d4117b56b14b51f3350a02c`;
  extracted evidence `revc84-gates-evidence.txt`: 15,995 B, SHA256
  `5b5be86c9f537f86fd102d03a820e26f5337ba4caae98c8dd63cf2d18e1fea0b`;
  profile log manifest `revc84-log-manifest.txt`: 1,629 B, SHA256
  `4ebe48b50e92a1df1155f4efa61a93d2b6611c76ce813536ed47e78cf1e1341d`
  (14 files, 22,224,194 B: 13 gate logs 19,924,406 B plus `dolphin.log`
  2,299,788 B, a copy of the last run `copshift`).
- No Dolphin process for this unit remained (own-profile process count 0);
  the profile `Logs` directory is empty.  The 14 profile logs were removed
  after the manifest and extracted evidence; all compact evidence files are
  listed in `revc84-evidence-manifest.txt` (35 files, 3,240 B, SHA256
  `e23d6c1a72f426e7ec14a8eba385fa0259263b9173845b904c4d2bf6ff8446ea`).
- The profile `Config/` and `Wii/` directories remain in place with the gate
  settings intact (`Dolphin.ini` SD path/card/SI1/WiimoteEnableSpeaker,
  `Logger.ini` WriteToFile, `WiimoteNew.ini` Nunchuk); Dolphin runtime state
  files (`Config/Qt.ini`, `Config/TimePlayed.ini`,
  `Wii/shared2/wc24/nwc24dl.bin`) were naturally updated and left as-is.
- Final SD restore/verify `revc84-sd-verify.txt`: 169 B, SHA256
  `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`
  (exit 0): `/APPS/REVC/input-script.txt` 1,088 B
  `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `/APPS/REVC/autotest.txt` 5 B
  `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
- Cleanup record `revc84-cleanup.txt`: 2,891 B, SHA256
  `3e32af9c966d55264c40261b02b77687da269c061056dc6de1b31c8f88511012`.
  Removed 14 profile logs (22,224,194 B), 75 temp/opencode scratch files
  (13,047,444 B: `revc84-mut/` 67 files 12,234,347 B, two local test build
  directories 685,693 B, probe/rename sources and executables 125,855 B, two
  local test build logs 1,549 B) plus 2 `__pycache__` bytecode files and 3
  transient evidence-recovery probe scripts; `D:/PortalData/temp` had no
  `revc84*` entries.  The pre-existing untracked `build-log.txt` and
  `build-wii-release/` were not staged, reverted or deleted.
- Repository release identity/changelog: `RELEASE-IDENTITY.md` and
  `CHANGELOG.md` were absent from the repository and its history.  This unit
  adds them with the REVC-84 release identity and changelog entry; the full
  per-unit history remains in `docs/REVC-*.md` and `COOP-REVIEW.md`.

## 5. Cleanup and not covered

Cleanup and final SD/process verification are recorded in section 4.3 and
`revc84-cleanup.txt`; the final SD baseline is verified with exit 0 and no
own Dolphin remains.

Not covered: real Wii hardware and audible output (Dolphin is hidden and
muted, so no audible, wall-clock audio-render or real Wiimote speaker claim
is made).  The 13 gameplay gates exercise audio-stack initialisation and the
streaming/cache service, but none deliberately injects a failing SD write,
full card, flush/fsync/close failure or power loss during
`WriteLengthCache`, and none installs a corrupt/torn `audio/wii_sound.cache`
on the emulated SD card; the atomic publish, failure preservation, cleanup
and checksum-reload behavior rest on the 188-check host test, the 22-failure
pre-fix baseline and the 16 killed mutants rather than a gameplay gate.
Host MinGW `rename` replaces an existing target; Wii libfat `f_rename`/`f_sync`
provide the corresponding calls in the release link, but real FAT behavior
across a sudden power loss (including directory-entry durability after
rename) is not hardware-tested.  A failed cache publication is not retried
in the same session (one-shot behavior unchanged); the next boot reloads a
preserved valid cache or rescans/rewrites a missing/invalid one.  ASND
IRQ timing versus `StopVoice`, malformed WAV/ADPCM acceptance and
trailing-chunk handling (REVC-83), duplicate-`fmt ` scratch leak, >32 KB IMA
block handling, MPEG decode/seek/close, non-Wii audio backends, and
save/replay content validation beyond the gates are also not newly covered.
