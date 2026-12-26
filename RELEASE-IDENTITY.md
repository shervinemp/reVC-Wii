# Release identity

## REVC-87 (current release)

- Fix commit: `501aee19acfdbe49fd39b040b49cc6bbb31bffdf` (parent
  `d6f891e044d18478bee4b78d0f5bddb8295673d9`), branch `coop-debug`, clean tree
  (the pre-existing untracked `build-log.txt` and `build-wii-release/` are
  excluded from the commit and build identity).
- Build: `CMAKE_BUILD_TYPE=Release`, `REVC_WII_MEMSET_GUARD=OFF`,
  `/usr/bin/cmake --build build-wii-release --target reVC -j4`; embedded
  build stamp `'Dec 26 2026 15:53:52 UTC'`, embedded git SHA
  `501aee19acfdbe49fd39b040b49cc6bbb31bffdf`.
- ELF `build-wii-release/src/reVC.elf`: 37,530,348 B, MD5
  `BB0F303A51C448C9A2A66DF2E289BA39`, SHA256
  `724afdc329d6facdc0fa41d92c50279709c628096f3d79b3d3fb3bcf98d59ba5`.
- DOL `build-wii-release/src/reVC.dol`: 5,455,248 B, MD5
  `B0336401700C5707310000CA4B0B9DDC`, SHA256
  `eb9237491877d2dde21886d54437bcd8f46141d23b8e72378c59462edb97d97d`.
- Loadable image: 5,454,972 B, raw SHA256
  `ec9a98a12b26841518036155ee63f7f2980a3bc9b318451f4f126dc13a5154df`,
  normalized SHA256
  `fd67a24e1d8024012a4a72610e3ed805030bed37028e357dfbff6a47ad178d2b`
  (stamp and git SHA normalized to NUL bytes); `__wrap_ symbols: 0`, no
  `WII memguard` string. Release gate record `revc87-release-gate.txt`:
  968 B, SHA256
  `973755838baf52574d443b06f7de8165b2fa9b16dfb759beb4f6e6663976db65`.
- Verification: 25/25 host test files pass (`wii_audio_streaming_test`
  296 checks, 0 failures; 3 failures against parent source); 12/12 curated
  mutants killed; all 13 hidden, muted release gates passed in one
  uninterrupted invocation on the rebuilt ELF (2,286.2 s total, each gate's
  only game run).  A direct Dolphin `-e` boot of the rebuilt DOL timed out
  before game start and is recorded as a failed pre-run attempt, not a gate
  result.  Final shared SD baseline restored and verified.
- Detailed record: `docs/REVC-87-WII-SAVE-DELETE-REPORTING.md`.

`RELEASE-IDENTITY.md` and `CHANGELOG.md` were created for REVC-84 after being
absent from the repository and its history; this file records the current
REVC-87 release identity. Per-unit release identities and evidence for
REVC-80..86 are in `docs/REVC-*.md`, `COOP-REVIEW.md` and the prior REVC-86
identity in this file's git history.
