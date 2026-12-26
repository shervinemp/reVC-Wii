# Release identity

## REVC-88 (current release)

- Fix commit: `37c17acdfbbaa6b349178d6dd060baadd2006935` (parent
  `79bde7759512fc2f7e1f9c1bed564dfefae56ff2`), branch `coop-debug`, clean tree
  (the pre-existing untracked `build-log.txt` and `build-wii-release/` are
  excluded from the commit and build identity).
- Build: `CMAKE_BUILD_TYPE=Release`, `REVC_WII_MEMSET_GUARD=OFF`,
  `/usr/bin/cmake --build build-wii-release --target reVC -j4`; embedded
  build stamp `'Dec 26 2026 16:54:02 UTC'`, embedded git SHA
  `37c17acdfbbaa6b349178d6dd060baadd2006935`.
- ELF `build-wii-release/src/reVC.elf`: 37,530,396 B, MD5
  `D69D5378512F6221AABDEA511030FCAB`, SHA256
  `58b109e3bb7dd4c023cd0736bb8e17ba660fbf905476db90fe773ce1318c185b`.
- DOL `build-wii-release/src/reVC.dol`: 5,455,312 B, MD5
  `8DBDFB54E37C54E256C0682DE1FCE0F0`, SHA256
  `b0023655b64ca50cd0fed2871f73654bdbd501cccb5a0627d6c684b753de7a81`.
- Loadable image: 5,455,004 B, raw SHA256
  `50f66a54783db590667ddebd5fdfec62eb2d08c7ba3e8d773e9dc25ea27c991c`,
  normalized SHA256
  `1af6553508a1dfe498354f68a82b62d11fc07405030b48223390edfc8eab7011`
  (stamp and git SHA normalized to NUL bytes); `__wrap_ symbols: 0`, no
  `WII memguard` string. Release gate record `revc88-release-gate.txt`:
  968 B, SHA256
  `b05c42c3f5e487a255abf0fe95f747b1b2dada30d8b8083c18d6200edd306794`.
- Verification: 25/25 host test files pass (`wii_audio_streaming_test`
  304 checks, 0 failures; 1 failure against parent source); 10/10 curated
  mutants killed; all 13 hidden, muted release gates passed in one
  uninterrupted invocation on the rebuilt ELF (2,142.3 s total, each gate's
  only game run).  Final shared SD baseline restored and verified.
- Detailed record: `docs/REVC-88-WII-SAVE-SHORT-WRITE-REPORTING.md`.

`RELEASE-IDENTITY.md` and `CHANGELOG.md` were created for REVC-84 after being
absent from the repository and its history; this file records the current
REVC-88 release identity. Per-unit release identities and evidence for
REVC-80..87 are in `docs/REVC-*.md`, `COOP-REVIEW.md` and the prior REVC-87
identity in this file's git history.
