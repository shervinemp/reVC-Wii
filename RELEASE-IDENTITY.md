# Release identity

## REVC-89 (current release)

- Fix commit: `bfe807f4b3b4afcefc9c23a5899079ccc2385d2d` (parent
  `53fc8d9f8d0d6d53a6fbd4fe5c9cf2dae3663a24`), branch `coop-debug`, clean tree
  (the pre-existing untracked `build-log.txt` and `build-wii-release/` are
  excluded from the commit and build identity).
- Build: `CMAKE_BUILD_TYPE=Release`, `REVC_WII_MEMSET_GUARD=OFF`,
  `/usr/bin/cmake --build build-wii-release --target reVC -j4`; embedded
  build stamp `'Dec 26 2026 17:41:17 UTC'`, embedded git SHA
  `bfe807f4b3b4afcefc9c23a5899079ccc2385d2d`.
- ELF `build-wii-release/src/reVC.elf`: 37,530,676 B, MD5
  `8DF67C25E0FF28431081B13B25177C5D`, SHA256
  `c25f198d49acb344370eaae78bee80a6abc193fc4a2b5fe8ac40527fc01faa30`.
- DOL `build-wii-release/src/reVC.dol`: 5,455,312 B, MD5
  `25FB767241154FE04E60CC16BDB27E4E`, SHA256
  `a83817f4ca090d45785b8c12c925a497497bfc815b6cee243eb34b5bf52a4087`.
- Loadable image: 5,455,032 B, raw SHA256
  `d62677f97950750798c3160f87ffa200327a6fd24e5c68b49140710935c2dbc3`,
  normalized SHA256
  `9672bbf35ef55256a29a9435f4695cf44368a79fec739a3c48d41bc461841725`
  (stamp and git SHA normalized to NUL bytes); `__wrap_ symbols: 0`, no
  `WII memguard` string. Release gate record `revc89-release-gate.txt`:
  968 B, SHA256
  `7d2d23f530cf64645d8bacc68e21cfc0c2e54cfbe5e0b08849138c912944f10c`.
- Verification: 25/25 host test files pass (`wii_audio_streaming_test`
  326 checks, 0 failures; 9 failures against parent source); 12/12 curated
  mutants killed; all 13 hidden, muted release gates passed in one
  uninterrupted invocation on the rebuilt ELF (2,187.6 s total, each gate's
  only game run).  Final shared SD baseline restored and verified.
- Detailed record: `docs/REVC-89-WII-SAVE-SLOT-PROBE-VALIDATION.md`.

`RELEASE-IDENTITY.md` and `CHANGELOG.md` were created for REVC-84 after being
absent from the repository and its history; this file records the current
REVC-89 release identity. Per-unit release identities and evidence for
REVC-80..88 are in `docs/REVC-*.md`, `COOP-REVIEW.md` and the prior REVC-88
identity in this file's git history.
