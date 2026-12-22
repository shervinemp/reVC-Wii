# Running the co-op build under Dolphin

What works, what does not, and why. Written from a debugging session on the
co-op branch (`coop`, tip e673dc46) against Dolphin 2503a.

## Boot the ELF, not the DOL

Dolphin loads `build-wii/src/reVC.elf` fine. The packaged `reVC.dol` hangs at
about 3% CPU with a black screen, while the same build as an ELF runs at full
speed. The DOL is a byte-exact image of the ELF's loadable segments, so this is
not a bad DOL: Dolphin applies its HLE function patches (printf, puts,
DEBUGPrint) only when the boot executable carries an ELF symbol table, and
`DolReader::LoadSymbols` always returns false. A symbol-stripped ELF reproduces
the hang exactly, and renaming `printf` or `DEBUGPrint` in the ELF reproduces it
while renaming `puts` does not. On the console the DOL boots normally. There is
nothing to fix in the DOL generation for this; it is a Dolphin limitation.

## The SD card

The game needs a writable SD card with the game data on it:

- `sd:/apps/reVC` must hold the GTA VC assets (`DATA/GTA_VC.DAT` and the rest),
  because a DOL launched from a host path gets no usable launch directory.
- Leave free space on the card. With a completely full FAT image every write
  fails: `fclose` returns -1, `fsync` returns 0 but persists nothing, and
  `debug.log` stays at 0 bytes. This cost a whole session once.
- Dolphin's SD folder sync (folder -> image on boot, image -> folder on exit)
  is the easy way to change the card's contents.

## Reading the game's log

`apps/reVC/debug.log` is the port's log, but under Dolphin only data flushed by
`fclose` is reliable (libfat's `fsync` does not update the directory entry).
The practical channel is OSReport: define `WII_CONSOLE_REPORT` locally in
`WiiTrace.cpp` (a debug-only define, never in a shipped build) and every trace
line appears in Dolphin's own log, which can be read while the game runs.

Dolphin's log is in `<user folder>/Logs/dolphin.log`; with `-u <profile>` it is
in the profile, not `%APPDATA%`.

## Controllers: GameCube pads are the Dolphin route

Emulated Wii Remote extensions are never reported to the game under Dolphin:
with `Extension = Nunchuk` or `Classic` configured and an input device present,
`WPAD_Probe` returns an error and both the probe and `data.exp.type` read 0 on
every channel. A minimal libogc program that only calls `WPAD_Init` shows the
same, so it is the emulator, not this port (hardware testing used Nunchuks and
worked).

The co-op join path needs a controller with something to walk with, so under
Dolphin a Wii Remote partner can never join. GameCube pads take the same path:
set `SIDevice1..3 = 6` in `Dolphin.ini` (port 0 is a GC controller by default)
and map `GCPad2..4` to any input device. Partners then join and the shared
camera reports them:

    WII coop: partner 2 controller present
    WII coop: partner 2 joined
    WII coop: player 2 in
    WII coop: camera players=2 ...
    WII perf: ... players 2-2 state=9

Four pads gave a four-player session (`players 4-4`, 59.9 fps, clean quit).

## Unattended runs

Put `autotest.txt` in `sd:/apps/reVC` with `<players> <seconds>` (e.g. `2 40`).
The game then skips the frontend, starts the free-roam script, joins that many
players as their controllers are there, plays, and quits itself. The run's
perf line lands in the log every ten seconds.
