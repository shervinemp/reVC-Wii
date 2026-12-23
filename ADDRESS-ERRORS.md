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
