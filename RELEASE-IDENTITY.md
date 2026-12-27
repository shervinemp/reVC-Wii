# Release identity

## REVC-93 (current release)

- Optimization commit: `d664f123acfed3cdd0a282e8b46c22b934643bda` (parent
  `e7c9029aa4fdd3d2337406fc9720511946c3fa68`), branch `coop-debug`, clean
  tracked tree (pre-existing untracked `build-log.txt` and
  `build-wii-release/` excluded from the commit; release outputs live in
  `build-wii-release/`).
- Change: `WiiAudioDecoder.cpp` whole 8-sample IMA ADPCM group fast path
  (per-channel local state, nibble pair decode, exact frame stride and group/
  block bookkeeping); partial groups fall through to existing loop.  No
  wall-clock/frame-time claim; behavior preserved and covered by host
  equivalence test `scenario_decoder_wav_ima_partial_group_resume`.
- Build: `CMAKE_BUILD_TYPE=Release`, `REVC_WII_MEMSET_GUARD=OFF`, embedded
  stamp `'Dec 26 2026 21:58:35 UTC'`, embedded git SHA
  `d664f123acfed3cdd0a282e8b46c22b934643bda` (OAL audio, GX).
- ELF `build-wii-release/src/reVC.elf`: 37,533,544 B, MD5
  `F02B1872F5005ED13271908341391273`, SHA256
  `283fd628d002dd566dcb17dc568d2f205f0f9e7240646808b6f31cb449b88142`.
- DOL `build-wii-release/src/reVC.dol`: 5,455,664 B, MD5
  `720F6708317D5004A019F9ADD1A32867`, SHA256
  `0b2d7cbee6445078b5c29cf62fce98706993f1aef00ef5325278a543388d345c`.
- Loadable image: 5,455,384 B, raw SHA256
  `45365934f27beaab5a13bb721a17e04465fd161b6809e4579d5214a4737ae146`,
  normalized SHA256
  `52d6f759c642f4dc83c4b4f379454f0affee5147ff17868907a38172bacec9cb`;
  `__wrap_ symbols: 0`, no `WII memguard` string. Release gate record
  `revc93-release-gate.txt` 978 B SHA256
  `17d7ba827b4c43f5d3ec3b84872d33d45e325ae2dacae73c46a84bc6d40aa99c`.
- Verification: 25/25 host tests pass (`wii_audio` 298 checks, +12; parent
  and fixed both 298/0), 15 mutants (14 killed, 1 equivalent, 0 survived).
  **Partial Dolphin release coverage:** hidden muted `hd` gate passed in
  attempt 3 (`exitCode=0`, 194.8 s, `maxVisibleWindows=0`, 0 faults,
  Shutdown complete 1); attempts 1/2 hit host-load timeout/Stop-CPU stall
  with no faults.  Remaining 12/13 gates were not run: REVC lane stopped
  after this unit per 2026-12-26 user directive (base game accepted; resume
  only for multiplayer polish).  Shared SD baseline restored and verified.
- Detailed record: `docs/REVC-93-WII-IMA-ADPCM-FULL-GROUP-FAST-PATH.md`.

## REVC-92 (previous release)

- Optimization commit: `5da08aa08e8d28d0d4b6765c144306615230c6a8` (parent
  `a65d44ecd0613924c4d52460a5c695c880b2b151`), branch `coop-debug`, clean tree
  (the pre-existing untracked `build-log.txt` and `build-wii-release/` are
  excluded from the commit and build identity).
- **Priority shift:** starting with REVC-92, lane work prioritizes deeper
  decompilation coverage/naming/documentation and performant native
  reimplementations/optimizations (audio streaming/cache, FileMgr/save,
  renderer/model/skinning hot paths, data structures/fast paths) over
  additional defensive validation checks, while keeping exactness gates,
  baseline/mutation evidence and honest limits.
- Change: `WiiSfxCache` full-table LRU scan replaced by an intrusive
  doubly-linked LRU list (O(1) touch/link/unlink; eviction from oldest
  resident, skipping pinned prefix).  No wall-clock/frame-time claim; exact
  behavior is preserved and proven by scripted/differential host tests.
- Build: `CMAKE_BUILD_TYPE=Release`, `REVC_WII_MEMSET_GUARD=OFF`,
  `/usr/bin/cmake --build build-wii-release --target reVC -j4`; embedded
  build stamp `'Dec 26 2026 20:41:54 UTC'`, embedded git SHA
  `5da08aa08e8d28d0d4b6765c144306615230c6a8`.
- ELF `build-wii-release/src/reVC.elf`: 37,532,908 B, MD5
  `15B1FF73DD4385E748A95BA5049378D4`, SHA256
  `ff7fa6754ceeb643a0bbb0e25fddb7779a265ee13e8c051d6ac77a992e50a294`.
- DOL `build-wii-release/src/reVC.dol`: 5,455,408 B, MD5
  `9F70D8F41DDC662CB8D69A84D96D1EBB`, SHA256
  `15702f76c054ef4e562a82ae4d4b145e9cf03ee39a632edb902a1a66643dd4a1`.
- Loadable image: 5,455,144 B, raw SHA256
  `68dd4bff8fb73aa1030d2df424f2604f2d3e76a002342fbdb7abacf008c07d66`,
  normalized SHA256
  `bd154b829650bfdb7ad3e76f3f616161431f64a4692683a8d1a93ce70de20178`
  (stamp and git SHA normalized to NUL bytes); `__wrap_ symbols: 0`, no
  `WII memguard` string. Release gate record `revc92-release-gate.txt`:
  978 B, SHA256
  `f654e391b0374b544c4abc43bedd91aec7d18ab81e41acfa0652067f6ce67121`.
- Verification: 25/25 host test files pass (`wii_audio_streaming_test`
  404 checks, 0 failures on both exact parent and optimized source; 42 new
  checks); 12/12 curated LRU-list mutants killed; all 13 hidden, muted release
  gates passed in one uninterrupted invocation on the rebuilt ELF (2,855.4 s
  total, each gate's only game run).  Final shared SD baseline restored and
  verified.
- Detailed record: `docs/REVC-92-WII-SFX-CACHE-LRU-OPTIMIZATION.md`.

`RELEASE-IDENTITY.md` and `CHANGELOG.md` were created for REVC-84 after being
absent from the repository and its history; this file records the current
REVC-93 release identity.  Per-unit release identities and evidence for
REVC-80..92 are in `docs/REVC-*.md`, `COOP-REVIEW.md` and prior identities in
this file's git history.  REVC work is paused after REVC-93 per user directive
unless explicitly scoped to multiplayer polish.
