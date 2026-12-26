# REVC-85: Wii user-track music boost volume, host test and release gates

Scope: the Wii stream-volume path left as an open audio parity gap after the
REVC-80..84 audio-stack units.  `cSampleManager::SetMP3BoostVolume` already
stored the in-game user-track "MP3 Boost" setting (0..65) in
`m_nMP3BoostVolume`, and the OAL/Miles backends apply it to non-effect music
streams:

```
if ( MusicManager.GetRadioInCar() == USERTRACK && !MusicManager.CheckForMusicInterruptions() )
    boostMult = m_nMP3BoostVolume / 64.f;
stream->SetVolume(m_nMusicFadeVolume*nVolume*(uint32)(m_nMusicVolume * boostMult + m_nMusicVolume) >> 14);
```

The Wii backend ignored it: `WiiAudioStreaming::ApplyVolume` always computed
`musicFadeVolume * volume * musicVolume >> 14` for non-effect streams, so the
slider in the audio options had no effect on user-track radio playback in a
vehicle on Wii.  The stored `m_nMP3BoostVolume` had no reader in
`sampman_wii.cpp`/`WiiAudioStreaming.cpp`.

**Result: one real audio-parity defect fixed** in
`src/audio/WiiAudioStreaming.cpp`, `src/audio/WiiAudioStreaming.h` and
`src/audio/sampman_wii.cpp`.  A `WiiAudioMusicBoostVolume()` hook returns the
stored boost setting only while `MusicManager.GetRadioInCar() == USERTRACK`
and there is no music interruption, otherwise 0.  The non-effect branch of
`WiiAudioStreaming::ApplyVolume` now applies the same
`(uint32)(music * boostMult + music)` scaling with `boostMult = boost / 64.f`
before the existing `>> 14` fade/master formula and `MAX_VOLUME` ceiling;
effect streams keep their unchanged formulas (`128` for streams 1/2,
`effectsFadeVolume` otherwise).  The fix is commit
`004a57153564e76651eeba3d66440c79ae647c05` on `coop-debug` (parent
`1b0fd58ebf5e408a3e966aadb47bb6b28cba6438`).  The extended
`tests/wii_audio_streaming_test.cpp` (228 checks) fails 11 checks against the
pre-fix source and passes 228/228 on the fix; all 25 host test files pass
(`count 25 failed 0`).  The curated mutation audit has 18 mutants: fresh
baseline each, 18/18 killed, 0 survivors, 0 proven equivalents.  The release
was rebuilt from the fix commit and all 13 hidden, muted release gates passed
(section 4).  SD was restored and verified before the runs, after every
Dolphin run and finally; this unit's profile logs and temp scratch were
removed after extracting compact evidence.

## 1. Release identities and fix commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `1b0fd58ebf5e408a3e966aadb47bb6b28cba6438` (`docs: record
  REVC-84 Wii audio length-cache atomic write, release gates and cleanup
  (REVC-84)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.
- Previous release was built from the REVC-84 fix commit `fa03323e`.
- The sandbox profile `dolphin-profile-revc27` was backed up before any
  Dolphin run as `revc85-profile-config-backup.zip` (12,573 B, SHA256
  `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`;
  `Config/` + `Wii/`).  The gate runner checks the profile configuration
  before every gate and restores it from this backup if an external cleanup
  resets it.
- Pre-change 25-file host baseline (`revc85-tests-before.txt`, 2,830 B,
  SHA256 `bb1d38cb64057631d6d3453bb4b71a689450de906da894c657d5f1e195639284`,
  identical to the REVC-84 final run): `count 25 failed 0`.

### 1.2 Defect and fix commit

`004a57153564e76651eeba3d66440c79ae647c05` (on `coop-debug`, parent
`1b0fd58ebf5e408a3e966aadb47bb6b28cba6438`):

```
fix: apply user-track music boost to Wii stream volumes (REVC-85)
```

`git show --numstat`:

```
9    2   src/audio/WiiAudioStreaming.cpp
5    0   src/audio/WiiAudioStreaming.h
18   1   src/audio/sampman_wii.cpp
121  0   tests/wii_audio_streaming_test.cpp
4 files changed, 153 insertions(+), 3 deletions(-)
```

Pre-fix `WiiAudioStreaming::ApplyVolume` (from
`1b0fd58ebf5e408a3e966aadb47bb6b28cba6438`) had:

```cpp
	if(m_effects[stream]){
		...
	}else
		volume = musicFadeVolume * volume * musicVolume >> 14;
	if(volume > MAX_VOLUME)
		volume = MAX_VOLUME;
```

`SetMP3BoostVolume` only assigned `m_nMP3BoostVolume`; no Wii code read it.
With `musicVolume=64`, fade/master `127`, stream volume `100`, pan center:
unboosted `127*100*64>>14 = 49` -> `98/98` at the stream; with the reference
boost of 64 (`boostMult=1`) it should be `127*100*128>>14 = 99` -> `198/198`
(and boost 32 with musicVolume 32 should be `32+(32*32/64)=48` ->
`127*100*48>>14 = 37` -> `74/74`).  Effects streams must stay unchanged.

The fix adds:

- `uint32_t WiiAudioMusicBoostVolume();` in `WiiAudioStreaming.h`.
- In `sampman_wii.cpp`: `#include "MusicManager.h"`, a file-local mirror
  `wiiAudioMP3BoostVolume` initialized/reset to 0 and updated by
  `SetMP3BoostVolume`, and the hook implementation:
  `if(MusicManager.GetRadioInCar() == USERTRACK &&
  !MusicManager.CheckForMusicInterruptions()) return wiiAudioMP3BoostVolume;
  return 0;`.
- In `WiiAudioStreaming::ApplyVolume`'s non-effect branch: read the hook,
  when non-zero compute `float boostMult = boost / 64.f;` and
  `music = (uint32)(music * boostMult + music);`, then the existing
  `musicFadeVolume * volume * music >> 14` and `MAX_VOLUME` clamp.  Effect
  branches, pan math and the stream setter mapping (`left*2/right*2`) are
  unchanged.

The existing `MAX_VOLUME` clamp is kept: the Wii ASND voice volume is capped at
255, so a boosted result that reaches full scale saturates at existing full
volume; the boost is realized exactly at lower master/stream volumes (as
pinned by the host test) and raises higher ones up to the same ceiling.  This
is a source-level parity fix, not a claim of audible/hardware validation.

### 1.3 Host baseline, fixed test and mutation audit

`tests/wii_audio_streaming_test.cpp` now provides a test stub for
`WiiAudioMusicBoostVolume()` (`g_musicBoostVolume` reset in `resetGlobals`),
and adds:

- `scenario_music_boost_wiring`: reads `src/audio/sampman_wii.cpp` and checks
  the required `MusicManager.h` include, stored-volume update, user-track
  condition, interruption guard and active-volume return.
- `scenario_music_boost_volume`: with the active hook set, checks boost 64
  (`198/198` on all three streams), inactive (`98/98`), partial boost 32 with
  musicVolume 64 (`148/148`), boost 32 scaling musicVolume 32 (`74/74`),
  effects stream 1 (`198/198`) and stream 0 (`196/196`), and pan 0/127 with
  boosted volume (`198/0`, `0/198`).

Host results:

- Pre-fix source with the final 228-check test
  (`revc85-newtest-baseline.txt`, 1,450 B, SHA256
  `8ce08bd3432dd15e24a29cc337774c6518a64eb90c8ec9c9a1fbb130f7d02f43`):
  **228 checks, 11 failures - FAILED**.  All failures are the boost-active
  (`98/98` vs `198/198`), boost-half (`98/98` vs `148/148`), boost-scaled
  (`48/48` vs `74/74`) and boosted-pan (`98/0` vs `198/0`, `0/98` vs
  `0/198`) checks; inactive/effects checks pass on both.
- Fixed source (`revc85-newtest-fixed.txt`, 64 B, SHA256
  `092cd717e65578d8a19199f608100ecb0c656c8ca61f77aafdd35f5b77f990b7`):
  **228 checks, 0 failures - all tests passed**.
- All 25 host test files pass via `revc67-tests.sh`, `count 25 failed 0`
  (`revc85-tests-final.txt`, 2,830 B, SHA256
  `56b1142ea40a4b2e1c8c2a61efce6b6957eec50676667f3a88ace212a5675fca`;
  `wii_audio_streaming_test` 228/0).

Mutation audit `revc85-mutate.py` (fresh baseline compile/run for every
mutant in a temporary tree, both changed production sources copied and
hash-checked unchanged after the audit):

- 18 mutants, **18 killed, 0 survivors, 0 proven equivalents**:
  `S01_drop_boost_hook`, `S02_ignore_boost_value`, `S03_wrong_boost_divisor`,
  `S04_boost_replaces_music`, `S05_always_double_music`,
  `S06_boost_off_by_one`, `S07_inverted_boost_condition`,
  `S08_boost_replaces_music_value`, `S09_add_boost_linearly`,
  `S10_music_shift_15`, `S11_fixed_boost_64`, `S12_boost_applied_to_effects`,
  `W01_drop_musicmanager_include`, `W02_boost_state_not_stored`,
  `W03_wrong_user_track_condition`, `W04_inverted_interruption_guard`,
  `W05_return_zero_boost`, `W06_drop_user_track_condition`.
- Restored production/test hashes: `WiiAudioStreaming.cpp`
  `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6`,
  `WiiAudioStreaming.h`
  `2beb3b1876d8dca8171b0e0d151db184b87e4a3cf3bc5411054c40c8612f69db`,
  `sampman_wii.cpp`
  `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae`,
  `wii_audio_streaming_test.cpp`
  `0ff23cfc6a06bde85872faf367b83b8c075bbc819dab37404aa5dd06b45adb04`.
- Evidence: `revc85-mut-results.json` (14,251 B, SHA256
  `cec481f8befd729192b8708e43b35eff5ccd608bdfa9731d316ef5325cb5f811`),
  `revc85-mut.log` (4,854 B, SHA256
  `1fe7e5df64a8cbf254234ecf8b63bf87538f2bdcd4300bc912b5284e464328ad`),
  `revc85-mutate.py` (11,290 B, SHA256
  `7a625f7c4dbf29df15f38df81e82e8d848b6480d3192f3c59d80e582429fa6ca`).
  The old-source baseline run inside the audit reproduced **228 checks, 11
  failures**.

## 2. Audit findings

| Subarea | Finding | Action |
|---|---|---|
| `sampman_wii::SetMP3BoostVolume` / Wii stream volume | Stored `m_nMP3BoostVolume` had no reader on Wii; the user-track boost setting was silently ignored while OAL/Miles apply it. | **Fixed** in `004a5715`: mirror stored in `sampman_wii.cpp`, active boost exposed by `WiiAudioMusicBoostVolume()` only for `USERTRACK` without a music interruption. |
| `WiiAudioStreaming::ApplyVolume` non-effect branch | Music formula omitted `(uint32)(musicVolume * boostMult + musicVolume)`. | **Fixed** in `004a5715`: same boost scaling as OAL/Miles before the existing shift/clamp; pan splitting and `left*2/right*2` mapping unchanged. |
| Effects branches | OAL/Miles intentionally leave effects streams unboosted (`128` for streams 1/2, `effectsFadeVolume` otherwise). | Audited unchanged; host checks pin `198/198` and `196/196` with boost active. |
| `WiiAudioStream` / decoder / cache / SFX / speaker | REVC-80..84 code unchanged; the boost hook only affects stream volume application. | Audited unchanged; no new defect in scope. |
| `MusicManager` / `SampleManager` wiring | `SetMP3BoostVolume` is called from `DMAudio`/`AudioManager` on preferences and menu changes; `GetRadioInCar()` and `CheckForMusicInterruptions()` are the exact condition used by OAL/Miles. | Wired in `sampman_wii.cpp`; source-text-checked in the host test and compiled in the Wii release. |

Remaining low-risk observations / limits: real Wii hardware, audible output
and real Wiimote speaker remain unvalidated (Dolphin is hidden and muted);
the `MAX_VOLUME` clamp limits boost at full-scale ASND volume as noted above;
the 13 gameplay gates exercise audio init and streaming but do not select a
user-track station in a vehicle, so the boost wiring is proven by the host
test/baseline/mutation plus release compile rather than a gameplay gate;
ASND IRQ timing vs `StopVoice`, WAV/ADPCM malformed edge cases, MPEG
decode/seek/close, cache FAT durability, non-Wii backends and save/replay
content beyond the gates remain as previously recorded in REVC-80..84.

## 3. Rebuilt release (from `004a5715`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc85-build-release-final.log`: 1,283 B, SHA256
`73eecba070529f5cb51063c079a5b8df8d1e6e36c5c3bd957f5705142bd7be32`.
The configure log shows `Building reVC GIT SHA1:
004a57153564e76651eeba3d66440c79ae647c05`; the build recompiled
`audio/WiiAudioStreaming.o`, `audio/sampman_wii.o`, `wii-port/wii_game.o` and
`extras/GitSHA1.o`, relinked the ELF and regenerated the DOL.

- ELF `build-wii-release/src/reVC.elf`: **37,529,212 B**, MD5
  `C4E9DF93FD39BD108C6182D878856148`, SHA256
  `9ceb3217ca0b7a0318796f905425699ca63cb12be1c7b6fa8ac736de3d540d6f`.
- DOL `build-wii-release/src/reVC.dol`: **5,454,800 B**, MD5
  `408E7FB3BC27DA6AEBE9849D38D5DA47`, SHA256
  `5c4acb3e9ed48ec5321d3bc27a12871cc9cf918cbc50c0e0f4d901bf4ad63091`.
- Against the REVC-84 release (37,525,080 B ELF / 5,454,288 B DOL): ELF
  **+4,132 B**, DOL **+512 B**, loadable **5,454,524 B** (**+524 B** vs
  5,454,000 B).
- Release gate `revc85-release-gate.txt`: 968 B, SHA256
  `6f668c2b1b504400c09196fed26cb2eff789e9453c5214bbf8e0df034eddc46f`;
  stamp `'Dec 26 2026 14:11:39 UTC'`, git SHA
  `004a57153564e76651eeba3d66440c79ae647c05`, raw loadable SHA256
  `f14eed2fe5c6cabd3a40e2177a857cf8e55a7aab6f193d7a9fe556833abb0092`,
  normalized loadable SHA256
  `52f41ca19f86cc3ba0560e7d93bb08f574b07db0c50cb0cf8039fc294cf64712`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 4. Release gates, SD and profile

### 4.1 Harness and profile

All 13 gates ran hidden and muted on the clean rebuilt `004a5715` ELF with the
established harness (`revc85-run.ps1`, identical content to `revc84-run.ps1`):
Dolphin `-b -e reVC.elf -u dolphin-profile-revc27` with
`Dolphin.DSP.Backend=No Audio Output`, `Muted=True`, `Volume=0`,
`WiiSDCard=True`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`,
`WriteLogToFile=True`, `WiimoteEnableSpeaker=True`, hidden
(`-WindowStyle Hidden`), and the 120 s post-close teardown grace.  The runner
`revc85-run-gates.py` used the same 13 input pairs as REVC-77..84; the profile
configuration was checked before each gate and did not need restoring from
`revc85-profile-config-backup.zip` (12,573 B, SHA256
`3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`).  The
shared SD baseline was restored through `revc73-restore-sd.py` and verified
with `revc58-check-sd.py` before the runs
(`revc85-sd-before-restore.txt`, 883 B, SHA256
`1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`;
`revc85-sd-before.txt`, 169 B, SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`),
after every recorded run (each normal console record contains
`SD_RESTORED_VERIFIED` with the expected baseline hashes), on resume and
finally.

### 4.2 Gate outcomes (each gate's only clean run, no retry)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc85-gate-hd` | `revc64-input-script.txt` `b23831e3…` / `revc64-autotest.txt` `d140d842…` | 191.9 s | 1,495,930 / 16,256 / `d2295b9868b44575b73cdf5674f00c4a8dd4831cc43afde7385f42e4afe3fc03` | 150 s played, quitting; replay save-to-HD/load-from-HD path=sd:/apps/reVC/replay.rep; replay ended frames=474 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 at t=85016 / load valid=1 at t=95009 |
| `revc85-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac16…` / `revc67-autotest.txt` `e1535c1a…` | 140.8 s | 1,314,987 / 14,169 / `e7db64c1226a216b197a33c16e1d0a9e7cfec9c7f04aeeefb3898b2265c69b5b` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc85-gate-hideout4` | `revc67-input-script.txt` `aac6d169…` / `revc67-autotest.txt` `e1535c1a…` | 136.7 s | 1,178,051 / 12,841 / `df6f945d8640ed707c4f3a1cc8f11d3753de94a0ad214e7f539a60a0a0f8f577` | 120 s played, quitting; garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27528; full branch stored=4 max=4 door=1 nearDoor=1 at t=30030; full message GA_21 at t=102035 |
| `revc85-gate-idx0` | `revc68-wider-idx0.txt` `629495cd…` / `revc68-autotest60.txt` `e2111cc5…` | 76 s | 1,086,399 / 11,605 / `ce9af5ad19ce0841ea8d1d4da29504aa4b5cc3b0e9e10ee4a5fa7628adaea40b` | 60 s played, quitting; garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18354; full message GA_21 at t=39558 |
| `revc85-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab50…` / `revc68-autotest60.txt` `e2111cc5…` | 76.6 s | 993,490 / 10,642 / `eb935518bc19c235155dc30f8eccbec427de193bf524dc6f38a5cc4cf62471ff` | 60 s played, quitting; garage type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18799; full message GA_21 at t=40003 |
| `revc85-gate-idx6` | `revc68-wider-idx6.txt` `afe61475…` / `revc68-autotest60.txt` `e2111cc5…` | 83.4 s | 1,065,724 / 11,400 / `f09867526ac35935674254a0205b1b5eac325ae1fe14380d0a36031fd631647c` | 60 s played, quitting; garage type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18451; full message GA_21 at t=39655 |
| `revc85-gate-koth` | `input-script-koth.txt` `7ea6ace6…` / `revc46-autotest-140.txt` `20ad30b4…` | 176.7 s | 1,692,561 / 18,300 / `1b06332c3a397b86f9e126fbc79e1124782033f765537106a5c9c670548bf2d6` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc85-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac1…` / `revc46-autotest-200.txt` `3659e0a6…` | 221.4 s | 1,903,109 / 20,653 / `6da10a6faaaf076443fd3757be1d8b3eb2205f4ac293e4bf89184d67ac9a9cea` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc85-gate-toyrace-driven` | `revc71-rc-drive.txt` `f0926101…` / `revc46-autotest-200.txt` `3659e0a6…` | 218.5 s | 1,856,550 / 20,154 / `3a26a3953138c081b9edd0861ed23bb9a096b3ad7b98e6039414d9c02949f2f9` | 200 s played, quitting; rc race on; to player 3, +$1000; rc race off (over) |
| `revc85-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d0…` / `revc46-autotest-140.txt` `20ad30b4…` | 170.6 s | 1,147,955 / 12,564 / `529aa47090ef3e9268424c74a46817e10b26239af1987813be15e6a5410beeba` | 140 s played, quitting; dance-off, 65 hits; prompts jump=96 duck=99 nod=101; to player 1, +$1130; off (over) |
| `revc85-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572…` / `revc46-autotest-360.txt` `2d3bd875…` | 381.9 s | 2,809,092 / 30,915 / `3bc3b89380da2c8526a4d18f3995f57c6a24515c624b36b30e812b5821f90ba0` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; run off (delivered); party wall is back |
| `revc85-gate-cnr` | `input-script-cnr-play.txt` `febf15ca…` / `revc46-autotest-100.txt` `6610fac6…` | 113.1 s | 1,063,169 / 11,541 / `a2a7bc48d38c3cc16963fc9b23a5fd36da3966b7d17dcaad3f33ff25b535ac80` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc85-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559b…` / `revc46-autotest-200.txt` `3659e0a6…` | 221.3 s | 2,071,920 / 22,307 / `6af0a9f3919c1c413a7b49c9dc4c8d34a0eeaafc9ca40298ad696e0e031b8222` | 200 s played, quitting; cop shift on; case open; case lost (leash); cop shift off (siren off); party wall is back; drive geo base=0.870 z=14.642 colz=-0.81,-0.81,-0.81,-0.81 nz=1.00,1.00,1.00,1.00 ratio=0.88,0.88,0.88,0.88 spring=0.45 line=0.80 t=176761 |

Total gate elapsed time: **2,208.9 s** (sum of the 13 completed run elapsed
times, including `idx0`'s 76 s from `revc85-run-idx0.txt`).  Every gate was
`killed=False exitCode=0`, had `faults=0 shutdown=1`, contained
`WII init: DMAudio done`, both expected `WII autotest:` lines, and the
expected gameplay outcome above; no timeout, hang, teardown stall or retry
occurred.

Interruption/resume: the first runner invocation completed `hd`, `garage`,
`hideout4` and `idx0` cleanly.  The host cancelled the background wrapper
during `idx0`; the detached runner child finished the complete `idx0` log and
wrote `revc85-run-idx0.txt`, then exited before recording the final `idx0`
console line or performing the post-run SD step.  `hd`, `garage` and
`hideout4` were recorded in `revc85-gates-console.log`; `idx0`'s complete
clean log was audited directly (never rerun).  Before resuming, the shared SD
baseline was restored through `revc73-restore-sd.py`
(`revc85-sd-resume-restore.txt`, 883 B, SHA256
`1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`) and
verified with `revc58-check-sd.py` exit 0 (`revc85-sd-resume-check.txt`,
169 B, SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`).  The
remaining nine gates (`idx3`, `idx6`, `koth`, `toyrace`, `toyrace-driven`,
`danceoff`, `smuggling`, `cnr`, `copshift`) then ran cleanly in one resume
batch (`revc85-gates-console-rest.log` and
`revc85-gates-summary-idx3-idx6-koth-toyrace-toyrace-driven-danceoff-smuggling-cnr-copshift.txt`).
Full input hashes and outcome lines are in `revc85-gates-evidence.txt`;
per-gate runner records are in `revc85-run-*.txt`.

### 4.3 Records, SD verification and cleanup

- Runner console `revc85-gates-console.log`: 3,333 B, SHA256
  `ff2dcab0eb44954c5cec611d66267de7066a257200485d23b9dc777e8367510d`;
  resume console `revc85-gates-console-rest.log`: 9,707 B, SHA256
  `4bebe1cc444ea42584fc996ca33304a9b362347cfd40d17d56054e241871e59b`;
  resume note `revc85-gates-resume-note.txt`: 1,735 B, SHA256
  `dad9964cc55aef88e28c0bcd1e02d09f2ae495aa80a5bd9084ffc4f682f1d29c`;
  resumed-gates summary
  `revc85-gates-summary-idx3-idx6-koth-toyrace-toyrace-driven-danceoff-smuggling-cnr-copshift.txt`:
  4,203 B, SHA256
  `01536a5bbe57453063d78dc5f98344608620aaa5252256127655048b579959bd`;
  extracted evidence `revc85-gates-evidence.txt`: 17,291 B, SHA256
  `fc9291275052039fb5ca469f13a5feb55f6c380217b016678cda1e0b0cac18e7`;
  profile log manifest `revc85-log-manifest.txt`: 1,628 B, SHA256
  `3861a197d4021adf47732bae57c1045d86300cd8dc6d368f3c276af806b17a9e`
  (14 files, 21,750,857 B: 13 gate logs 19,678,937 B plus `dolphin.log`
  2,071,920 B, a copy of the last run `copshift`).
- No Dolphin process for this unit remained (own-profile process count 0);
  the profile `Logs` directory is empty.  The 14 profile logs were removed
  after the manifest and extracted evidence; all compact evidence files are
  listed in `revc85-evidence-manifest.txt` (39 files, 3,703 B, SHA256
  `5308cda39eec4d40214b309ac6c8720a12c391596aa80c8997f0167d26eab608`).
- The profile `Config/` and `Wii/` directories remain in place with the gate
  settings intact (`Dolphin.ini` SD path/card/SI1/WiimoteEnableSpeaker,
  `Logger.ini` WriteToFile, `WiimoteNew.ini` Nunchuk).
- Final SD restore/verify `revc85-sd-verify.txt`: 169 B, SHA256
  `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`
  (exit 0): `/APPS/REVC/input-script.txt` 1,088 B
  `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `/APPS/REVC/autotest.txt` 5 B
  `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
- Cleanup record `revc85-cleanup.txt`: 1,709 B, SHA256
  `2d295094be2c5666946689000a3193fe4fd3bc40f439dc34c8345f9b2fe45fa3`.
  Removed 14 profile logs (21,750,857 B); temp/opencode scratch removed
  (`revc85-baseline/` 3 files 408,366 B, `revc85-fixed-test/` 1 file
  351,098 B, `revc85-mut/` 94 files 14,694,553 B, three empty local test
  build logs, plus 2 `__pycache__` bytecode files including
  `revc85-gates-evidence.cpython-313.pyc` 6,898 B; recorded scratch
  15,460,915 B); `D:/PortalData/temp` had no `revc85*` entries.  The
  pre-existing untracked `build-log.txt` and `build-wii-release/` were not
  staged, reverted or deleted; `DISPATCH-LEDGER.md` was not edited.
- `RELEASE-IDENTITY.md` and `CHANGELOG.md` (created in REVC-84) are updated
  with the current REVC-85 release identity and entry.

## 5. Cleanup and not covered

Cleanup and final SD/process verification are recorded in section 4.3 and
`revc85-cleanup.txt`; the final SD baseline is verified with exit 0 and no
own Dolphin remains.

Not covered: real Wii hardware and audible output (Dolphin is hidden and
muted, so no audible, wall-clock audio-render or real Wiimote speaker claim
is made).  The 13 gameplay gates exercise audio-stack initialisation and
streaming, but none selects a user-track radio station in a vehicle while
changing the in-game MP3 Boost slider, so the boost wiring/condition and
stream-volume formula rest on the 228-check host test (stub for the hook plus
source-text checks of `sampman_wii.cpp`), the 11-failure pre-fix baseline,
the 18 killed mutants and the release compile rather than a gameplay gate.
The existing `MAX_VOLUME`/ASND ceiling limits boost at full-scale volume.
ASND IRQ timing versus `StopVoice`, WAV/ADPCM malformed edge cases, >32 KB
IMA block handling, MPEG decode/seek/close, cache FAT durability across power
loss, non-Wii audio backends, and save/replay content beyond the gates remain
as previously recorded in REVC-80..84.
