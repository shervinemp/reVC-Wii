# Release identity

## REVC-84 (current release)

- Fix commit: `fa03323eff2757defbc44c4f597a473c1020a065` (parent
  `f97d0c4100b0296ccf9b8fc7d3c7b7b03d8da2c9`), branch `coop-debug`, clean tree
  (the pre-existing untracked `build-log.txt` and `build-wii-release/` are
  excluded from the commit and build identity).
- Build: `CMAKE_BUILD_TYPE=Release`, `REVC_WII_MEMSET_GUARD=OFF`,
  `/usr/bin/cmake --build build-wii-release --target reVC -j4`; embedded
  build stamp `'Dec 26 2026 13:14:41 UTC'`, embedded git SHA
  `fa03323eff2757defbc44c4f597a473c1020a065`.
- ELF `build-wii-release/src/reVC.elf`: 37,525,080 B, MD5
  `57F8A78B974466ED23BA79766E4AE4F8`, SHA256
  `f977718f597d35f2154ce21e16475b2d002cdd75b93f99506dfa8968c129fc93`.
- DOL `build-wii-release/src/reVC.dol`: 5,454,288 B, MD5
  `3E47994257EE16AE27358907FBD3E309`, SHA256
  `7e9c663bf8c1dd98612a833c9d5b1266c5b2afc76e4f2ef2d1a83f6e2611f281`.
- Loadable image: 5,454,000 B, raw SHA256
  `d3a2b26dcce53cb3ada9da9fee83eb31a5905d5bf32ebb10d0f310cde3ff3f0c`,
  normalized SHA256
  `4c10eb4f7fafeb5b9b18d2c77fe8676892a49bc2c723aa9370defa6c995c0d8b`
  (stamp and git SHA normalized to NUL bytes); `__wrap_ symbols: 0`, no
  `WII memguard` string. Release gate record `revc84-release-gate.txt`:
  968 B, SHA256
  `a1b8e2a95ad8d37955fe41b756263dff8abf05a803973e60d74c195de51dead1`.
- Verification: 25/25 host test files pass (`wii_audio_streaming_test`
  188 checks, 0 failures); 16/16 curated mutants killed; all 13 hidden,
  muted release gates passed in 2,205.4 s on the clean ELF; final SD baseline
  restored and verified.
- Detailed record: `docs/REVC-84-WII-AUDIO-CACHE-ATOMIC-WRITE.md`.

`RELEASE-IDENTITY.md` and `CHANGELOG.md` did not exist in this repository or
its history before REVC-84; this file records the current release identity.
Per-unit release identities and evidence for REVC-80..83 are in
`docs/REVC-*.md` and `COOP-REVIEW.md`.
