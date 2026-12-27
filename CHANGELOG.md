# Changelog

`CHANGELOG.md` did not exist in this repository or its history before
REVC-84; this file records the latest unit and points to the full per-unit
history in `COOP-REVIEW.md` and `docs/REVC-*.md`.

## REVC-93 - Wii IMA ADPCM full-group decoder fast path

- Native optimization in `src/audio/WiiAudioDecoder.cpp` (+28): when
  `m_imaGroupSample == 0 && groupFrames == 8`, decode a whole 8-sample IMA
  group directly per channel (local `ImaState`, low/high nibble pair decode,
  frame stride `m_channels`, one state store, group/frame/block bookkeeping);
  partial groups and all other paths keep the existing loop.  Commit
  `d664f123acfed3cdd0a282e8b46c22b934643bda`.
- `tests/wii_audio_test.cpp` (+73) adds
  `scenario_decoder_wav_ima_partial_group_resume` (520-byte stereo IMA WAV
  fixture, varied small decode capacities across 512 calls, PCM/frame/Tell/
  end/Seek/single-call equality, zero live allocations/double frees):
  `wii_audio` 286 -> 298 checks; exact parent and fixed source both pass
  298/0; all 25 host test files pass (`count 25 failed 0`); 15 curated
  mutants: 14 killed, 1 equivalent (`disable_fast_path`), 0 survived.
- Rebuilt release ELF `37,533,544 B` SHA256 `283fd628.`; DOL `5,455,664 B`
  SHA256 `0b2d7cbe.`.  Hidden/muted Dolphin `hd` gate accepted in attempt 3
  (`exitCode=0`, 194.8 s, `maxVisibleWindows=0`, 0 faults, Shutdown complete
  1); attempts 1/2 hit host-load timeout/Stop-CPU stall with 0 faults.  After
  the accepted `hd` gate, remaining 12/13 gates were not run because REVC
  work was stopped by user directive (base game accepted; resume only for
  multiplayer polish scope).  Shared SD baseline restored and verified.
- Details: `docs/REVC-93-WII-IMA-ADPCM-FULL-GROUP-FAST-PATH.md`,
  `RELEASE-IDENTITY.md`, `COOP-REVIEW.md`.

## REVC-92 - Wii SFX cache intrusive-LRU optimization

- **Priority shift:** starting with REVC-92, lane work prioritizes deeper
  decompilation coverage/naming/documentation and performant native
  reimplementations/optimizations (audio streaming/cache, FileMgr/save,
  renderer/model/skinning hot paths, data structures/fast paths) over
  additional defensive validation checks.  Exactness gates, baseline/mutation
  evidence and honest limits remain required.
- Replaced `WiiSfxCache`'s full-table LRU scan (`lastUse` serial age over all
  `m_sampleCount` = 524 entries on every eviction) with an intrusive
  doubly-linked LRU list embedded in the entry array: O(1) hit/insert/link/
  unlink updates, eviction from the oldest resident entry while skipping only
  pinned entries.  Behavior, budget accounting, pins, stats and failure paths
  are unchanged.  Commit
  `5da08aa08e8d28d0d4b6765c144306615230c6a8`.
- Extended `tests/wii_audio_streaming_test.cpp` with scripted and 600-operation
  deterministic differential LRU equivalence checks (42 new checks, 404
  total); exact parent and optimized source both pass 404/0 (expected for an
  equivalent optimization); all 25 host tests pass; 12/12 curated LRU-list
  mutants killed.
- Rebuilt release ELF/DOL from `5da08aa0` (ELF 37,532,908 B SHA256
  `ff7fa675.`; DOL 5,455,408 B SHA256 `15702f76.`); all 13 hidden, muted
  Dolphin gates passed in one uninterrupted run on the ELF from the same
  release build (2,855.4 s total, no retry); final SD baseline verified.
- Details: `docs/REVC-92-WII-SFX-CACHE-LRU-OPTIMIZATION.md`,
  `RELEASE-IDENTITY.md`, `COOP-REVIEW.md`.

## REVC-91 - Wii save slot probe month validation

- Fixed `C_PcSave::PopulateSlotInfo`: a non-empty save header with month 0 or
  13 was marked `SLOT_OK` with its name copied and `CheckDataNotCorrupt`
  called before the date switch, whose `default: assert(0)` aborted debug
  builds or (with `NDEBUG`) fell through with an uninitialized `month`
  pointer.  Headers with `SaveDateTime.wMonth < 1 || > 12` are now marked
  `SLOT_CORRUPTED` before name copy/corruption checks; the switch default is
  defensive (`SLOT_CORRUPTED; continue`).  Empty-marker and valid 1..12
  behavior is unchanged.  Commit
  `63b1f5734f4b921e9d099073345c2aacfacb07ac`.
- Extended `tests/wii_audio_streaming_test.cpp` with month 0, month 13 and
  valid January slot probe checks (13 new checks, 362 total; 6 failures
  against the exact parent source); all 25 host tests pass; 10/10 curated
  mutants killed.
- Rebuilt release ELF/DOL from `63b1f573` (ELF 37,530,284 B SHA256
  `70df7144.`; DOL 5,455,152 B SHA256 `e974a799.`); all 13 hidden, muted
  Dolphin gates passed in one uninterrupted run on the ELF from the same
  release build (2,587.3 s total, no retry); final SD baseline verified.
- Details: `docs/REVC-91-WII-SAVE-SLOT-MONTH-VALIDATION.md`,
  `RELEASE-IDENTITY.md`, `COOP-REVIEW.md`.

## REVC-90 - Wii FileMgr text-mode write failure reporting

- Fixed `CFileMgr` text-mode writes: `myfputc` now checks the CR `fputc`
  result during LF-to-CRLF expansion, and the text `myfwrite` loop stops on
  `myfputc(...) == EOF`, sets the per-slot `writeError` flag when short and
  returns the completed element count.  Previously it ignored both results,
  checked read-side `feof` and returned the full count while continuing to
  write after failure.  Commit
  `d4b5be51836af1868aeda751fc8a9174563471de`.
- Extended `tests/wii_audio_streaming_test.cpp` with clean text-write,
  CR-failure, LF-failure and reopen-reset checks (349 checks on the fix; 8
  failures against the parent source); all 25 host tests pass; 11/11 curated
  mutants killed.
- Rebuilt release ELF/DOL from `d4b5be51` (ELF 37,530,636 B SHA256
  `8698e2d6.`; DOL 5,455,312 B SHA256 `65dcdfef.`); all 13 hidden, muted
  Dolphin gates passed in one uninterrupted run on the ELF from the same
  release build (2,181.9 s total, no retry); final SD baseline verified.
- Details: `docs/REVC-90-WII-FILEMGR-TEXT-WRITE-REPORTING.md`,
  `RELEASE-IDENTITY.md`, `COOP-REVIEW.md`.

## REVC-89 - Wii save slot probe header validation

- Fixed `C_PcSave::PopulateSlotInfo`: it ignored the `CFileMgr::Read` result
  and `GetErrorReadWrite` and read into an uninitialized stack `header`, so a
  truncated save, short read or read error could be marked `SLOT_OK` with
  undefined name/date data.  It now zero-initializes the header, requires an
  exact `sizeof(header)` read with a clean FileMgr error state, and marks
  failed probes `SLOT_CORRUPTED`; valid saves and the explicit empty marker
  keep their previous states.  Commit
  `bfe807f4b3b4afcefc9c23a5899079ccc2385d2d`.
- Extended `tests/wii_audio_streaming_test.cpp` with valid-header, truncated
  header, injected-short-read, read-error and empty-marker probe checks (326
  checks on the fix; 9 failures against the parent source); all 25 host tests
  pass; 12/12 curated mutants killed.
- Rebuilt release ELF/DOL from `bfe807f4` (ELF 37,530,676 B SHA256
  `c25f198d.`; DOL 5,455,312 B SHA256 `a83817f4.`); all 13 hidden, muted
  Dolphin gates passed in one uninterrupted run on the ELF from the same
  release build (2,187.6 s total, no retry); final SD baseline verified.
- Details: `docs/REVC-89-WII-SAVE-SLOT-PROBE-VALIDATION.md`,
  `RELEASE-IDENTITY.md`, `COOP-REVIEW.md`.

## REVC-88 - Wii save short-write error reporting in FileMgr

- Fixed `CFileMgr` short-write reporting for saves: binary `myfwrite` now
  records a per-slot `writeError` flag when `fwrite` returns fewer than `n`
  items, `myferror` includes that flag, and `myfopen` clears it when a slot
  is opened.  Previously a short binary write whose stdio `ferror` stayed
  clear was invisible to `GetErrorReadWrite`, and `GenericSave` (which checks
  only `GetErrorReadWrite` after its checksum `Write`) could report success
  with a partial checksum.  Commit
  `37c17acdfbbaa6b349178d6dd060baadd2006935`.
- Extended `tests/wii_audio_streaming_test.cpp` with a short-write-without-
  ferror check and a reopen reset check (304 checks on the fix; 1 failure
  against the parent source); all 25 host tests pass; 10/10 curated mutants
  killed.
- Rebuilt release ELF/DOL from `37c17acd` (ELF 37,530,396 B SHA256
  `58b109e3.`; DOL 5,455,312 B SHA256 `b0023655.`); all 13 hidden, muted
  Dolphin gates passed in one uninterrupted run on the ELF from the same
  release build (2,142.3 s total, no retry); final SD baseline verified.
- Details: `docs/REVC-88-WII-SAVE-SHORT-WRITE-REPORTING.md`,
  `RELEASE-IDENTITY.md`, `COOP-REVIEW.md`.

## REVC-87 - Wii save deletion failure reporting

- Fixed `C_PcSave::DeleteSlot`: it ignored the `DeleteFile` result, cleared
  `SlotSaveDate` and returned true even when deletion failed, so the
  Frontend showed `MENUPAGE_DELETE_SUCCESSFUL` while the save file remained
  on the SD card.  Commit `501aee19acfdbe49fd39b040b49cc6bbb31bffdf`.
- Added a portable `DeleteSaveFile` helper (Windows `DeleteFile` returns
  non-zero on success; Wii/POSIX `unlink` returns 0 on success); on failure
  `DeleteSlot` sets `SAVESTATUS_DELETEFAILED8` and returns false without
  clearing the slot date; success clears the date and returns true.
  Frontend already maps false to the delete-failed warning screen.
- Extended `tests/wii_audio_streaming_test.cpp` with deletion success and
  failure-injection checks (296 checks on the fix; 3 failures against the
  parent source); all 25 host tests pass; 12/12 curated mutants killed.
- Rebuilt release ELF/DOL from `501aee19` (ELF 37,530,348 B SHA256
  `724afdc3.`; DOL 5,455,248 B SHA256 `eb923749.`); all 13 hidden, muted
  Dolphin gates passed in one uninterrupted run on the ELF from the same
  release build (2,286.2 s total, no retry).  A direct Dolphin `-e` boot of
  the DOL timed out before game start (recorded as a failed pre-run attempt);
  final SD baseline verified.
- Details: `docs/REVC-87-WII-SAVE-DELETE-REPORTING.md`,
  `RELEASE-IDENTITY.md`, `COOP-REVIEW.md`.

## REVC-86 - Wii save failure reporting and FileMgr write errors

- Fixed `CFileMgr::GetErrorReadWrite`: it now returns `myfeof(fd) ||
  myferror(fd)` instead of only `feof`, so write errors (including save block
  and checksum writes) are detected while truncated reads still report EOF.
  Commit `9bf9f9c6f2299836b560c424ad8a555b7e1c6efa`.
- Fixed `C_PcSave::SaveSlot`: create failure, `GenericSave` failure and close
  failure now return `2` (non-zero) to the Frontend, the save handle is always
  closed, `GenericSave`'s error code is preserved and a close failure sets
  `SAVESTATUS_ERR_SAVE_CLOSE`.
- Fixed `C_PcSave::PcClassSaveRoutine`: exact header/data `CFileMgr::Write`
  return counts are checked in addition to `GetErrorReadWrite`; a failure sets
  `SAVESTATUS_ERR_SAVE_WRITE` and records the save name.
- Extended `tests/wii_audio_streaming_test.cpp` and its minimal PCSave stub
  headers (`tests/audio_stub/Font.h`, `Messages.h`, `Text.h`) with FileMgr and
  save-slot fault-injection checks (282 checks on the fix; 14 failures against
  the parent source); all 25 host tests pass; 21/21 curated mutants killed.
- Rebuilt release ELF/DOL from `9bf9f9c6` (ELF 37,530,052 B SHA256
  `ad6ed776.`; DOL 5,455,184 B SHA256 `cc937aa4.`); all 13 hidden, muted
  Dolphin gates passed in one uninterrupted run (2,130.5 s total, no retry);
  final SD baseline verified.
- Details: `docs/REVC-86-WII-SAVE-FAILURE-REPORTING.md`,
  `RELEASE-IDENTITY.md`, `COOP-REVIEW.md`.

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
