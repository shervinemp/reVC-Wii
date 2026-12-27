# REVC-93: Wii IMA ADPCM full-group decode fast path

Scope: native audio-decoder optimization in `src/audio/WiiAudioDecoder.cpp`
and its host equivalence test in `tests/wii_audio_test.cpp`.  This continues
the REVC-92 optimization direction (performant native implementations and
fast paths in understood audio hot loops, guarded by exactness/equivalence
evidence).  It is not multiplayer polish.  After this unit the REVC lane is
paused per the 2026-12-26 user directive: the base game is considered good,
so REVC work stops here unless a multiplayer-polish scope is requested.  The
unit was rounded out to a committed code/test pair, release build, evidence,
documentation and push; the full 13-gate Dolphin sequence was not completed
(1/13 gates passed, attempts and limits recorded below).

## 1. Commit and code change

- Branch `coop-debug`, optimization commit
  `d664f123acfed3cdd0a282e8b46c22b934643bda` (parent
  `e7c9029aa4fdd3d2337406fc9720511946c3fa68`, REVC-92 docs), 2 files,
  +101 lines:
  - `src/audio/WiiAudioDecoder.cpp` +28: when `m_imaGroupSample == 0 &&
    groupFrames == 8` (a complete 8-sample IMA group), decode the whole group
    directly instead of walking per-sample/group logic.  For each channel it
    loads `m_imaStates[channel]` into a local `ImaState`, walks the four packed
    bytes of `group + channel * 4`, decodes low nibble then high nibble via
    `decodeImaSample`, writes with frame stride `m_channels`, stores the state
    back, advances `framesDecoded += 8`, `m_imaFrame += 8` (block wrap at
    `m_samplesPerBlock`) and `m_imaGroup++`, then continues.  Partial groups,
    other group-frame counts and non-IMA paths keep the existing loop.
  - `tests/wii_audio_test.cpp` +73: new
    `scenario_decoder_wav_ima_partial_group_resume` writes a 520-byte-block
    stereo IMA WAV fixture (`revc93-wav-ima-partial.wav`, rate 1000,
    `makeImaBlock(2, blockSize, 0x93AB)`), compares against
    `refDecodeImaBlocks`, then decodes through a `WiiWavDecoder` with varied
    small capacities (4..62 frames) across 512 calls so full groups use the
    new path while the final partial group exercises the unchanged fallback;
    it checks PCM equality, frame counts, `Tell`, end-of-stream `Decode`
    returning 0, `Seek(0)` followed by single-call decode, byte equality, and
    zero live allocations/double frees.  Registered in `main` after
    `scenario_decoder_wav_ima_blocks`.
- Fixed source hashes:
  - `src/audio/WiiAudioDecoder.cpp` 18,382 B, SHA256
    `8a5125c96689fa5f3dec276036c5a7be923ea30ff213411d4f3e5125ea72cc56`
    (parent blob 18,076 B SHA256
    `fb6b780ce3363b6b9449e48633460bc9a237f64d6128192f88cdd56b89ded724`).
  - `tests/wii_audio_test.cpp` 61,886 B, SHA256
    `2c2338728a8ae331a6917507eebe59a8fb2831b8b39f73c170df789f53ec53bb`.
  - `src/audio/WiiAudioStream.cpp` unchanged 14,792 B, SHA256
    `de19fae35bc9425cb241e5204204523e0b642055ede342bb93312745338ecaf5`.
- No wall-clock, frame-time or audible-quality claim is made.  The fast path
  is a structural decode-loop change proven equivalent by the host tests,
  differential/mutation audit and release build; real Wii hardware/audible
  audio remains unverified.

## 2. Host tests, equivalence and mutation audit

- New test compiles `WiiAudioDecoder.cpp` directly against the test audio
  stubs (`WII_AUDIO_DECODER_SOURCE`); `revc93-baseline-build.sh` (498 B,
  SHA256 `51291f152b048a8faa65f87d5edbb837b87833dc2dc452bf3ecb08192e8fdaa1`)
  compiles the same final test against the parent decoder snapshot.
- Parent-source baseline: **298 checks, 0 failures** (`revc93-newtest-baseline.txt`
  53 B SHA256 `68c1ae2c22f378dde8f3962914b3230225c634f309ee0c29cce81a1583165ce2`).
- Fixed source: **298 checks, 0 failures** (`revc93-newtest-fixed.txt`
  54 B SHA256 `30495818eee61ecbd45d16764504f308866a4a1603d799c26b303f6abf7fb4f8`).
  Both passing is the expected equivalence baseline for a semantics-preserving
  optimization; the partial-group/resume scenario pins fallback behavior and
  the differential/mutation audit pins the fast-path behavior.
- Full host suite (`count 25 failed 0`): pre-change `revc93-tests-before.txt`
  7,089 B SHA256 `28274189e1573da4dcfe577e6276f2e3c64cce0902d984d622503d0d12947bc3`
  (`wii_audio_test` 286 checks); final `revc93-tests-final.txt` 7,089 B SHA256
  `c029473231c3c2cf2fd52dc2d8f09ae2bf2e00298597aab654d2c82696f71e40`
  (`wii_audio_test` 298 checks, +12; all 25 test exes exit 0, failed 0).
- Mutation audit `revc93-mutate.py` 8,701 B SHA256
  `6746b6d5df9f5b33cd34677a0b9313b5330f6fbfc7be12664b3119679bcf66ce`:
  **15 curated mutants, 14 killed, 1 proven equivalent
  (`K15_disable_fast_path`), 0 survived, 0 compile-fail/timeout**.  Killed
  mutants cover fast-path strip channel, nibble swap, high/low misuse, state
  store/reset, pair count, frame stride, group advance, frame count, fallback
  nibble/resume/channel-offset and channel-loop coverage; results
  `revc93-mut-results.json` 17,226 B SHA256
  `384953c1ab0c41dc42405ee67f6cc1bc3f76e00b82c89e5cb62f3aff705dbb3c`, log
  `revc93-mut.log` 5,147 B SHA256
  `5980fa257b84453fbec3309d931ce5bc912529c21275602c791dd377d5ef310a`.
  Restored files matched `WiiAudioDecoder.cpp` `8a5125c9...`,
  `WiiAudioStream.cpp` `de19fae3...`, `wii_audio_test.cpp` `2c233872...`.

## 3. Release build

- Rebuilt in `build-wii-release/` from commit `d664f123` (git SHA embedded
  `d664f123acfed3cdd0a282e8b46c22b934643bda`; build log
  `revc93-build-release-final.log` 1,210 B SHA256
  `fdbf7eb5075013f02a6fcae1441d24d4fed06c0e4b2fb834d260748b0ce14ad0`;
  build stamp `'Dec 26 2026 21:58:35 UTC'`; `CMAKE_BUILD_TYPE=Release`,
  `REVC_WII_MEMSET_GUARD=OFF`, OAL audio, GX librw platform).
- ELF `build-wii-release/src/reVC.elf`: **37,533,544 B**, MD5
  `F02B1872F5005ED13271908341391273`, SHA256
  `283fd628d002dd566dcb17dc568d2f205f0f9e7240646808b6f31cb449b88142`
  (+636 B over REVC-92).
- DOL `build-wii-release/src/reVC.dol`: **5,455,664 B**, MD5
  `720F6708317D5004A019F9ADD1A32867`, SHA256
  `0b2d7cbee6445078b5c29cf62fce98706993f1aef00ef5325278a543388d345c`
  (+256 B over REVC-92).
- Release gate record `revc93-release-gate.txt` 978 B SHA256
  `17d7ba827b4c43f5d3ec3b84872d33d45e325ae2dacae73c46a84bc6d40aa99c`:
  loadable bytes 5,455,384, raw loadable SHA256
  `45365934f27beaab5a13bb721a17e04465fd161b6809e4579d5214a4737ae146`,
  normalized (stamp + git SHA replaced by NUL) SHA256
  `52d6f759c642f4dc83c4b4f379454f0affee5147ff17868907a38172bacec9cb`,
  `__wrap_ symbols: 0`, no `WII memguard` string.
- No direct DOL boot was attempted in this unit; the accepted Dolphin gate
  ran `build-wii-release/src/reVC.elf` from this release build.

## 4. Partial Dolphin gates, SD restore and cleanup

- Fresh private profile `dolphin-profile-revc93` seeded from the retained
  REVC-92 config/Wii backup (`revc93-profile-config-backup.zip` 12,573 B
  SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`);
  hidden runner `revc93-run.ps1` (3,601 B SHA256
  `10a7a009cb7b3b0acb37333244a154baf55ae63dc8992d68813de26f54a99011`)
  used `-WindowStyle Hidden`, own PID only, `No Audio Output`, `Muted=True`,
  `Volume=0`, `ConfirmStop=False`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`,
  250 ms visible-window probe, fault stop check and 120 s post-close grace.
  Gate driver `revc93-run-gates.py` 7,439 B SHA256
  `d1f63eed1f83539c8198d1310e89fea971e6357a2840287c8a8d666cf71efbc5` loads
  the REVC-64 input and autotest scripts and checks `killed=False exitCode=0`,
  `maxVisibleWindows=0`, 0 fault markers, `Shutdown complete` 1 and autotest
  output.  The intended sequence is the same 13 hidden muted gates used by
  REVC-92 (`hd`, `garage`, `hideout4`, `idx0`, `idx3`, `idx6`, `koth`,
  `toyrace`, `toyrace-driven`, `danceoff`, `smuggling`, `cnr`, `copshift`).
- **Attempt 1 (interrupted by 600 s per-gate limit under host load):**
  `revc93-gate-hd` pid 34664 killed=True, 600.5 s TIMEOUT,
  `maxVisibleWindows=0`; log 1,061,221 B SHA256
  `49c73667dcb26d70e27e3295b9fb8f115e30f26d2621afd68f37680748336d29`,
  `WII autotest: 1`, `WII replay: ended 1`, `Shutdown complete 0`,
  `Invalid read 0`, `Invalid write 0`, `PANIC 0` (no game fault; host load).
  Note `revc93-gates-attempt1-note.txt` 189 B SHA256
  `a57bc3bc70263a730f6092a9c436f0b05af30196734b7008a9e0530731566fe5`;
  console `revc93-gates-console-attempt1.log` 877 B SHA256
  `40ac83aef2404d766ed6c602572644ba65bc0ab41457531cdc472428e777f71c`.
  SD restored/verified before retry.
- **Attempt 2 (fresh profile, stopped after post-close stall):**
  `revc93-gate-hd` pid 18176 killed=True, 330.2 s elapsed,
  `maxVisibleWindows=0`, runner message "Dolphin still alive 120 s after ES:
  Close"; log 1,426,802 B SHA256
  `8b540113ae6a28553071bace9c5ff27d118e4e0f3e14edb74edac395ee95e201`,
  `WII autotest: 2`, `WII replay: ended 1`, `ES: Close 1`,
  `Shutdown complete 0`, `Stop CPU 1`, `Invalid read 0`, `Invalid write 0`,
  `PANIC 0` (no game fault; Dolphin stalled at Stop CPU under host load).
  Note `revc93-gates-attempt2-note.txt` 216 B SHA256
  `454661031a0d467341243d780a8f50fea8dd88fc3df0d83a46eeb21bd61c0645`;
  console `revc93-gates-console-attempt2.log` 921 B SHA256
  `3b43cd8fd6e8444b2c61d9866ac6fb46f744a8c732f14023dc1287ae2ba435d7`.
  SD restored/verified before retry.
- **Attempt 3 (fresh profile, accepted `hd` gate):**
  `revc93-gate-hd` pid 14376 **killed=False exitCode=0**, 194.8 s,
  `maxVisibleWindows=0`, accepted run record `revc93-run-hd.txt` 215 B
  SHA256 `5aa74e8b0b9fc4b824f5ea261a65676e50a4aa917aac9d759b9e4238e3acb3cb`;
  log 1,466,045 B SHA256
  `93601b748b4b24ae9af9771659a9f52f4f31187be93424b0ccf43e165ddb15d1`,
  15,124 lines, `WII autotest: 2`, `WII replay: ended 1` (frames=473,
  player_peds=4, partner_peds=3), `ES: Close 1`, `Stop CPU 1`,
  `Shutdown complete 1`, `Invalid read 0`, `Invalid write 0`, `PANIC 0`;
  autotest lines `4 player(s), 150 s of free roam, then quit` and
  `150 s played, quitting`.  Note `revc93-gates-attempt3-note.txt` 629 B
  SHA256 `cf2f46cc57fcf45449ef276302ba5610c9801720d5e77b263539b002bb95b41c`.
  After this accepted `hd` pass the driver was interrupted by the user
  directive to stop non-multiplayer REVC work; the remaining **12/13 gates
  were not run** for REVC-93.  This is partial release coverage compared with
  REVC-92's complete 13-gate run and is recorded as a limit, not hidden.
- Shared SD image baseline restored with `revc73-restore-sd.py` and checked
  with `revc58-check-sd.py` (exit 0) after the interrupted run and again at
  final cleanup: `/APPS/REVC/input-script.txt` 1,088 B SHA256
  `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `/APPS/REVC/autotest.txt` 5 B SHA256
  `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
  Final records `revc93-sd-final-restore.txt` 883 B SHA256
  `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`,
  `revc93-sd-final-verify.txt` 169 B SHA256
  `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`.
- Cleanup record `revc93-cleanup.txt` 635 B SHA256
  `6721b51cafee2204cc7a0014a216735ab610327e737f50766b01cdecae8a2771`:
  removed 4,010,107 B of scratch/profile — private profile
  `dolphin-profile-revc93` (39 files, 3,347,163 B), baseline test exe
  (322,501 B), baseline source copy (17,430 B), fixed test exe (323,013 B),
  empty mutation dir and two empty build logs.  No own REVC Dolphin/Python
  process remained.  Pre-existing untracked `build-log.txt` and
  `build-wii-release/` were not staged, reverted or deleted (the release
  ELF/DOL in `build-wii-release/` are the rebuilt REVC-93 outputs).
  Retained compact `revc93-*` evidence files under Temp/opencode; prior
  REVC-91/92 evidence untouched; `DISPATCH-LEDGER.md` is edited only by the
  parent session.

## 5. Not covered / limits

- REVC lane is paused after REVC-93 per user directive; base game is accepted
  and no further REVC unit should be dispatched unless it is explicitly
  multiplayer polish.
- Real Wii hardware, console audio/audible output and physical controllers
  remain unverified; all Dolphin runs were hidden and muted (`No Audio
  Output`, `Muted=True`, `Volume=0`).
- No wall-clock/frame-time benchmark on this loaded host; structural fast
  path + equivalence + mutation evidence only.
- Only 1/13 Dolphin gates (`hd`) completed on the rebuilt ELF in attempt 3;
  attempts 1/2 hit host-load timeout/Stop-CPU stall with no game fault and
  the remaining 12 gates were not run.  The earlier 12 gates from REVC-92
  cannot substitute for REVC-93 code change verification.
- Host test fixture covers one stereo IMA partial-group/whole-group WAV; it
  compiles `WiiAudioDecoder.cpp` directly with stubs, not full ASND/stream
  stack.  Partial groups, mono/multi-channel variants beyond the fixture and
  malformed IMA streams are not exhaustively fuzzed; the fast path is limited
  to `m_imaGroupSample == 0 && groupFrames == 8`.
- No direct DOL boot test; previous REVC-93 gates used the release ELF.
