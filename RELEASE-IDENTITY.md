# Release identity

## REVC-85 (current release)

- Fix commit: `004a57153564e76651eeba3d66440c79ae647c05` (parent
  `1b0fd58ebf5e408a3e966aadb47bb6b28cba6438`), branch `coop-debug`, clean tree
  (the pre-existing untracked `build-log.txt` and `build-wii-release/` are
  excluded from the commit and build identity).
- Build: `CMAKE_BUILD_TYPE=Release`, `REVC_WII_MEMSET_GUARD=OFF`,
  `/usr/bin/cmake --build build-wii-release --target reVC -j4`; embedded
  build stamp `'Dec 26 2026 14:11:39 UTC'`, embedded git SHA
  `004a57153564e76651eeba3d66440c79ae647c05`.
- ELF `build-wii-release/src/reVC.elf`: 37,529,212 B, MD5
  `C4E9DF93FD39BD108C6182D878856148`, SHA256
  `9ceb3217ca0b7a0318796f905425699ca63cb12be1c7b6fa8ac736de3d540d6f`.
- DOL `build-wii-release/src/reVC.dol`: 5,454,800 B, MD5
  `408E7FB3BC27DA6AEBE9849D38D5DA47`, SHA256
  `5c4acb3e9ed48ec5321d3bc27a12871cc9cf918cbc50c0e0f4d901bf4ad63091`.
- Loadable image: 5,454,524 B, raw SHA256
  `f14eed2fe5c6cabd3a40e2177a857cf8e55a7aab6f193d7a9fe556833abb0092`,
  normalized SHA256
  `52f41ca19f86cc3ba0560e7d93bb08f574b07db0c50cb0cf8039fc294cf64712`
  (stamp and git SHA normalized to NUL bytes); `__wrap_ symbols: 0`, no
  `WII memguard` string. Release gate record `revc85-release-gate.txt`:
  968 B, SHA256
  `6f668c2b1b504400c09196fed26cb2eff789e9453c5214bbf8e0df034eddc46f`.
- Verification: 25/25 host test files pass (`wii_audio_streaming_test`
  228 checks, 0 failures); 18/18 curated mutants killed; all 13 hidden,
  muted release gates passed in 2,208.9 s total across an interrupted/resumed
  batch (each gate's only clean run, no gate rerun); final shared SD baseline
  restored and verified.
- Detailed record: `docs/REVC-85-WII-MUSIC-BOOST-VOLUME.md`.

`RELEASE-IDENTITY.md` and `CHANGELOG.md` were created for REVC-84 after being
absent from the repository and its history; this file records the current
REVC-85 release identity. Per-unit release identities and evidence for
REVC-80..84 are in `docs/REVC-*.md`, `COOP-REVIEW.md` and the prior
REVC-84 identity in this file's git history.
