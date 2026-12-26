# REVC-82: Wii audio length-cache checksum, transactional load and release gates

Scope: the length-cache observation left open by the REVC-80 audio-stack
audit (`docs/REVC-80-WII-AUDIO-STACK-AUDIT.md`, section 2.5) and the failed
load path in `WiiAudioStreaming::LoadLengthCache`.  The cache file
`audio/wii_sound.cache` stored the 1,224 streamed-track durations with only a
magic, version and count header; the values themselves had no integrity check,
and `LoadLengthCache` read directly into `m_lengths` before validation
finished.  A corrupted/torn cache could therefore supply arbitrary track
lengths, and even a cache that was *rejected* as truncated could leave its
already-read prefix active in `m_lengths` (the caller only sees `false` from
`LoadLengthCache`), so `GetLength` returned cached partial values without
opening a decoder.  `MusicManager::SetStartingTrackPositions` and
`GetTrackStartPos` take `% m_nLength` for radio/ambient tracks, so a corrupt
zero length can also reach a modulo-by-zero crash path.

**Result: one real cache-validation defect found and fixed** in
`src/audio/WiiAudioStreaming.cpp`.  The cache format is now version 2 with an
FNV-1a 32-bit checksum over every cached length, and `LoadLengthCache` reads
into a temporary array and copies into `m_lengths` only after magic, version,
count, all lengths and checksum validate.  Any rejected/truncated/corrupt load
leaves all lengths unresolved, so `GetLength` rescans through the decoder and
rewrites a valid cache.  The fix is commit
`8f8a0613ffb9013c64f8f03e27ca7164cf83919f` on `coop-debug`.  The extended
`tests/wii_audio_streaming_test.cpp` (114 checks) fails 10 checks against the
pre-fix source and passes 114/114 on the fix; all 25 host test files pass
(`count 25 failed 0`).  The curated mutation audit has 14 mutants: fresh
baseline each, 14/14 killed, 0 survivors, 0 proven equivalents.  The release
was rebuilt from the fix commit, and all 13 release gates reached their
expected outcomes on the clean ELF (section 4).  SD was restored and verified
after every Dolphin run (section 5), and this unit's logs/temp scratch were
removed after extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `baee6ae36102fdea408030d0e181748d2031893c` (`docs: record
  REVC-81 Wii preload loop fix, release gates and cleanup (REVC-81)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.
- Previous release was built from the REVC-81 fix commit `2535d31c`.
- The sandbox profile `dolphin-profile-revc27` was backed up before any
  Dolphin run as `revc82-profile-config-backup.zip` (11,180 B, SHA256
  `32d670b01ca282ebd57820d81586b37ae50e83547e6298a2168a909ab090419a`;
  `Config/` + `Wii/`).  The gate runner checks the profile configuration
  before every gate and restores it from this backup if an external cleanup
  resets it again.

### 1.2 Defect and fix commit

`8f8a0613ffb9013c64f8f03e27ca7164cf83919f` (on `coop-debug`, parent
`baee6ae3`):

```
fix: validate Wii audio length cache with checksum and transactional load (REVC-82)
```

`git show --numstat`:

```
23   3   src/audio/WiiAudioStreaming.cpp
321  3   tests/wii_audio_streaming_test.cpp
2 files changed, 344 insertions(+), 6 deletions(-)
```

Source changes:

- `LengthCacheVersion` goes from 1 to 2; a helper
  `LengthCacheChecksum(const uint32 *lengths, uint32 count)` computes FNV-1a
  over all `count * sizeof(uint32)` bytes of the lengths array.
- `WriteLengthCache` appends the 32-bit checksum after the lengths and treats
  a short checksum write as a cache write failure.
- `LoadLengthCache` reads magic/version/count with the existing checks, then
  reads the lengths into a local `uint32 lengths[TOTAL_STREAMED_SOUNDS]` and
  reads/validates the trailing checksum.  Only if every condition succeeds
  does it `memcpy` the local array into `m_lengths` and mark the cache loaded.
  Therefore corrupt/truncated/legacy files return `false` without changing
  `m_lengths`, leaving every entry at `InvalidLength` from `Initialise` so the
  normal `GetLength` decoder-scan fallback runs and writes a fresh valid cache.

Why this is a real defect:

- Before the fix, changing one byte of a cached length (or the last length
  byte / trailing checksum byte) was accepted: `GetLength(track)` returned the
  changed value without opening a decoder.  The test baseline returns e.g.
  `2001` for a corrupted length 2000 and `16781439` for a corrupted trailing
  byte instead of rescanning.
- Before the fix, a truncated cache with a valid header/count and two lengths
  made `LoadLengthCache` return `false`, but the first two `m_lengths` entries
  had already been written by `fread`; `GetLength(track)` then returned the
  partial cached value (`4000`) without opening a decoder, despite the load
  being rejected.
- Before the fix, a valid version-1 cache with no checksum was accepted; the
  fixed version-2 reader rejects it and rescans, which is safe because the
  cache is a write artifact rebuilt from the streamed assets.
- `cMusicManager::SetStartingTrackPositions` computes
  `(... ) % m_aTracks[i].m_nLength` for the radio/ambient range, so arbitrary
  or zero cached lengths are not merely cosmetic.

### 1.3 Rebuilt release (from `8f8a0613`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc82-build-release-final.log`: 1,212 B, SHA256
`fa90debc8b670375fc40b65c878316fd68ca9992d51ee70665e84a6d006e311a`.
The configure log shows `Building reVC GIT SHA1:
8f8a0613ffb9013c64f8f03e27ca7164cf83919f`; the build recompiled
`audio/WiiAudioStreaming.o`, `wii-port/wii_game.o` and `extras/GitSHA1.o`,
relinked ELF and regenerated DOL.

- ELF `build-wii-release/src/reVC.elf`: **37,523,736 B**, MD5
  `E5578C01FC38F3A3C17641C8554FAA19`, SHA256
  `7558ba4ddf70338640d282568342dd2a3d28f72e239c2a084fe12ea888c53056`.
- DOL `build-wii-release/src/reVC.dol`: **5,453,840 B**, MD5
  `ADBE08F6F0C8BADD73E28AD1C637822D`, SHA256
  `6b2ffb741e0c075c5ea54ed88c8f1f4f5e9dda55bfe6dd54177f9ac4e0b95847`.
- Against the REVC-81 release (37,522,172 B ELF / 5,453,648 B DOL): ELF
  **+1,564 B**, DOL **+192 B**, loadable **5,453,548 B** (**+188 B** vs
  5,453,360 B).
- Release gate `revc82-release-gate.txt`: 968 B, SHA256
  `b12f6d0344689c121c41b98795cb5fe4264b341b6abdbae308d89748a14ffa4a`;
  stamp `'Dec 26 2026 02:53:45 UTC'`, git SHA
  `8f8a0613ffb9013c64f8f03e27ca7164cf83919f`, raw loadable SHA256
  `da25f52700381abecf53c3e49b0a71cf4276f51b3530267dd2c263aeca048659`,
  normalized loadable SHA256
  `00d2d3d704841d164693d11b12e3a74183d9db2d836a8da96468dde94672b512`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `WiiAudioStreaming::LoadLengthCache` integrity | Magic/version/count were checked but the cached durations had no checksum; corrupt length bytes or a torn trailing length were accepted and returned by `GetLength` without decoding. | **Fixed** in `8f8a0613`: version 2 cache has an FNV-1a checksum over all lengths; corrupt/trailing-byte/last-length tests must rescan through the decoder. |
| `WiiAudioStreaming::LoadLengthCache` failed-load state | The function read directly into `m_lengths` before validation completed.  A truncated cache leaves its already-read prefix in `m_lengths` even though the function returns false; `GetLength` then treats the prefix as resolved and never decodes those tracks. | **Fixed** in `8f8a0613`: reads into a local lengths array and only `memcpy`s into `m_lengths` after all validation/checksum succeeds; rejected loads leave all entries `InvalidLength`. |
| `WiiAudioStreaming::WriteLengthCache` / format | The writer is only called once all `TOTAL_STREAMED_SOUNDS` (1,224) lengths resolve; new version-2 format writes the checksum after lengths and fails the write if any header/length/checksum write is short. | **Fixed** with the format bump; valid v2 cache round-trips and avoids decoders on the next boot; v1 caches are rejected and rebuilt. |
| `WiiAudioStreaming::Initialise` / `GetLength` fallback | `Initialise` resets lengths and cache state before calling `LoadLengthCache`; on rejection every `GetLength` uses `CreateWiiAudioDecoder`/`GetLength` and `WriteLengthCache` rewrites the cache after the last track resolves.  Bounds checks and stream loops from REVC-81 are unchanged. | Audited clean; pinned by the existing 5 streaming scenarios plus the new cache scenarios (valid load, corrupt length, trailing checksum, last length, truncation, legacy v1). |
| `MusicManager` cache consumer | `SetStartingTrackPositions` uses the lengths for initial radio positions (`% m_nLength`) and `GetTrackStartPos` also does `pos %= m_nLength`; it has no way to distinguish a corrupted cached length from a real one.  With the fix a failed/legacy cache cannot supply corrupt lengths. | No consumer change required; the cache producer/reader now enforces integrity. |
| `WiiAudioDecoder` / `WiiAudioStream` / `WiiSfxCache` / `sampman_wii` | REVC-80/81 code is unchanged by this unit.  The remaining REVC-80 observations are still open (2.3). | No new defect found in this unit's scope. |

### 2.1 Defect detail (pre-fix baseline vs fix)

Pre-fix baseline with the final 114-check test (`revc82-newtest-baseline.txt`,
975 B, SHA256
`6590d8ac310f7c08eb49ff1462d5eca405352fbf3fcedb9eeb7f77f9fe4644f5`):
**114 checks, 10 failures**:

```text
FAIL ...: corrupt length cache returned cached length=2001
FAIL ...: corrupt length cache did not rescan (decoders=0)
FAIL ...: trailing-byte cache returned cached length=16781439
FAIL ...: trailing-byte cache did not rescan (decoders=0)
FAIL ...: last-length cache returned cached length=4722
FAIL ...: last-length cache did not rescan (decoders=0)
FAIL ...: truncated cache returned partial length=4000
FAIL ...: truncated cache did not rescan (decoders=0)
FAIL ...: legacy unchecked cache returned cached length=5000
FAIL ...: legacy cache did not rescan (decoders=0)
```

With the fix (`revc82-newtest-fixed.txt`, 64 B, SHA256
`bf4b429f307d8a8162d8007b4000df131fd3a0e6e225ebec2dfe85f2ee94a5e5`):
**114 checks, 0 failures**.  The new cache scenarios cover:

- generating a valid cache through the real writer with fake decoder lengths
  for all 1,224 tracks, loading it in a fresh instance with **0 decoder
  creates** and checking first/last cached durations;
- flipping one byte of the first cached length, the trailing byte/checksum,
  and a byte in the **last** cached length: each must reject the whole cache
  and make `GetLength` open a decoder and return the new fake duration;
- truncating a valid cache after the header and two lengths: `GetLength(0)`
  must rescans (returning the new duration and opening 1 decoder), not return
  the partially-read `4000`;
- a raw legacy version-1 cache with no checksum: rejected and rescanned;
- all negative cases leave `g_liveDecoders == 0` after the streaming objects
  are destroyed.

### 2.2 Audited-clean detail

- `LoadLengthCache` checks the 8-byte magic, version and 1,224 count before
  reading lengths; the count comparison short-circuits before the fixed-size
  local array read, and the checksum covers all `count * 4` bytes, including
  the last cached length.  A short read of any field or checksum rejects the
  cache.
- `m_lengths` remains the `InvalidLength` sentinel on every failure path (the
  local array is only copied after `loaded` is true); `Initialise` has already
  reset it and each stream's state.  `m_resolvedLengths`/`m_lengthCacheWritten`
  are only set on a successful load.
- `WriteLengthCache` still writes only when `m_resolvedLengths ==
  TOTAL_STREAMED_SOUNDS` and `m_lengthCacheWritten` is false; the write
  condition includes the checksum write and only sets the written flag if all
  writes succeeded.
- `WiiUserCachePath` / `LengthCacheFilename` are unchanged; the cache remains
  a write artifact in the user-files directory (or install tree when they
  match).  Existing version-1 cache files are ignored and regenerated.
- The REVC-81 preload loop-flag fix and its 73 checks remain in the same
  streaming test; the new cache scenarios were inserted after them and did
  not alter those checks.

### 2.3 Remaining low-risk observations not changed

- A malformed WAV with more than one `fmt ` chunk still overwrites
  `m_adpcmBuffer` without freeing the previous ADPCM scratch allocation.
- An IMA ADPCM WAV block whose decoded block exceeds the 32 KB stream buffer
  still returns 0 from `Decode` and is treated as end-of-stream.
- ASND callback/thread IRQ timing around `StopVoice` on real Wii hardware was
  not exercised; host tests cover ordering.
- A torn cache write is detected on the next boot by the new checksum/short
  reads and repaired by rescanning; the writer itself does not add an
  fsync/atomic-rename step.

## 3. Host tests and mutation audit

### 3.1 Extended streaming host test

`tests/wii_audio_streaming_test.cpp` already includes
`src/audio/WiiAudioStreaming.cpp` whole with a recording `WiiAudioStream`;
REVC-82 extends it with a `FakeLengthDecoder` (mapping `StreamedNameTable`
paths to per-track fake lengths), a configurable cache path and temporary
`revc82-test.wii_sound.cache` file helpers.  The test removes its temporary
cache file after each cache scenario.  Build command:

```
g++ -std=c++17 -Wall -Wextra -I tests/audio_stub -I src/audio \
    -I src/wii-port tests/wii_audio_streaming_test.cpp \
    -o tests/build/wii_audio_streaming_test.exe
```

Host results:

| Evidence | Size | SHA256 | Result |
|---|---:|---|---|
| `revc82-tests-before.txt` (25 files at baseline HEAD `baee6ae3`) | 2,829 B | `59379c29abb2a015a811c36380b33095f9cbc865ccb4b7d3edd5bd6ff94b970f` | `count 25 failed 0` (same output as REVC-81 final) |
| `revc82-tests-final.txt` (all 25 files with extended test) | 2,830 B | `0c21b8e6140acddaea3ea242d4d7e1247c3146efbf85c5aaa280505fb9a98403` | `count 25 failed 0`; streaming `114 checks, 0 failures`; audio `203 checks, 0 failures` |
| `revc82-newtest-baseline.txt` (114-check test against pre-fix source) | 975 B | `6590d8ac310f7c08eb49ff1462d5eca405352fbf3fcedb9eeb7f77f9fe4644f5` | `114 checks, 10 failures` |
| `revc82-newtest-fixed.txt` (114-check test against fix) | 64 B | `bf4b429f307d8a8162d8007b4000df131fd3a0e6e225ebec2dfe85f2ee94a5e5` | `114 checks, 0 failures` |

The host harness is `/c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`
(unchanged from REVC-81); the 24 other test files are untouched.

### 3.2 Mutation audit

`revc82-mutate.py` copies the extended test and a mutated
`WiiAudioStreaming.cpp` into per-mutant scratch directories; each mutant
requires a fresh baseline build/run with exit 0 and no failures before the
mutated source is compiled and run.  A kill requires a non-zero test exit with
a `FAIL` line.

**14 mutants, 14 killed, 0 survivors, 0 proven equivalents.**  Results
`revc82-mut-results.json`: 7,428 B, SHA256
`41cf0434600788024444103b68afe01f3ddd603be10893e4acd74fb5f780ddde`; log
`revc82-mut.log`: 4,901 B, SHA256
`bc0983c240a0628275a75b998e424c67f7c067eda8c4b06ed8eb6ef47da99c83`.

| Mutant | Semantic | Killed by |
|---|---|---|
| `C01_drop_checksum_validation` | accept any checksum in `LoadLengthCache` | corrupt length/trailing/last-length cache checks |
| `C02_invert_checksum_validation` | compare checksum with `!=` | valid cache round-trip checks |
| `C03_checksum_constant_zero` | checksum helper always returns 0 | corrupt length/trailing/last-length checks |
| `C04_load_reads_into_m_lengths` | read directly into `m_lengths` (restores partial-load pollution) | corrupt/truncated cache checks |
| `C05_load_checksum_uses_m_lengths` | checksum the reset `m_lengths` instead of the read buffer | valid cache round-trip checks |
| `C06_drop_memcpy` | never copy loaded lengths into `m_lengths` | valid cache round-trip checks |
| `C07_partial_memcpy` | copy only half of the loaded lengths | valid cache last-length/decoder checks |
| `C08_drop_checksum_fread` | never read trailing checksum | valid cache round-trip checks |
| `C09_load_wrong_checksum_count` | validate checksum over `count - 1` entries | valid cache round-trip checks |
| `C10_checksum_prefix_only` | hash only `count` bytes instead of `count * 4` | last-length corruption check |
| `C11_checksum_skips_last_word` | hash loop stops before the final 32-bit word | last-length corruption check |
| `C12_write_drop_checksum` | writer omits trailing checksum | valid cache round-trip checks |
| `C13_write_checksum_zero` | writer stores checksum 0 | valid cache round-trip checks |
| `C14_write_wrong_checksum_count` | writer checksums `count - 1` entries | valid cache round-trip checks |

## 4. Release regression gates

All 13 gates ran on the clean rebuilt `8f8a0613` ELF
(`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`)
with the established hidden, muted Dolphin harness (`revc82-run.ps1`, identical
content to `revc81-run.ps1` including its 120 s post-close teardown grace) and
the same thirteen input pairs as REVC-77..81.  Every run passed on its first
completed attempt: `killed=False exitCode=0`, 0 fault markers (`Invalid read`,
`Invalid write`, `VK_ERROR_DEVICE_LOST`, `PANIC`, `CoreTiming.*assert`,
`-nan`), `Shutdown complete` 1, the expected autotest quit and gameplay
outcome, and `WII init: DMAudio done` present in every log (confirming the
rebuilt streaming/audio stack initialises before gameplay).  The runner
checked the sandbox profile before each gate (restoring it from the compact
backup if needed), restored the shared SD baseline through
`revc73-restore-sd.py` after every Dolphin run and verified it with
`revc58-check-sd.py`.  No teardown stall, hang, retry or profile restore was
needed.

### 4.1 Gate records

- `revc82-gates-console.log` (13,772 B, SHA256
  `05336c3cbf66d342de511251ae675969fc51503f40bf08240e9b44c7e12b0006`)
  records all 13 gates: each input `put`/size/SHA256, the runner line
  (`killed=False exitCode=0`, elapsed, log path/bytes), the
  `input=... auto=... bytes=... lines=... sha256=... faults=0 shutdown=1`
  record, and the `SD_RESTORED_VERIFIED` record after each run.
- `revc82-gates-summary.txt` (6,032 B, SHA256
  `53cfaf970655e968f7d70c7d213f313f71a365c474d3cfd3a660e229f4f82153`) is the
  machine-readable runner summary for all 13 gates.
- `revc82-run-<gate>.txt` (13 files, 185-209 B each) hold the per-gate runner
  output; sizes and hashes are in the evidence manifest.
- Full extracted outcome lines, runner records and SD restore/verify records
  are in `revc82-gates-evidence.txt` (16,000 B, SHA256
  `e4ceb74dd08c318520c40ef300ef9f458abefd66f34b997fa20cab3c20bcde75`).
- **Final verdict: all 13 gates passed on the clean `8f8a0613` ELF, all on
  their first completed attempt.**

### 4.2 Gate outcomes (each gate's only run)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc82-gate-hd` | `revc64-input-script.txt` `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` / `revc64-autotest.txt` `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` | 207.8 s | 3,990,646 / 42,481 / `bb47c6ec857717782039d075fa6fb458ec15012fafcadf92384bfbcb9bb6dafd` | 150 s played, quitting; replay save/load path=sd:/apps/reVC/replay.rep; replay ended frames=474 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 / load valid=1 |
| `revc82-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 155.3 s | 1,338,954 / 14,360 / `7b40bfe09f8d06059c2caff98ed1035597cd9a88516e7e956b1fa382dbccca77` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc82-gate-hideout4` | `revc67-input-script.txt` `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 170.4 s | 1,193,773 / 12,967 / `6324d610386fd5b4abc3de265ede223f7f4c0cfde5a474b38a2e06c2d1311938` | 120 s played, quitting; type=16 open at t=27528; full branch stored=4 max=4 door=1 nearDoor=1 at t=30030; full message GA_21 at t=102035 |
| `revc82-gate-idx0` | `revc68-wider-idx0.txt` `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 123.5 s | 1,072,531 / 11,446 / `7e625fd563ac8fcefafb6e2d4fd4c81f3492f8086256590f540f69d2c04e4248` | 60 s played, quitting; type=17 open at t=18354; full message GA_21 stored=4 max=4 at t=39558 |
| `revc82-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 82.8 s | 1,013,387 / 10,800 / `a464c1c3a20c92da40d23c630d66b0b5f38db4a13757284face2bbdedb2321af` | 60 s played, quitting; type=18 open at t=18799; full message GA_21 stored=4 max=4 at t=40003 |
| `revc82-gate-idx6` | `revc68-wider-idx6.txt` `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 90.6 s | 1,074,912 / 11,475 / `f036fffbfbbacd49cd528f8ef3a0006db1a2e4225fd9123edb06ac13ea1e51a7` | 60 s played, quitting; type=25 open at t=18450; full message GA_21 stored=4 max=4 at t=39654 |
| `revc82-gate-koth` | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 171.7 s | 1,702,552 / 18,380 / `a07e0cdbaa896d7f6fba55f826ffdbfb85384fcec221b7dd201b009afffe1576` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc82-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 250.8 s | 1,915,033 / 20,729 / `9360e2995c5c41d993680c901cc82e388056ce351037727173d75deb6fa66fbc` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc82-gate-toyrace-driven` | `revc71-rc-drive.txt` `f09261019d518741dd850e5a065be1add913d06bd7257b71b7a1d876d1a0fb3c` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 254.2 s | 1,849,231 / 20,089 / `5b7d0188fe18abbe9d19b7098f36079e85a03efc656da4c7cc6c9c5f13d14b39` | 200 s played, quitting; rc race on; rc race to player 3, +$1000; rc race off (over) |
| `revc82-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 175.6 s | 1,167,172 / 12,716 / `48341d0287b29a4ca577c957268253e92da2487e4f712e2c6355c706411612a4` | 140 s played, quitting; dance-off 65 hits; prompts jump=96 duck=99 nod=101; to player 1, +$1130; off (over) |
| `revc82-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc46-autotest-360.txt` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 445.2 s | 2,858,519 / 31,468 / `9f1e4fc0b4c743e21f3b89515bbb576c25302ebdab9bb1346af74e46109e9504` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; off (delivered); party wall is back |
| `revc82-gate-cnr` | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `revc46-autotest-100.txt` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | 134.4 s | 1,099,544 / 11,827 / `99cc85c5f07c8297ecf36bd2c30dd8cd2124ef6d304ca6cd49ad0c65c94fa79d` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc82-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 338.3 s | 2,339,913 / 25,127 / `b618ceabe36f725bf42acc8e65b26012cff8d2f8d0a80239242626ca2099ee3a` | 200 s played, quitting; cop shift on; case open; case lost (timeout); cop shift off (session); party wall is back; drive geo base=0.870 z=5.480 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=94680 |

Total gate elapsed time: 2,600.6 s.  Every log had `faults=0 shutdown=1`
and both `WII autotest:` lines (the configured free-roam duration followed by
`<N> s played, quitting`).

## 5. SD restore, cleanup and not covered

SD `/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` were restored
through `revc73-restore-sd.py` after every Dolphin run and verified with
`revc58-check-sd.py`; the final restore/verify is `revc82-sd-verify.txt`
(1,052 B, SHA256
`547a98c29cd8332ad3150370a8c79a6fe12ddac65f8d83095c01f57e250c1d7e`; it also
captures the restore script's Python `pkg_resources` deprecation warning), with
the same baseline hashes as REVC-80/81:

```text
verify /APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
verify /APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process for this unit remained on `dolphin-profile-revc27` (only
other lanes' Dolphin processes were present).  The compact backup
`revc82-profile-config-backup.zip` (11,180 B, SHA256
`32d670b01ca282ebd57820d81586b37ae50e83547e6298a2168a909ab090419a`) was made
before the first run and used by the gate runner to check/restore the profile
if needed; no restore was needed.  After extracting
`revc82-log-manifest.txt` (1,629 B, SHA256
`7b3a9fd20e3f93e6f2d39d0ba5bb3efa83ff0d807320fd8690c1d6fc6bc21c7c`; 14
profile logs, 24,956,080 B) and `revc82-gates-evidence.txt`, all 13
`dolphin-revc56-revc82-gate-*.log` files (22,616,167 B) plus `dolphin.log`
(2,339,913 B) were removed from the profile `Logs` directory, which is now
empty.

Temp/opencode scratch removed: `revc82-mut/` (59 files, 10,041,411 B, the
mutation build scratch: 15 case directories with baseline/mutant source copies
and executables; no odd/NUL-named files were present) and `revc82-probe.exe`
(324,900 B, the initial direct probe build) - 60 files, 10,366,311 B total.
`D:\PortalData\temp` had no `revc82*` entries (0).  The cleanup record is
`revc82-cleanup.txt` (SHA256 and size in the evidence manifest).  The compact
evidence set is listed in `revc82-evidence-manifest.txt`; it retains the
profile config/Wii backup zip, the rebuilt `Config/` + `Wii/` directories were
left in place so the profile works for later units, and the pre-existing
untracked `build-log.txt` and `build-wii-release/` in the repo were not
touched or staged.

Not covered: real Wii hardware and audible output (Dolphin is hidden and
muted, so no audible or wall-clock audio-render claim is made; real Wiimote
speaker output is also blocked).  The 13 gameplay gates exercise audio-stack
initialisation and the streaming service, but none deliberately installs a
corrupt/torn `audio/wii_sound.cache` on the emulated SD card, so cache
rejection/rescan and the version-2 checksum are proved by the 114-check host
test, its pre-fix baseline and the 14 killed mutants rather than by a gameplay
gate; no new cache-corruption fixture was added to the gate inputs.  A torn
cache write is detected on the next boot and repaired by rescanning, but the
writer does not add an fsync/atomic-rename step.  Remaining REVC-80 low-risk
observations are unchanged: duplicate-`fmt ` ADPCM scratch leak on malformed
WAV, >32 KB IMA block treated as end of stream, and ASND callback/thread IRQ
timing versus `StopVoice` on real hardware.  Non-Wii audio backends,
malformed WAV/ADPCM input acceptance, and save/replay content validation
beyond the gates are not covered.
