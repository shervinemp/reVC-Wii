# Wiimote speaker: libogc model, REVC-58 fixes, host test and REVC-59 audit

This document covers `src/wii-port/WiiSpeaker.cpp` and `src/wii-port/WiiSpeaker.h`
(the remote speaker for radio static, player-1 gunshots, ringing payphones and
phone-call speech). It records the libogc behaviour the code is built around, the
three defects fixed in REVC-58, the host test, the REVC-59 mutation audit of that
test, the release identities and the `coop-debug` rebase mapping.

**Hardware status:** the Wiimote speaker has never been heard on real hardware.
All runtime evidence is from hidden, muted Dolphin runs (`Dolphin.DSP.Backend=No
Audio Output`, `Dolphin.DSP.Muted=True`, `Dolphin.DSP.Volume=0`), so Dolphin can
only prove that the game boots and runs without a fault; it cannot prove that a
remote actually makes sound. Hardware validation remains blocked.

## The libogc Wiimote speaker / stream model

None of this is documented by libogc; the shape of `WiiSpeaker.cpp` comes from
reading libwiiuse (`WPAD_SendStreamData`, `WPAD_IsSpeakerEnabled`,
`WPAD_ControlSpeaker`, `WPAD_EncodeData`). The code and tests are built around:

- **One asynchronous stream per remote, pushed by a 150 Hz alarm.** The remote
  speaker is driven by an alarm that pushes the buffer given to
  `WPAD_SendStreamData` to the remote **20 bytes at a time**, one packet every
  **6667 us** (about 150 packets/s).
- **`WPAD_SendStreamData` does not send synchronously.** It stores the pointer
  and length and arms the alarm; libogc reads the buffer *after the call has
  returned*. The buffer must therefore outlive the call, and calling it again
  while the alarm is running would arm the alarm twice. `WiiSpeaker.cpp` keeps
  exactly one clip or call stream in flight at a time, each in its own static
  buffer, and waits for the estimated stream end (`s_clipEnd`) before re-arming.
- **Wire format: 6 kHz Yamaha 4-bit ADPCM, 3000 bytes/s.** 6 kHz at 4 bits per
  sample is 3000 bytes/s (150 packets/s x 20 bytes), not PCM. `WPAD_EncodeData`
  is the supported encoder; the first call uses `WPAD_ENC_FIRST` (0), later
  calls `WPAD_ENC_CONT` (1).
- **Enabling is asynchronous and must be waited out.** Data sent before the
  speaker has finished enabling is silently dropped. The player's remote must be
  powered with `WPAD_ControlSpeaker(chan, 1)` and warmed up before streaming.
- **`WPAD_IsSpeakerEnabled` returns an error code, not a boolean.** It returns
  `WPAD_ERR_NONE` (**0**) once the remote's speaker is ready, and
  `WPAD_ERR_NOT_READY` (**-2**) before then (other negative `WPAD_ERR_*` codes
  exist in libogc's `wiiuse/wpad.h`, e.g. `WPAD_ERR_NO_CONTROLLER` = -1). Testing
  `<= 0` or treating any non-zero as "ready" is wrong.

The constants in `src/wii-port/WiiSpeaker.cpp` encode that model:

| Constant | Value | Meaning |
| --- | --- | --- |
| `kPacketBytes` | 20 | bytes per alarm packet |
| `kPacketMicros` | 6667 | microseconds per packet (150 Hz) |
| `kSampleRate` | 6000 | remote speaker sample rate (Yamaha 4-bit ADPCM) |
| `kGuardPackets` | 2 | packets of margin past the last packet before re-arming |
| `kLingerMs` | 4000 | speaker stays on after a clip/call stream ends |
| `kWarmupTimeoutMs` | 2000 | warm-up gives up after this |
| `kWakeLingerMs` | 8000 | `WiiSpeakerWake` keeps the speaker up for a call |
| `kCallBytesPerMs` | 3 | 3000 bytes/s = 3 bytes per ms |
| `kCallSlackBytes` | 400 | 20 packets (~130 ms) of slack past the stated line length |
| `kCallMaxBytes` | 360000 | 120 s cap on one call buffer |
| `kCallTvDuckPercent` | 100 | "both" means both: the TV is not ducked |
| `kRetiredCallBuffers` | 4 | old call buffers kept alive until libogc's alarm is done |
| `kClipMaxAgeMs` | shot 100, static 400, ring 900 | how long a waiting clip is still worth playing |

State machine (`WiiSpeaker.cpp`):

- `STATE_OFF`: nothing powered. A clip request, wake or call calls
  `WPAD_ControlSpeaker(channel, 1)` and enters `STATE_WARMING` with
  `s_deadline = now + 2000 ms` and `s_retryAt = now + 500 ms`.
- `STATE_WARMING`: `WPAD_IsSpeakerEnabled(channel) != WPAD_ERR_NONE` means it is
  not ready yet. Past `s_deadline` it powers down; otherwise the enable is
  re-sent at `s_retryAt` and the next retry is 750 ms later. When it returns
  `WPAD_ERR_NONE`, the state becomes `STATE_ON`, the linger deadline is
  `now + 4000 ms`, and `s_pendingTime` is reset to `now` so a clip that waited
  through warm-up is not judged against the time it was first asked for.
- `STATE_ON`: before anything else, if `WPAD_IsSpeakerEnabled` is no longer
  `WPAD_ERR_NONE` the code re-enables the speaker and goes back to
  `STATE_WARMING` (`s_deadline = now + 2000 ms`, `s_retryAt = now + 500 ms`).
  A pending clip plays only when `now >= s_clipEnd`, then `s_clipEnd` is set to
  the packet estimate plus `kGuardPackets` and the linger deadline is extended.
  With no pending clip, no active call, past both the 4 s linger and the wake
  linger, it powers down.
- Channel ownership is followed through `WiiPadSpeakerChannel()` every time.
  Player 1's remote is the speaker; if player 1 is on a GameCube pad, the
  first partner remote is used for phone audio. Clips check
  `speakerIsPlayerOnes()` (not `WiiPadRemoteIsPartners()`); phone calls check
  `speakerCanPhone()` (`WiiRemoteSpeakerEnabled && WiiPhoneRemoteMode != 0`)
  and are allowed through a partner's remote. `WiiSpeakerService` also enforces
  this per frame, including the transient `WiiSpeakerWake` window.

## The three defects fixed in REVC-58 (commit `326110bf`)

REVC-58 also added the host test and the stub. Pre-fix output below is from building
the REVC-58 test (`git show 326110bf:tests/wii_speaker_test.cpp`, 644 lines, 12
scenarios, 104 checks) against the pre-fix `WiiSpeaker.cpp` (its parent `25699081`; exact procedure: copy
`WiiSpeaker.cpp`/`WiiSpeaker.h` from `326110bf~1` and the test/stub from
`326110bf` into a temp dir, then run the build command below).
The five failures reproduce the reported pre-fix lines exactly:

Reported short form (without the `tests/` path prefix that `__FILE__` adds):

```text
FAIL wii_speaker_test.cpp:319: warm-up timed out and powered down: calls=5 last=0
FAIL wii_speaker_test.cpp:326: no more control calls after timeout: 5
FAIL wii_speaker_test.cpp:537: new channel plays immediately, not behind the old ring: calls=1 chan=0 len=3000
FAIL wii_speaker_test.cpp:556: lost speaker state re-enables it: control=1 last=1
FAIL wii_speaker_test.cpp:559: lost speaker state re-enters warm-up: 2
```

Actual verbatim run of the same build:

```text
FAIL tests/wii_speaker_test.cpp:319: warm-up timed out and powered down: calls=5 last=0
FAIL tests/wii_speaker_test.cpp:326: no more control calls after timeout: 5
FAIL tests/wii_speaker_test.cpp:537: new channel plays immediately, not behind the old ring: calls=1 chan=0 len=3000
FAIL tests/wii_speaker_test.cpp:556: lost speaker state re-enables it: control=1 last=1
FAIL tests/wii_speaker_test.cpp:559: lost speaker state re-enters warm-up: 2
wii_speaker: 104 checks, 5 FAILED
```

Post-fix (REVC-58, 104 checks):

```text
wii_speaker: 104 checks, 0 failures - all tests passed
```

### Defect 1: warm-up timeout was checked after the retry

- **Before:** in `STATE_WARMING`, the retry block (`now >= s_retryAt` ->
  `WPAD_ControlSpeaker(channel, 1)`, next retry 750 ms) ran before the timeout
  check. At the 2000 ms deadline the retry fired at 2000 ms first, then the
  timeout fired in the same service tick, producing enable at 0 ms, retries at
  500, 1250 and 2000 ms, and disable at 2000 ms: 5 control calls instead of 4.
- **After:** the timeout check (`if(now > s_deadline)`) is first inside the
  not-ready branch and returns after `powerDown()`. The retries happen at 0 ms
  (initial enable), 500 ms and 1250 ms, then the timeout powers down at 2000 ms:
  4 control calls (`calls=4 last=0`). The test comment in
  `scenario_warmup_timeout` records this ordering.

### Defect 2: stale `s_clipEnd` across a channel switch

- **Before:** `powerDown()` keeps `s_clipEnd` (so a new clip cannot re-arm the alarm
  while the old stream is still draining), and `syncChannel()` did not clear it.
  Switching player 1's remote from channel 0 to channel 1 therefore made the new
  channel wait behind the old channel's 1 s ring estimate. The new shot was not
  sent at all in the switch test: `calls=1 chan=0 len=3000`.
- **After:** `syncChannel()` clears `s_clipEnd = 0` when the channel changes
  (`WiiSpeaker.cpp:294`), because the new remote has its own alarm; `powerDown()`
  still deliberately keeps `s_clipEnd` (`WiiSpeaker.cpp:271-275`) for the same
  channel. The new channel plays immediately: `calls=2 chan=1 len=300`.
- **Boundary pinned by REVC-59:** `powerDown()` keeping `s_clipEnd` is now tested
  too (`powerdown_and_abort`): after a probe loss mid-ring, a new ring requested
  before the old stream end waits, and plays once it passes.

### Defect 3: lost speaker enabled state while ON was not re-established

- **Before:** `WPAD_IsSpeakerEnabled` was only checked in `STATE_WARMING`. If the
  speaker state bit was cleared while `STATE_ON` (status report after reconnect,
  extension handshake, etc.), `WPAD_SendStreamData` silently did nothing and
  clips/calls were dropped into a disabled speaker. The test saw no new control
  call and the state stayed ON: `control=1 last=1` and
  `lost speaker state re-enters warm-up: 2`.
- **After:** after the warming block, while ON, the service checks
  `WPAD_IsSpeakerEnabled(channel) != WPAD_ERR_NONE` (`WiiSpeaker.cpp:693-704`),
  calls `WPAD_ControlSpeaker(channel, 1)`, sets `STATE_WARMING`, `s_deadline =
  now + 2000 ms` and `s_retryAt = now + 500 ms`, and returns before sending
  anything that tick. It recovers through the normal warm-up path and plays
  again afterwards.

## Host test

Test: `tests/wii_speaker_test.cpp`
Stubs: `tests/speaker_stub/` (`gccore.h`, `WiiPad.h`, `WiiTrace.h`,
`ogc/lwp_watchdog.h`, `wiiuse/wpad.h`). The test includes
`../src/wii-port/WiiSpeaker.cpp` whole, so the production clip queue, state
machine, resampler and ADPCM buffer writer run unmodified; only libogc and the
two WiiPad helpers are mocked.

Exact build command (run from the repository root):

```sh
g++ -std=c++17 -g -Wall -Wextra -I tests/speaker_stub -I src/wii-port tests/wii_speaker_test.cpp -o wii_speaker_test.exe
```

Run:

```powershell
.\wii_speaker_test.exe
```

The 12 scenarios added in REVC-58 (and their check counts, unchanged in REVC-59):

| Scenario | Checks |
| --- | --- |
| `clip_lifecycle` | 18 |
| `warmup_pending_plays` | 5 |
| `priority` | 5 |
| `warmup_timeout` | 4 |
| `call_basic` | 17 |
| `call_resampling` | 12 |
| `call_waits_for_ring` | 7 |
| `call_consecutive` | 7 |
| `ownership` | 11 |
| `channel_switch` | 6 |
| `state_loss_recovery` | 7 |
| `pending_age` | 5 |

REVC-58 total: **104 checks, 0 failures**.

REVC-59 added 12 scenarios (same build command; the test file is now 1233 lines,
24 scenarios, **227 checks**):

| Scenario | Checks | Covers |
| --- | --- | --- |
| `protocol_constants` | 20 | libogc constants, 17/152 packet stream ends, clip cache, call stream end |
| `warmup_deadline` | 5 | strict `>` timeout, retry at the deadline, 3 control calls |
| `powerdown_and_abort` | 14 | `powerDown` keeps `s_clipEnd`; `WiiSpeakerAbortCall`; retired/current call free time |
| `call_guards` | 28 | packet rounding, 120 s cap, exact 6000 Hz, mode 0/1/2, probe failures, pending drop, feed guards, channel change ends call |
| `call_encoding` | 9 | first/continuation encoder flags, stereo averaging, capacity guard |
| `call_buffers` | 13 | retired started call buffers, 4-slot capacity, exact free time |
| `wake_and_modes` | 6 | `WiiSpeakerWake` 8 s linger on a partner-held remote, mode 0 no-op |
| `partner_handoff` | 3 | handing the remote to a partner mid-clip powers down |
| `priority_refresh` | 4 | equal-priority request refreshes pending age |
| `pending_age_bounds` | 6 | exact 100/400/900 ms boundaries for shot/static/ring |
| `state_loss_pending` | 6 | state loss returns before sending a due pending clip; recovers |
| `linger_after_stream` | 9 | 4 s linger for both clips and calls |

Exact post-REVC-59 output:

```text
scenario clip_lifecycle         checks=18 failures=0
scenario warmup_pending_plays   checks=5 failures=0
scenario priority               checks=5 failures=0
scenario warmup_timeout         checks=4 failures=0
scenario call_basic             checks=17 failures=0
scenario call_resampling        checks=12 failures=0
scenario call_waits_for_ring    checks=7 failures=0
scenario call_consecutive       checks=7 failures=0
scenario ownership              checks=11 failures=0
scenario channel_switch         checks=6 failures=0
scenario state_loss_recovery    checks=7 failures=0
scenario pending_age            checks=5 failures=0
scenario protocol_constants     checks=20 failures=0
scenario warmup_deadline        checks=5 failures=0
scenario powerdown_and_abort    checks=14 failures=0
scenario call_guards            checks=28 failures=0
scenario call_encoding          checks=9 failures=0
scenario call_buffers           checks=13 failures=0
scenario wake_and_modes         checks=6 failures=0
scenario partner_handoff        checks=3 failures=0
scenario priority_refresh       checks=4 failures=0
scenario pending_age_bounds     checks=6 failures=0
scenario state_loss_pending     checks=6 failures=0
scenario linger_after_stream    checks=9 failures=0
wii_speaker: 227 checks, 0 failures - all tests passed
```

### Stub semantics

The stub headers mirror the libogc declarations and values used by the code:

- `WPAD_Probe(chan, &type)`: returns `WPAD_ERR_NONE` when connected and an error
  code otherwise; stub writes type 0 (`WPAD_EXP_NONE`) and returns `g_probe`
  (default `WPAD_ERR_NONE`, settable to `WPAD_ERR_NO_CONTROLLER` etc.).
- `WPAD_IsSpeakerEnabled(chan)`: `g_speaker`, default `WPAD_ERR_NOT_READY`
  (-2), set to `WPAD_ERR_NONE` (0) when ready. `wpad.h` defines the full libogc
  error set (`WPAD_ERR_NONE` 0, `WPAD_ERR_NO_CONTROLLER` -1, `WPAD_ERR_NOT_READY`
  -2, ... `WPAD_ERR_BADCONF` -9) and `WPAD_ENC_FIRST` 0 / `WPAD_ENC_CONT` 1,
  matching `C:\devkitPro\libogc\include\wiiuse\wpad.h`.
- `WPAD_ControlSpeaker(chan, enable)`: records channel/value, returns
  `WPAD_ERR_NONE`, matching libogc's "queue the configuration command" contract.
- `WPAD_SendStreamData(chan, buf, len)`: records chan, length, time and pointer,
  and copies the buffer at call time. Real libogc reads the buffer later from the
  alarm, so tests that care about buffer lifetime check `s_call.buffer` and
  `s_retiredCall[]` pointers directly instead of relying on the copy.
- `WPAD_EncodeData(info, flag, pcm, numSamples, enc)`: records flag and first PCM
  sample, honours `flag & 1` by clearing `info->data` for `WPAD_ENC_FIRST`,
  writes deterministic bytes, matching the encoder's first/continuation and
  2-samples-per-byte shape.
- `gettime()` / `microsecs_to_ticks()` / `millisecs_to_ticks()`: the stub uses
  1 tick = 1 microsecond and exact linear conversion (`microsecs_to_ticks(us) =
  us`, `millisecs_to_ticks(ms) = ms * 1000`). Real libogc returns PPC timer ticks
  (see `ogc/lwp_watchdog.h`: `gettime()` -> `PPCGetTickCount()`,
  `millisecs_to_ticks(msec)` -> `PPCMsToTicks(msec)`, `microsecs_to_ticks(usec)`
  -> `PPCUsToTicks(usec)`). Ordering, zero/equality comparisons and durations are
  preserved; absolute tick values are not.

## Mutation audit (REVC-59)

The committed REVC-58 test (104 checks) was mutation-audited against
`WiiSpeaker.cpp` in a temporary copy (never modifying the committed tree). Each
mutation changed one condition or constant, was compiled with the exact host test
command and run; the result was recorded as killed if the test exited non-zero or
printed a `FAIL` line.

Harness: `C:\Users\sherv\AppData\Local\Temp\opencode\revc59_mutate.py`
(temp copies under `...\Temp\opencode\revc59-mut`, removed after the audit).
**98 single-condition mutations**:
- first run against the REVC-58 test (104 checks): 43 killed, 51 survived, 4
  patterns needed anchoring (re-run cleanly after anchoring);
- against both the REVC-58 and final REVC-59 test (227 checks): **93 killed, 5
  survived**;
- no additional runtime defect was found in `WiiSpeaker.cpp`/`WiiSpeaker.h`: all
  surviving mutations are equivalent/unreachable or non-behavioural (below). No
  production source was changed in REVC-59.

Results of all 98 mutations against the final 227-check test:

```text
m01_warmup_ready_cmp                   KILLED
m02_warmup_timeout_off                 KILLED
m03_warmup_timeout_late                KILLED
m04_warmup_retry_500                   KILLED
m05_warmup_retry_1000                  KILLED
m06_request_retry_0                    KILLED
m07_request_skip_warm                  KILLED
m08_request_no_control                 KILLED
m09_warmup_timeout_ge                  KILLED
m10_warmup_ready_pendingtime           KILLED
m11_sync_keep_clipend                  KILLED
m12_sync_no_disable_old                KILLED
m13_sync_no_active_reset               KILLED
m14_sync_no_retry_reset                SURVIVED
m15_powerdown_clears_clipend           KILLED
m16_powerdown_keeps_pending            KILLED
m17_powerdown_keeps_call_active        KILLED
m18_powerdown_control_1                KILLED
m19_powerdown_no_control               KILLED
m20_state_loss_cmp                     KILLED
m21_state_loss_off                     KILLED
m22_state_loss_control_0               KILLED
m23_state_loss_deadline_now            KILLED
m24_state_loss_absent                  KILLED
m25_linger_5000                        KILLED
m26_linger_0                           KILLED
m27_warmup_timeout_1000                KILLED
m28_wake_linger_0                      KILLED
m29_guard_0                            KILLED
m30_packet_micros                      KILLED
m31_packet_bytes                       KILLED
m32_sample_rate                        KILLED
m33_call_tv_duck                       KILLED
m34_call_max_bytes                     KILLED
m35_retired_count_1                    KILLED
m36_priority_gt                        KILLED
m37_priority_keep_first                KILLED
m38_priority_lower                     KILLED
m39_pending_age_ge                     KILLED
m40_pending_age_off                    KILLED
m41_request_no_pendingtime             KILLED
m42_max_age_200                        KILLED
m43_max_age_static_200                 KILLED
m44_max_age_ring_500                   KILLED
m45_player_ones_invert                 KILLED
m46_player_ones_true                   KILLED
m47_phone_mode_not_1                   KILLED
m48_phone_no_enabled                   KILLED
m49_request_no_partner                 KILLED
m50_service_no_phoning                 KILLED
m51_service_no_partner_gate            KILLED
m52_service_probe_ignored              KILLED
m53_wake_no_can_phone                  KILLED
m54_wake_no_control                     KILLED
m55_wake_probe_ignored                 KILLED
m56_wake_no_wakeuntil                  KILLED
m57_powerdown_no_wake_gate             KILLED
m58_call_rate_le                       KILLED
m59_call_rate_no_check                 KILLED
m60_call_begin_skip_wake               KILLED
m61_call_begin_skip_probe              KILLED
m62_call_begin_skip_busy               KILLED
m63_call_begin_free_started            KILLED
m64_call_begin_keep_pending            KILLED
m65_call_begin_no_round                KILLED
m66_call_begin_no_max                  KILLED
m67_call_begin_slack_0                KILLED
m68_feed_no_inactive_guard            KILLED
m69_feed_no_null_guard                KILLED
m70_feed_no_channels_guard            KILLED
m71_feed_sum_overwrite                KILLED
m72_feed_no_channels_div               KILLED
m73_feed_no_phase_sub                 KILLED
m74_encode_flag_swap                  KILLED
m75_encode_no_capacity                KILLED
m76_encode_capacity_ge                KILLED
m77_endcall_noop                      KILLED
m78_abort_no_powerdown                KILLED
m79_abort_no_active_guard             KILLED
m80_startcall_wait_clip               SURVIVED
m81_startcall_started                 KILLED
m82_startcall_deadline                KILLED
m83_clip_deadline                     KILLED
m84_clip_wait_clip                    KILLED
m85_retired_free_gt                   KILLED
m86_retired_never_free                KILLED
m87_call_free_gt                      KILLED
m88_call_free_never                   KILLED
m89_tv_percent_always100              KILLED
m90_tv_percent_mode0                  KILLED
m91_service_off_guard                 KILLED
m92_service_channel_guard             SURVIVED
m93_request_skip_probe                KILLED
m94_noise_seed                        SURVIVED
m95_begin_memset_silence              KILLED
m96_call_encoder_fresh                KILLED
m97_clip_built_cache                 KILLED
m98_begin_channel_fail_warm           SURVIVED

TOTAL=98 KILLED=93 SURVIVED=5 BAD=0
```

The REVC-58-fix mutations (`m01` ready comparison, `m03` timeout ordering, `m11`
channel-switch `s_clipEnd`, `m20`/`m24` lost-state recovery) are all killed. The 12 added scenarios were written to close the real
test gaps exposed by the 51 initial survivors:
- `powerDown` keeping `s_clipEnd` (`m15`), `powerDown` clearing call active
  (`m17`), `WiiSpeakerAbortCall` (`m78`, `m79`);
- `WiiSpeakerWake` and wake linger (`m28`, `m50`, `m55`, `m56`, `m57`);
- packet/stream constants and exact stream ends (`m29`, `m30`);
- exact call buffer sizing, rounding, max, encode flags, capacity (`m34`, `m65`,
  `m66`, `m74`, `m75`, `m76`, `m96`);
- retired call buffers and free times (`m35`, `m63`, `m85`, `m86`, `m87`, `m88`);
- equal-priority refresh (`m36`) and exact pending ages (`m39`, `m42`, `m43`, `m44`);
- handler/feed guards (`m68`, `m69`, `m70`, `m71`, `m72`, `m58`, `m64`);
- channel-change call reset (`m13`), state loss with pending clip (`m21`), 4 s linger
  for clips and calls (`m82`, `m83`), warm-up deadline boundary (`m09`), clip cache
  (`m97`), probe guards (`m55`, `m61`, `m93`), phone mode 0/1/2 (`m47`), partner
  handoff (`m51`), stereo averaging (`m71`, `m72`), clip/call encoder freshness
  (`m74`, `m96`).

Survivor classification:

| Mutation | Classification |
| --- | --- |
| `m14_sync_no_retry_reset` | **Equivalent.** `syncChannel()` leaves `STATE_OFF`; every OFF-to-WARMING path (`request`, `WiiSpeakerWake`, `WiiSpeakerBeginCall`, state-loss recovery) overwrites `s_retryAt` before it is read. |
| `m80_startcall_wait_clip` | **Equivalent.** The internal `if(now < s_clipEnd) return;` is redundant with both callers: `encodeCall` (`gettime() >= s_clipEnd`) and `WiiSpeakerService` (`now >= s_clipEnd`). |
| `m92_service_channel_guard` | **Equivalent/unreachable.** `syncChannel()` sets the state to OFF whenever the channel becomes invalid (`-1`), and no OFF-to-WARMING path can run with `channel < 0`; the guard is defensive only. |
| `m94_noise_seed` | **Not a test gap.** It changes the xorshift seed used to synthesize the static/shot timbre; the wire format, lengths and state machine are unchanged. Pinning a PRNG waveform is not a behavioural contract (actual speaker audio is unverified on hardware). |
| `m98_begin_channel_fail_warm` | **Equivalent (control).** The mutation inserts `if(false) return false;`, dead code. It confirms the harness reports equivalence rather than false kills. |

## Release identities (verified on disk)

All values below were read from the files on 2026-12-24 (git hashes from
`git show`, hashes from `Get-FileHash` / SHA-256; the worktree ELF loadable and
normalized hashes were recomputed with
`C:\Users\sherv\AppData\Local\Temp\opencode\revc44-release-gate.py`).

### `definitive-qol` (main repo, HEAD at verification `326110bf`)

- Build stamp: `Dec 24 2026 23:03:48 UTC` (`build-wii/wii_build_stamp.h`)
- Embedded git sha: `g_GIT_SHA1 = "326110bf9d38fe6612b4eac29116685d9e3adca8"` (`build-wii/src/extras/GitSHA1.cpp`)
- ELF `build-wii/src/reVC.elf`: **37,147,080 bytes**, MD5 `D4CC09065263947927E5666B42425E6C`, SHA256 `B1CD4C06B770005CD3A7BC450719F39989208ACFBD6DD1F6ECF35DBEDDA2FE0B`
- DOL `build-wii/src/reVC.dol` and `dist/apps/reVC/boot.dol`: **5,390,192 bytes**, MD5 `D86609E912E9285D6A027C3682F35D25`, SHA256 `29172460227B44E55FE1D711ED968ED2A3C82B74CF90D739965C01743C473E68`
- (The main-repo ELF loadable SHA256 is `bac5cceefb9314d7e2f743620127ad1d2504835216c961378c16477b3a39b3d7`, 5,389,932 loadable bytes; normalized loadable SHA256 is `214d8824c65088c34bf098c43a34c17bc84bbd23a8da5305b76ef3b617700340`.)

### Rebased `coop-debug` (worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, HEAD at verification `08a514a8`)

- Build stamp: `Dec 24 2026 22:52:23 UTC` (`build-wii-release/wii_build_stamp.h`)
- Embedded git sha: `g_GIT_SHA1 = "08a514a8c4aa8a582d6277c5c59151dd1060a843"` (`build-wii-release/src/extras/GitSHA1.cpp`)
- ELF `build-wii-release/src/reVC.elf`: **37,451,544 bytes**
  - raw SHA256 `dad05d2390a771a240b5995d0d506250230dc9199dd9959640481b75d9f0e5ac`
  - loadable bytes 5,441,068; raw loadable SHA256 `4d6e599273d9750e3c13f1ecd5a4598990fe527713c4977d5dd45f025cd9b590`
  - normalized loadable SHA256 (build stamp and git sha replaced by NULs) `d6d0baaf5f8daabaedee04407e34618e2f332d1d219672b0ccaa0bf13d0d097f`
- DOL `build-wii-release/src/reVC.dol`: **5,441,360 bytes**, MD5 `712D0F01A20F829BA535B693E977A162`, SHA256 `BD6B84A3BEEF8C817ACAC18434AA4580916F35751003615D78E023B5687DBC40`
- `REVC_WII_MEMSET_GUARD=OFF`; the release gate reports `__wrap_ symbols: 0`, no `WII memguard` strings.
- Because REVC-59 changed only tests and docs (no `src/` file), no release rebuild was needed; the binaries above remain the build of `definitive-qol` `326110bf` and rebased `coop-debug` `08a514a8`, and `CMakeLists.txt` does not compile `tests/` or `docs/`.

## `coop-debug` rebase mapping (old -> new)

`coop-debug` was rebased onto `definitive-qol` (`326110bf`), taking the 71
co-op commits from the backup branch `backup/coop-debug-pre-definitive-qol`
(`0fb610f6`). Old hashes below are on the backup branch; new hashes are on
`coop-debug` in the worktree. All were verified with `git rev-parse`/`git log`.

| Unit | Old code -> new code | Old docs -> new docs |
| --- | --- | --- |
| REVC-52 | `89870b1d` -> `ea5601c9` | `e63c1810` -> `01c4fdc6` |
| REVC-53 | `7e6a45c6` -> `42e9e818` | `7df4f27e` -> `0b216d58` |
| REVC-54 | `f834684d` -> `025b8dd3` | `30c1bdeb` -> `ab632271` |
| REVC-55 | `26a535f3` -> `97322775` | `1be2690f` -> `89e5507c` |
| REVC-56 | `3b358f7a` -> `85f4828e` | `fe377a92` -> `d1cca5a5` |
| REVC-57 | `0fb610f6` -> `08a514a8` | (REVC-57 was a single debug commit; old hash only on the backup branch) |

**Note:** documentation inside the rebased co-op commits (notably
`COOP-REVIEW.md` and `DOLPHIN-DEBUGGING.md`) still cites the pre-rebase hashes
for REVC-52..56 (e.g. `89870b1d`, `3b358f7a`, `fe377a92`) and the pre-rebase
release sizes/stamps. Those hashes exist only on
`backup/coop-debug-pre-definitive-qol`, not on `coop-debug`; use the table above
when matching a doc citation to a commit on `coop-debug`.

## Hidden muted Dolphin evidence

No new Dolphin run was made in REVC-59 because no runtime source changed.

### Rebased `coop-debug` (`08a514a8`, worktree ELF)

Log:
`C:\Users\sherv\AppData\Local\Temp\opencode\dolphin-profile-revc27\Logs\dolphin-revc56-rebased-qol-clean2.log`

- 8,789 lines; exit 0; 0 fault markers (`Invalid read`, `Invalid write`,
  `VK_ERROR_DEVICE_LOST`, `HLE_OS...PANIC`, `CoreTiming...assert` all 0).
  (The 6 lines matching `ERROR`/`Exception` are Dolphin's own `Error reading MO
  file`, `generic_error_category`/`io_error_category`/`runtime_error` symbol
  names and the two shutdown `ISI exception at 0x00000000` lines; none are game
  errors. The 3 `FAIL` matches are Dolphin's cover-download 404 warnings.)
- Boot line: `Core\Boot\Boot.cpp:546 N[BOOT]: Booting from executable: C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf`
- Game identity line: `Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: dol 08a514a8c4aa8a582d6277c5c59151dd1060a843   built Dec 24 2026 22:52:23 UTC`
- Exact required lines found:
  `Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: health cheat healed=0xf health=100,100,100,100`
  `Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: armour cheat armoured=0xf armour=100,100,100,100`
- Shutdown: `Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----`

### QoL `definitive-qol` (`326110bf`, main-repo ELF)

Log:
`C:\Users\sherv\AppData\Local\Temp\opencode\dolphin-profile-revc27\Logs\dolphin-revc56-qol-speaker.log`

- 7,985 lines; exit 0; same 0 fault markers. The QoL build has no OSReport
  mirror, so the log has no `WII` OSReport lines; the boot line is
  `Core\Boot\Boot.cpp:546 N[BOOT]: Booting from executable: C:/Users/sherv/Desktop/Projects/reVC-Wii/build-wii/src/reVC.elf`
  and the log ends with `Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----`.
- The SD image's `sd:/apps/reVC/debug.log` (read with `revc45-sd.py get
  debug.log`; 50 lines) shows the build and a perf line:
  `[1065132405] dol 326110bf9d38fe6612b4eac29116685d9e3adca8   built Dec 24 2026 23:03:48 UTC`
  `[1065157710] WII perf: 600 frames 59.9 fps | frame 16.6ms worst 17ms | update 4.0 render 4.6 (skin 2.1, 10981 verts) gpu-wait 0.0 vsync-wait 7.9 | skin repeats 3 stalls 0 | players 4-4 state=9`
- The SD image was read only for this check; its `input-script.txt` and
  `autotest.txt` still match the restored originals (`revc58-check-sd.py`:
  `input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`).

## Existing documentation cross-check

- `README.md`: no Wiimote speaker claim to correct (searched for `speaker`,
  `RemoteSpeaker`, `PhoneCalls`, `WII_RMK`, `WII_PHN`).
- `DOLPHIN-DEBUGGING.md`: no Wiimote speaker claim to correct (only unrelated
  Wiimote/extension notes).
- `COOP-REVIEW.md` item 10 previously claimed "The remote speaker is player 1's
  channel 0 for everything" and that only gunshots checked
  `WiiPadRemoteIsPartners()`. That is stale: `WiiPadSpeakerChannel()` picks
  player 1's remote or the first partner remote, `speakerIsPlayerOnes()` gates
  all clip entry points in `WiiSpeaker.cpp`, `speakerCanPhone()` handles phone
  ownership, and `WiiSpeakerService` enforces it each frame. Item 10 was updated
  to point at this document and the current code.

## What is not covered

- **Real hardware speaker audio**: never heard on a real Wiimote; hardware
  validation is blocked. Dolphin runs are muted and cannot prove sound.
- The libogc alarm's exact packet pacing and the remote speaker enable timing
  are verified only against the host model in `tests/speaker_stub/`, not against
  a real Wiimote.
- The ADPCM waveform content (noise seed, tones, loudness) is not asserted by
  the host test; only lengths, flags, first-sample averaging, silence prefill,
  channel/state behavior and buffer lifetime are checked.
