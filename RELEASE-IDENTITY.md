# Release identity

## REVC-90 (current release)

- Fix commit: `d4b5be51836af1868aeda751fc8a9174563471de` (parent
  `902ccaa50eee676b847599620918c8f57b1b50f7`), branch `coop-debug`, clean tree
  (the pre-existing untracked `build-log.txt` and `build-wii-release/` are
  excluded from the commit and build identity).
- Build: `CMAKE_BUILD_TYPE=Release`, `REVC_WII_MEMSET_GUARD=OFF`,
  `/usr/bin/cmake --build build-wii-release --target reVC -j4`; embedded
  build stamp `'Dec 26 2026 18:24:35 UTC'`, embedded git SHA
  `d4b5be51836af1868aeda751fc8a9174563471de`.
- ELF `build-wii-release/src/reVC.elf`: 37,530,636 B, MD5
  `E536EB4894EC645563DEFB16B00B6F1C`, SHA256
  `8698e2d6fe24676e7fa5248fa1d7f0b6f423fe3a2bd0efbdbbd4cefcec796766`.
- DOL `build-wii-release/src/reVC.dol`: 5,455,312 B, MD5
  `C145DBC32A78923E4219F765686D0CD2`, SHA256
  `65dcdfef7f2169c3405095fc3f7107d7f0ba496d840615d45927b36ad8ac3f78`.
- Loadable image: 5,455,040 B, raw SHA256
  `dfc7643013e1e1ce867b2c09de30551e6e2c666b6a2253bf9f79486352cab4be`,
  normalized SHA256
  `2523226b0412d57e3c5c5547af2c648f6b5d954276d9a90bdd5d21fe51eed344`
  (stamp and git SHA normalized to NUL bytes); `__wrap_ symbols: 0`, no
  `WII memguard` string. Release gate record `revc90-release-gate.txt`:
  968 B, SHA256
  `826f08a2f10e178ee3f389180a3594692cffc29046db6bb60c27d6b82914497f`.
- Verification: 25/25 host test files pass (`wii_audio_streaming_test`
  349 checks, 0 failures; 8 failures against parent source); 11/11 curated
  mutants killed; all 13 hidden, muted release gates passed in one
  uninterrupted invocation on the rebuilt ELF (2,181.9 s total, each gate's
  only game run).  Final shared SD baseline restored and verified.
- Detailed record: `docs/REVC-90-WII-FILEMGR-TEXT-WRITE-REPORTING.md`.

`RELEASE-IDENTITY.md` and `CHANGELOG.md` were created for REVC-84 after being
absent from the repository and its history; this file records the current
REVC-90 release identity. Per-unit release identities and evidence for
REVC-80..89 are in `docs/REVC-*.md`, `COOP-REVIEW.md` and the prior REVC-89
identity in this file's git history.
