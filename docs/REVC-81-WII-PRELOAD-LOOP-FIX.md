# REVC-81: Wii preloaded-stream loop-flag fix, host test and release gates

Scope: the highest-value defect left open by the REVC-80 audio-stack audit
(`docs/REVC-80-WII-AUDIO-STACK-AUDIT.md`, section 2.5).  The Wii streaming
backend kept a per-stream loop flag in `WiiAudioStreaming::m_loops[]`.  A
cutscene track is preloaded on stream 0 after `ChangeMusicMode(MUSICMODE_CUTSCENE)`
stops the previous stream, but `cMusicManager::PreloadCutSceneMusic` does not
call `SetStreamedFileLoopFlag(FALSE)`.  If stream 0 was last used by a looping
radio/ambient track, `m_loops[0]` stayed true and
`WiiAudioStreaming::Preload` inherited it: the cutscene track was prepared and
started looping instead of playing once.  The OAL and Miles backends create a
preloaded stream with loop count 1 (play once), so the Wii backend diverged
from both and from the original game's cutscene-music contract.

**Result: one real release-affecting logic defect found and fixed** in
`src/audio/WiiAudioStreaming.cpp`.  `Preload` now clears the target stream's
deferred loop flag before opening/preparing the track, so every preload is
one-shot while a later explicit `SetLoop(true)` is still honoured.  The fix is
commit `2535d31ccd77554e2e664305a49bd7ad9aa8799b` on `coop-debug`, with a new
host test (`tests/wii_audio_streaming_test.cpp`, 73 checks) that fails 14
checks against the pre-fix source and passes all 73 on the fix.  All 25 host
test files pass (`count 25 failed 0`).  The curated mutation audit has 11
mutants: fresh baseline for every mutant, 11/11 killed, 0 survivors, 0
equivalents.  The release was rebuilt from the fix commit, and all 13 release
gates reached their expected outcomes on the clean ELF (section 4).  SD was
restored and verified after every Dolphin run (section 5), and this unit's
logs/temp scratch were removed after extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `47b603edf24463d4eae8f6602d69798bf5cc9f64` (`docs: record
  REVC-80 Wii audio-stack audit, fixes, release gates and cleanup (REVC-80)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.
- Previous release was built from the REVC-80 fix commit `58416a58`.
- The sandbox profile `dolphin-profile-revc27` was backed up before any
  Dolphin run as `revc81-profile-config-backup.zip` (11,180 B, SHA256
  `406c4a1eb7e45a5c23fe6fb52e70bf37770eb9a08a3ad35ffe06b9711da66a23`;
  `Config/` + `Wii/`, 29 files, 199,633 B uncompressed).  The gate runner
  re-checks the profile configuration before every gate and restores it from
  this compact backup if an external cleanup resets it again.

### 1.2 Defect and fix commit

`2535d31ccd77554e2e664305a49bd7ad9aa8799b` (on `coop-debug`, parent
`47b603ed`):

```
fix: reset Wii stream loop flag on preload so cutscene music is one-shot (REVC-81)
```

`git show --numstat`:

```
6    0   src/audio/WiiAudioStreaming.cpp
8    0   tests/audio_stub/crossplatform.h
660  0   tests/wii_audio_streaming_test.cpp
3 files changed, 674 insertions(+)
```

The source change is one statement plus its explanatory comment in
`WiiAudioStreaming::Preload`:

```cpp
void
WiiAudioStreaming::Preload(tTrack track, uint32 stream)
{
	if(stream >= MAX_STREAMS)
		return;
	/* Preloaded tracks are one-shot: do not inherit the loop flag left by the
	 * previous track on this stream (radio loops on stream 0, so a cutscene
	 * preload would otherwise loop forever).  This matches the OAL/Miles
	 * PreloadStreamedFile backends.  An explicit SetLoop after Preload still
	 * makes the preloaded track loop. */
	m_loops[stream] = false;
	...
}
```

Why this is the right layer:

- `cMusicManager::PreloadCutSceneMusic` (`MusicManager.cpp:1125`) stops the
  current stream, calls `SampleManager.PreloadStreamedFile(track)` (default
  `stream = 0`), sets the cutscene volume/pan, and later
  `PlayPreloadedCutSceneMusic` calls `SampleManager.StartPreloadedStreamedFile()`.
  The same preload path is used by `CCutsceneMgr::LoadCutscene` and the
  `COMMAND_LOAD_END_OF_GAME_TUNE` script command (`Script6.cpp`).
- `cMusicManager::ChangeMusicMode(MUSICMODE_CUTSCENE)` stops the previous
  stream and clears MusicManager's own `m_nNextLoopFlag`, but it does not
  clear the Wii backend's `m_loops[0]`.  Radio/ambient tracks set that flag
  true via `SetStreamedFileLoopFlag(TRUE)` in `ServiceTrack` before
  `StartStreamedFile`; after a radio/ambient track `m_loops[0]` remains true.
- Before the fix, `WiiAudioStreaming::Preload` called `Open(stream, track)`,
  whose implementation applies `m_streams[stream].SetLoop(m_loops[stream])`,
  and `StartPreloaded` re-applied `m_loops[stream]` before
  `StartPrepared()`.  A cutscene preload after a looping radio track was
  therefore prepared and started looped; the track repeated until
  `StopCutSceneMusic` at cutscene end.
- The OAL backend opens a fresh `CStream` with `m_nLoopCount = 1`
  (`src/audio/oal/stream.cpp`), and the Miles backend's
  `PreloadStreamedFile` calls `AIL_set_stream_loop_count(..., 1)`
  (`sampman_miles.cpp:2247`); both are one-shot preloads and
  `StartPreloadedStreamedFile` does not alter that.  The Wii backend is the
  only one that carries a stale loop flag across a preload.
- No caller of `PreloadStreamedFile` wants a looping preload: cutscene music
  and mission/police speech (streams 0/1) are all one-shot.  Resetting
  `m_loops[stream]` at the top of `Preload` keeps the fix in the Wii backend
  where the divergence is, and leaves an explicit `SetLoop(true)` after
  `Preload` (before `StartPreloaded`) fully functional.

### 1.3 Rebuilt release (from `2535d31c`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc81-build-release-final.log`: 1,212 B, SHA256
`2396c12778e0401b773ddbeaf56046581808d427efe3f7dd9062640040c6a529`.
The configure log shows `Building reVC GIT SHA1:
2535d31ccd77554e2e664305a49bd7ad9aa8799b`; the incremental build recompiled
`audio/WiiAudioStreaming.o`, `wii-port/wii_game.o` and `extras/GitSHA1.o`,
relinked ELF and regenerated DOL.

- ELF `build-wii-release/src/reVC.elf`: **37,522,172 B**, MD5
  `3D2F2F4C7B754FF1996488A20605C42C`, SHA256
  `29c193bb13ac8f686c8a722d292934ce12ab192957045ed3ec830021df9c9899`.
- DOL `build-wii-release/src/reVC.dol`: **5,453,648 B**, MD5
  `31C140063A9E3983CA109EFAFBF4CFC0`, SHA256
  `01b3c4ab187fd34326096cf996782f6d4acbcafe87e64ee315745cebf9fe8b18`.
- Against the REVC-80 release (37,522,132 B ELF / 5,453,648 B DOL): ELF
  **+40 B**, DOL **0 B** (content changed), loadable **5,453,360 B**
  (**+12 B** vs 5,453,348 B).
- Release gate `revc81-release-gate.txt`: 968 B, SHA256
  `25cc68a814e83f75a1edb5020b7598b7b810a73c93fda18e08f7ef20f114e375`;
  stamp `'Dec 26 2026 01:47:38 UTC'`, git SHA
  `2535d31ccd77554e2e664305a49bd7ad9aa8799b`, raw loadable SHA256
  `52c90f2c3243ca47923cdfccb53b29985e72dfa4df3a10915421a71d03c025d4`,
  normalized loadable SHA256
  `399af5411542ae0253a304b70794dcff3f589486156af08ce6f463d909176160`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `WiiAudioStreaming::Preload` / cutscene preload | `m_loops[stream]` was not reset by `Preload`.  After a radio/ambient track left `m_loops[0] = true`, `PreloadCutSceneMusic`'s stream-0 preload opened and prepared the cutscene track with `SetLoop(true)`; `StartPreloaded` re-applied it and the track looped until cutscene end.  OAL (`CStream::Open` sets `m_nLoopCount = 1`) and Miles (`AIL_set_stream_loop_count(..., 1)`) preload one-shot streams. | **Fixed** in `2535d31c`: `Preload` clears `m_loops[target stream]` before `Open`/`Prepare`; a later explicit `SetLoop(true)` still loops the preloaded track. |
| `WiiAudioStreaming` normal start/stop/volume/cache | `Start` still applies `m_loops[stream]` for normal music/radio/ambient starts (MusicManager/ServiceTrack calls `SetStreamedFileLoopFlag` before each start); `StartPreloaded` applies `m_loops`, so an explicit post-preload loop request works.  Bounds checks on stream/track, `MP3_PLAYER` rejection, `Open` applying `m_loops`, `ApplyVolume` math, cache magic/version/count read/write and decoder initialisation/shutdown ordering were re-checked. | Audited clean; no change.  Pinned by the new streaming test's normal-start, bounds, failure-cleanup and init/shutdown checks. |
| `sampman_wii` stream wrappers and callers | `PreloadStreamedFile`/`StartPreloadedStreamedFile`/`StartStreamedFile`/`StopStreamedFile`/`SetStreamedFileLoopFlag` pass through to `audioStreaming` with valid stream defaults.  Preload callers are cutscene music (`MusicManager::PreloadCutSceneMusic`), mission audio (`AudioLogic.cpp` slot+1) and police mission audio (`PolRadio.cpp` stream 1); all are one-shot.  Radio/ambient/front-end/announcement paths explicitly set their loop flag before normal `Start`. | Audited clean; the backend fix makes every preload one-shot and preserves explicit loop requests after preload. |
| `WiiAudioStream` / decoder / cache / SFX cache | REVC-80's fixes (`SetLoop` finished/mid-tail, pause-before-start, failed-start routing, truncated-tail loop retry) remain in `58416a58` and are unchanged here; `WiiAudioStream` does not itself own the cross-track loop flag.  `WiiAudioDecoder`, `WiiSfxCache` and `WiiAudioStream` ring/voice paths are unchanged. | No new defect found in this unit's scope.  Remaining REVC-80 low-risk observations are listed in 2.3. |

### 2.1 Defect detail (pre-fix baseline vs fix)

Pre-fix baseline with the final 73-check test (`revc81-newtest-baseline.txt`,
1,246 B, SHA256
`0be23a1a28da7ffaddf95015ba2ab75cae4bbadd285109749a4ba6ccb4e6ef2a`):
**73 checks, 14 failures**.  The failures are the cutscene/retry/stream-1/2
preload loop assertions, e.g.

```text
FAIL ...: cutscene preload inherited stale stream-0 loop flag
FAIL ...: preload did not apply loop=false falseCalls=0
FAIL ...: preload applied loop=true trueCalls=3
FAIL ...: cutscene preloaded stream started looping
FAIL ...: StartPreloaded re-applied stale loop=true trueCalls=4
FAIL ...: retried preload inherited stale loop flag
FAIL ...: preload after failed prepare loop=1
```

With the fix (`revc81-newtest-fixed.txt`, 63 B, SHA256
`b37b975d5fc6e84887f5f1752466b549fce8d482383a44ffb9ecab37561f239e`):
**73 checks, 0 failures**.  The test verifies:

- radio path: `SetLoop(true, 0)` then `Start(radio, 0, 0)` loops; `Stop(0)`,
  then cutscene `Preload(CUTSCENE, 0)` records `SetLoop(false)` (not true) and
  `StartPreloaded(0)` keeps loop false;
- retry path: failed `Open` and failed `Prepare` still clear the old loop flag,
  so the retry preloads one-shot; an explicit `SetLoop(true, 0)` after
  `Preload` makes the preloaded track loop once started;
- isolation: stale loop flags on streams 0/1/2 are cleared only by that
  stream's own preload (including a non-cutscene announcement track on
  stream 1), and preloading streams 1/2 does not disarm stream 0's deferred
  loop flag (a later `Start` on stream 0 still loops);
- normal `Start` honours the requested loop flag and start position, failed
  `Start` closes the stream, out-of-range stream/track and `MP3_PLAYER` calls
  remain no-ops, and decoder-init failure/shutdown ordering is clean.

The pre-fix source was obtained with
`git show HEAD:src/audio/WiiAudioStreaming.cpp` (HEAD `47b603ed`); the fixed
source is the working/committed `2535d31c` version.

### 2.2 Audited-clean detail

- `WiiAudioStreaming::Open` still applies `m_loops[stream]` for normal
  `Start` so `ServiceTrack` (radio/ambient), `ServiceFrontEndMode`,
  `ServiceAnnouncement` and `StartPreloaded` after an explicit post-preload
  `SetLoop` all behave as before.  `Preload` now resets the flag before
  `Open`, so the `Open` call sees `false`.
- `WiiAudioStreaming::Start` rejects stream `>= MAX_STREAMS`, track
  `>= TOTAL_STREAMED_SOUNDS`, and `STREAMED_SOUND_RADIO_MP3_PLAYER`; preload
  rejects stream bounds; `Stop`, `Pause`, `SetLoop`, `SetVolumeAndPan`,
  `GetPosition`, `IsPlaying` and `SetRemoteCall` guard stream bounds.
- `Initialise` resets all loop/volume/pan/effect/length state and calls
  `Shutdown` first; `Shutdown` shuts down all streams and terminates decoders
  only when initialised; decoder-init failure leaves streams untouched.
  `LoadLengthCache` still validates magic/version/count, and `WriteLengthCache`
  only writes once all lengths resolve.
- `MusicManager::PreloadCutSceneMusic` stops the old stream and preloads track
  0; `PlayPreloadedCutSceneMusic` starts it; `StopCutSceneMusic` stops it at
  cutscene end.  No caller of `PreloadStreamedFile` expects looping.  Normal
  `StartStreamedFile` paths still call `SetStreamedFileLoopFlag` explicitly
  before starting.
- `WiiAudioStream`/decoder/SFX cache code from REVC-80 is untouched, so the
  REVC-80 host results and mutation evidence remain valid for those files.

### 2.3 Remaining low-risk observations not changed

- A malformed WAV with more than one `fmt ` chunk overwrites
  `m_adpcmBuffer` without freeing the previous scratch allocation; shipped
  WAVs have one `fmt ` chunk.
- An IMA ADPCM WAV block larger than the 32 KB stream buffer (or whose decoded
  block exceeds the stream buffer) returns 0 from `Decode` and is treated as
  end-of-stream; standard blocks fit and there is no bounds overrun.
- The audio length cache has magic/version/count validation but no checksum;
  a torn cache can leave a valid header with stale/partial lengths (used for
  radio positions/lengths only).
- ASND callback/thread IRQ timing around `StopVoice` in the real Wii audio
  library was not exercised on hardware; `WiiAudioStream`/`sampman_wii` host
  tests cover the ordering.

## 3. Host tests and mutation audit

### 3.1 New streaming host test

`tests/wii_audio_streaming_test.cpp` includes `src/audio/WiiAudioStreaming.cpp`
whole and replaces `WiiAudioStream` with a recording fake that captures
`Open`/`Prepare`/`StartPrepared`/`Close`/`SetLoop`/`SetVolume`/`Pause`/`Service`
calls and per-stream state.  It stubs `InitialiseWiiAudioDecoders`,
`TerminateWiiAudioDecoders`, `CreateWiiAudioDecoder`, `WiiUserCachePath`,
`wiiLog` and `WiiTraceReport`; `tests/audio_stub/crossplatform.h` provides the
minimal `fcaseopen` mapping, and the test supplies the small set of
`common.h` typedefs needed by `sampman.h`/`audio_enums.h` (the engine
`common.h` pulls in RenderWare and is guarded off).  Build command:

```
g++ -std=c++17 -Wall -Wextra -I tests/audio_stub -I src/audio \
    -I src/wii-port tests/wii_audio_streaming_test.cpp \
    -o tests/build/wii_audio_streaming_test.exe
```

The test has 73 checks in five scenarios: cutscene preload after looping
radio; retry/failed-preload and explicit post-preload loop; stream isolation,
bounds and pause/stop routing; normal `Start` loop/position and failure
cleanup; decoder-init failure and shutdown ordering.

Host results:

| Evidence | Size | SHA256 | Result |
|---|---:|---|---|
| `revc81-tests-before.txt` (24 existing files before fix) | 2,730 B | `7becbbd4445595ff9bebc616b545971d4a63a6e58135ec9723db5f0d46cbb79e` | `count 24 failed 0` |
| `revc81-tests-final.txt` (all 25 files after fix) | 2,829 B | `59379c29abb2a015a811c36380b33095f9cbc865ccb4b7d3edd5bd6ff94b970f` | `count 25 failed 0`; streaming `73 checks, 0 failures`; audio `203 checks, 0 failures` |
| `revc81-newtest-baseline.txt` (73-check test against pre-fix source) | 1,246 B | `0be23a1a28da7ffaddf95015ba2ab75cae4bbadd285109749a4ba6ccb4e6ef2a` | `73 checks, 14 failures` |
| `revc81-newtest-fixed.txt` (73-check test against fix) | 63 B | `b37b975d5fc6e84887f5f1752466b549fce8d482383a44ffb9ecab37561f239e` | `73 checks, 0 failures` |

The host harness is `/c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`
(updated to pass the `tests/audio_stub`, `src/audio`, `src/wii-port` include
paths for the new test; the 24 existing test files are untouched).

### 3.2 Mutation audit

`revc81-mutate.py` copies `wii_audio_streaming_test.cpp` and a mutated
`WiiAudioStreaming.cpp` into per-mutant scratch directories, compiles the
baseline first and requires it to exit 0 with no failures, then compiles and
runs the mutant and counts a kill only when the test exits non-zero with a
`FAIL` line.  Every mutant got a fresh baseline.

**11 mutants, 11 killed, 0 survivors, 0 proven equivalents.**  Results
`revc81-mut-results.json`: 9,563 B, SHA256
`01608b8c0cec63c856947d7ca77f03389aac63b5758390c7bba85f16f8895e53`; log
`revc81-mut.log`: 3,788 B, SHA256
`34219159eca6c7bece98346938eba1bc2087b54783ee1c9c31f4b9b198f9f186`.

| Mutant | Semantic | Killed by |
|---|---|---|
| `P01_drop_reset` | remove `m_loops[stream] = false` (restores baseline defect) | cutscene/retry/stream preload loop checks |
| `P02_set_true` | set `m_loops[stream] = true` instead of false | cutscene/retry/stream preload checks |
| `P03_reset_stream_zero` | always clear stream 0, ignoring `stream` | stream 1/2 isolation checks |
| `P04_reset_next_stream` | clear `(stream + 1) % MAX_STREAMS` | cutscene/preload retry checks |
| `P05_reset_all_streams` | clear all `m_loops[]` entries on any preload | stream 0 deferred loop survives other preloads check |
| `P06_reset_only_stream0` | only clear when `stream == 0` | stream 1/2 preload checks |
| `P07_reset_only_nonzero` | only clear when `stream != 0` | cutscene stream-0 preload checks |
| `P08_reset_after_open` | clear after `Open` (so `Open` still applies stale loop) | preload `SetLoop(false)`/loop checks |
| `P09_reset_after_prepare` | clear after `Open`/`Prepare` block | preload `SetLoop(false)`/loop checks |
| `P10_reset_only_cutscene_tracks` | only clear for `track >= STREAMED_SOUND_CUTSCENE_ASS_1` | non-cutscene preload and stream 1/2 checks |
| `P11_reset_only_non_cutscene_tracks` | only clear for `track < STREAMED_SOUND_CUTSCENE_ASS_1` | cutscene preload checks |

## 4. Release regression gates

All 13 gates ran on the clean rebuilt `2535d31c` ELF
(`C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`)
with the established hidden, muted Dolphin harness (`revc56-run.ps1`, plus
the `revc81-run.ps1` copy with a 120 s post-close teardown grace for the
`toyrace-driven` retry) and the same thirteen input pairs as REVC-77..80.
Every final passing run had `killed=False exitCode=0`, 0 fault markers
(`Invalid read`, `Invalid write`, `VK_ERROR_DEVICE_LOST`, `PANIC`,
`CoreTiming.*assert`, `-nan`), `Shutdown complete` 1, and the expected
autotest quit and gameplay outcome.  `WII init: DMAudio done` is present in
every gate log, confirming the rebuilt streaming/audio stack initialises
before gameplay.  The runner restored the shared SD baseline through
`revc73-restore-sd.py` and verified it with `revc58-check-sd.py` after every
Dolphin run, including the two hung `toyrace-driven` attempts.

### 4.1 Gate records and teardown attempts

- `revc81-gates-console.log` (1,092 B, SHA256
  `083b00dc749e916db6aced3ecb0d89b35d63c5e28a961bd1db56ca685e31126d`)
  records the `hd` gate: clean on its first run (193.3 s, `exitCode=0`,
  faults 0, shutdown 1).
- `revc81-gates-console-rest.log` (12,918 B, SHA256
  `ce92eb4ebe25937219ac9fcaa006b1388ab29601472b6b60baa9bc54eb90ad27`)
  records the remaining 12 gates: `garage`, `hideout4`, `idx0`, `idx3`,
  `idx6`, `koth`, `toyrace`, `danceoff`, `smuggling`, `cnr` and `copshift`
  all passed cleanly; **`toyrace-driven` hung in Dolphin teardown** after the
  game reached the expected rc-race outcome, 0 faults and `Shutdown complete`
  (`killed=True`, 286.5 s, log 1,860,249 B, 20,179 lines, SHA256
  `5dcee045d5999ce35ba877543454b0880495405b917239abf71abab4be1de2a2`,
  shutdown 1).  The runner stopped its own Dolphin PID 20 s after `ES: Close`.
- `revc81-gates-console-toyrace-driven-rerun.log` (3,152 B, SHA256
  `b889676389ee5149abafb4a6863596da2525252c493b0a88e8bb2a8821a04b5e`)
  records a second attempt, which stopped in Dolphin `Core::Stop` before
  `Shutdown complete` (0 game faults, expected rc-race outcome; log
  1,877,874 B, 20,416 lines, SHA256
  `37acf00ed2328544a5cbf2c47d8fcf87fe91782e61b81c3251345017b18a497f`,
  shutdown 0; killed at 239.9 s).  The immediate SD restore raced with the
  terminating Dolphin's image handle and hit a transient `PermissionError`;
  after confirming no own Dolphin remained, the SD baseline was restored and
  verified manually before the next attempt.  No source or release binary
  changed.
- `revc81-gates-console-toyrace-driven-rerun2.log` (1,188 B, SHA256
  `f160888095e9f0dc689108ccfc8a72cff8a74da236e7b328157161d4bbb14277`)
  records the passing retry using the same hidden muted harness with
  `PostCloseSeconds=120` (otherwise identical configuration/ELF):
  `killed=False exitCode=0 elapsed=232.3s`, log 1,836,422 B, 19,991 lines,
  SHA256 `78446b1e377018b2932d04eb14684df8ac756ddbd4942c72e5e28c146163733e`,
  faults 0, shutdown 1, rc race on, rc race to player 3, `+$1000`, off.
  These two teardown hangs are host Dolphin process-teardown stalls after
  clean game exit (the first had already logged `Shutdown complete`), not
  game faults; no source change was made for them.
- Gate summary records: `revc81-gates-summary-hd.txt` (447 B, SHA256
  `ee15df2c3ea9c2762cc8e84de266bffcb4986100d2876a76fceb821e585ceec3`),
  `revc81-gates-summary-garage-hideout4-idx0-idx3-idx6-koth-toyrace-toyrace-driven-danceoff-smuggling-cnr-copshift.txt`
  (5,619 B, SHA256
  `4918a39f93f311e9da6dcc7c5d714539aa8e286e31880b494b65e796124567fd`) and
  `revc81-gates-summary-toyrace-driven.txt` (483 B, SHA256
  `31a0f4fe4fede1310023a170ee89cb8f9bb6ce9cc6955a4c94e93a9b67e48cde`).
- Full extracted outcome lines, runner records and SD restore/verify records
  are in `revc81-gates-evidence.txt` (17,338 B, SHA256
  `244c217122221ab5e1183ae1199d49d7db3868fb2160f0ee104f51e9e887b2cc`).
- **Final verdict: all 13 gates passed on the clean `2535d31c` ELF.**  Twelve
  passed on their first completed attempt; `toyrace-driven` passed on its
  retry after two host teardown stalls.  Every final passing log was retained
  until the evidence/manifest extraction, then removed in section 5.

### 4.2 Gate outcomes (final passing run per gate)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc81-gate-hd` | `revc64-input-script.txt` `b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d` / `revc64-autotest.txt` `d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c` | 193.3 s | 1,443,891 / 15,712 / `7becc63cd603930b2abc63ca4a6e9350e2d24d514e34e20b5d30105e134cbf0d` | 150 s played, quitting; replay save/load path=sd:/apps/reVC/replay.rep; replay ended frames=477 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 / load valid=1 |
| `revc81-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 168.9 s | 1,321,942 / 14,250 / `dffa6fff772270b66a364048b16d8bc347618b24c0e1649376ac7db1626e0392` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc81-gate-hideout4` | `revc67-input-script.txt` `aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd` / `revc67-autotest.txt` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 206.4 s | 1,173,181 / 12,769 / `a23ac8b3c9383ca5c8f36e259f5739c8403d45ec00e30b5a527086f94f7497f6` | 120 s played, quitting; type=16 open at t=27529; full branch stored=4 max=4 door=1 nearDoor=1 at t=30031; full message GA_21 at t=102036 |
| `revc81-gate-idx0` | `revc68-wider-idx0.txt` `629495cd78c549e816d3b68b4b5c9a77244e646f1ba24e79cf8dfdd82c8948f8` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 112.7 s | 1,092,686 / 11,635 / `ddd79764b284ffa4ecf9d19b7529cbb70f438198ca6a3aa8429a2b71a9ef03de` | 60 s played, quitting; type=17 open at t=18353; full message GA_21 stored=4 max=4 at t=39557 |
| `revc81-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab5087f863aaa8fcf31492e1f0936b96ae8af4765854db2386942587a3cb` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 79.9 s | 995,325 / 10,657 / `142ff70a2a29275493940eb64e7683fb8b66a3092b96af8b7471d75cce021f8b` | 60 s played, quitting; type=18 open at t=18799; full message GA_21 stored=4 max=4 at t=40003 |
| `revc81-gate-idx6` | `revc68-wider-idx6.txt` `afe61475b71dc4d667b87784f4f8be531b8b21ccce57caa3fd05894a4b7719ac` / `revc68-autotest60.txt` `e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8` | 77.1 s | 1,066,389 / 11,407 / `151bece9559d45ccc3c4248f0cc71dfb47b285e949cea8450e1b8baf71fa8e9c` | 60 s played, quitting; type=25 open at t=18451; full message GA_21 stored=4 max=4 at t=39655 |
| `revc81-gate-koth` | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 189 s | 1,694,432 / 18,313 / `2d114125418cf37f9a882cf1e4cd5385a09b885d81ff65f75e2d11e196af35b8` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc81-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 282.5 s | 1,959,814 / 21,134 / `d12ba25eaa7e9e83e62142f63e756782953e1bd8f7c4b150ca62dac8bdb5c330` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc81-gate-toyrace-driven` | `revc71-rc-drive.txt` `f09261019d518741dd850e5a065be1add913d06bd7257b71b7a1d876d1a0fb3c` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 232.3 s | 1,836,422 / 19,991 / `78446b1e377018b2932d04eb14684df8ac756ddbd4942c72e5e28c146163733e` | 200 s played, quitting; rc race on; rc race to player 3, +$1000; rc race off (over) |
| `revc81-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `revc46-autotest-140.txt` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 234.9 s | 1,168,905 / 12,731 / `c1f85ae983f74d7255b3028c24987d2a985a14ed5d4f5867e81cc2f6aa64e8b9` | 140 s played, quitting; dance-off 65 hits; prompts jump=96 duck=99 nod=101; to player 1, +$1130; off (over) |
| `revc81-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc46-autotest-360.txt` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 425.9 s | 2,925,520 / 32,106 / `9799bc0714354dfc64a3ae9471965751ecdb82b6ff86a66df7391651b9d60c43` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; off (delivered); party wall is back |
| `revc81-gate-cnr` | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `revc46-autotest-100.txt` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | 115.7 s | 1,078,740 / 11,661 / `98653f2a8d527243dd0d3c52c669e3a63b17401869607d2235ea6104b9c48094` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc81-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 220.7 s | 2,445,036 / 26,244 / `7d3db662387dd66d684fb37bcb0113cbaf7c067fc5ad7ae43bfef277d8346c84` | 200 s played, quitting; cop shift on; case open; case lost (timeout); cop shift off (siren off); party wall is back; drive geo base=0.870 z=14.642 t=176761 |

## 5. SD restore, cleanup and not covered

SD `/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` were restored
through `revc73-restore-sd.py` after every Dolphin run and verified with
`revc58-check-sd.py`; the final restore/verify is `revc81-sd-verify.txt`
(577 B, SHA256
`a3aaf1af84c5e1a3db25fd328f1e545d424438b8234384059b2791124be7d482`, the same
baseline hashes as REVC-80):

```text
verify /APPS/REVC/input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
verify /APPS/REVC/autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
```

No Dolphin process for this unit remained on `dolphin-profile-revc27` (only
other lanes' Dolphin processes were present).  After extracting
`revc81-log-manifest.txt` (1,628 B, SHA256
`8d2cabb3a6f5bf24c9d11382bbc74b6427e59c34b7c7a4d14a6e4c2cd1b6ffc5`; 14
profile logs, 22,038,705 B) and the gate evidence, all 13 retained
`dolphin-revc56-revc81-gate-*.log` files (20,202,283 B) plus `dolphin.log`
(1,836,422 B) were removed from the profile `Logs` directory, which is now
empty.  Temp/opencode scratch removed: `revc81-mut/` (48 files, 7,814,383 B,
including a stray `NUL` output removed through an extended-length path),
`revc81-probe/` (2 files, 4 B), `revc81-probe.exe` (269,495 B),
`revc81-doc-tables.py` (3,267 B) and `revc81-doc-tables.out` (7,558 B) -
53 files, 8,094,707 B total.  `D:\PortalData\temp` had no `revc81*` entries
(0).  The cleanup record is `revc81-cleanup.txt` (2,966 B, SHA256
`0ec67f4f4cf2ef9a1d2163e6d9b0b30d742ac7584ebda1212f171ec45f942201`).
The compact evidence set is listed in `revc81-evidence-manifest.txt` (39
files, 3,810 B, SHA256
`58a1f87809bb6407a08d6ca0909722b7d9a9b957489ca8a2f62bdbc89c29603a`);
the profile config/Wii backup `revc81-profile-config-backup.zip` is retained
and the rebuilt `Config/` + `Wii/` directories were left in place so the
profile works for later units.

Not covered: real Wii hardware and audible output (Dolphin is hidden and
muted, so no audible or wall-clock audio-render claim is made; real Wiimote
speaker output is also blocked).  The 13 gameplay gates exercise audio-stack
initialisation and the streaming service, but none enters a radio/ambient
loop followed by a cutscene-music preload, so the fixed flag transition itself
is proved by the 73-check host test, its pre-fix baseline and the 11 killed
mutants rather than by a cutscene gate; no new cutscene audio fixture was
added.  Remaining REVC-80 low-risk observations are unchanged: duplicate-`fmt `
ADPCM scratch leak on malformed WAV, >32 KB IMA block treated as end of
stream, length-cache checksum absence.  ASND callback/thread IRQ timing versus
`StopVoice` on real hardware, non-Wii audio backends, malformed WAV/ADPCM
input acceptance, and save/replay content validation beyond the gates are not
covered.  The two `toyrace-driven` teardown stalls are host Dolphin
process-teardown behaviour after clean game exit; no game source change was
made for them.
