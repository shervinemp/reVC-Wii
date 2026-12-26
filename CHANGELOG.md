# Changelog

`CHANGELOG.md` did not exist in this repository or its history before
REVC-84; this file records the latest unit and points to the full per-unit
history in `COOP-REVIEW.md` and `docs/REVC-*.md`.

## REVC-85 - Wii user-track music boost volume

- Fixed the Wii stream-volume parity gap: `WiiAudioStreaming::ApplyVolume`
  now applies the in-game MP3 Boost setting (0..65) to non-effect music
  streams via `WiiAudioMusicBoostVolume()` when
  `MusicManager.GetRadioInCar() == USERTRACK` and there is no music
  interruption, matching the OAL/Miles formula.  Effects streams keep their
  unchanged formulas; the existing `MAX_VOLUME`/ASND ceiling is preserved.
  Commit `004a57153564e76651eeba3d66440c79ae647c05`.
- Extended `tests/wii_audio_streaming_test.cpp` with boost volume, pan,
  effects-isolation and wiring checks (228 checks on the fix; 11 failures
  against the pre-fix source); all 25 host tests pass; 18/18 curated mutants
  killed.
- Rebuilt release ELF/DOL from `004a5715` (ELF 37,529,212 B SHA256
  `9ceb3217…`; DOL 5,454,800 B SHA256 `5c4acb3e…`); all 13 hidden, muted
  Dolphin gates passed in 2,208.9 s total across an interrupted/resumed
  batch (each gate's only clean run, no gate rerun); final SD baseline
  verified.
- Details: `docs/REVC-85-WII-MUSIC-BOOST-VOLUME.md`,
  `RELEASE-IDENTITY.md`, `COOP-REVIEW.md`.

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
