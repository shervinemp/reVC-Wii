# REVC-80: Wii audio stack audit, stream loop/pause/routing fixes, host tests and release gates

Scope: a dedicated audit of reVC's Wii audio stack after the REVC-75..79
vehicle/hideout state sweep and the November loop-restart change
(`25699081`).  The audited sources are `src/audio/WiiAudioStream.cpp/.h`,
`WiiAudioDecoder.cpp/.h`, `WiiAudioStreaming.cpp/.h`, `WiiSfxCache.cpp/.h`,
`sampman_wii.cpp`, and their `AudioManager.cpp` / `MusicManager.cpp` /
`AudioLogic.cpp` callers, against the conventions in `docs/WII-SPEAKER.md`.
The audit covered stream buffer lifetimes and wraparound, decoder bounds and
malformed/truncated/zero-length inputs, loop/restart/seek state, pause and
routing, voice allocation/steal/free, sample-cache bounds and eviction,
pan/volume/rate arithmetic, ASND callback/ISR lifetime ordering, suspend/
resume and shutdown cleanup.

**Result: four real stream-state defects found and fixed.**  `SetLoop(true)`
on a finished stream did not resume it (and on a still-playing tail tried to
restart the active voice, cutting the tail short); pausing a preloaded line
before `StartPrepared` was discarded, so mission speech started audibly and
armed the Wiimote speaker while the game was paused; a failed `ASND_SetVoice`
in `StartPrepared` leaked the remote-call route and Wiimote speaker call; and
`FillBuffer` did not retry `Seek(0)` when a truncated tail shorter than one
frame trimmed to zero, stopping a looping stream permanently.  All four are
fixed in commit `58416a58a635208a64702ccc72a303dfb2215b48` on `coop-debug`.
The decoder, sample-cache, SFX voice/callback and streaming-cache paths were
audited and found free of hard bounds/lifecycle defects; four low-risk
malformed-input/edge observations are recorded in section 2.5 without a
shipped-path fix.  All 24 host test files pass (`count 24 failed 0`); the new
`wii_audio_test` has 203 checks and 0 failures, while the same test against
the pre-fix `WiiAudioStream.cpp` fails 31 checks.  Mutation audit has 31
entries: fresh baseline passed and 31/31 mutants killed, 0 survivors and 0
equivalents.  The release was rebuilt from the fix commit and all 13 release
gates reached their expected outcomes on the clean ELF (section 4): 11 passed
on the first pass, and cnr/copshift passed after the sandbox profile's
SD/logging configuration was restored following an external reset of the
profile directory (section 4.1).  A bounded audio-route fixture (speaker
state machine and in-car stream path) ran cleanly on the same ELF (section
5).  SD was restored/verified after Dolphin, and this unit's logs/temp files
were removed after extracting compact evidence (section 6).

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `e990f8c1` (`docs: record REVC-79 timed-fuse fix, sweep,
  release gates and cleanup (REVC-79)`).  The only untracked entries were the
  pre-existing `build-log.txt` and `build-wii-release/`; neither was staged,
  reverted or deleted.
- Previous release was built from REVC-79 fix commit `f5440b4e`.

### 1.2 Fix commit

`58416a58a635208a64702ccc72a303dfb2215b48` (on `coop-debug`, parent
`e990f8c1`):

```
fix: restore audio stream loop/pause/routing state transitions (REVC-80)
```

`git show --numstat`:

```
42   20  src/audio/WiiAudioStream.cpp
53   0   tests/audio_stub/asndlib.h
17   0   tests/audio_stub/gccore.h
6    0   tests/audio_stub/wii-port/WiiLog.h
13   0   tests/audio_stub/wii-port/WiiSpeaker.h
6    0   tests/audio_stub/wii-port/WiiTrace.h
1092 0   tests/wii_audio_test.cpp
7 files changed, 1229 insertions(+), 20 deletions(-)
```

The host test includes `src/audio/WiiAudioStream.cpp` whole and mocks only
the libogc ASND surface, the decoder factory and the `WiiSpeaker` calls.  The
host harness `revc67-tests.sh` gained the include paths for the new
`tests/audio_stub/` headers; the other 23 test files are untouched.

### 1.3 Rebuilt release (from `58416a58`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc80-build-release-final.log`: 1,209 B, SHA256
`5dacde41943e5e500381e800229c3be44d98c3aa8a4f748f0c3b93a35943b78a`.

- ELF `build-wii-release/src/reVC.elf`: **37,522,132 B**, MD5
  `637EE8C961D94C035E21FC7F66C61FAA`, SHA256
  `35c6e75b34dbb143c93b3381d44df69eeb54f02f8cc48edb277c421d22cec2bf`.
- DOL `build-wii-release/src/reVC.dol`: **5,453,648 B**, MD5
  `187566E8BFDEF92DE405C06A43631DAC`, SHA256
  `9c99e2de1973f77b328f66ea9d316ebf7a724bfdb633a31c0341db5c583566bb`.
- Against the REVC-79 release (37,521,904 B ELF / 5,453,520 B DOL): ELF
  **+228 B**, DOL **+128 B**, loadable **+96 B** (5,453,348 vs 5,453,252).
- Release gate `revc80-release-gate.txt`: 968 B, SHA256
  `ae0d171a8fc10f155bb8a5306725726c96229a94677a6aa0d02a4fef134d1e12`;
  stamp `'Dec 25 2026 22:15:15 UTC'`, git SHA
  `58416a58a635208a64702ccc72a303dfb2215b48`, raw loadable SHA256
  `9d12efba3caf3b6769fb408bd0052473e7553483220d889c116028fe8b25d34c`,
  normalized loadable SHA256
  `f27920424ce96beef799e0d3d57e6a8a272fe32cfbf7d46036b3692f009d68bd`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `WiiAudioStream::SetLoop` / restart / position | Restart required `m_playing`, but `Service()` clears `m_playing` when the decoder and last buffer finish, so enabling loop on a finished stream left it silent.  Enabling loop while the decoder was at EOF but the final voice buffers were still playing called `BeginVoice()` from `SetLoop`; the next queue buffer was usually `FREE`, so it returned false and set `m_playing=false`, cutting the tail short, or restarted an active voice.  A finished restart also retained old `m_timerOffset`/`m_startPosition`, reporting a stale position. | **Fixed** in `58416a58`: `SetLoop` only clears the EOF/finish flags and, if the stream had actually started (`m_queuedBuffers != 0`) and finished (`!m_playing`), resumes with timer/start position reset; it never calls `BeginVoice()` from `SetLoop`, so `Service()` refills from `Seek(0)` and appends behind a live tail. |
| `WiiAudioStream::Pause` before `StartPrepared` | `Pause` returned immediately when `!m_playing`.  `AudioLogic.cpp` mission-audio path calls `PauseStream(TRUE, slot+1)` before `StartPreloadedStreamedFile(slot+1)` while paused; `StartPrepared` then cleared `m_paused`, started the voice and armed the remote call, so a phone line played for at least a frame while paused and fed the Wiimote speaker. | **Fixed** in `58416a58`: `Pause` records `m_paused` for a non-playing stream; `StartPrepared` captures it, skips remote routing and starts the voice paused with `ASND_PauseVoice(...,1)`; `Pause(false)` resumes it, and cancelled pause-before-start clears normally. |
| `WiiAudioStream::StartPrepared` failed start | `WiiSpeakerBeginCall` ran before `BeginVoice`.  If `ASND_SetVoice` failed, `m_playing` was cleared but `m_routed` stayed true and the speaker call stayed active; `StartPreloaded` does not `Close()` on failure, so the line remained busy for the next call, and a later `Close()` could end the call a second time. | **Fixed** in `58416a58`: on `BeginVoice` failure while routed, `WiiSpeakerEndCall()` runs and `m_routed` is cleared before returning false. |
| `WiiAudioStream::FillBuffer` truncated tail | The loop `Seek(0)` only ran when raw `Decode` returned 0, before trimming a partial frame.  A malformed/truncated tail of 1..3 bytes (stereo 16-bit) trimmed to 0 and ended the stream permanently instead of wrapping; a retry decode also needed the same frame trim. | **Fixed** in `58416a58`: both the initial decode and the loop-retry decode are trimmed to whole frames before the zero test/retry decision. |
| `WiiAudioDecoder.cpp` MPEG / WAV | MPEG: handle/IO-buffer FILE close ordering is safe (`closeMpegInput` nulls `input->file` before the fallback `fclose`), format/rate/channel checks reject bad headers, seek offset cast is guarded, read errors/EOF return 0.  WAV: RIFF/WAVE and chunk-size checks, channels 1/2/rate/block-size validation, PCM data rounded to whole blocks, IMA ADPCM header/nibble bounds (step index clamped 0..88, sample clamped to int16), block alignment and data-size checks; truncated blocks stop cleanly and zero-length data is rejected. | Audited clean; no shipped-path bounds defect found.  Low-risk observations in 2.5. |
| `WiiAudioStream` ring buffers / zero-length / voice lifecycle | `BufferCount=6` FIFO fill/queue indices, reclaim via `ASND_TestPointer`, 32 KB aligned buffers, flush size rounded up within capacity, double-buffer queueing, zero-length stream fails `Prepare` cleanly, `Close`/`Shutdown` stop the voice, delete the decoder, reset buffers and free all allocations; `TapBuffer` 512-sample slice holds 256 frames × 2 channels; `Scaled` and volume clamps fit uint32. | Audited clean and pinned by the new host test (including underrun restart and position clamp/wrap). |
| `WiiAudioStreaming` / length cache | Stream/track bounds checks, MP3-player track rejection, volume/pan/fade math ranges (≤255×127×127 before shift, pan 0..127 clamped to `MAX_VOLUME=127`) fit uint32, cache magic/version/count validated before reading lengths, shutdown terminates mpg123 and shuts down streams, preloads close on failure. | Audited clean; no hard defect found.  Cache values are not checksummed (only durations drive radio pos/loop) and preload loop-flag persistence is noted in 2.5. |
| `WiiSfxCache` | Budget aligned to 32, `Acquire` rejects required > budget before `m_budget - required`, pins block eviction, LRU ignores pinned/empty entries, failed reads free temporary allocation, `Evict` subtracts allocation and zeroes the entry, `Shutdown` frees every entry.  In-game cache keys are fixed sample IDs with fixed descriptor sizes. | Audited clean; no leak/bounds defect found. |
| `sampman_wii.cpp` SFX voices/loops/ISR | Bank descriptor and RAW range validation, ped-comment chunked load bounded by `PED_BLOCKSIZE` and bank offsets, mission buffer `ensureBuffer`/range checks, voice owner/cached-sample acquire/release pairs, steal/free clears owner and channel voice, loop callback validates voice range/owner/loop data, loop points clamped and even-aligned, volume/pan math ranges fit uint32, `ReleaseDigitalHandle`/`Reacquire` pause/resume ASND, `Terminate` stops streams and SFX voices before `ASND_End`, releases cache pins before cache shutdown and frees ped/mission buffers.  Loop storage is only freed in `releaseVoiceBuffers` after voices stop, and `clearVoiceOwner` stops the voice before clearing owner/releasing data. | Audited clean; no hard ISR/lifetime defect found. |
| `AudioManager`/`MusicManager`/`AudioLogic` callers | Mission streams are `slot+1` (1..2 within `MAX_STREAMS=3`); music/frontend/announcement set the loop flag before `StartStreamedFile`; phone call routing is scoped to `SFX_MISSION_MOB_*`; pause path is the trigger for the pause-before-start fix. | Audited; no additional caller defect found.  See 2.5 for preload loop flag note. |

### 2.1 SetLoop restart/mid-tail detail

Pre-fix host baseline (`revc80-tests-old-baseline.txt`): 31 failures,
including `SetLoop(true) did not resume finished stream`, `SetLoop mid-tail
stopped stream`, `looped buffer was not appended` and stale/restarted
positions.  Post-fix: finished non-loop stream resumes from byte 0 on
`SetLoop(true)` and loops through the normal `FillBuffer` path; enabling loop
while the tail is playing keeps `m_playing`, `m_timerOffset` and
`m_startPosition` and appends the refilled buffer behind the live voice;
prepared-but-never-started short streams do not auto-start; re-enabling loop
on a stream whose wrap seek failed does not retry silently.

### 2.2 Pause-before-start detail

The mission-audio path in `AudioLogic.cpp` (`PauseStream(TRUE, slot + 1)`
immediately before `StartPreloadedStreamedFile(slot + 1)`) is the concrete
caller.  Pre-fix baseline failed paused-start assertions (`ASND pause calls=0`,
`paused line armed remote call begin=1`, `feeds=8`, `position=100`).
Post-fix a paused line starts `m_playing=true` with the voice paused,
`m_routed=false` and zero remote calls/feeds; `Pause(false)` clears the
pause and continues; pausing then resuming before start does not leave a
stale pause.

### 2.3 Failed-start routing detail

Pre-fix baseline failed `EndCall calls after failed start=0`, `speaker call
still active after failed start`; the route-clear mutant also fails `Close
ended an already-ended call again=2`.  Post-fix failure calls `EndCall` once,
clears `m_routed`, and a subsequent `Close()` does not end the call again.

### 2.4 Truncated-tail detail

A decoder returning a 1-byte tail with stereo 16-bit frames previously
trimmed to zero without a loop retry (`truncated tail prevented loop refill
add=1`); post-fix it seeks to 0, decodes 4096 bytes and appends from byte 0.
A 1-byte stream with loop enabled is still rejected by `Prepare` (not
prepared/playing).

### 2.5 Low-risk observations not changed

- A malformed WAV containing more than one `fmt ` chunk with ADPCM encoding
  overwrites `m_adpcmBuffer` without freeing the previous scratch allocation
  (freed at `Close` only); shipped WAVs have one `fmt ` chunk.
- `WiiAudioStreaming::Preload` applies the last `m_loops[stream]` value; the
  cutscene preload path does not call `SetStreamedFileLoopFlag(FALSE)`, so a
  cutscene track preloaded after a looping radio stream on stream 0 inherits
  `loop=true`.  Cutscene music is explicitly stopped at cutscene end; no
  source change was made outside this unit's fixed release.
- An IMA ADPCM WAV block larger than the 32 KB stream buffer cannot be decoded
  by the block-per-call decoder (returns 0, treated as end); standard WAV
  blocks fit and no bounds overrun occurs.
- The audio length cache has magic/version/count validation but no checksum;
  a torn cache can leave a valid prefix of lengths (used for radio
  position/length only).

## 3. Host tests and mutation audit

Host command:

```
C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh
```

- Final `revc80-tests-final.txt`: **2,730 B**, SHA256
  `7becbbd4445595ff9bebc616b545971d4a63a6e58135ec9723db5f0d46cbb79e`;
  exit 0, `count 24 failed 0`; `wii_audio_test` exit 0 with `wii_audio:
  203 checks, 0 failures - all tests passed`.
- Pre-fix baseline `revc80-tests-old-baseline.txt` (same test compiled
  against `HEAD:src/audio/WiiAudioStream.cpp`): 2,198 B, SHA256
  `35212f3412e9cb7c0dbcaf7d9f87e943131a3bcf359a7c9e94d7d459c3c6f58e`,
  exit 1, `wii_audio: 203 checks, 31 failures - FAILED`.

New `tests/wii_audio_test.cpp` scenarios: open/prepare/start/close buffer
order and decoder cleanup; finished loop restart, disable and re-enable;
mid-tail loop toggle preserving voice/position; prepared-only short stream
not auto-started; truncated tail and zero-length handling; pause-before-start
(including remote-call suppression and cancel); failed-start route cleanup;
remote-call routing PCM byte swap, TV percent scaling and unroute on loss;
underrun restart and clamped/wrapped position; seeked loop restart position
reset; failed-wrap no retry; prepare/open failure cleanup.

Mutation audit `revc80-mutate.py` (fresh baseline compile+run before every
mutant, 4 workers; mutated `WiiAudioStream.cpp` copies under
`D:\PortalData\temp\revc80-mut`, removed in the section 6 cleanup):

- **31 mutants: 31 killed, 0 survivors, 0 proven equivalents.**  9
  `StartPrepared` pause/route mutants, 4 `Pause` pending-state mutants, 12
  `SetLoop` mutants and 6 `FillBuffer` frame-trim/retry mutants.
- Results `revc80-mut-results.json`: 17,938 B, SHA256
  `b6bb92a7efdebc300f1289c097ac98f6537a9ce6360d79f97c819f55d28c9d47`;
  log `revc80-mut.log`: 6,432 B, SHA256
  `86ac52de310b70d4457e232016313585214fe17c4a3e674f9321ee292fb70636`.

## 4. Release regression gates

All 13 gates ran on the clean rebuilt `58416a58` ELF
(`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`)
with `revc80-run-gates.py` and the same thirteen input pairs as
REVC-77/78/79.  Every passing run on this ELF had `killed=False exitCode=0`,
0 fault markers (`Invalid read`, `Invalid write`, `VK_ERROR_DEVICE_LOST`,
`PANIC`, `CoreTiming.*assert`, `-nan`), one `Shutdown complete`, and the
expected autotest quit and gameplay outcome.

### 4.1 First pass, profile reset and passing runs

- The first pass (`revc80-gates-console.log`, 9,478 B, SHA256
  `12da141df73a396a373cc539cee2ebd3041311caa8b7db4056720e623c69a884`)
  ran 11 gates cleanly: `hd`, `garage`, `hideout4`, `idx0`, `idx3`, `idx6`,
  `koth`, `toyrace`, `toyrace-driven`, `danceoff` and `smuggling`.
- At 22:53:23, while the first-pass runner was being stopped at its harness
  timeout (after `smuggling` had finished), the sandbox profile directory
  `dolphin-profile-revc27` was reset by an external cleanup: the profile's
  `Config`/`Wii` files and the ten earlier gate logs (`hd`..`danceoff`) were
  deleted; only `smuggling`'s log survived.  From then until the profile was
  rebuilt, the `cnr`/`copshift` launches sat in Dolphin's hidden
  first-run/no-SD state with empty logs (`cnr` attempts stopped at 600 s and
  1800 s with 0-byte logs; they are not gate results).  No source file or
  release binary changed.
- The sandbox profile configuration was rebuilt: `Dolphin.ini` `[General]
  WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, `[Core] WiiSDCard=True`,
  `WiiSDCardEnableFolderSync=False`, `SIDevice1..3=6`, `[Analytics]
  PermissionAsked=True`; `Logger.ini` categories enabled with
  `WriteToFile=True` and `Verbosity=5`; `WiimoteNew.ini` `[Wiimote1]
  Source=1`, `Extension=Nunchuk`.  After that the hidden muted runs booted,
  logged and exited normally again.
- `cnr` and `copshift` then passed cleanly on the same ELF
  (`revc80-gates-console-rest.log`, 1,791 B, SHA256
  `bf554a5c1526d60f5148ca9d5c47fa9bdd29fa9131a8e168d5464b193535d64b`;
  summary `revc80-gates-summary-cnr-copshift.txt`, 937 B, SHA256
  `519a3cb321dfd1774338f98538cf991dcaf472f5f9f7b0ab664ab2b72530546a`).
- The ten gates whose logs had been deleted were rerun on the same ELF so
  that a retained log and gameplay outcome line exist for every gate
  (`revc80-gates-console-rerun10.log`, 6,791 B, SHA256
  `56e29d96450e81bd1a51af5498d465e8f7064abf6acf9bddb340ee31e1a8972b`;
  summary `revc80-gates-summary-hd-garage-hideout4-idx0-idx3-idx6-koth-toytrace-toytrace-driven-danceoff.txt`,
  3,658 B, SHA256
  `df11e5dbf6a32bc3c9d772446d69176c8c1068b4b880a362950cd42631f74c32`;
  and `revc80-gates-console-rerun3.log`, 2,653 B, SHA256
  `ea899dbd0e2d0812ba046cb54fc629d163cb7738634b99003528a727551eab30`,
  summary `revc80-gates-summary-idx6-toyrace-toyrace-driven.txt`, 1,402 B,
  SHA256 `d5490066071e2bc98c9fcc736b46b15cb0a363c3080bfc298246924f14ae0f2b`,
  for the `idx6` repeat plus `toyrace` and `toyrace-driven`).  The
  first-pass runner records (input hashes, elapsed, log hash/bytes/lines,
  faults, shutdown, exit) remain in `revc80-gates-console.log` and are
  tabulated in Table B; Table A is the retained-log passing run used for
  evidence in `revc80-gates-evidence.txt` (18,083 B, SHA256
  `301d81882d1f138e9ab3bfc404d88d882166e80a726dbb9cb1e3a25048246611`).
- One second-pass `idx6` attempt hung in Dolphin process teardown: the game
  reached `WII autotest: 60 s played, quitting`, `WII game boot: exiting`
  and `ES: Close` with 0 faults, then Dolphin stayed in `Core::Stop` after
  `Stop CPU` and was stopped by hand at 604.1 s (log 1,063,424 B, SHA256
  `5e54320c1abe2ad69ab3f6d040c251a282e34516b6d0a39d2bc11b364d8efb06`,
  `shutdown=0`).  This is a host Dolphin teardown hang, not a game fault;
  the gate's first-pass run and its `idx6` repeat both exited cleanly
  (`exitCode=0`, 0 faults, `Shutdown complete` 1).  No source change was
  made for it.
- **Final verdict: all 13 gates passed on the clean `58416a58` ELF.**  11
  passed on the first pass; `cnr` and `copshift` passed after the profile
  rebuild; every gate has a retained clean passing log (the ten reruns plus
  the `idx6` repeat, with `smuggling`, `cnr` and `copshift` from their
  passing runs).

### 4.2 Table A: passing retained-log run for each gate

| Gate run | Inputs (script SHA256 / autotest SHA256) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc80-gate-hd` | `revc64-input-script.txt` `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` / `revc64-autotest.txt` `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` | 258 s | 1,494,286 / 16,224 / `200ac16bcdda5accfaf63ae52c2caf19d128d782fe2710b772bb976d8bfe0603` | 150 s played, quitting; replay: save-to-HD attempt path=sd:/apps/reVC/replay.rep; replay: load-from-HD attempt path=sd:/apps/reVC/replay.rep; replay: ended frames=474 player_peds=4 partner_peds=3; [SAVEDEBUG] GenericSave OK totalSize=201728; WII input: step 19 save quicksave ok=1 at t=85016; WII input: step 20 load quicksave valid=1 at t=95009 |
| `revc80-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 151.1 s | 1,324,707 / 14,247 / `84d84aa34d8f5073587e9703b97df1c73100b3799bb44f8c94d405ecd961b0c2` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc80-gate-hideout4` | `revc67-input-script.txt` `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 202.7 s | 1,178,787 / 12,845 / `504f75c5294fedb3f4df64d856dfc712a53a23674a43be99b5a27f346cbcf74e` | 120 s played, quitting; garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528; garage type=16 full branch stored=4 max=4 door=1 nearDoor=1 at t=30030; garage type=16 full message GA_21 stored=4 max=4 door=1 nearDoor=1 at t=102035 |
| `revc80-gate-idx0` | `revc68-wider-idx0.txt` `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 77.4 s | 1,090,442 / 11,618 / `bab1db103ae4daea99957d9f5e1d4b674f48023cde93915ac14300fccd61811d` | 60 s played, quitting; garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18354; garage type=17 full message GA_21 stored=4 max=4 door=1 nearDoor=1 at t=39558 |
| `revc80-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 79.8 s | 994,685 / 10,650 / `ad584f8d23f00e7bf83ecd96811c62ef04cf5b7de9e3d15f966c7f1d48ce3073` | 60 s played, quitting; garage type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18799; garage type=18 full message GA_21 stored=4 max=4 door=1 nearDoor=1 at t=40003 |
| `revc80-gate-idx6` | `revc68-wider-idx6.txt` `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 100.6 s | 1,087,367 / 11,575 / `2ea3762883e231b981c9a947898b52bcc101eb7657b0df57f5d33053c79697fc` | 60 s played, quitting; garage type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18451; garage type=25 full message GA_21 stored=4 max=4 door=1 nearDoor=1 at t=39655 |
| `revc80-gate-koth` | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 185.8 s | 1,715,573 / 18,486 / `41ef645cd4ecc367107c6256dffd1803ac5fa2271de6eddc364dca0105edd47d` | 140 s played, quitting; king of the hill on at -1524 -1135; king of the hill to player 1, +$1000 (89990 ms held); king of the hill off (over) |
| `revc80-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 231.3 s | 1,914,578 / 20,775 / `cc883771089dd637b619ca38400c51eb0e4208de705e8d5a540bf8fb79b33538` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc80-gate-toyrace-driven` | `revc71-rc-drive.txt` `f09261019d518741dd850e5a065be1add913d06bd7257b71b7a1d876d1a0fb3c` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 225.8 s | 1,850,538 / 20,143 / `0b08ebbbfe51c17d679e3883f69c24f63a4a75cdf5f2bf43ce7bb8e3b222f29c` | 200 s played, quitting; rc race on; rc race to player 3, +$1000; rc race off (over) |
| `revc80-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 178.9 s | 1,174,974 / 12,781 / `eb46d5fee219086bb8a8f31b91fd560a6480d6ad7c09e773cc9aeca83897355d` | 140 s played, quitting; dance-off, 65 hits; dance-off prompts jump=96 duck=99 nod=101; dance-off to player 1, +$1130; dance-off off (over) |
| `revc80-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc46-autotest-360.txt` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 210.4 s | 3,034,591 / 33,089 / `cba3cd85e755a5792ce39899614290f5537c6a66fb0325195d775f05a70e5bb9` | 360 s played, quitting; smuggling run on; drop 1, 4 crates; drop 2, 4 crates; drop 3, 4 crates; smuggling run off (delivered); the party wall is back |
| `revc80-gate-cnr` | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `revc46-autotest-100.txt` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | 137.7 s | 1,071,921 / 11,604 / `b0a931db97b56519c4653934d5660792972395c21d75d0ef7ca68e2eefbcafec` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc80-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 265.2 s | 2,301,276 / 24,720 / `bbcee8cb0afba15997fadfcd6be881a9cdfc7a3883bc7d93cce10787b0b7ad69` | 200 s played, quitting; cop shift on; case open; case lost (leash); cop shift off (siren off); the party wall is back; WII drive geo: base=0.870 z=14.635 colz=-0.81,-0.81,-0.81,-0.81 nz=1.00,1.00,1.00,1.00 ratio=0.86,0.86,0.86,0.86 spring=0.45 line=0.80 t=176796 |

### 4.3 Table B: first-pass (hd..smuggling) and cnr/copshift runner records

| Gate run | Elapsed | Log bytes / lines / SHA256 (first-pass record; logs hd..danceoff not retained) | Verdict |
|---|---:|---|---|
| `revc80-gate-hd` | 393.3 s | 1,522,473 / 16,467 / `d0140fa8cbf14bb1fa1db5df60e3cc97e34171529f1f20a8844fe13df90fa445` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-garage` | 231.7 s | 1,362,627 / 14,597 / `94df4809bb70c9e457084c25361fa48462d46e113572fe93487376212c4d968f` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-hideout4` | 188.9 s | 1,211,134 / 13,140 / `f163ef92584a606fe6e8fd87ff56f52f5fde86198fff89be02e090238ccae16d` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-idx0` | 142.6 s | 1,131,563 / 11,994 / `de7d6e858ee184f71da69756bd8252750a1bffe52bffb07215c60edb357d7f5e` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-idx3` | 127.2 s | 1,032,945 / 11,002 / `72300dda586d81ade4a00d24e1c6845fc8190be11c91a3b4ac3300067ebb3c39` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-idx6` | 112.2 s | 1,099,197 / 11,709 / `674204447c222f264c2679fbfa0921166eb98b519468a605e8860b9e91112850` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-koth` | 151.8 s | 1,732,140 / 18,665 / `ce8d96ce4053c77fbe5c3cf0d029690054acebaf3a2a6d6eddbd3298631fd229` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-toyrace` | 207.1 s | 1,944,080 / 21,053 / `3af441d66d6b5e3fd431ee150ef3bedb7c02b21d0cfc68a26c8ef1e98f2ab4c4` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-toyrace-driven` | 191.9 s | 1,933,726 / 20,919 / `3e459031f10efc7c292f18ad6fd07f48ad977e03d6b2150e4bdb7347f6366179` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-danceoff` | 96.9 s | 1,185,004 / 12,910 / `51243d4d2834de47ba6dfccccd228198453a0d70389c8d2e3ce7b7a1f3af4252` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-smuggling` | 210.4 s | 3,034,591 / 33,089 / `cba3cd85e755a5792ce39899614290f5537c6a66fb0325195d775f05a70e5bb9` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-cnr` | 137.7 s | 1,071,921 / 11,604 / `b0a931db97b56519c4653934d5660792972395c21d75d0ef7ca68e2eefbcafec` | exitCode=0, faults=0, shutdown=1 |
| `revc80-gate-copshift` | 265.2 s | 2,301,276 / 24,720 / `bbcee8cb0afba15997fadfcd6be881a9cdfc7a3883bc7d93cce10787b0b7ad69` | exitCode=0, faults=0, shutdown=1 |

## 5. Bounded audio-stack runtime evidence

Release builds use `CREATE_LOG=1` (`src/wii-port/WiiTrace.h`), so `wiiLog()`
and `WII_AUDIO_TRACE_LOG` (`[WII][AUDIO]...`) are compiled out of the release
ELF; the four fixed stream-state transitions are verified by
`tests/wii_audio_test.cpp` (203 checks) and the 31/31-killed mutation audit,
not by release-build traces.  `WiiTraceReport` lines are mirrored to Dolphin's
OSReport log and are visible.

A bounded one-player fixture (`revc80-audio-fixture.txt`, 1,088 B, SHA256
`b078c1a4084282e9be1225d467425ccb65b8bceaa121c2a5a068fdf8e9fad285`;
`revc80-autotest30.txt` `1 030`, 5 B, SHA256
`994b1655e9b3bf3384e05250276a0a967d8ed879cbee31db58da5995cb4b05b6`) ran on
the same clean `58416a58` ELF in the hidden muted profile.  For this run
`SIDevice0..3=0`, so the emulated Wiimote is channel 0
(`WII pad dbg: ch0 ready=1 exp=0 playable=0 gc=0x0`; all steps logged
`chan=0 probe=0`).  The script warps player 1 to `-1524,-1135` at 2 s, calls
`speaker shot/static/ring/wake`, `speaker call 1500 ms @ 32000 Hz` at 11 s,
`hcar 13000 1 -1524 -1135` (Cheetah 145, seated, in-car audio path) and
`speaker call 900 ms @ 22050 Hz` at 16 s.

Result (`revc80-run-audio-fixture.txt`, 195 B, SHA256
`69b0dff9e6d4e1389d03e70c90b372475c8a48689572c95d1ba97d9160d9772c`):
`name=revc80-audio-fixture killed=False exitCode=0 elapsed=53.8s`; log
1,004,575 B, 10,610 lines, SHA256
`34ec42a950b5af86fb66641d77c2df31d16eb184a7a8ebb9288771cbce1d3435`, 0
faults, one `Shutdown complete`.  Key lines:

```text
WII init: DMAudio done
WII autotest: 1 player(s), 30 s of free roam, then quit
WII input: script loaded, 8 steps
WII input: step 1 speaker shot at t=3001 chan=0 probe=0
WII input: step 2 speaker static at t=5003 chan=0 probe=0
WII input: step 3 speaker ring at t=7005 chan=0 probe=0
WII input: step 4 speaker wake at t=9007 chan=0 probe=0
WII input: step 5 speaker call at t=11009 chan=0 probe=0
WII input: step 6 (player 1) hcar model=145 pos=-1524.000000,-1135.000000 seated=1 inVeh=1 at t=13011
WII input: step 7 speaker call at t=16014 chan=0 probe=0
WII speaker: ready
WII speaker: first clip streaming bytes=300
WII speaker: call begin state=2 rate=32000 length=1500ms bytes=4900
WII speaker: first call streaming
WII speaker: call begin state=2 rate=22050 length=900ms bytes=3100
WII perf: 600 frames 59.9 fps | frame 16.6ms worst 17ms | update 1.0 render 1.6 (skin 0.2, 1153 verts) gpu-wait 0.0 vsync-wait 13.9 | skin repeats 0 stalls 0 | players 1-1 state=9
WII autotest: 30 s played, quitting
WII game boot: exiting
Stop		---- Shutdown complete ----
```

The SD `debug.log` from a 30 s fixture run (8,183 B, 126 lines, SHA256
`0f1c2aac2b932839c79a36a566204feb07571b476e4af198f550a41eff9a66ca`) and from
the passing `copshift` gate (173,658 B, 1,525 lines, SHA256
`86193f66b77d414446ff829e286861305477c788003eb5d160b075bb84e37a3c`) carry
`WII init: DMAudio done`, the autotest start/quit and 59.9 fps perf lines
(e.g. copshift `players 4-4 state=9`, 200 s played, exiting).  Extracted
lines are in `revc80-audio-evidence.txt` (3,907 B, SHA256
`e8677d80bb92b19a7c00858120268ec6334f03c34624c5210cbf8e852a646414`).  This
proves the release binary initialises the audio stack, reaches the speaker
state machine and call-streaming paths, seats the player in a radio/SFX
vehicle and exits cleanly; audible output is not claimed (Dolphin is muted).

## 6. SD restore, cleanup and not covered

SD `/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` were restored
through `revc73-restore-sd.py` after the last Dolphin run and verified
read-only with `revc58-check-sd.py` (`revc80-sd-verify.txt`, 577 B, SHA256
`a3aaf1af84c5e1a3db25fd328f1e545d424438b8234384059b2791124be7d482`):

```text
verify /APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
verify /APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process for this unit remained on `dolphin-profile-revc27`
(only another lane's Ballanced Dolphin was present).  After extracting
`revc80-log-manifest.txt` (2,532 B, SHA256
`72d2eb022b0646ca0a21bef05a120b9a44b8255e918135842a68bb697336cc74`; 14
retained logs, 21,238,300 B), `revc80-gates-evidence.txt` and
`revc80-audio-evidence.txt`, all 14 `dolphin-revc56-revc80-*.log` files
(21,238,300 B) plus `dolphin.log` (1,850,538 B) were removed from the
profile `Logs` directory; 12 `revc80*` scratch entries under
`D:\PortalData\temp` (108 files, 11,053,132 B: mutation and test build
dirs, fixture/log copies, peek logs, old test exe/source, dialog png), the
`Temp/opencode` `revc80-mut/` and `revc80-tests/` scratch dirs, and
intermediate table/error files were removed (`revc80-cleanup.txt`, 3,002 B,
SHA256 `98eef76a1d2335d5f73fcc3b1cfce621496953604b079bb3304f4a3dd7936f7a`).
The compact evidence set is listed in `revc80-evidence-manifest.txt`
(39 files, 3,798 B, SHA256
`adbf0215c5c35c077daabf7f0d431ee221d5f8e1f8a21ad81d07592f9b059c14`).  The
sandbox profile's rebuilt `Config/Dolphin.ini`, `Logger.ini` and
`WiimoteNew.ini` were left in place so the profile works for later units.

Not covered: real Wii hardware and audible output (Dolphin is hidden and
muted, so no audible or wall-clock audio claim is made); real Wiimote speaker
output; codecs/streams outside the game's supplied WAV/ADF/MP3 data; a
malformed duplicate-`fmt ` WAV fixture; hardware timing of the ASND IRQ
callback relative to `StopVoice`; property purchase/`CHANGE_GARAGE_TYPE`/
`main.scm`; save/replay content validation beyond the release gates; and
non-Wii audio backends.
