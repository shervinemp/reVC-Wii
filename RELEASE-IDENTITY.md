# Release identity

## REVC-92 (current release)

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
REVC-92 release identity. Per-unit release identities and evidence for
REVC-80..91 are in `docs/REVC-*.md`, `COOP-REVIEW.md` and the prior REVC-91
identity in this file's git history.
