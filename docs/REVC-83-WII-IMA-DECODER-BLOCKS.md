# REVC-83: Wii IMA ADPCM WAV large-block streaming, duplicate `fmt ` scratch cleanup and release gates

Scope: the remaining decoder observations left open by the REVC-80
audio-stack audit (`docs/REVC-80-WII-AUDIO-STACK-AUDIT.md`, section 2.5) and
carried in the REVC-81/82 limits: the 32 KB IMA ADPCM block limit in
`WiiWavDecoder::Decode` and the ADPCM scratch overwrite leak on a malformed WAV
with repeated `fmt ` chunks in `WiiWavDecoder::Open`.

The decoder computed
`blocks = capacity / (m_samplesPerBlock * frameSize)` and returned
`framesDecoded * frameSize` for whole blocks only.  A valid mono IMA ADPCM WAV
with `blockAlign >= 8196` (or stereo with `blockAlign >= 8200` in the valid
8-byte alignment) decodes each block to more than the stream's 32,768-byte
buffer, so `blocks` was zero on every call: `Decode` returned 0 and
`WiiAudioStream::FillBuffer` treated it as end of stream (silent stream,
instant finish, loop retry at the same block).  Separately, `Open` parsed `fmt `
chunks in a loop; each valid ADPCM `fmt ` chunk did
`m_adpcmBuffer = malloc(m_blockSize)` without freeing the previous allocation,
so a WAV with two ADPCM `fmt ` chunks leaked the first buffer after `Close`
freed only the latest one.

**Result: two real decoder defects found and fixed** in
`src/audio/WiiAudioDecoder.cpp`.  IMA ADPCM decoding is now incremental across
`Decode` calls: per-channel IMA state, block frame/group cursor and partial
group progress are retained, a block larger than the output capacity is emitted
in as many calls as needed (including a one-frame/two-byte tail), decoding
continues into the next block when capacity remains, and `Seek`/`Close` reset
the partial-block state.  The previous ADPCM scratch allocation is freed (and
nulled) at the start of every `fmt ` chunk before parsing the replacement, so
repeated ADPCM `fmt ` chunks leak nothing and an ADPCM-then-PCM header releases
the scratch immediately.  `Tell` reports the partially emitted block position.
The fix is commit
`4bcf136e85871c779c892aa5e2a52400eaf20984` on `coop-debug`.  The extended
`tests/wii_audio_test.cpp` (286 checks) fails 27 checks against the pre-fix
source and passes 286/286 on the fix; all 25 host test files pass
(`count 25 failed 0`).  The curated mutation audit has 23 mutants: fresh
baseline each, 23/23 killed, 0 survivors, 0 proven equivalents.  The release
was rebuilt from the fix commit, and all 13 release gates passed on the first
completed attempt on the clean ELF (the first batch was interrupted by a
session rate limit after nine clean gates; the remaining four were resumed,
section 4).  SD was restored and verified after every Dolphin run and on
resume (section 5), and this unit's logs/temp scratch were removed after
extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `5bce8fc60037ecc010753c3b08b7b27aaab25e9b` (`docs: record
  REVC-82 Wii audio cache validation fix, release gates and cleanup (REVC-82)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.
- Previous release was built from the REVC-82 fix commit `8f8a0613`.
- The sandbox profile `dolphin-profile-revc27` was backed up before any
  Dolphin run as `revc83-profile-config-backup.zip` (11,176 B, SHA256
  `89876b5a3c9baae113a31672dbf4e8084d3ad03a78dfbafe49dddf39d756e9a3`;
  `Config/` + `Wii/`).  The gate runner checks the profile configuration
  before every gate and restores it from this backup if an external cleanup
  resets it again.

### 1.2 Defects and fix commit

`4bcf136e85871c779c892aa5e2a52400eaf20984` (on `coop-debug`, parent
`5bce8fc6`):

```
fix: stream large IMA ADPCM WAV blocks and free replaced fmt scratch (REVC-83)
```

`git show --numstat`:

```
86   36   src/audio/WiiAudioDecoder.cpp
58   0    tests/audio_stub/mpg123.h
664  0    tests/wii_audio_test.cpp
3 files changed, 808 insertions(+), 36 deletions(-)
```

Source changes:

- `WiiWavDecoder` keeps `m_imaStates[2]`, `m_imaFrame` (0 = no active block,
  otherwise the next frame index in the loaded block), `m_imaGroup` and
  `m_imaGroupSample`.
- On a new block, `Decode` reads one block into `m_adpcmBuffer` only when the
  decoded data size is within `m_dataSize`, parses the per-channel headers
  (initial predictor/step index, clamped to 88), emits frame 0, and then emits
  groups of up to 8 frames per channel, clamping to the block, output-capacity
  and remaining-group counts.  It copies nibbles from the current group offset
  so a group split across calls resumes at the exact nibble; finishing a block
  clears `m_imaFrame` and the loop continues to the next block if capacity
  remains.  `maxFrames == 0` (capacity smaller than one frame) returns 0 without
  touching state.
- `consumed` is advanced by one block per `fread` and the data-end guard stops
  before reading past `m_dataSize` (so trailing chunks after `data` are never
  decoded).
- `Open` frees and nulls `m_adpcmBuffer` at the start of every `fmt ` chunk,
  before parsing the replacement format, and `Close` resets the IMA state.
- `Seek` resets `m_imaFrame` after a successful seek; `Tell` subtracts the
  partially emitted frame count of the active block instead of reporting the
  whole block.
- The PCM `Decode` path is unchanged except that its `consumed >= m_dataSize`
  early return is inside the PCM branch (so ADPCM can drain an already-loaded
  partial block when the file is at the end of `data`).

Why these are real defects:

- Pre-fix baseline with the final 286-check test (`revc83-newtest-baseline.txt`,
  1,838 B, SHA256
  `1133bdcb95e105d31eec6883ba632afb3f06950a0e8603b42f8af2e8bf96c003`):
  **286 checks, 27 failures**.  The large mono/stereo cases report
  `large mono first decode=0`, `large stereo first decode=0`, `Tell=0` and
  all-zero/mismatch content; the stream backend treats that 0 as end of
  stream.  Duplicate-`fmt ` cases report `duplicate ADPCM fmt live allocs=3`
  (expected 2), `duplicate ADPCM fmt leaked live allocs=1` after `Close`, and
  `ADPCM->PCM live allocs=2` (expected 1: only the 64 KB stdio buffer).
- With the fix (`revc83-newtest-fixed.txt`, 54 B, SHA256
  `faa0133a8f9068ca18e562ea20332cb34a14086b6ee8469c30aa301a4c89db9a`):
  **286 checks, 0 failures**.

### 1.3 Rebuilt release (from `4bcf136e`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc83-build-release-final.log`: 1,210 B, SHA256
`ebe1bbb3990685149f4acb825755630c1b7de44ff5c86da420b54187aef0ee7d`.
The configure log shows `Building reVC GIT SHA1:
4bcf136e85871c779c892aa5e2a52400eaf20984`; the build recompiled
`audio/WiiAudioDecoder.o`, `wii-port/wii_game.o` and `extras/GitSHA1.o`,
relinked ELF and regenerated DOL.

- ELF `build-wii-release/src/reVC.elf`: **37,524,376 B**, MD5
  `C46D679534724FC2B0DD691837B1ECE8`, SHA256
  `9ddf1b0c5a5d4044b4c995f4278dddfc2a2aff4b5699438bd2e155193555e710`.
- DOL `build-wii-release/src/reVC.dol`: **5,454,032 B**, MD5
  `C5B6D4898B1514A73FA48880C5AB30F8`, SHA256
  `e5e681eb86be0775e6477ccae24b84065586f9897bcc95393062b47d82a05af3`.
- Against the REVC-82 release (37,523,736 B ELF / 5,453,840 B DOL): ELF
  **+640 B**, DOL **+192 B**, loadable **5,453,764 B** (**+216 B** vs
  5,453,548 B).
- Release gate `revc83-release-gate.txt`: 968 B, SHA256
  `0c56ac52003735a8b82526960fa17cb65ea4ed26eb1222989d229b95f2770c98`;
  stamp `'Dec 26 2026 03:58:41 UTC'`, git SHA
  `4bcf136e85871c779c892aa5e2a52400eaf20984`, raw loadable SHA256
  `a50431345f60d38689975239a714d8c839012e15248f4d211892c40162c76349`,
  normalized loadable SHA256
  `2ac591cf64c969080334a922aa95ce8055664f813bc4c5a06bad983b6723f1c8`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `WiiWavDecoder::Decode` IMA ADPCM capacity | Whole-block sizing `capacity / (m_samplesPerBlock * frameSize)` produced 0 for any block whose decoded PCM exceeds the 32 KB stream buffer (mono blockAlign >= 8196, stereo >= 8200 aligned); every call returned 0, treated as end of stream by `WiiAudioStream::FillBuffer`. | **Fixed** in `4bcf136e`: incremental per-call block/group/nibble state emits a large block across calls (including the 2-byte mono tail and 4-byte stereo tail), continues into the next block, and preserves exact reference PCM. |
| `WiiWavDecoder::Open` repeated `fmt ` | Every ADPCM `fmt ` chunk overwrote `m_adpcmBuffer` with `malloc` without freeing the earlier scratch; `Close` freed only the latest pointer. | **Fixed** in `4bcf136e`: `free(m_adpcmBuffer); m_adpcmBuffer = NULL;` at the start of every `fmt ` chunk. Duplicate-ADPCM and ADPCM-then-PCM WAVs now have exact live allocation counts and no double free. |
| `WiiWavDecoder::Tell` / `Seek` / `Close` | `Tell` reported whole blocks from the file position even when a block was only partly emitted; `Seek` and `Close` had no partial-block state to reset. | **Fixed** with the incremental state: `Tell` uses `(blocksRead - 1) * m_samplesPerBlock + m_imaFrame` for an active ADPCM block, `Seek` resets `m_imaFrame`, `Close` clears states/cursors; reopen and seek-from-partial-block tests pass. |
| `WiiWavDecoder::Decode` data boundary | With a trailing `JUNK` chunk after `data`, the decoder must stop at `chunkSize`-rounded `m_dataSize`, not treat trailing file bytes as another block. | **Fixed/pinned**: `consumed` advances per block and the data-end guard breaks; one large-capacity call returns exactly two blocks (8,136 bytes) and ignores the 2,048-byte trailing chunk. |
| `WiiWavDecoder` standard blocks / PCM / MPEG | Standard stereo 1024-byte blocks still decode byte-identically to the test reference across calls and blocks; PCM ADPCM->PCM header switch and decode work; existing RIFF/format/seek/cleanup checks unchanged. MPEG code is not changed. | Audited clean; pinned by regression checks in the same scenario. |
| `WiiAudioStream` / `WiiAudioStreaming` / `WiiSpeaker` / `sampman_wii` | REVC-80/81/82 code is unchanged by this unit. The stream's `FillBuffer` now receives data even when a single IMA block exceeds 32 KB; no stream state machine change required. | No new defect found in this unit's scope. |

### 2.1 Host test detail

`tests/wii_audio_test.cpp` already includes `WiiAudioStream.cpp` whole with
mocked ASND/decoder/speaker calls.  For REVC-83 it also includes
`src/audio/WiiAudioDecoder.cpp` whole (with a new minimal
`tests/audio_stub/mpg123.h` stub, the three decoder exported hooks renamed so
the stream test keeps its own fakes, and tracked `malloc`/`free`/`memalign`
wrappers).  New scenarios:

- `scenario_decoder_wav_ima_blocks`:
  - Mono IMA `blockAlign=8196` (16,385 frames / 32,770 bytes, 2 bytes over the
    buffer): `Decode(1)` returns 0 and leaves `Tell=0`; `Decode(32768)` returns
    32,768 bytes matching the independent reference decoder and `Tell=16384`;
    `Decode(32768)` returns the 2-byte last frame, `Tell=16385`, then EOS;
    `Seek(0)` from the partial block restarts byte-exactly; `Open` re-open from
    a partial block resets state; `Seek(100000)` clamps to end and decodes 0.
  - Stereo IMA `blockAlign=8200` with two blocks (8,193 frames each, 32,772
    bytes per block): first/second calls each return 32,768 bytes covering a
    split block and the next block; third returns the 8-byte tail; `Seek(8193)`
    lands on block 1 and decodes block 1 byte-exactly.  `Tell` checks at
    8,192 / 16,384 / 16,386 ms.
  - Standard stereo `blockAlign=1024` two-block WAV with a trailing `JUNK`
    chunk: repeated 4,096-byte calls accumulate exactly 8,136 bytes equal to
    the reference, EOS is clean, and one 8,192-byte single call returns exactly
    8,136 bytes (never the trailing chunk); `Tell` ends at 2,034 ms.
- `scenario_decoder_duplicate_fmt`: a WAV with two ADPCM `fmt ` chunks (512
  then 1024 blockAlign) decodes with the second format and is left with exactly
  2 live allocations (64 KB stdio buffer + second scratch), 3 total allocation
  calls, 0 leaked after destruction; an ADPCM-then-PCM `fmt ` WAV switches byte
  order/channels and holds only 1 live allocation (stdio buffer) with 2 total
  allocation calls; both report 0 double frees.  The tracked wrappers count
  every decoder `malloc`/`memalign`/`free` and detect freeing unknown pointers.

### 2.2 Audited-clean detail

- The independent reference decoder in the test (own 89-entry step table, own
  header/group maker) compares every output byte for all large and standard
  blocks; it does not share production state or helpers.
- `Decode` checks capacity before touching state and never writes more than
  `capacity / frameSize` frames on the fixed path; tests pass padded buffers so
  count/clamp mutants cannot corrupt the host heap.
- `m_dataSize` is already rounded to whole blocks at `Open`; per-block `fread`
  only runs while `consumed < m_dataSize`; trailing chunks are ignored.
- `Seek` resets the active block only after a successful `fseek`; `Close`
  resets states/cursors and frees both buffers; `Open` calls `Close` first, so
  failed opens and reopens leave no stale block state.
- Pre-existing decoder range checks (RIFF/WAVE, fmt constraints, channels 1/2,
  sample rate nonzero, block alignment, IMA formula, nibble/step clamps) are
  unchanged and still exercised by the existing and new tests.

### 2.3 Remaining low-risk observations not changed

- ASND callback/thread IRQ timing versus `StopVoice` on real Wii hardware was
  not exercised; host tests cover ordering.
- The length-cache writer does not add an fsync/atomic-rename step; a torn
  write is detected by the REVC-82 checksum/short reads on the next boot and
  repaired by rescanning.
- A malformed WAV with an invalid format after a valid ADPCM `fmt ` still
  fails `Open` (now without leaking the first scratch buffer) and rejects the
  stream; no partial audio is played.
- MPEG decode/seek/close code is untouched by this unit.

## 3. Host tests and mutation audit

### 3.1 Host results

Command (unchanged harness):

```
C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh
```

| Evidence | Size | SHA256 | Result |
|---|---:|---|---|
| `revc83-tests-before.txt` (25 files at baseline HEAD `5bce8fc6`) | 2,830 B | `0c21b8e6140acddaea3ea242d4d7e1247c3146efbf85c5aaa280505fb9a98403` | `count 25 failed 0` (same as REVC-82 final) |
| `revc83-tests-final.txt` (all 25 files with extended audio test) | 2,830 B | `5187abcc7ac9337430ab163e30179bd363f3e44a6cbe9b4ebfbb135a40eb39a3` | `count 25 failed 0`; `wii_audio_test`: 286 checks, 0 failures; `wii_audio_streaming_test`: 114 checks, 0 failures |
| `revc83-newtest-baseline.txt` (286-check test against pre-fix source) | 1,838 B | `1133bdcb95e105d31eec6883ba632afb3f06950a0e8603b42f8af2e8bf96c003` | `wii_audio: 286 checks, 27 failures - FAILED` |
| `revc83-newtest-fixed.txt` (286-check test against fix) | 54 B | `faa0133a8f9068ca18e562ea20332cb34a14086b6ee8469c30aa301a4c89db9a` | `wii_audio: 286 checks, 0 failures - all tests passed` |

The 24 other test files are untouched; the test harness file list is
unchanged (the new checks live in `tests/wii_audio_test.cpp`, with the new
`tests/audio_stub/mpg123.h`).

### 3.2 Mutation audit

`revc83-mutate.py` copies the extended test, `WiiAudioStream.cpp` and a
mutated `WiiAudioDecoder.cpp` into per-mutant scratch directories; each mutant
requires a fresh baseline compile/run with exit 0 and no failures before the
mutated source is compiled and run.  A kill requires a non-zero test exit with a
`FAIL` line.

**23 mutants, 23 killed, 0 survivors, 0 proven equivalents.**  Results
`revc83-mut-results.json`: 17,954 B, SHA256
`2b113dd8b9d972c48325bdea20e31cbbb515334bc05d9fbd478926c450843685`; log
`revc83-mut.log`: 5,853 B, SHA256
`1b25f0a94c5d52604d1a39ffe8766775981c593682891dc118f214ba2cf37db9`.

| Mutant | Semantic | Killed by |
|---|---|---|
| `W01_drop_duplicate_fmt_free` | remove free+null at `fmt ` start | duplicate ADPCM/ADPCM->PCM live-allocation checks |
| `W02_drop_duplicate_fmt_null` | free old scratch but leave dangling pointer | ADPCM->PCM double-free check |
| `W03_old_whole_block_max_frames` | restore `capacity / (samplesPerBlock * frameSize)` | large mono/stereo decode and standard-block loop |
| `W04_drop_tiny_capacity_guard` | treat zero maxFrames as 1 | 1-byte capacity and Tell checks |
| `W05_consumed_no_increment` | do not advance `consumed` after a block read | single-call two-block + trailing-chunk check |
| `W06_drop_data_end_guard` | disable the `consumed >= m_dataSize` break | trailing-chunk / repeated EOS checks |
| `W07_drop_header_frame_count` | do not count IMA frame 0 | large mono/stereo content and Tell checks |
| `W08_header_frame_marker_zero` | set `m_imaFrame=0` after loading block | all large-block decode checks |
| `W09_group_sample_start_one` | start nibble group cursor at 1 | reference PCM mismatch |
| `W10_group_pointer_no_header` | drop header offset from group pointer | reference PCM mismatch |
| `W11_group_pointer_wrong_stride` | use `m_imaGroup * 4` instead of `m_channels * 4` | stereo reference PCM mismatch |
| `W12_swap_nibble_order` | swap low/high nibble selection | reference PCM mismatch |
| `W13_ima_sign_inverted` | invert the IMA sign bit | reference PCM mismatch |
| `W14_drop_output_remaining_clamp` | remove the capacity clamp | first-decode byte counts and content |
| `W15_frames_add_eight` | add 8 frames per group even when partial | decode byte counts/content |
| `W16_frame_add_eight` | add 8 block frames even when partial | partial Tell/tail checks |
| `W17_group_sample_zero` | reset group cursor every group | reference PCM mismatch |
| `W18_group_no_advance` | do not increment `m_imaGroup` after a group | reference PCM mismatch |
| `W19_seek_no_frame_reset` | `Seek` no longer clears `m_imaFrame` | Seek-from-partial-block replay |
| `W20_close_no_frame_reset` | `Close` no longer clears `m_imaFrame` | reopen-from-partial-block check |
| `W21_tell_ignore_partial` | `Tell` always uses whole blocks | partial Tell checks |
| `W22_tell_wrong_block_index` | use `blocksRead` instead of `blocksRead - 1` | partial Tell checks |
| `W23_tell_ignore_frame` | omit `+ m_imaFrame` from Tell | partial Tell checks |

One candidate mutant (`packed` instead of `packed & 0x0F` for the even nibble)
was removed from the curated set after it passed: `decodeImaSample` consumes
only bits 0-3 (`adpcm & 4`, `& 3`, `& 8`), so masking the high nibble out of an
even-index packed byte is semantically a no-op.  It is not counted as a
survivor or equivalence in the table above; the sign-inverted decode mutant
covers the nibble math instead.

## 4. Release regression gates

All 13 gates ran on the clean rebuilt `4bcf136e` ELF
(`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`)
with the established hidden, muted Dolphin harness (`revc83-run.ps1`, identical
content to `revc82-run.ps1` including its 120 s post-close teardown grace) and
the same thirteen input pairs as REVC-77..82.  Every final run passed on its
first completed attempt: `killed=False exitCode=0`, 0 fault markers (`Invalid
read`, `Invalid write`, `VK_ERROR_DEVICE_LOST`, `PANIC`, `CoreTiming.*assert`,
`-nan`), `Shutdown complete` 1, the expected autotest quit and gameplay
outcome, and `WII init: DMAudio done` present in every log (confirming the
rebuilt audio stack initialises before gameplay).  The runner checked the
sandbox profile before each gate (no restore was needed), restored the shared
SD baseline through `revc73-restore-sd.py` after every normal Dolphin run and
verified it with `revc58-check-sd.py`.  No teardown stall, hang or gate retry
occurred.

The first batch ran the first nine gates (`hd` through `toyrace-driven`).  A
session rate limit cancelled the runner controller immediately after
`revc83-run-toyrace-driven.txt` was written and before the runner emitted its
final console record and post-run SD restore step.  `toyrace-driven` itself
had already completed cleanly (`killed=False exitCode=0`, 227.4 s, complete
1,841,474-byte log, 0 faults, `Shutdown complete` 1, expected rc-race outcome).
On resume the shared SD baseline was restored and verified first (exit 0,
expected hashes; `revc83-sd-resume-restore.txt`, `revc83-sd-resume-check.txt`)
before the remaining four gates (`danceoff`, `smuggling`, `cnr`, `copshift`)
were run.  `toyrace-driven` was not rerun, so each gate has exactly one
completed run and every gate passed on that run.  The interruption was a
session/controller cancellation, not a game or Dolphin fault.

### 4.1 Gate records

- `revc83-gates-console.log` (8,513 B, SHA256
  `2948b6022158a2b2129911f30e13445968d62209b49accec82e900f83690fc1b`)
  records the first batch: full runner/verify records for the eight gates
  `hd` through `toyrace`, plus the `toyrace-driven INPUT` line.  Its final
  `toyrace-driven` runner and SD lines were not written because the controller
  was cancelled at that point.
- `revc83-gates-console-rest.log` (4,402 B, SHA256
  `81916b6774c9e2f0529a4096186f32bc997a535ec84d028b2931a2bd2f099c45`)
  records the resumed batch: input `put`/size/SHA256, runner line
  (`killed=False exitCode=0`, elapsed, log path/bytes), the
  `input=... auto=... bytes=... lines=... sha256=... faults=0 shutdown=1`
  record, and the `SD_RESTORED_VERIFIED` record for all four gates.  Each
  record includes the restored/verified baseline hashes.
- `revc83-gates-summary-danceoff-smuggling-cnr-copshift.txt` (1,896 B, SHA256
  `0c6cc3d42c06a896e173676e6f94380aaa23dfe484f21be84dad1e188aed8f28`) is the
  machine-readable runner summary for the four resumed gates.  No combined
  summary file exists for the interrupted first batch; its console records,
  per-gate run files and extracted evidence are the record.
- `revc83-run-<gate>.txt` (13 files, 185-209 B each) hold the per-gate runner
  output, including `revc83-run-toyrace-driven.txt` from the completed
  first-batch run; sizes and hashes are in the evidence manifest.
- Full extracted `DMAudio done`/outcome lines, runner records, resume note and
  SD restore/verify records are in `revc83-gates-evidence.txt` (16,474 B,
  SHA256
  `d15c521d75142c49b8dd3c21516e7a59d24797bf1331a53aa1a5ee8fb297873b`).
- **Final verdict: all 13 gates passed on the clean `4bcf136e` ELF, each on
  its only completed run (nine before the controller cancellation, four on
  resume), with no teardown stall or retry.**

### 4.2 Gate outcomes (each gate's only run)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc83-gate-hd` | `revc64-input-script.txt` `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` / `revc64-autotest.txt` `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` | 240.3 s | 1,503,344 / 16,298 / `ed27244e598462c58dbf70ac5b24f2fd41c089449ff1b986e5496ea94ec8c372` | 150 s played, quitting; replay save-to-HD/load-from-HD path=sd:/apps/reVC/replay.rep; replay ended frames=474 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 at t=85016 / load valid=1 at t=95009 |
| `revc83-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 167.0 s | 1,328,599 / 14,278 / `ffa5fb00459b6ad72ec645610b7f26c26b33d430f5107cf0652beabd2dee0ade` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc83-gate-hideout4` | `revc67-input-script.txt` `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 176.2 s | 1,174,168 / 12,783 / `a2111ca3ab810f887f9c37cf8e0beb1dea1d76711bc2a727ecfb31994b9bdab0` | 120 s played, quitting; type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528; full branch stored=4 max=4 door=1 nearDoor=1 at t=30030; full message GA_21 at t=102035 |
| `revc83-gate-idx0` | `revc68-wider-idx0.txt` `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 113.3 s | 1,128,503 / 11,922 / `b043afe4105a8d35b93c92716b52f22911d5abf21bcc2685b210169859c20c0e` | 60 s played, quitting; type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18353; full message GA_21 stored=4 max=4 at t=39557 |
| `revc83-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 109.7 s | 993,456 / 10,631 / `7549cf501388f13d604181848e0f8ab5ff0a5ec28f94cae2fc9a44d432d4990b` | 60 s played, quitting; type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18799; full message GA_21 stored=4 max=4 at t=40003 |
| `revc83-gate-idx6` | `revc68-wider-idx6.txt` `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 110.0 s | 1,069,917 / 11,433 / `b5db6e8e640fe79a0e27f1e8269293b77317880bf32cb0cc14ab59698bc73f7b` | 60 s played, quitting; type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18450; full message GA_21 stored=4 max=4 at t=39654 |
| `revc83-gate-koth` | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 164.5 s | 1,700,070 / 18,362 / `0d5ea00399144b12d50e9913b3ff2f291d4525dc084f0a692f779176862d3439` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc83-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 243.9 s | 1,945,746 / 20,979 / `c6587b41cd07979f36b08b609de49b627caf492d86330ca7acfc801271fcd0cb` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc83-gate-toyrace-driven` | `revc71-rc-drive.txt` `f09261019d518741dd850e5a065be1add913d06bd7257b71b7a1d876d1a0fb3c` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 227.4 s | 1,841,474 / 20,027 / `fad1296075e6575e907946fb6d8ff26935358943c7123a72c12174bd9559d3f5` | 200 s played, quitting; rc race on; rc race to player 3, +$1000; rc race off (over) |
| `revc83-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 221.3 s | 1,182,944 / 12,826 / `df082bd4d1b533dec6d804c68b2ce6253808cec956cd4f23c7a306486a1ab0f1` | 140 s played, quitting; dance-off 65 hits; prompts jump=96 duck=99 nod=101; to player 1, +$1130; off (over) |
| `revc83-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc46-autotest-360.txt` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 378.2 s | 2,920,255 / 31,985 / `c3e422ae35760a17549b3ea23a060f26bd441d3821ee2a4a9dd79bb639494bf1` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; off (delivered); party wall is back |
| `revc83-gate-cnr` | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `revc46-autotest-100.txt` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | 114.0 s | 1,062,639 / 11,531 / `94f87d538e0af41c28d2c97d3884d68dce9663cf116a51f44ff3962ae231eeb3` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc83-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 214.5 s | 2,234,711 / 24,051 / `2ffddaf4cd9911a541799ac7150c5cc65a1ff70d7f5d18e760593afda2bdcb14` | 200 s played, quitting; cop shift on; case open; case lost (timeout); cop shift off (siren off); party wall is back; drive geo base=0.870 z=14.639 colz=-0.81,-0.81,-0.81,-0.81 nz=1.00,1.00,1.00,1.00 ratio=0.87,0.87,0.87,0.87 spring=0.45 line=0.80 t=176761 |

Total gate elapsed time: 2,480.3 s (first batch 1,552.3 s for nine gates;
resumed batch 928.0 s for four gates).  Every log had `faults=0 shutdown=1`
and both `WII autotest:` lines (the configured free-roam duration followed by
`<N> s played, quitting`).

## 5. SD restore, cleanup and not covered

SD `/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` were restored
through `revc73-restore-sd.py` after every normal Dolphin run and verified with
`revc58-check-sd.py`; the runner's `SD_RESTORED_VERIFIED` records are in the
console logs and `revc83-gates-evidence.txt`.  After the first-batch
controller cancellation (section 4), the shared SD baseline was restored and
verified on resume before any remaining gate ran (`revc83-sd-resume-restore.txt`
883 B, `revc83-sd-resume-check.txt` 169 B SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, both exit
0 with the expected hashes).  The final restore/verify is
`revc83-sd-verify.txt` (1,052 B, SHA256
`547a98c29cd8332ad3150370a8c79a6fe12ddac65f8d83095c01f57e250c1d7e`; it also
captures the restore script's Python `pkg_resources` deprecation warning), with
the same baseline hashes as REVC-80..82:

```text
verify /APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
verify /APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process for this unit remained on `dolphin-profile-revc27`
(own-process check returned 0; only other lanes' Dolphin processes may be
present).  The compact backup `revc83-profile-config-backup.zip` (11,176 B,
SHA256
`89876b5a3c9baae113a31672dbf4e8084d3ad03a78dfbafe49dddf39d756e9a3`) was made
before the first run and used by the gate runner to check/restore the profile
before each gate; no profile restore event was needed.  The profile `Config/`
and `Wii/` directories were left in place with the gate settings intact
(`Dolphin.ini` SD path/card/SI1/WiimoteEnableSpeaker, `Logger.ini`
WriteToFile, `WiimoteNew.ini` Nunchuk; Dolphin's runtime state files such as
`Config/Qt.ini`, `Config/TimePlayed.ini` and
`Wii/shared2/wc24/nwc24dl.bin` were naturally updated and left as-is).
After extracting `revc83-log-manifest.txt` (1,628 B, SHA256
`19e5bf2120c7b8543d9485f0e83acbf00bc11a3d6d986849b34f2d97f7ef8092`; 14
profile logs, 22,320,537 B) and `revc83-gates-evidence.txt`, all 13
`dolphin-revc56-revc83-gate-*.log` files (20,085,826 B) plus `dolphin.log`
(2,234,711 B, 24,051 lines, SHA256
`2ffddaf4cd9911a541799ac7150c5cc65a1ff70d7f5d18e760593afda2bdcb14`, a copy of
the last gate run `copshift`) were removed from the profile `Logs` directory,
which is now empty.

Temp/opencode scratch removed: `revc83-mut/` (119 files, 17,204,657 B, the
mutation build scratch: fresh baseline plus 23 mutant case directories
`m01..m23`; no odd/NUL-named files were present), `revc83-baseline/` (4 files,
409,747 B, the pre-fix baseline build with `bin/baseline.exe` and old-source
copies) and `revc83-probe.exe` (319,341 B, the initial direct probe build) -
124 files, 17,933,745 B total.  `D:\PortalData\temp` had no `revc83*` entries
(0).  The cleanup record is `revc83-cleanup.txt` (3,876 B, SHA256
`1d25e9715ee8574c1aee66562d10df7d7cf1c25936e61314545b229b6b9c1f7f`).  The
compact evidence set is listed in `revc83-evidence-manifest.txt` (37 files,
3,506 B, SHA256
`fea95ea390bb1fc6d714e7dba03aeff6655376ede5fe5d03cead6de152bae68c`); it
retains the profile config/Wii backup zip, and the rebuilt `Config/` + `Wii/`
directories were left in place so the profile works for later units.  The
pre-existing untracked `build-log.txt` and `build-wii-release/` in the repo
were not touched or staged.

Not covered: real Wii hardware and audible output (Dolphin is hidden and
muted, so no audible or wall-clock audio-render claim is made; real Wiimote
speaker output is also blocked).  The 13 gameplay gates exercise audio-stack
initialisation and the streaming service, but none deliberately loads a WAV
with an IMA ADPCM block larger than 32 KB or a duplicate-`fmt ` header, so
incremental large-block decode, partial-block `Tell`/`Seek`/`Close` and
duplicate-`fmt ` scratch cleanup are proved by the 286-check host test, its
pre-fix baseline (27 failures) and the 23 killed mutants rather than by a
gameplay gate; no new WAV fixture was added to the gate inputs.  Malformed
WAV/ADPCM input acceptance and trailing-chunk handling are host-test only;
MPEG decode/seek/close code is unchanged and not newly exercised; ASND
callback/thread IRQ timing versus `StopVoice` on real hardware and the
REVC-82 length-cache fsync/atomic-rename observation remain not covered.
Non-Wii audio backends and save/replay content validation beyond the gates
are also not covered.
