# Running the co-op build under Dolphin

What works, what does not, and why. Written from the debugging of the co-op
branch (`coop`, tip e673dc46) against Dolphin 2503a. Everything below was
verified on this machine unless it says otherwise.

## Boot the ELF, not the DOL

Dolphin loads `build-wii/src/reVC.elf` fine. The packaged `reVC.dol` hangs at
about 3% CPU with a black screen, while the same build as an ELF runs at full
speed.

The DOL is not the problem: it is a byte-exact image of the ELF's loadable
segments (entry and every section compared by hash), with no overlaps. Dolphin
applies its HLE function patches (printf, puts, DEBUGPrint in this build) only
when the boot executable yields an ELF symbol table, and
`DolReader::LoadSymbols` always returns false. A symbol-stripped ELF reproduces
the hang exactly; renaming `printf` or `DEBUGPrint` in the ELF reproduces it
while renaming `puts` does not. On the console the DOL boots normally.

So: in Dolphin, boot the ELF. There is nothing to fix in the DOL generation
for this.

## The SD card

The game needs a writable SD card with the game data on it:

- `sd:/apps/reVC` must hold the GTA VC assets (`DATA/GTA_VC.DAT` and the rest).
  A DOL/ELF launched from a host path gets no usable launch directory, and the
  stock install list is `sd:/apps/reVC`, `usb:/apps/reVC`, ... so the card is
  the only place a Dolphin run can find the data.
- Leave free space on the card. This is not a detail: with a completely full
  FAT image every write fails. `fclose` returns -1, `fsync` returns 0 but
  persists nothing, and `debug.log` stays at 0 bytes after a complete run
  including a clean exit. The card must have free clusters.
- Dolphin's SD folder sync (folder -> image on boot, image -> folder on exit)
  is the easy way to change the card's contents, but see the persistence note
  below before trusting the exit direction.

## Profile and log

- Do not run against the player's real profile: copy the user folder and pass
  it with `-u <profile>`. The whole configuration (NAND, Wiimote mappings, SD
  path) is then a sandbox copy.
- Dolphin's log is `<user folder>/Logs/dolphin.log`; with `-u` it is inside the
  profile, not `%APPDATA%`.
- If `Dolphin.ini` has `GDBPort` set, the emulator blocks in `accept()` before
  the CPU starts ("Waiting for gdb to connect...") and the game never runs.
  Remove the setting unless a debugger is actually attached.

## The working co-op configuration

Emulated Wii Remote extensions are never reported to the game under Dolphin
(see below), so under Dolphin partners join through GameCube pads:

- `Dolphin.ini`, `[Core]`: `SIDevice1..3 = 6` (Standard Controller; port 0 is
  one by default).
- `GCPad2..4` mapped to any input device (the mapping only matters for real
  input; presence is what the game sees).
- Boot the ELF with the assets on the SD card.

Partners then join and the shared camera reports them:

    WII coop: partner 2 controller present
    WII coop: partner 2 joined
    WII coop: player 2 in
    WII coop: camera players=2 ...
    WII perf: ... | players 2-2 state=9

Verified: two players (`players 2-2`) and four players (`players 4-4`, 59.9 fps,
skin repeats 3, stalls 0) with a clean quit.

### Unattended runs

Put `autotest.txt` in `sd:/apps/reVC` with `<players> <seconds>` (e.g. `2 40`).
The game skips the frontend, starts the free-roam script, joins that many players
as their controllers are present, plays, and quits itself. A perf line lands in
the log every ten seconds.

## Wii Remote extensions: a Dolphin limitation

With `Extension = Nunchuk` or `Classic` configured for a Wiimote
(`WiimoteNew.ini`), `Source = 1`, and an input device present, the game still
logs:

    WII pad dbg: ch0 ready=1 exp=0 playable=0 gc=0x0

`WPAD_Probe` returns an error and both the probe and `data.exp.type` read 0 on
every channel. The settings are correct as written - `Extension = <name>` is
the key Dolphin's own UI writes (`Attachments::LoadConfig`).

Minimal reproduction: `wpad.elf`, a ~40-line libogc program that only does
`WPAD_Init`, `WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR)` and prints
`WPAD_Probe`, `data.exp.type`, `err` and buttons per channel through
`SYS_Report`. It prints `probe=-1 exp=0 data.exp=0 err=0` for every channel under
Dolphin. The same API returns NUNCHUK/CLASSIC on hardware (the hardware co-op
test used Nunchuks), so this is the emulator, not this port.

Consequence: the co-op join path needs "something to walk with", so a Wii
Remote partner can never join under Dolphin. A bare remote cannot play (no
stick). Use GameCube pads.

## The watchdog, and the 4.9 s first frame

- A watchdog thread wakes every second. Liveness is a serial bumped at the end
  of every completed frame; after 5 s without a change it reports the current
  zone, the streaming counters and a heap sample.
- The initial world load under Dolphin spends about 4.9 s in one frame (the
  emulated SD/IPC and the model work behind it run far slower than the
  console). It is a slow frame, not a freeze: the frame completes, partners
  join, and the next windows report worst 17 ms.
- Classified as an emulator-speed artifact: identical with the Vulkan and Null
  video backends, identical on repeated runs with the SD image warm in the OS
  cache, and `cdwait` is 7 ms of the 4945 ms (the port's own CD/SD wait is not
  where the time goes).
- The diagnostic is now bounded instead of removed: for the first 60 s after
  the watchdog starts the no-frame alarm uses a 30 s threshold, then the
  ordinary 5 s returns (`1ac8b860`). The per-frame "WII stall" line is
  unchanged and still carries the measurement.

## Long unattended sessions

- `autotest.txt` with a long time (`4 600`, `2 300`) runs a full session, but it
  presses nothing: it is a steady-state check (stability, partner life-cycle,
  frame cost), not a mechanics test. Input-driven things (walking, the tether,
  vehicles, minigames) cannot be exercised this way.
- Measured under Dolphin: four players over 600 s - every perf window after the
  load at 59.9 fps, update ~4.1 ms, render ~4.2 ms, `skin repeats 3`,
  `stalls 0`, pads constant (`gc=0xe`, `exp=0`), no exceptions, clean quit to
  the system menu. Two players over 300 s: 59.9 fps, update ~3.5 ms, render
  ~3.6 ms. The four-player cost over two is about +0.6 ms update and +0.6 ms
  render.
- Turn frame dumping off for long runs: the XFB dump costs ~80 ms per frame and
  writes hundreds of MB, and the session then runs at roughly 0.2x real time.
- The heap trend is only visible with `CREATE_LOG >= 2` (the arena sampler is
  compiled out at the default level 1), so a slow leak cannot be seen in a
  default long run.

## debug.log persistence

- `WiiTraceLogLine` writes and flushes into libfat; `commitLog` (once a second,
  from the watchdog) calls `fsync`.
- On this SD path `fsync` returns 0 without persisting anything: the data and
  the directory entry are only written on `fclose`. A file written and fsynced
  but not closed reads back as 0 bytes; a file that is closed reads back whole.
- Practical consequence: after a crash or a kill, the tail of `debug.log` (and
  even its size field) may be missing. The reliable way to read the game's
  output while debugging is OSReport: define `WII_CONSOLE_REPORT` locally in
  `WiiTrace.cpp` (debug-only, never in a shipped build) and every trace line
  appears in Dolphin's log.
- If crash-proof logs ever matter for the port, the pattern that works with
  this filesystem is a periodic close-and-reopen, not fsync.

## Menu route to a minigame

Gesture-started modes need open ground where the party stands, so a spawn in a
street refuses them ("NEED OPEN GROUND") and a wanted party refuses every mode.
The menu start has no such check and is the route that always works. With the
party joined and clean, from the pause menu:

1. Start opens the pause menu (row 0 is Resume).
2. Six downs to "Enhancements", A.
3. One down to "Couch co-op", A.
4. Six downs to "Minigames", A.
5. Choose a row - abandon, cop shift, smuggling run, Bloodring derby, RC race,
   dance-off, cops & robbers, Caddy football, King of the Hill - and A.

Choosing a row logs "menu minigame N armed" and closes the menu; the mode
teleports and makes its vehicles afterwards. Verified with four players and the
Bloodring derby: "lobby armed for mode 2", "derby on", "derby round 1", and
"derby round 2" after the 90 s round cap, with every perf window at 59.9 fps and
players 4-4.

Driving it unattended uses input-script.txt (a debug build reads it from the
install directory): one step per line,
`<start_ms> <duration_ms> <player 1..4> <buttons> [stickX stickY]`, with buttons
from a,b,x,y,z,start,select,up,down,left,right,l,r,zl,zr,none. Times start at the
first frame the game is playing. For example:

    8000 280 1 start
    10000 150 1 down          # repeat six times
    13500 200 1 a            # into Enhancements
    15000 150 1 down
    16000 200 1 a            # into Couch co-op
    17500 150 1 down         # repeat six times
    21000 200 1 a            # into Minigames
    22500 150 1 down         # three times for the derby
    24500 200 1 a

## Caddy football: how a goal can happen

- The ball is a Caddy spawned as a mission vehicle at the pitch centre with
  `STATUS_ABANDONED`, `bIsLocked = true`, `m_nDoorLock = CARLOCK_LOCKED`, the
  engine off, the handbrake OFF, bulletproof and fireproof, health 1000. The
  code's own comment says why: "locked so the world leaves it alone ... and
  handbrake off so it rolls when it is hit".
- So it cannot be entered or driven. It moves only when something hits it -
  a player's car - and `PlayerInDerbyCar`/`PlayerInPitchCar` exclude the ball
  explicitly, so sitting in it would not even count as a player car.
- A touch is the nearest eligible pitch car within 4 m of the ball, recorded
  in `s_pitch.lastTouch` and kept until the next touch or a goal.
- A goal needs the ball within 4.5 m (2D) of a goal centre AND
  `lastTouch >= 0`, checked after a 2 s reset gate; a goal resets the ball to
  the spot, clears the touch and scores for the team defending the other goal.
  Traffic can push the ball in, but with no touch it scores nothing.
- Supported strategy: push. The script should first put a car behind the ball
  on the line to the goal, then seek past the ball towards the goal:
    seek <t> 1 -696 994 2 15000      # behind the ball (goal is +y here)
    seek <t> 1 -696 1014 2 30000     # through the ball into goal 1
  Expected lines: "WII seek: p1 d=..." falling, "WII coop dbg: pitch ball ...
  touch 0", then "WII coop: pitch goal to team 1".  If the ball rolls off the
  line, read its position from the debug line and aim the next seek behind
  wherever it is now.

## Why a menu-seated car may not move

Readings while a scripted seek held Cross in a pitch loaner: `cross=255`
(the injected state has the button), `speed=0.00`, `status=0`, `hb=0`.  Status 0
is STATUS_PLAYER (Entity.h), not abandoned, so this is not the abandoned-car
physics skip.

The path, in order:

- `CPad::GetAccelerate()` returns `NewState.Cross` (modes 0/2), or 0 when
  `ArePlayerControlsDisabled()` - that is `DisablePlayerControls !=
  PLAYERCONTROL_ENABLED`.  The default is ENABLED (Pad.cpp:870); only the debug
  camera (Cam.cpp:4846) and the debug menu set anything else, and Coop.cpp:2381
  mirrors the lead's value onto partner pads.
- `CAutomobile::ProcessControlInputs` turns that into `m_fGasPedal`, but zeroes
  it for a driver who is arrested, dragged out, exiting, or has the leave-car
  objective, and while being car-jacked.
- The thrust is applied per wheel only while that wheel has ground contact
  (`m_aWheelTimer` from the suspension spring ratio), so a car in the air, on
  its roof, or with no wheel contact gets no drive however hard the pedal is.

One run tells them apart.  The seek line now prints:

    WII seek: p1 d=.. err=.. steer=.. cross=.. acc=.. gas=.. gear=.. eng=..
              hb=.. speed=.. upz=.. z=.. status=.. pedstate=.. at t=..

Decision tree:

- acc = 0            -> the pad reports no gas: controls disabled.
- acc > 0, gas = 0   -> the car zeroed it itself: read pedstate/objective.
- gas > 0, upz < 0.7 -> the car is not on its wheels.
- gas > 0, upz ~ 1, speed 0 -> no wheel contact or no drive: compare z with the
  ground under the car, and gear/engine.

The candidate fixes are prepared in `CoopModes.cpp` (`MenuSettleCar`) and all
compiled out by default.  After the diagnostic run, define exactly one:

- `WII_PITCH_FIX_CONTROLS` (serves acc = 0): re-enables player controls on the
  driver's pad.  Only the debug camera/menu ever disable them, so this firing
  would itself be the finding.
- `WII_PITCH_FIX_PEDSTATE` (serves acc > 0, gas = 0): forces the driver to
  PED_DRIVING with no objective.
- `WII_PITCH_FIX_UPRIGHT` (serves gas > 0, upz < 0.7): stands the car back up
  on the ground at its own heading.
- `WII_PITCH_FIX_WHEELCONTACT` (serves gas > 0, upz ~ 1, speed 0): puts the car
  base exactly on the ground at zero speed so the suspension can settle.

Which one the code evidence favours: `WII_PITCH_FIX_WHEELCONTACT` first.  The
loaner is placed with a single ground query (SpawnLoaner: FindGroundZFor3DCoord
from the ped's z + 2, plus the centre-of-mass offset, facing north, no settling
frames), the golf-course venue can be uneven, and drive thrust needs a
compressed suspension (spring ratio < 1) that a car resting off the ground
never gets.  Second is `WII_PITCH_FIX_PEDSTATE`, because SeatMenuDriver warps
the driver in through the enter objective's own machinery rather than the
ordinary enter path.

Symbols used by the four fix bodies, checked against the headers (no build
needed), all OK:

- `GetPadFromPlayer(CPlayerPed*)` -> `CPad*` (PlayerPed.h:129)
- `CPad::DisablePlayerControls` `uint16` (Pad.h:192); `PLAYERCONTROL_ENABLED`
  is the unnamed-enum constant 0 (Pad.h:5)
- `CPed::SetPedState(PedState)` (Ped.h:982); `PED_DRIVING` is a `PedState`
  (Ped.h:338)
- `CPed::SetObjective(eObjective)` (Ped.h:721); `OBJECTIVE_NONE` is an
  `eObjective` (Ped.h:192)
- `CEntity::GetUp()` -> `CVector&` (CPlaceable, Placeable.h:23)
- `MenuGround(const CVector&, float)` -> `CVector` (local to CoopModes.cpp)
- `CEntity::GetDistanceFromCentreOfMassToBaseOfModel()` -> `float`
  (Entity.h:155)
- `CEntity::Teleport(CVector)` (Entity.h:130, virtual; Automobile.h:89
  overrides)
- `CPlaceable::SetOrientation(float, float, float)` (Placeable.h:28)
- `CPlaceable::GetForward()` -> `CVector&` (Placeable.h:22)
- `CVector::Heading()` -> `float` (Vector.h:22)
- `CPlaceable::GetMatrix()` -> `CMatrix&` (Placeable.h:24)
- `CMatrix::UpdateRW()` (Matrix.h:55)
- `CEntity::UpdateRwFrame()` (Entity.h:163)
- `CPhysical::m_vecMoveSpeed`, `m_vecTurnSpeed` (`CVector`, Physical.h:22-23)
- `COOP_LOG` (macro, CoopModes.cpp:51)

No type or const mismatch was found: `GetUp().z` is a float, `GetPosition()`
binds to the `const CVector&` parameter, and every call takes or returns the
types the bodies assume.

### The first diagnostic run: three branches out, one left (REVC-27)

The pitch script (menu route to Caddy football, calibrate, the two seeks) was
run under Dolphin on the wheel-contact candidate build - `WII_PITCH_FIX_WHEELCONTACT`
defined, and four "WII coop dbg: car settled on the ground" lines at the
minigame start. 45 seek lines over both seeks:

- `acc=255`, `gas=1.00` in 42 of 45 lines.  The three zeros are the first frame
  of each seek (the injected pad state lags a frame) and one mid-seek frame at
  t=77028 where `acc=255` but `gas=0.00` - the car zeroed it for a frame.
- `upz=0.92` on every line; `status=0` (STATUS_PLAYER), `pedstate=50`
  (PED_DRIVING), `gear=1`, `eng=1`, `hb=0`.
- The ground is found on every line (28.3-28.4).  The origin sits 1.46-1.53 m
  above it - if the base is on the ground (MenuSettleCar put it there with the
  same query), that is the car's centre-of-mass height, not a floating car.
- `wheels` is a count (`m_nWheelsOnGround++` in Automobile.cpp): 4 in 35
  lines, 3 in 3, 2 in 7 - never 0.
- `ratio0` (wheel 0 spring ratio, 1 = at rest, lower = compressed) is
  0.86-0.95 on every line: the suspension is compressed.
- `speed` is 0.00-0.01 on every line, and the distance to each seek target
  only creeps: 10.4 -> 10.1 over the first seek, 27.7 -> 27.5 over the second.
  The calibrate agrees: 1.2 s phases with the stick deflected moved the car
  0.2 m at most.

Branch: the last one - thrust is applied, the car is upright, the wheels
report contact and the spring is compressed, and the speed stays zero.  "No
ground under the car", "wheels 0 / ratio 1" and "gas 0" are all ruled out by
the values.

So the wheel-contact candidate does not move the car: with it enabled the
speed never rises.  Whatever remains is downstream of contact - the drive
force itself (the car may be blocked by collision, or the engine force may not
reach the wheels) - not the seating.

### Where the drive force goes (REVC-28)

The drive path itself is instrumented in `CAutomobile::ProcessControl` (behind
a local `WII_DRIVE_DEBUG`, once a second, for the player's car only).  Next to
the pedals it prints the `CalculateDriveAcceleration` result,
`m_fForceMultiplier`, `fEngineAcceleration`, the
brake/handbrake/static/frozen/water gates, the wheel timers and drive-wheel
count, the speed, the friction vector and the collision records; a second line
carries the geometry (centre-of-mass to base offset, wheel contact heights and
normals, spring ratios).

Readings from the Bloodring loaner (170 drive lines, both seeks):

- `gas=1.00 brake=0.00`, `accel=0.0031`, `fmult=1.00`, `engAcc=0.00192` -
  BLOODRA's handling 24.0 through the game's own conversion (x0.4, /2500,
  /2 for rear drive), not a zero.  `gear=1`, `hb=0`, `frozen=0`, `static=0`,
  `waitcol=0`, `statFrames=0`, `water=0`; `dtype=R` with two drive wheels on
  ground about half the time.
- `speed` never leaves a 0.003-0.012 band.  The post-thrust sample is no
  larger than the next pre-thrust one, and the seek distance does not fall.
- Geometry: the origin is 1.47 m above the ground under the car's centre
  (COM to base 0.94).  The front wheel contact points sit about 0.9 m above
  the base with spring ratio 0.79; the rear (drive) wheels hang at ratio
  ~1.0.  `upz=0.92`: the car is pitched about 22 degrees nose-up, front
  wheels pressed up a 36 degree slope, drive wheels unloaded.

So the pedal reaches the transmission, the acceleration is computed, the
multiplier is 1 and no frozen, static or blocked gate is set.  The force is
applied and then absorbed, because the car is wedged nose-up on a terrain
step with its drive wheels carrying no weight.  This is a placement/physics
wedge, not a force-starved pedal or transmission.

Two placement variants were tried and re-run, both behind the wheel-contact
define; neither moved the car (`speed` 0.00-0.01, `z` 29.86, `ratio` 0.86-0.95):

1. Seat above the highest ground under the footprint, with a 0.3 m drop.
2. Seat the pitch cars in a line through the venue centre.

Next step: validate a seat spot before putting a car on it.  Query the ground
under the four wheel positions and accept only a spot where they agree on one
surface, retrying elsewhere otherwise, so the car cannot be seated on a step.

(Two leftovers of earlier runs also have to be cleared before a run: an
orphaned Dolphin instance keeps the SD image open exclusively, and the next
instance then fails to boot with "Failed to open SD Card image".)

### Validating the seat, and the venue that could not be fixed (REVC-29)

Seat validation.  The wheel-contact branch of MenuSettleCar now searches rings
around the slot and accepts a spot only when the ground under the four wheel
positions (projected from the car's heading) agrees within 0.05 m.  Three rules
were learned here: every query starts from a fixed high z (200), because
FindGroundZFor3DCoord only looks down and a low car misses the terrace it
stands on; the spot must be on the car's own terrace (within 2 m of the slot's
ground); and no ground more than 2 m below the seat may be found within a car
length of the footprint (no cliff beside the car).

First validated run: all four cars accepted with spread 0.00 (two slots at
ground 30.42, two at 10.22 - the pitch straddles a 20 m terrace edge).  p1's
car then rolled off the shelf with no gas (speed 0 -> 0.43 in five seconds),
fell 20 m and wedged on world objects at -674,1038,11.1.  The collision
instrumentation (CPhysical::ProcessCollision, same WII_DRIVE_DEBUG flag)
showed it blocked every frame: hits 1811, 2062, 1893, hitwall 1.

Then the venue.  The code's own rule says the airport apron is the flat venue
for vehicle modes, and only Caddy football pointed at the golf course.
With kCaddyMenu = kAirportMenu the same script gives: all four seats at ground
13.83 (spread 0.00), and the car DRIVES - speed 0.25, 0.42, 0.39, 0.53, 0.67,
0.71 with gear 2-4, and the seek distance falls 2147.6 -> 2042.4, 105 m in five
seconds.  It then hits airport structures (blocked with hits 243, 1028, 962,
933 at -1470.8,-895.7): the script's seek targets are still the golf-course
coordinates, 2 km away, so the car drove blind across the apron and crashed.
That wedge is the script's stale target, not the car.

Verdict: the drive chain was never broken.  The pitch car could not move
because every seat put it on a hillside.  A validated seat on flat ground
moves it.  kCaddyMenu stays on the airport apron.

### Caddy football at the airport: pushing the ball (REVC-30)

The mode's own debug line gives the airport pitch geometry: ball -1520.3
-1090.5, goal1 -1520.3 -1076.5.  The pitch forward is +y, so a goal means
pushing the ball about 9.5 m north into the 4.5 m goal radius after a car
within 4 m has touched it.

The script is committed as `input-script-caddy-football.txt`: the menu route
to Caddy football, calibrate, then seeks that park behind the ball on the
goal line and drive through it into the goal.

Two seek-tool changes came out of the runs: near the target a seek caps its
speed (full gas outside 15 m, a short stick inside) and after arriving it
brakes to a stop.  The first runs showed the car flying past every waypoint at
0.7 speed and coasting 180 m between seeks.

Result: no goal, and no sustained push.  The ball was touched once in the
first run (touch 0) and nudged 5 m east, then the mode reset it to the middle
as stuck; in every later run the ball never moved (17 identical ball lines,
touch -1).  The car is repeatedly pinned by airport structures inside the
pitch ring before it reaches the ball: blocked with hits 959,868 at y -1108
(the ring is 19.5 m), 638,959,243,241 at -1541,-1058.5, and in the final run it
sat 16.2 m from the goal target with gas 1.0 and speed 0.00 for the rest of
the match.

Narrowed reason: the scripted seek is a blind chase.  It arrives from an
unpredictable direction (the menu route's a-presses drive the car for ~15 s
after the arm), it cannot avoid the airport's collision geometry, and a goal
needs slow, sustained contact with the ball, not a pass.  Next step: place the
pitch car behind the ball in the mode's own setup (`s_pitch.ball` is right
there) instead of steering to it, then push with a short forward seek.

### Placing the pitch car behind the ball (REVC-31)

The pitch setup now seats player 1's car on the ball-to-goal line when the
Caddy first exists (once per match, behind `WII_PITCH_FIX_WHEELCONTACT`): 2.8 m
behind the ball, facing goal 1, then the validated seat from REVC-29.  The
script drops the seeks: the menu route, then one long gas hold.  The script
clock is the emulated timebase and a run's speed varies, so short bursts fall
between the once-a-second samples; the autotest is raised to 400 s so the
script fits the match at the speeds seen.

Readings (4 players, airport apron):

- The placement put the car at -1520.3 -1093.3 facing the goal, but the
  validated seat could not accept the spot: the ground query from above finds
  an overhead surface at 23.14 m over the pitch middle while the four wheels
  see 13.83, so it reports BEST with no candidate accepted.  The car settles
  at -1520,-1095, 4.5 m from the ball.
- The ball never moves: 60 identical lines at -1520.3 -1090.5, status 4
  (STATUS_ABANDONED), static 0.
- `touch` stays -1 for the whole match and no goal line is printed; the match
  ends "caddy football abandoned, +$0".
- With gas held (`gas=1.00` in 25 samples) the car's speed peaks at 0.07 and
  decays to about 0.01, and its position does not change.

Remaining wedge: the car holds at ~4.5 m from the ball, outside the 4 m touch
radius, so a touch can never register - and the ball does not move from the
push.  Next step: find what stops the car at 4.5 m (the ball's own collision,
or something in the pitch) and either close that gap or widen the touch credit
to the real contact distance.

### What the records show: no contact, and a seat off the line (REVC-32)

More instrumentation: collision-record model indices on the live collision
line, the ball's model, status, speed and collision records on the pitch line,
and player 1's car distance, speed and records next to it.

Readings (4 players, airport apron, gas held):

- The Caddy (model 187) never appears in the car's collision records.  The
  car's partners are airport map objects (1028, 962, 933 for 57 of 60
  samples, 959 twice).  The closest the car ever gets to the ball is 4.88 m,
  and for most of the match it is wedged 200 m away against the terminal.
  Its speed does reach 0.63 - the car drives, it just never touches the ball.
- The ball stays at -1520.3 -1090.5 for every sample (STATUS_ABANDONED, not
  static), speed oscillating up to 0.084, its only records 959 and 868, and
  it is reset as stuck 49 times.  959 is also a car partner, so at least one
  of the two is ordinary ground contact - either way the ball is never hit.
- `touch` stays -1 and no goal line prints; the match ends "caddy football
  abandoned, +$0".

The seat fix does land: the apron has a structure over the pitch middle (a
query from 200 m finds 23.14 m where every wheel sees 13.83), and MenuSettleCar
now re-queries from just above the car when the surface from high up is more
than 2 m above it.  But that same structure is why the validated search moves
the car four metres east of the goal line: it cannot seat the car under the
bridge, so the straight push misses the ball by 4 m.

Next step: move the pitch off the structure (the ball spot and the car's line
both need clear overhead space), or let the placement keep the car on the line
when no validated spot exists there.  The touch range is not the problem: there
was never contact to credit.

### At the airport: contact at last, the Caddy still does not move (REVC-33)

- The pitch-centre search (seven points along the ball-to-goal line, high vs
  low ground query) found no overhead surface at the middle (worst overhead
  0.00), so the pitch stays at -1520.3 -1090.5.
- The car is placed 6 m behind the ball on the ball-to-goal line, and the
  validated seat is skipped for this placement: its ring search had been
  sliding the car 4 m east of the line, and an off-line car drives past the
  ball.
- Contact is proven both ways: the car's collision records include 187 (the
  Caddy), the ball's include 234 (the car), at a stable 4.67 m between
  origins.
- The touch credit was 4.0 m and strict, so a real touch could never
  register.  It is now 5.0 m, the measured contact distance with margin, and
  the touch line reads `touch 0`.
- The ball still does not move: every sample is -1520.3 -1090.5, its speed
  reaches 0.085, its records are always 959 and 868 (plus the car while it
  pushes).  No goal line prints; the match ends "caddy football abandoned,
  +$0".
- An 18 m runway was tried and was worse: the car was placed at the fence
  line and never reached the ball (no contact).

Remaining wedge: the Caddy is STATUS_ABANDONED, so ProcessControl keeps a 0.2
parking brake on it at rest, and the push the car can deliver (its own speed at
contact is about 0.01) does not move it.  Next step: give the car a clear
runway so it hits with real speed, or have the mode keep its own ball rolling
(it is a mode-owned mission vehicle; the brake is the mode's to clear).

### The Caddy's anchor, and the first ball movement (REVC-34)

- The 0.2 brake is `m_fBrakePedal`, set in `CAutomobile::ProcessControl`'s
  STATUS_ABANDONED case while the speed is under 0.1.  The mode now clears it
  for its own ball (`CCoopModes::IsPitchBall`), and the ball line confirms
  `brake 0.00`.
- Cleared, the ball still did not move, and `bIsStuck` read 1: it spawns
  embedded in geometry and the collision resolver never finds it a safe
  position.  The stuck reset kept putting it back into the same place.
- So the stuck reset now advances through the candidate spots (middle, +5, -5
  m ... along the pitch's right axis), and player 1's car is re-placed behind
  the ball on every reset.
- Result: the ball moves.  Track: -1510.3 -1090.5 -> -1514.6 -1082.5 (8.3 m
  from goal1) -> back to -1515.5 -1089.0, speed up to 0.119, touch registers
  (3, then 0).  Then it returns to the middle and the cycle repeats.
- No goal: the closest logged approach is 8.3 m from the goal centre (radius
  4.5) and the ball rebounds before reaching it.

Next step: the push is off-line - the ball travels north-east, not north:
the car's contact is off-centre, and another parked car joins at times (the
touch read 3 at one point).  Aiming the contact, or pushing from further back
on the line, is the next cut.

### Aiming the push (REVC-35)

- Touch credit is now a collision, not proximity: a car is credited only
  when it appears in the ball's collision records that frame.  The parked car
  had been taking the credit for a ball it never touched.
- The other cars were parked 12-16 m to the side to clear the ball line
  (25-40 m was tried first).  Both distances ended the match as "session", so
  that part was reverted; the rebound off a parked car remains.
- Ball track in the last two runs: -1510.3 -1090.5 -> -1515.8 -1088.5 ->
  reset -> -1529.1 -1080.2, speed up to 0.140, touch 0 while the pushing car
  was in contact.  The closest logged approach to goal1 is 9.5 m (radius is
  4.5), and no goal line prints.

Next step: the ball is pushed past the goal rather than into it (the push
vector is a few degrees off and it overshoots in x), and the match can end as
"session" when the partners' cars are moved.  Aiming the contact from the
measured car-to-ball offset, without touching the partners' cars, is the next
cut.

### Aiming by the measured push, and the first goal (REVC-36)

- The ball line now carries the ball's velocity vector: `vx`, `vy`, and its
  components along and across the ball-to-goal line (`lat` positive is right of
  the goal direction).
- The script's last phase is a seek to goal1 with the approach-speed cap
  instead of a raw gas hold, so the car arrives slowly and the push is
  straighter.
- The car's start is shifted by `kPitchAimShift` for the iterative correction
  (0 in this run; the hook is in place for the next off-line push).
- Measured right after contact: `along 0.082`, `lat -0.026` - about 18 degrees
  left of the goal line.
- Result: the goal registers, in two runs with identical readings:
  "WII coop: pitch goal to team 1".  The match then ends with the standard
  end lines.

This closes the Caddy football chain at the airport: the ball is seated
clear, its brake is off, a real touch is credited, and a pushed ball scores.

### One goal counts; the loop does not close yet (REVC-37)

- The goal line carries the score now: "pitch goal to team 1 (score 1-0)".
  `teamScore[scoringTeam]` is incremented before the log, so the goal counts
  in the mode's state.  The "+$0" end line is not the goal's doing: the match
  cap (`kPitchMatchCapMs`, 300 s) ends a match nobody has reached 3 goals in,
  and that finish is "abandoned" with a $0 pot.
- After a goal the ball resets and the car is re-placed behind it; the script
  runs three capped seeks at goal1.  One goal scored (1-0).  The reset leaves
  the ball free and playable (`stuck 0`) at spot 1, but the scripted car
  delivered no second push - a second goal is possible in state, not yet
  demonstrated.
- Aim: lat -0.029 at along 0.078, about 20 degrees left of the goal line.  The
  goal registers with the shift at 0.  A shift of -1.0 m was tried: lat
  -0.031 and no goal, so it is reverted to 0.

### The shift table, and the second goal that does not come (REVC-38)

The aim was tested at four lateral shifts of the car's start spot, reading
lat/along from the ball line:

| shift (m) | lat after contact | goal |
|-----------|-------------------|------|
| 0.0       | -0.029            | yes  |
| -1.0      | -0.031            | no   |
| +0.5      | -0.001 .. +0.025  | no   |
| +1.0      | +0.013 .. +0.028  | no   |

The sign is confirmed: a negative shift sends the ball further left, a
positive one right, and +0.5 aims closest to zero.  But only shift 0 has ever
scored (four runs, "pitch goal to team 1"), so the constant stays 0 - the aim
angle alone does not decide whether the ball reaches the 4.5 m radius.

The script now has five capped seek windows at goal1, and the car is
re-placed behind the reset ball after every goal, so a second goal is
possible in state.  It did not happen: every extended-script match ended with
one goal or none, the last one "off (session)" after 1-0.  The reset is
playable (the ball sits free at spot 1), but the scripted car delivers no
second push.

### The reset ball, the steering sign, and a won match (REVC-40 trace, REVC-43 fixes)

REVC-40 added a once-a-second pitch trace that runs through the whole match,
the 2 s goal gate included: ball and car position/speed, ball height, struck
and safe flags, car-ball distance, ball-to-goal distances, touch, score,
spot shift, and the scripted seek's target/arrived/active state.  With it,
and with the exact runs in
`dolphin-profile-revc27/Logs/dolphin-revc43-run*.log`, the causes of "no
second goal" are:

- **The reset ball was always seated wrong.**  `ResetPitchBall` put the
  Caddy's origin on the ground with no centre-of-mass offset and no
  clearance, while `SpawnPitchBall` adds both.  The reset ball was buried,
  reported `stuck 1 safe 0` and vibrated at 0.02 speed.  It now uses the same
  seat as the spawn (base offset + 0.3 m) and `Teleport`, so it is
  re-registered with the world.  After a reset the trace shows `stk 0 safe 1`,
  z settling from 14.83 to 14.47.
- **The stuck timer never expired for a vibrating ball.**  A REVC-40 edit
  restarted the still timer whenever ball speed was over 0.01, so a ball
  wedged against the world at 0.02-0.08 never timed out (run 4: 11 s and
  more at `still 0 stk 1`).  It is back to the displacement rule alone (no
  1 m of travel in 6 s).  A ball with no player car within 12 m is parked,
  not wedged, and does not advance the spot cycle.
- **Every goal threw players 2-4 out of their cars.**  The teleport that
  places player 1's car behind the ball looked to `CCoop` like "player 1 was
  moved": the log of run 3 shows `player 2 out (player 1 was moved)` ...
  `player 2 in (riding along)`, and players 3 and 4 end up on foot (`veh=0`).
  `PlacePitchCarBehindBall` now calls `CCoop::ClearTeleportWatch()` like the
  menu placement does.  Runs 11 and 12 have no `out`/`in` lines after goals.
- **The scripted seek steered with the wrong sign.**  The default was
  `s_turnSign = 1`, but the game computes
  `m_fSteerInput += (-GetSteeringLeftRight()/128.0f - ...)`, so a positive
  stick value lowers the heading.  Only a `calibrate` step would have flipped
  it, and no script has one.  Run 10's log shows the error growing from -118
  to -155 degrees with steer -100.  The default is now -1; this is why every
  earlier run made wide loops after an overshoot.
- **The scripted seek now has a ball-following step.**
  `seekball <start_ms> <player> [max_ms]` targets the football every frame:
  line up 6 m behind the ball on the ball-to-goal line, then drive through
  the ball at its own speed plus 0.05 (max 0.3) while lined up, and turn at
  0.1-0.2 otherwise.  The turn direction is held at the +-180 degree boundary
  (run 5 oscillated between +180 and -180 with steer flipping every frame).
  `input-script-caddy-football.txt` uses one `seekball 35000 1 99999`.
- The pitch trace also prints the position of each entity the ball is
  colliding with.

Measured results, final build, two consecutive hidden Dolphin runs (4-player
autotest, 200 s, 4P Caddy football started from the menu route):

```
run 11 (ELF banner: dol 06c1dfc8...-dirty   built Dec 23 2026 19:15:22 UTC)
16:12:036 N[OSREPORT]: WII coop: caddy football on (4 players)
16:16:802 N[OSREPORT]: WII coop: pitch goal to team 1 (score 1-0)
16:19:763 N[OSREPORT]: WII coop: pitch goal to team 1 (score 2-0)
16:23:151 N[OSREPORT]: WII coop: pitch goal to team 1 (score 3-0)
16:23:152 N[OSREPORT]: WII coop: player 1 has won 1 mode(s)
16:23:152 N[OSREPORT]: WII coop: player 3 has won 1 mode(s)
16:23:152 N[OSREPORT]: WII coop: caddy football to team 1, +$1000
16:24:804 N[OSREPORT]: WII coop: caddy football off (over)
run 12 (same ELF, same session after another boot)
18:36:167 N[OSREPORT]: WII coop: caddy football on (4 players)
18:41:664 N[OSREPORT]: WII coop: pitch goal to team 1 (score 1-0)
18:44:924 N[OSREPORT]: WII coop: pitch goal to team 1 (score 2-0)
18:50:452 N[OSREPORT]: WII coop: pitch goal to team 1 (score 3-0)
18:50:452 N[OSREPORT]: WII coop: player 1 has won 1 mode(s)
18:50:453 N[OSREPORT]: WII coop: player 3 has won 1 mode(s)
18:50:453 N[OSREPORT]: WII coop: caddy football to team 1, +$1000
18:52:070 N[OSREPORT]: WII coop: caddy football off (over)
```

Push speeds at the trace samples just before each goal: run 11 ball 0.176 /
0.191 / 0.057 with car 0.163 / 0.188 / 0.072; run 12 ball 0.129 / 0.163 /
0.146 with car 0.107 / 0.155 / 0.139.  The goal radius is 4.5 m; the pushes
were aimed from the ball-to-goal line and entered it at ball-to-goal
distances of 5.0 / 7.3 / 5.2 m (run 11) and 5.1 / 8.0 / 5.5 m (run 12) on
the previous sample.

Remaining: the exact pitch centre spot (-1520.3, -1090.5) at the airport is
obstructed -- the ball sits at z 14.83 instead of 14.47, `stk 1 safe 0`,
colliding with map model 868 (`ap_gatesA`) -- so every kickoff and every
post-goal reset waits for the 6 s stuck reset, which moves the ball to spot 1
(-1515.3, -1090.5) where it settles and rolls.  A vertical line-of-sight
probe from 1.5 m to 0.1 m above the ground returned clear there, so the
obstruction is something the LOS query does not see.

Release identity: with `REVC_WII_MEMSET_GUARD` OFF (the default), the release
ELF has no debug wrappers (0 `__wrap_` symbols, no "WII memguard" string).
Its loadable image, normalized for the build stamp and git SHA strings, is
SHA256 `228bf764c6e18c20159b02d75672b550e50d9996d0c86fa5b0206233aa5b350b`
(the raw ELF hash also carries the commit's own SHA string, so it changes
with the commit; the normalized image does not).  The rebuilt 06c1dfc8 baseline
normalizes to `8c5c0126964d4af8307d7626a50b55880f1a515fde060a92e0a9dceae418d770`;
it differs because REVC-43 changes game code, not the guard: the functions
whose code sizes changed are ApplySeek, PlacePitchCarBehindBall,
ResetPitchBall, UpdatePitch, loadInputScript, WiiPadScriptedInput,
WiiPadSeekStatus, the two new getters, and a few link-order-dependent
libstdc++ facet shims.

## What remains

- The 4.9 s first frame itself: emulator speed at the initial load. Removing it
  would mean profiling inside the frame (streaming update vs model parsing),
  not changing the watchdog.
- Wii Remote extension detection under Dolphin: if Dolphin ever reports
  emulated extensions to libogc, the Wiimote partner path becomes testable
  again; `wpad.elf` is the reproduction to re-run.
- The exact PPC PC of the DOL wedge: it needs a working GDB stub (the stub
  blocks in `accept()` before the CPU starts, and gdb could not connect in
  this setup).
