# Invalid memory accesses in Dolphin runs

What the emulator reported across the archived reVC-coop run logs, what the
exact binary says those addresses are, and what is and is not proven about
them.  Recorded in the REVC-40 baton.

## The occurrences

Across the 47 archived logs in the Dolphin profile's `Logs` directory there
are exactly **two** invalid memory accesses, both writes, no reads:

| log | build | access |
|---|---|---|
| `dolphin-revc27-run1.log:16754` | `dol 4e5abc8f...` built Dec 22 2026 13:40:44 UTC | `Warning: Invalid write to 0x00000004, PC = 0x80454ea0.` |
| `dolphin-revc37-run1.log:26824` | `dol d4827c94...-dirty` built Dec 22 2026 17:27:35 UTC | `Warning: Invalid write to 0x00000010, PC = 0x80456e1c.` |

The exact text, from Dolphin's `Core\PowerPC\MMU.cpp:1221`:

```
W[MASTER]: Warning: Invalid write to 0x00000004, PC = 0x80454ea0.
The game probably would have crashed on real hardware. Enable MMU in advanced settings to accurately emulate game crashes.
```

Both are the **last event of their run**.  The lines immediately before are
the shutdown sequence, not gameplay:

```
DSP_CONTROL halt bit changed: 0990 -> 0804
Switching to ROM ucode
Wrote PI_FIFO_RESET: 00000001 / 00000000
Opening /shared2/sys/SYSCONF
ES: Close
Warning: Invalid write ...
```

39 of the archived logs reach that shutdown sequence; 2 of those 39 show the
fault (about 5%).  Nothing in gameplay ever produced one.

## Attribution

The builds that produced the two faults no longer exist as binaries, but the
commits do.  Commit `4e5abc8f` (the revc27 build, clean) was rebuilt exactly
with the same devkitPPC toolchain in a scratch worktree, and the PCs were
mapped through its own symbol table and disassembly:

* `0x80454ea0` = `memset+0x118` (`memset` at `0x80454d88`, size `0x180`).
  The instruction there is `stwu r10,4(r8)` with `r8 = r9-4`, so the reported
  address is the running destination pointer `r9`; the destination given to
  `memset` was NULL (or NULL+4 once the word loop is entered).  The write is
  the word-fill loop of `memset`.
* `0x80456e1c` = `quorem+0x44` (`quorem` at `0x80456dd8`, size `0x340`).
  The instruction at that PC in this layout is `lwzx r31,r28,r11`, a load,
  so the exact instruction for this second fault is **not** verified -- its
  build was dirty and cannot be rebuilt byte-exactly.  The address lands
  inside `quorem` in this layout.
* The two fault addresses are `0x1f7c` apart in two different builds.  That
  distance is a property of newlib's internal layout, which does not change
  between builds, so both faults are in the same newlib region in both
  binaries.

`memset` and `quorem` are both reachable from newlib's formatted-output path
(`__svfprintf_r` pads with `memset` and formats floats through `_dtoa_r`),
which is consistent with a printf-family call during teardown.

## Mechanism and status

A near-NULL destination written inside newlib during the shutdown tail, after
IOS has been shut down.  The most consistent explanation is a printf-family
call on a torn-down stream or state from a thread still running while the
main thread resets the console -- but the caller is not in the log, so that
is the explanation the symbols support, not a proven call chain.

On real hardware with the MMU active this is a DSI (data storage interrupt) --
the "address error" the user saw reported by other ports.  Under Dolphin the
write is discarded with a warning, so the run exits normally.  It has no
gameplay effect: the game has already quit when it happens.

**Not fixed.**  A fix needs the caller, and the caller is not recoverable
from these logs.  The available next step is a probe in a future run:

* Dolphin's own warning is already a report-only probe before any address
  masking (it reports PC, address and direction).  It cannot be extended to
  thread/size/first-N here because Dolphin's source is not in this
  environment and is not rebuilt by this port.
* To name the caller, run the profile with MMU enabled so the next
  occurrence raises a DSI and libogc prints the register dump, or wrap
  `memset` in the port with a report of `__builtin_return_address(0)`.
  Both need a re-occurrence (~5% of clean shutdowns) to produce evidence.

## REVC-41: the memset guard, and the next occurrence

The debug build now wraps `memset` at the link: `REVC_WII_MEMSET_GUARD`
(CMake option, default OFF) adds `src/wii-port/WiiMemGuard.cpp` and
`-Wl,--wrap=memset`.  A destination below `0x1000` is reported with the
destination, the size, the return address, the LWP thread id and up to six
text-range words from the stack; one "armed" line per boot proves the wrapper
is in the link even when nothing faults.

* Release untouched: the rebuilt release ELF has the same bytes as the
  pre-change one once the two always-regenerated strings (build stamp, git
  SHA) are normalized (normalized SHA256 `33e025d3f7fed8636ddf754b043017891d0fe9d7e6c0123321a4a78c67ebde06`).
  The raw hashes differ only there: `30f0d792...` before, `8e72f77a...` after.
* Host test: `tests/wii_memguard_test.cpp` checks the predicate at the
  boundary (0x4, 0x10, 0x2c8, 0x2e8, 0x318 and 0xfff caught; 0x1000 not).

### The recurrence, and why it is still unnamed

The REVC-41 run hit the teardown again.  This time the exact running ELF was
still on disk, so every PC in the cluster is attributed through its own
symbol table (Dolphin `dolphin.log`, one shutdown):

| count | access | address | PC | symbol |
|---|---|---|---|---|
| 53 | read | 0x318 | 0x804578f0 | `__locale_mb_cur_max` |
| 53 | read | 0x318 | 0x804621e0 | `_svfprintf_r` |
| 1 | read | 0x318 | 0x8045feec | `_localeconv_r` |
| 1 | write | 0x2e8 | 0x803c7fac | `_sbrk_r` (libogc sbrk.c:57) |
| 1 | read | 0x2c8 | 0x803b3ed8 | `KMutexUnlock` (sync.c:143) |
| 1 | read | 0x2cc | 0x803b3b90 | `KThreadRemoveWaiter` (sync.c:57) |
| 1 | read | 0x2c8 | 0x803b3f04 | `KMutexUnlock` (sync.c:147) |

The armed guard logged only its armed line: the destination 0x2e8 is above
the first predicate (64), and -- more decisively -- the faulting store is
`_sbrk_r`'s own, not a `memset` call, so no memset predicate can catch that
site.  The predicate is widened to `0x1000` anyway, which covers the whole
low-address cluster for the memset class; it is untested against a real
occurrence until the next one.

The cluster reads as one printf-family call running while the locale, the
reent mutex and the heap are already torn down: `_svfprintf_r` and
`__locale_mb_cur_max` read the locale at 0x318, `_localeconv_r` does too,
`_sbrk_r` extends the heap, and the mutex helpers touch 0x2c8-0x2cc.  The
caller of that printf is still not in the log.  Naming it needs either
Dolphin with MMU enabled (the DSI dump carries SRR0/LR and libogc prints a
traceback) or a `--wrap=_svfprintf_r` probe that reports its return address
when the reent or locale pointer is near-NULL.

## REVC-42: probing the allocator entries

The debug probes now wrap `memset`, `_sbrk_r` and `_malloc_r` (same
`REVC_WII_MEMSET_GUARD` option, default OFF).  They report when the reent --
or a non-NULL locale it points at -- is below `0x1000`, with the destination
(or the sbrk increment, or the malloc size), the near-NULL pointer, the
return address, the thread id, the arena bounds and six text-range stack
words.  Reporting starts only after `WiiMemGuardMarkLive()`, called from the
boot path once the log is open.

* Link evidence in the debug ELF: 417 call sites go to `__wrap_memset`,
  6 to `__wrap__sbrk_r`, 21 to `__wrap__malloc_r`, and no direct calls to
  `_sbrk_r`/`_malloc_r` remain.
* A first attempt wrapped `_svfprintf_r`/`_vfprintf_r` instead.  It hung the
  boot (no console output at all, a repeated locale read loop at 0x318) and
  was dropped; the allocator probes above replace it.
* Run result: **20 clean shutdowns** (two batches of ten 120 s autotests;
  autotest.txt in the SD image was patched in place for the hunt and put back
  to 400 afterwards).  The probe did not fire.  At the historical rate of
  about 5% per shutdown that is unremarkable, so the caller is still unnamed
  and the probe stays armed for the next occurrence.
* Release gate: a fresh release build with the option OFF has the same
  loadable image as the baseline once the build stamp and git SHA are
  normalized (normalized SHA256 `a9e6e8e559302d41dae8eb7576799f3df6d84806255e0b13e9e7e40cd7d31f36`).

## REVC-43: a new shutdown fault, and the accumulated counts

During the REVC-43 Caddy football work one more shutdown fault appeared, of a
different kind:

```
dolphin-revc43-run11.log:21171: 17:09:194 Core\PowerPC\MMU.cpp:1228 W[MASTER]: Warning: Invalid read from 0x00000000, PC = 0x803bb824.
```

The PC maps, through the exact running ELF's symbol table, to
`__call_resetfuncs` at libogc `system.c:304` -- libogc's reset-function list
walk (`lwz r31,0(r31)`) during `SYS_ResetSystem`.  The run's last lines are
again the shutdown sequence, right after `ES: Close`.  The armed probes
(`memset`, `_sbrk_r`, `_malloc_r`) did not fire, correctly: this is a read of
0x0 while walking a reset-function list, not a memset or an allocation.  The
list node with a NULL next pointer is libogc state, and no game symbol is
involved.

Counting every warning in the accumulated `dolphin.log` (814,442 lines,
covering the Dec 23 builds from 14:19 to 19:22 UTC), not only the per-run
slices:

* invalid writes: 4, all `0x000002e8`: one at PC `0x803c7fac` (build
  14:19:19 UTC) and three at PC `0x803c820c` (build 15:43:35 UTC, the
  `b5096508-dirty` build -- these are the "three times" the recurrence
  report quoted);
* invalid reads: 422 in three clusters:
  * 53 x `0x318` @ `0x804578f0` + 53 x `0x318` @ `0x804621e0` + 1 x `0x318`
    @ `0x8045feec` + 1 write `0x2e8` + `0x2c8`/`0x2cc` in `KMutexUnlock` /
    `KThreadRemoveWaiter` (the REVC-41 cluster, one shutdown);
  * 147 x `0x318` @ `0x80457b50` + 147 x `0x318` @ `0x80462440` + 8 x
    `0x318` @ `0x8046014c` + 3 writes `0x2e8` + 3 x `0x2c8`/`0x2cc` (three
    shutdowns of the 15:43:35 build);
  * 1 x `0x0` @ `0x803bb824` (`__call_resetfuncs`, run 11 above).
* per-run slices kept in the Logs directory: `dolphin-revc27-run1.log`
  (write `0x4` @ `0x80454ea0`), `dolphin-revc37-run1.log` (write `0x10` @
  `0x80456e1c`), `dolphin-revc43-run11.log` (read `0x0` @ `0x803bb824`).

The near-NULL reent fault is still unfixed and its printf caller is still
unnamed; the probes stay armed in the debug build.  The `__call_resetfuncs`
read is a separate libogc reset-list fault, not seen before, and no game
caller is implied.

## REVC-48: a gameplay invalid read from a Predator spawned on the crew

Not a shutdown fault, and not near-NULL.  On unmodified `07fc841b`, running
the smuggling run on a route whose first drop is at (-322,-1111) crashed
right after the first police boat spawned (`dolphin-revc48-base1.log`, debug
build with the memset guard armed):

```
47:38:259 N[OSREPORT]: WII coop: drop 1 at -322 -1111
47:38:307 N[OSREPORT]: WII coop: heat on the water
47:38:315 W[MASTER]: Warning: Invalid read from 0xbf7f8783, PC = 0x801941fc.
```

The PC maps through that build's symbol table to
`CPhysical::ProcessShiftSectorList(CPtrList*) + 0xd4`, the `lwzu r27,4(r30)`
that reads a sector list entry.  `r30` was the `lists` pointer passed in from
`CPhysical::ProcessShift`, i.e. `node->sector->m_lists` for an entry-info
node; `0xbf7f8783` (a subnormal-float-looking word, not a Wii pointer) was
the value reached there.

The trigger was the first Predator spawning on top of a crew boat.  The
water-node search in `SpawnPursuer` aims `kPursuerDistance` (130 m) from the
crew but calls `FindWaterNodeNear(..., 200.0f)`, so near a sparse coast it
can return the node the crew is on.  A diagnostic boot with the random seed
fixed to 1 (`dolphin-revc48-seed1.log`, temporary instrumentation) shows it:

```
WII coop: drop 1 at -633 -1132
WII coop dbg: police boat 1 spawn at -604 -1280 6, boat at -604 -1280
WII clearspace: entity model=160 at -604.5 -1279.5 6.8: 2 found
WII clearspace:  [0] type=2 model=176 pos=-604.5 -1279.5 7.4
WII clearspace:  [1] type=3 model=0 pos=-603.8 -1279.1 8.0
15:32:232 W[PowerPC]: ISI exception at 0x3d76c704
15:32:239 W[MASTER]: Warning: Invalid read from 0xbceb26d1, PC = 0x803d1884.
```

The ISI and the second read are the panic path (`__libogc_print_stack`);
the corruption came from spawning the Predator on the player's boat.  Fixed in
REVC-48 in `SpawnPursuer`: up to 8 headings are tried, and a candidate within
`kPursuerMinDistance` (80 m) of any crew boat is rejected by
`RunSpawnClearOfCrew` (host-tested in `tests/wii_run_target_test.cpp`).
After the fix, `dolphin-revc48-final1.log` and `final2.log` spawned the two
Predators 150 m and 163 m from the crew, completed all three drops, and had 0
`Invalid read` and 0 `Invalid write` lines (each armed memguard log had only
its boot line).

DOLPHIN-DEBUGGING.md has the complete REVC-48 run evidence.
