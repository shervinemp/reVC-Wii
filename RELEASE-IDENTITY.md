# Release identity

## REVC-86 (current release)

- Fix commit: `9bf9f9c6f2299836b560c424ad8a555b7e1c6efa` (parent
  `789915b06d4385b2a769de4ac34938547d95a943`), branch `coop-debug`, clean tree
  (the pre-existing untracked `build-log.txt` and `build-wii-release/` are
  excluded from the commit and build identity).
- Build: `CMAKE_BUILD_TYPE=Release`, `REVC_WII_MEMSET_GUARD=OFF`,
  `/usr/bin/cmake --build build-wii-release --target reVC -j4`; embedded
  build stamp `'Dec 26 2026 15:08:46 UTC'`, embedded git SHA
  `9bf9f9c6f2299836b560c424ad8a555b7e1c6efa`.
- ELF `build-wii-release/src/reVC.elf`: 37,530,052 B, MD5
  `6ED5CEC942F5BFA930B6AA96ABB6DA2D`, SHA256
  `ad6ed7764e6bf85dab156265248965e04ac7c5f1704b1603fe10f9138c4ef07f`.
- DOL `build-wii-release/src/reVC.dol`: 5,455,184 B, MD5
  `73466328C22B000997F832A907C2DAE6`, SHA256
  `cc937aa4e47d0201059ea3ff2c0e7bd52539509eec08ec5bc87df2a839084c5a`.
- Loadable image: 5,454,920 B, raw SHA256
  `41b41d1ff5b4f774f2b0c969277e7344bcdf939246bd646c26375c1ecc193c37`,
  normalized SHA256
  `f1706dc2423605e293e24c47e7e230f4b9e671a80c475c95decdd90113bae9b4`
  (stamp and git SHA normalized to NUL bytes); `__wrap_ symbols: 0`, no
  `WII memguard` string. Release gate record `revc86-release-gate.txt`:
  968 B, SHA256
  `be9fa280fafb6219c2f75c59631d86eaf69583b5a74e75e7153adb037abe3b2a`.
- Verification: 25/25 host test files pass (`wii_audio_streaming_test`
  282 checks, 0 failures; 14 failures against parent source); 21/21 curated
  mutants killed; all 13 hidden, muted release gates passed in one
  uninterrupted invocation (2,130.5 s total, each gate's only run); final
  shared SD baseline restored and verified.
- Detailed record: `docs/REVC-86-WII-SAVE-FAILURE-REPORTING.md`.

`RELEASE-IDENTITY.md` and `CHANGELOG.md` were created for REVC-84 after being
absent from the repository and its history; this file records the current
REVC-86 release identity. Per-unit release identities and evidence for
REVC-80..85 are in `docs/REVC-*.md`, `COOP-REVIEW.md` and the prior REVC-85
identity in this file's git history.
