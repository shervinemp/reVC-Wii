# REVC-92: Wii SFX cache intrusive-LRU optimization

Scope and priority shift: this unit starts the shift away from additional
defensive validation fixes toward deeper native optimization and decompilation
coverage.  It targets the Wii SFX sample cache (`src/audio/WiiSfxCache.cpp/.h`),
the 6 MB `WiiSfxCache` used by `sampman_wii.cpp` for file-backed SFX
(`SAMPLEBANK_MAX = 524` entries, `TOTAL_AUDIO_SAMPLES = 9,941`).  The pre-change
cache kept a `lastUse` serial in every entry and selected an eviction victim by
scanning the entire `m_entries` table:

```cpp
bool
WiiSfxCache::EvictLeastRecentlyUsed()
{
	Entry *victim = NULL;
	uint32_t victimAge = 0;
	for(uint32_t i = 0; i < m_sampleCount; i++){
		Entry &entry = m_entries[i];
		if(entry.data == NULL || entry.pins != 0)
			continue;
		uint32_t age = m_useSerial - entry.lastUse;
		if(victim == NULL || age > victimAge){
			victim = &entry;
			victimAge = age;
		}
	}
	if(victim == NULL)
		return false;
	Evict(*victim);
	return true;
}
```

Every eviction on a full cache scanned all 524 entries (including empty and
pinned ones), and `MakeRoom` repeated that scan once per evicted entry.  Hits
and insertions only updated a serial number; eviction order itself was not
maintained as a data structure.

**Result: one native data-structure optimization in the Wii SFX cache
hot path** in `src/audio/WiiSfxCache.cpp/.h`.  The serial-scan LRU is replaced
with an intrusive doubly-linked LRU list embedded in the existing `Entry`
array (`prev`/`next` indices, `m_lruHead` oldest, `m_lruTail` newest).  Cache
hits and inserts move/link an entry at the newest end in **O(1)**; eviction
starts at the oldest resident entry and only walks past pinned entries until
the first unpinned entry (normally the head, so no full-table scan).  The
cache's externally observable behavior is preserved: same data bytes, pins,
budget accounting, hit/miss/eviction counters, `Acquire` failure cases,
mismatched-size touch behavior, `Release`, `Shutdown` and failure handling.
No wall-clock or frame-rate claim is made; the improvement is structural and
pinned by exact-equivalence and mutation audits.  The optimization is commit
`5da08aa08e8d28d0d4b6765c144306615230c6a8` on `coop-debug` (parent
`a65d44ecd0613924c4d52460a5c695c880b2b151`).  The extended
`tests/wii_audio_streaming_test.cpp` has 404 checks (42 new): the exact parent
source and the optimized source both pass all 404 checks, which is the expected
equivalence baseline for a semantics-preserving optimization; all 25 host test
files pass (`count 25 failed 0`).  The curated 12-mutant audit kills 12/12 with
0 survivors and 0 proven equivalents.  The release was rebuilt from the fix
commit and all 13 hidden, muted release gates passed in one uninterrupted
runner invocation on the rebuilt ELF from the same release build (section 4).
SD was restored and verified before the runs, after every Dolphin run and
finally; the private profile and temp scratch were removed after extracting
compact evidence.

## 1. Release identities and optimization commit

### 1.1 Unit start

- Worktree `C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop`, branch
  `coop-debug`, HEAD `a65d44ecd0613924c4d52460a5c695c880b2b151` (`docs: record
  REVC-91 Wii save-slot month validation fix, release gates and cleanup
  (REVC-91)`).
- The only untracked entries at unit start were the pre-existing
  `build-log.txt` and `build-wii-release/`; neither was staged, reverted or
  deleted.  `DISPATCH-LEDGER.md` was not edited.
- Previous release was built from the REVC-91 fix commit `63b1f573`.
- A fresh private profile `dolphin-profile-revc92` was seeded for this unit
  by extracting `revc92-profile-config-backup.zip` (12,573 B, SHA256
  `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`, a
  byte-identical copy of the retained REVC-91 config/Wii backup).  The
  private profile directory was deleted at cleanup.
- Pre-change 25-file host baseline (`revc92-tests-before.txt`, 7,089 B,
  SHA256 `8d3d55bd0d4c7052d142074fc54e49960d29b935c35c83e5db5c75c927b5d724`,
  identical to the REVC-91 final run): `count 25 failed 0`.

### 1.2 Optimization commit

`5da08aa08e8d28d0d4b6765c144306615230c6a8` (on `coop-debug`, parent
`a65d44ecd0613924c4d52460a5c695c880b2b151`):

```
perf: use intrusive LRU list in Wii SFX cache (REVC-92)
```

`git show --numstat`:

```
57  18  src/audio/WiiSfxCache.cpp
10  3   src/audio/WiiSfxCache.h
380 0   tests/wii_audio_streaming_test.cpp
3 files changed, 447 insertions(+), 21 deletions(-)
```

The header replaces `Entry::lastUse` and `m_useSerial` with `Entry::prev`/
`Entry::next` and `m_lruHead`/`m_lruTail` (sentinel `NoEntry = 0xFFFFFFFFu`)
and adds private `LinkMostRecent`, `Unlink`, `Touch` helpers; `Evict` now
takes the entry index so it can unlink before freeing.  The entry array and
public API are unchanged.  The linked-list operations are:

```cpp
void
WiiSfxCache::LinkMostRecent(uint32_t index)
{
	Entry &entry = m_entries[index];
	entry.prev = m_lruTail;
	entry.next = NoEntry;
	if(m_lruTail != NoEntry)
		m_entries[m_lruTail].next = index;
	else
		m_lruHead = index;
	m_lruTail = index;
}

void
WiiSfxCache::Unlink(uint32_t index)
{
	Entry &entry = m_entries[index];
	if(entry.prev != NoEntry)
		m_entries[entry.prev].next = entry.next;
	else
		m_lruHead = entry.next;
	if(entry.next != NoEntry)
		m_entries[entry.next].prev = entry.prev;
	else
		m_lruTail = entry.prev;
	entry.prev = NoEntry;
	entry.next = NoEntry;
}

void
WiiSfxCache::Touch(uint32_t index)
{
	if(m_lruTail == index)
		return;
	Unlink(index);
	LinkMostRecent(index);
}
```

`Acquire` preserves the old ordering side effect on a resident entry even
when the requested size differs: it touches the entry first, then returns
`NULL` without incrementing `pins` or `hits`; a matching hit increments both.
A new miss keeps the original allocation/read/flush path, links the entry at
the newest end, and updates `m_residentBytes` and `m_misses`.  Eviction walks
the list from `m_lruHead`, skips entries with `pins != 0`, evicts the first
unpinned resident entry, unlinks it before freeing, clears its links, subtracts
its allocation and increments `m_evictions`.  `Shutdown` resets both list
ends to `NoEntry`; `MakeRoom` and all failure paths keep their original
semantics.  The `m_entries` table is still one `calloc` allocation; the list
adds only `prev`/`next` (8 bytes, padded to 32-byte entries) per sample.

Complexity change: old eviction scanned all `m_sampleCount` (524) entries for
every victim.  New hit updates, insertions and unlink/relink operations are
O(1); eviction reaches the common unpinned head directly, and only traverses
pinned resident entries ahead of it.  If many/all entries are pinned it can
still walk that pinned prefix (worst case the resident set), and `MakeRoom`
still loops once per eviction required; no wall-clock benchmark is claimed.

### 1.3 Host equivalence and mutation audit

`tests/wii_audio_streaming_test.cpp` now includes `WiiSfxCache.cpp` through
`WII_SFXCACHE_SOURCE` (with a no-op `DCFlushRange` host stub) and adds 42
checks (404 total):

- `scenario_sfx_cache_lru_order`: invalid initialise inputs; budget alignment;
  initial misses/resident bytes; hit touches sample 0 so sample 1 is evicted;
  pinned entries never evicted; all-pinned miss returns `NULL` without
  changing state; pinned-head skip evicts the first unpinned entry; later
  evictions unlink cleanly; `Shutdown` resets counters/list and rejects
  `Acquire`; reinitialise resets list/stats; mismatched-size `Acquire` returns
  `NULL` but still updates LRU order (so the next miss evicts the former second
  entry, not the mismatched sample); data bytes are verified from every
  successful pointer.
- `scenario_sfx_cache_lru_differential`: 600 deterministic pseudo-random
  operations over 12 samples, budget 192, varied sizes/pins/releases, compared
  after every operation against an independent reference model that reproduces
  the old `lastUse`/serial full-scan algorithm, checking success/NULL, data
  bytes, hits, misses, evictions and resident bytes.  Requires non-zero hits,
  misses and evictions for coverage.

Host results:

- Exact parent `src/audio/WiiSfxCache.cpp`
  (`5c009a3f0eab96ea493fe6517aad6a69fd56b8422fa519e94c93a0cd6092223e`,
  3,004 B) and `WiiSfxCache.h`
  (`c1cc6bccf8d9d3af66aff7cd0eb81e08d52cb98a87713e29bb8ca4b9854d4f6e`,
  1,020 B) were extracted with `git show HEAD:...` into `revc92-baseline-src/`
  and compiled with the final test through `WII_SFXCACHE_SOURCE`
  (`revc92-baseline-build.sh`, 499 B, SHA256
  `1ec0b7f7c9e8597a143d2f655f86b775af0d8edbb5581b024360349b298ffb7f`;
  empty build log, 0 B).
- Parent result (`revc92-newtest-baseline.txt`, 4,192 B, SHA256
  `3f966177008f3acdf5f58ff137fab5da5a19443f0331960a08722032df617182`):
  **404 checks, 0 failures - all tests passed**.  Parent passing is expected
  for an exactness-preserving optimization; the differential model is derived
  from the pre-change algorithm.
- Optimized source (`revc92-newtest-fixed.txt`, 4,258 B, SHA256
  `04d6c25f0a31c31a3449ed6e74d9b3c8ea7bc10f615b4afc525ab99918a08384`):
  **404 checks, 0 failures - all tests passed**.
- All 25 host test files pass via `revc67-tests.sh`, `count 25 failed 0`
  (`revc92-tests-final.txt`, 7,089 B, SHA256
  `28274189e1573da4dcfe577e6276f2e3c64cce0902d984d622503d0d12947bc3`;
  `wii_audio_streaming_test` 404/0).

Mutation audit `revc92-mutate.py` (fresh baseline compile/run for every
mutant in a temporary tree, production/test sources copied and hash-checked
unchanged after the audit):

- 12 mutants, **12 killed, 0 survivors, 0 proven equivalents**:
  `M01_evict_from_tail`, `M02_ignore_pins`, `M03_no_touch_on_hit`,
  `M04_skip_mismatch_touch`, `M05_no_link_on_insert`,
  `M06_no_unlink_on_evict`, `M07_unlink_head_not_updated`,
  `M08_unlink_next_prev_not_updated`, `M09_tail_not_updated_on_link`,
  `M10_no_prev_link_on_insert`, `M11_touch_noop`, `M12_link_prev_wrong`.
- Restored production/test hashes: `WiiSfxCache.cpp`
  `f725a6a3914f8d9a9e3e0af84a383bf92d9d4326a824244279b706ac19bb2ef2`;
  `WiiSfxCache.h`
  `d1a4601d374f6bdaf8f86cc5ec8a886702b656b988476cba65a5c2a59a12790f`;
  `wii_audio_streaming_test.cpp`
  `675eb4cc9315b26ef9be53cfbf476ad5e5b417974c06d009bbb7f3e54e141685`;
  unchanged sources `FileMgr.cpp`
  `e2f56c35cf6634b5f959ebd42efc7dfb97eded5ebc3993525f1a0a83b8506026`,
  `PCSave.cpp`
  `8972715d6389cf81b37ddb24c2e0e0c51c36f32036d9027d221a41cdd970e960`,
  `WiiAudioStreaming.cpp`
  `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` and
  `sampman_wii.cpp`
  `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae`
  matched before and after.
- Evidence: `revc92-mut-results.json` (13,572 B, SHA256
  `e597b3a743f13f28273c61e27dc8b9696d035a6578deae50bd2478d81562a350`),
  `revc92-mut.log` (4,703 B, SHA256
  `c398e2c4de4464483b4beab4fc3f6d70d94f4a1b3cf92181b5e1c4a6c89ea7bc`),
  `revc92-mutate.py` (9,246 B, SHA256
  `b4e5ecec2d9d535e49019628fddf1e0c8e27bd18b4d0e00dda74c1755afed4ab`).
  Every mutant ran a fresh baseline compile/run and required the fixed
  baseline to pass before the mutated `WiiSfxCache.cpp` was compiled; all 12
  failed with clean test `FAIL` output.

## 2. Audit findings and limits

| Subarea | Finding | Action |
|---|---|---|
| `WiiSfxCache::EvictLeastRecentlyUsed` | Every eviction scanned all `m_sampleCount` (524) entries to find the oldest unpinned one; repeated evictions via `MakeRoom` repeated the scan. | **Optimized** in `5da08aa0`: intrusive head/tail LRU list; O(1) touch/link/unlink, eviction walks only pinned prefix from head. |
| `WiiSfxCache::Acquire` hit/mismatch/insert order | Hits and mismatched-size resident accesses must update recency; inserts must become newest; failure paths must leave state unchanged. | Reimplemented via `Touch`/`LinkMostRecent` with the same ordering semantics; pinned by scripted and differential tests (`M03`, `M04`, `M05`, `M09`–`M12` killed). |
| `WiiSfxCache::MakeRoom` / `Evict` accounting | Pins block eviction; all-pinned returns `NULL`; eviction unlinks, frees, subtracts allocation, zeros entry and increments evictions; `Shutdown` frees/reset. | `Evict(index)` unlinks before free and clears list; pinned-all behavior and stats preserved (`M02`, `M06`–`M08` killed). |
| Existing REVC-80..91 fixes | Stream state, cache checksum/atomic write, FileMgr save/write reporting, PCSave probe validation. | Unchanged; all prior host checks pass. |
| No wall-clock claim | Host tests do not time the cache; Dolphin gates do not instrument CPU work or frame rate. | Structural complexity reduction plus exact-equivalence/differential proof only. |

Remaining low-risk observations / limits: real Wii hardware, audible output
and real Wiimote speaker remain unvalidated (Dolphin is hidden and muted);
the optimization is verified by source/equivalence tests and 13 gameplay gates
but has no controlled wall-clock/frame-time measurement; `EvictLeastRecentlyUsed`
still walks pinned resident entries ahead of the victim and scans the resident
list when all entries are pinned (worst case O(resident entries), common
unpinned head O(1)); the host test compiles `WiiSfxCache.cpp` directly with a
no-op `DCFlushRange` stub and a fixture file rather than the full engine/ASND
audio stack; no direct Dolphin boot of the DOL was attempted in this unit
(section 4.1), so the gameplay gates ran on the ELF from the same release
build; `WiiSfxCache` still uses a single fixed 6 MB budget and synchronous
`fseek`/`fread` on misses; prior REVC-80..91 audio/cache/save limits remain as
recorded.

## 3. Rebuilt release (from `5da08aa0`, clean tree)

Build command (MSYS bash, `CMAKE_BUILD_TYPE=Release`,
`REVC_WII_MEMSET_GUARD=OFF` in `build-wii-release/CMakeCache.txt`):

```
/usr/bin/cmake --build build-wii-release --target reVC -j4
```

Log `revc92-build-release-final.log`: 1,277 B, SHA256
`0e4ffecc6608b50ee990dc9f2ee2ae006e56a3209261fda02413304e985e5e7b`.
The configure log shows `Building reVC GIT SHA1:
5da08aa08e8d28d0d4b6765c144306615230c6a8` and `git sha for the banner:
5da08aa08e8d28d0d4b6765c144306615230c6a8`; the build recompiled
`extras/GitSHA1.o`, `audio/WiiSfxCache.o`, `audio/sampman_wii.o` and
`wii-port/wii_game.o`, and relinked the ELF; the DOL artifact was regenerated
from that link and its bytes changed from the REVC-91 build.

- ELF `build-wii-release/src/reVC.elf`: **37,532,908 B**, MD5
  `15B1FF73DD4385E748A95BA5049378D4`, SHA256
  `ff7fa6754ceeb643a0bbb0e25fddb7779a265ee13e8c051d6ac77a992e50a294`.
- DOL `build-wii-release/src/reVC.dol`: **5,455,408 B**, MD5
  `9F70D8F41DDC662CB8D69A84D96D1EBB`, SHA256
  `15702f76c054ef4e562a82ae4d4b145e9cf03ee39a632edb902a1a66643dd4a1`.
- Against the REVC-91 release (37,530,284 B ELF / 5,455,152 B DOL): ELF
  **+2,624 B**, DOL **+256 B**, loadable **5,455,144 B** (**+260 B** vs
  5,454,884 B); the added list fields/helpers account for the code/data
  growth while removing the full scan.
- Release gate `revc92-release-gate.txt`: 978 B, SHA256
  `f654e391b0374b544c4abc43bedd91aec7d18ab81e41acfa0652067f6ce67121`;
  stamp `'Dec 26 2026 20:41:54 UTC'`, git SHA
  `5da08aa08e8d28d0d4b6765c144306615230c6a8`, raw loadable SHA256
  `68dd4bff8fb73aa1030d2df424f2604f2d3e76a002342fbdb7abacf008c07d66`,
  normalized loadable SHA256
  `bd154b829650bfdb7ad3e76f3f616161431f64a4692683a8d1a93ce70de20178`,
  `__wrap_ symbols: 0`, no `WII memguard` string.

## 4. Release gates, SD and profile

### 4.1 Harness and profile

A fresh private profile `dolphin-profile-revc92` was seeded from
`revc92-profile-config-backup.zip` (12,573 B, SHA256
`3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`).  The
shared SD baseline was restored through `revc73-restore-sd.py` and verified
with `revc58-check-sd.py` before the runs (`revc92-sd-before-restore.txt`,
883 B, SHA256
`1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`;
`revc92-sd-before.txt` and `revc92-sd-pre.txt`, 169 B each, SHA256
`c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`).

The runner `revc92-run.ps1` (3,601 B, SHA256
`40effb6227cc42e31be99dd2bc6d6fdd903b5adac5df7151224cfb8fe02e86e6`)
ran Dolphin `-b -e <release binary> -u dolphin-profile-revc92` with
`Dolphin.DSP.Backend=No Audio Output`, `Muted=True`, `Volume=0`,
`ConfirmStop=False`, `WiiSDCard=True`, `WiiSDCardEnableFolderSync=False`,
`WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, `WriteLogToFile=True`,
`WiimoteEnableSpeaker=True`, hidden (`-WindowStyle Hidden`), own PID only, a
250 ms visible-window watcher on that PID, fault-marker stop check and the
120 s post-close teardown grace.  The runner `revc92-run-gates.py` (7,439 B,
SHA256 `6a5c97cfabb3d54c1aa573cf05aff9e7edee5ea93bd5dd0a954bcb37c6295e58`)
used the same 13 input pairs as REVC-77..91 and asserts `killed=False`,
`exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and an autotest
line before accepting each gate.  It restored and verified the shared SD
baseline after every gate.

No direct DOL boot was attempted in this unit.  The established hidden muted
route loaded the ELF `build-wii-release/src/reVC.elf` from the same
`5da08aa0` release build as `reVC.dol`; the release gate records a DOL hash,
and only the DOL hash is recorded.  All 13 gates below are from that clean
ELF run in one uninterrupted runner invocation, each on its only game run.

### 4.2 Gate outcomes (each gate's only run, no retry)

| Gate | Inputs (script / autotest) | Elapsed | Log bytes / lines / SHA256 | Outcome |
|---|---|---:|---|---|
| `revc92-gate-hd` | `revc64-input-script.txt` `b23831e3.` / `revc64-autotest.txt` `d140d842.` | 299.1 s | 1,463,865 / 15,903 / `db7e6f456c679548ea3e7ceab928017aeb6c01012f71dc714d506c1a618db0d4` | 150 s played, quitting; replay save-to-HD/load-from-HD path=sd:/apps/reVC/replay.rep; replay ended frames=477 player_peds=4 partner_peds=3; GenericSave OK totalSize=201728; quicksave ok=1 at t=85015 / load valid=1 at t=95008; SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0 |
| `revc92-gate-garage` | `revc61-garage-passenger.txt` `b8c2ac16.` / `revc67-autotest.txt` `e1535c1a.` | 223.0 s | 1,340,326 / 14,374 / `51763aee7710783590f69154e92436f5ee51a698f4a77299747c5a7edd390f46` | 120 s played, quitting; respray on player 2's car; respray froze player 2's controls; garage released controls |
| `revc92-gate-hideout4` | `revc67-input-script.txt` `aac6d169.` / `revc67-autotest.txt` `e1535c1a.` | 220.2 s | 1,192,261 / 12,937 / `fc6a2209025465d0c4f0f9983d7c46e4cba59748f49830c150476c4d75955c6e` | 120 s played, quitting; garage type=16 open foot=0 car=1 stored=0 max=4 state=3 at t=27527; full branch stored=4 max=4 door=1 nearDoor=1 at t=30029; full message GA_21 at t=102034 |
| `revc92-gate-idx0` | `revc68-wider-idx0.txt` `629495cd.` / `revc68-autotest60.txt` `e2111cc5.` | 101.8 s | 1,081,921 / 11,549 / `c97df8286d66542f1d382d4ff4e9cd28d9d9b0d3dcf3a7d7e5bb39d73c07ed9d` | 60 s played, quitting; garage type=17 open foot=0 car=1 stored=0 max=4 state=3 at t=18353; full message GA_21 at t=39557 |
| `revc92-gate-idx3` | `revc68-wider-idx3.txt` `a3a1ab50.` / `revc68-autotest60.txt` `e2111cc5.` | 90.5 s | 995,830 / 10,650 / `3578bf514ef8ca45dfbfc19aab6a1edec9ee156a6e2acf774c3af4dc4c54d7b1` | 60 s played, quitting; garage type=18 open foot=0 car=1 stored=0 max=4 state=3 at t=18799; full message GA_21 at t=40003 |
| `revc92-gate-idx6` | `revc68-wider-idx6.txt` `afe61475.` / `revc68-autotest60.txt` `e2111cc5.` | 79.6 s | 1,067,919 / 11,419 / `03da9265bbb4df88c02907b491995cbba843b2b525ff5c59c064fb6cf578fb56` | 60 s played, quitting; garage type=25 open foot=0 car=1 stored=0 max=4 state=3 at t=18450; full message GA_21 at t=39654 |
| `revc92-gate-koth` | `input-script-koth.txt` `7ea6ace6.` / `revc46-autotest-140.txt` `20ad30b4.` | 217.7 s | 1,698,307 / 18,345 / `6863ea133230248de6dbbc8ba6c7f78faaa53ecf8396de4f329dc06bb5587153` | 140 s played, quitting; king of the hill on at -1524 -1135; to player 1, +$1000 (89990 ms held); off (over) |
| `revc92-gate-toyrace` | `input-script-rc-race.txt` `82dc9ac1.` / `revc46-autotest-200.txt` `3659e0a6.` | 348.4 s | 1,942,149 / 21,008 / `46f875bb7803e5800035b88411bc9ae585d6f564e68c8b3af0376f4d687f1e0f` | 200 s played, quitting; rc race on; rc race off (over) |
| `revc92-gate-toyrace-driven` | `revc71-rc-drive.txt` `f0926101.` / `revc46-autotest-200.txt` `3659e0a6.` | 263.5 s | 1,824,683 / 19,868 / `ca29f7bbdea61e78d5cc01a4df318652bb18ffd672c97c50363991b1dbc9d845` | 200 s played, quitting; rc race on; to player 3, +$1000; rc race off (over) |
| `revc92-gate-danceoff` | `input-script-dance-off-hits.txt` `b1cc33d0.` / `revc46-autotest-140.txt` `20ad30b4.` | 195.5 s | 1,204,222 / 13,035 / `7c814bdf0efdb92c959b64519ca72013af4699dbf8da0897ab3f3ed848bf09b4` | 140 s played, quitting; dance-off, 59 hits; prompts jump=98 duck=103 nod=95; to player 1, +$1118; off (over) |
| `revc92-gate-smuggling` | `input-script-smuggling-run-sail.txt` `c5c92572.` / `revc46-autotest-360.txt` `2d3bd875.` | 432.1 s | 2,958,005 / 32,368 / `8428d3bcb16c9a4cbd9a2223597f707960f559864d105675590ff211b79b3bc0` | 360 s played, quitting; smuggling run on; drop 1/2/3 each 4 crates; run off (delivered); party wall is back |
| `revc92-gate-cnr` | `input-script-cnr-play.txt` `febf15ca.` / `revc46-autotest-100.txt` `6610fac6.` | 129.6 s | 1,081,865 / 11,671 / `0d43591f0f95bb8130906d752444cf98546c92b5b25f82164b09b3d2f8130272` | 100 s played, quitting; cops & robbers on; case to player 1; case delivered by player 1 |
| `revc92-gate-copshift` | `input-script-cop-shift-takedown.txt` `ac8e559b.` / `revc46-autotest-200.txt` `3659e0a6.` | 254.4 s | 2,075,234 / 22,346 / `f5dd57ef7f38c15a886b622879d2db8e960e5d95d81a1d18a72c3ed2d669a014` | 200 s played, quitting; cop shift on; case open; case lost (leash); cop shift off (siren off); party wall is back; drive geo base=0.870 z=14.642 colz=-0.81,-0.81,-0.81,-0.81 nz=1.00,1.00,1.00,1.00 ratio=0.88,0.88,0.88,0.88 spring=0.45 line=0.80 t=176761 |

Total gate elapsed time: **2,855.4 s** on the ELF gate run, one uninterrupted
runner invocation, each gate its only game run.  Every gate was
`killed=False exitCode=0`, had `maxVisibleWindows=0`, `faults=0 shutdown=1`,
contained `WII init: DMAudio done`, both expected `WII autotest:` lines, and
the expected gameplay outcome above; no timeout, hang, teardown stall, retry
or host interruption occurred in the accepted run.  (Host load made this run
slower than REVC-91's 2,587.3 s, but every gate still completed on its first
run.)  Full input hashes, runner records and outcome lines are in
`revc92-gates-evidence.txt`; per-gate runner records are in
`revc92-run-*.txt`.

### 4.3 Records, SD verification and cleanup

- Runner console `revc92-gates-console.log`: 14,546 B, SHA256
  `5fe7174e9ad7e3515a8c03ab26a38f1dcdfcd7d4c79b049162bfbcb90d889332`;
  gate summary `revc92-gates-summary.txt`: 6,418 B, SHA256
  `27184058b4594e39a25cdbfd45963aff0b627e31cd17e804a7dc230ead0ada8e`;
  extracted evidence `revc92-gates-evidence.txt`: 16,894 B, SHA256
  `60e10b5e8aea5de98a9a68f6a40cdb34d56298fbb9b6bf05754a3f87d659960f`
  (generated by `revc92-gates-evidence.py`, 4,807 B, SHA256
  `4e1528b04f4bf3fb509033afc1e498bbd1590a963c240b00fa4b7db14133a704`);
  profile log manifest `revc92-log-manifest.txt`: 1,628 B, SHA256
  `5a27f591c04df1db8eb63ca42a26df4268a475ece84fb4c7785e16eb6124ef60`
  (14 files, 22,001,821 B: 13 gate logs 19,926,587 B plus `dolphin.log`
  2,075,234 B, a copy of the last run `copshift`).
- No REVC-92 Dolphin process remained (no Dolphin.exe command line matched
  the REVC-92 profile/ELF; two unrelated Dolphin.exe processes from other
  lanes were present and were not touched).  The private profile
  `dolphin-profile-revc92` was deleted entirely at cleanup (51 files,
  22,534,938 bytes including the 14 logs).  Compact evidence files are listed
  in `revc92-evidence-manifest.txt` (38 files, 3,520 B, SHA256
  `149ebc8f6490e6b5330c99ec8f286c4651ba444e240bf0c293d26240d995d935`).
- Final SD restore/verify on the shared image `F:/opencode_tmp/reVC-sd-39.img`:
  `revc92-sd-final-restore.txt` 883 B, SHA256
  `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`
  (exit 0); `revc92-sd-verify.txt` 169 B, SHA256
  `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`
  (exit 0): `/APPS/REVC/input-script.txt` 1,088 B
  `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
  `/APPS/REVC/autotest.txt` 5 B
  `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
  The shared SD image was restored to baseline, not deleted; a final
  post-cleanup `revc58-check-sd.py` also exited 0 with the same hashes.
- Cleanup record `revc92-cleanup.txt`: 2,473 B, SHA256
  `2a16da277b72ef74b974963244f5fb46d292c27a75ae7ec137919fbb3be84434`.
  Removed the private profile directory (51 files, 22,534,938 B); temp/
  opencode scratch removed (`revc92-baseline-test/` 1 file 413,326 B,
  `revc92-baseline-src/` 2 files 4,024 B, `revc92-fixed-test/` 1 file
  414,022 B, `revc92-mut/` 108 files 11,784,447 B, two empty build logs,
  0 `revc92-*.pyc`; recorded scratch 12,615,819 B); `D:/PortalData/temp`
  had no `revc92*` entries.  The pre-existing untracked `build-log.txt` and
  `build-wii-release/` were not staged, reverted or deleted;
  `DISPATCH-LEDGER.md` was not edited.
- `RELEASE-IDENTITY.md` and `CHANGELOG.md` (created in REVC-84) are updated
  with the current REVC-92 release identity, optimization result and the
  priority note; `COOP-REVIEW.md` records the unit before `## Not covered`.

## 5. Cleanup and not covered

Cleanup and final SD/process verification are recorded in section 4.3 and
`revc92-cleanup.txt`; the final SD baseline is verified with exit 0 and no
own Dolphin remains.

Not covered: real Wii hardware, audible output and real Wiimote speaker
(Dolphin is hidden and muted, so no audible, wall-clock audio-render or real
Wiimote speaker claim is made).  No controlled wall-clock/frame-time
benchmark was run, so no frame-rate or latency improvement is claimed; this
unit proves the structural change (full-table scan removed from the common
unpinned eviction path; O(1) hit/insert/link/unlink operations) and exact
behavioral equivalence against the parent algorithm.  The equivalence test
compiles `WiiSfxCache.cpp` directly with a no-op `DCFlushRange` stub and a
file fixture, not the full ASND/sampman stack; the 13 gates exercise normal
SFX/cache use but do not instrument cache hit/miss/eviction counts or CPU
time.  No direct Dolphin boot of the rebuilt DOL was attempted in this unit
and the accepted 13-gate run used the ELF from the same `5da08aa0` release
build, with both ELF and DOL hashes recorded by the release gate.  Eviction
still walks pinned resident entries ahead of the victim and scans the resident
list if all entries are pinned; the synchronous miss path (`fseek`/`fread`)
and fixed 6 MB budget are unchanged.  Prior REVC-80..91 limits remain as
recorded, including non-Wii save backends, save/replay content beyond the
gates, `ReadInSizeofSaveFileBuffer`/`MakeValidSaveName`/`GenericSave` call-site
observations, WAV/ADPCM malformed edge cases, >32 KB IMA blocks, MPEG
decode/seek/close, cache FAT durability and ASND IRQ timing versus `StopVoice`.
