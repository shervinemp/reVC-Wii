# Release identity

## REVC-91 (current release)

- Fix commit: `63b1f5734f4b921e9d099073345c2aacfacb07ac` (parent
  `0d22e66e0b54b34c05482f88abde038df5315945`), branch `coop-debug`, clean tree
  (the pre-existing untracked `build-log.txt` and `build-wii-release/` are
  excluded from the commit and build identity).
- Build: `CMAKE_BUILD_TYPE=Release`, `REVC_WII_MEMSET_GUARD=OFF`,
  `/usr/bin/cmake --build build-wii-release --target reVC -j4`; embedded
  build stamp `'Dec 26 2026 19:11:58 UTC'`, embedded git SHA
  `63b1f5734f4b921e9d099073345c2aacfacb07ac`.
- ELF `build-wii-release/src/reVC.elf`: 37,530,284 B, MD5
  `A507F88083D914F7FCFC0C2F095F2334`, SHA256
  `70df714490c1e3c8f603e5c114968f526cca8ace216ab79f7f5c271211871392`.
- DOL `build-wii-release/src/reVC.dol`: 5,455,152 B, MD5
  `732E087882257051A56010694017FC0E`, SHA256
  `e974a799dd67b932ee4c7d979f44b3ef8dfac9d5c667eca778c7965a8a0d6f43`.
- Loadable image: 5,454,884 B, raw SHA256
  `59d36fdf529ce66a0c8a74ade6bc52cf51687902d3524e8d16ceb3cbc1da95df`,
  normalized SHA256
  `b1c31fea42c5a83f4a03c81b8891d479448dfbc5af5ad53b6570fa152404c029`
  (stamp and git SHA normalized to NUL bytes); `__wrap_ symbols: 0`, no
  `WII memguard` string. Release gate record `revc91-release-gate.txt`:
  978 B, SHA256
  `cf94b7cf84b63590552f7e5a51e4e5ef877975397fabccc28a3d8227a23bbd79`.
- Verification: 25/25 host test files pass (`wii_audio_streaming_test`
  362 checks, 0 failures; 6 failures against exact parent source); 10/10
  curated mutants killed; all 13 hidden, muted release gates passed in one
  uninterrupted invocation on the rebuilt ELF (2,587.3 s total, each gate's
  only game run).  Final shared SD baseline restored and verified.
- Detailed record: `docs/REVC-91-WII-SAVE-SLOT-MONTH-VALIDATION.md`.

`RELEASE-IDENTITY.md` and `CHANGELOG.md` were created for REVC-84 after being
absent from the repository and its history; this file records the current
REVC-91 release identity. Per-unit release identities and evidence for
REVC-80..90 are in `docs/REVC-*.md`, `COOP-REVIEW.md` and the prior REVC-90
identity in this file's git history.
