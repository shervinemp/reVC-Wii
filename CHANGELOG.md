# Changelog

`CHANGELOG.md` did not exist in this repository or its history before
REVC-84; this file records REVC-84 and points to the full per-unit history
in `COOP-REVIEW.md` and `docs/REVC-*.md`.

## REVC-84 - Wii audio length-cache atomic write

- Fixed `WiiAudioStreaming::WriteLengthCache`: the cache is written to
  `audio/wii_sound.cache.tmp` (derived from a single `WiiUserCachePath` call),
  checked through `fflush`, `fsync(fileno(...))`, `fclose` and `rename`, and
  only then marked written; any failure removes the temporary file and leaves
  an existing valid cache untouched.  Commit
  `fa03323eff2757defbc44c4f597a473c1020a065`.
- Extended `tests/wii_audio_streaming_test.cpp` with atomic-publish and
  write/flush/fsync/close/rename failure injection (188 checks on the fix;
  22 failures against the pre-fix source); all 25 host tests pass; 16/16
  curated mutants killed.
- Rebuilt release ELF/DOL from `fa03323e` (ELF 37,525,080 B SHA256
  `f977718f…`; DOL 5,454,288 B SHA256 `7e9c663b…`); all 13 hidden, muted
  Dolphin gates passed in 2,205.4 s; final SD baseline verified.
- Details: `docs/REVC-84-WII-AUDIO-CACHE-ATOMIC-WRITE.md`,
  `RELEASE-IDENTITY.md`, `COOP-REVIEW.md`.
