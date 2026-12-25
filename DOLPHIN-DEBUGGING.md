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
obstruction is something the LOS query does not see.  Fixed in REVC-44 below.

Release identity at REVC-43: with `REVC_WII_MEMSET_GUARD` OFF (the default), the release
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

### The obstructed pitch centre: ap_gatesA, and a probe that could not see buildings (REVC-44)

The REVC-43 remaining item is a real obstruction, and it is identified to the
entity and the triangle:

- **Model 868 is `ap_gatesA`**, the airport gate/jet-bridge structure.  In
  `data/MAPS/AIRPORT/airport.ipl`:
  `868, ap_gatesA, 0, -1519.899292, -1014.809753, 19.52980423, 1, 1, 1, 0, 0, 0.7071067691, 0.7071067691`.
  Its collision entry in `data/MAPS/AIRPORT/airport.col` (entry at file offset
  9132, size 12516) has a bounding sphere of radius 93.298 at local
  (0.000, 0.101, -0.115), a local bounding box min (-92.806, -25.558, -6.953)
  max (92.806, 25.761, 6.722), and 16 spheres, 19 boxes, 0 lines, 325
  vertices, 480 triangles.
- The game reads the IPL rotation as axis (0, 0, 0.7071) with angle
  `-RADTODEG(2*Acos(0.7071)) = -90 degrees` (`CFileLoader::LoadObjectInstance`),
  so the world bounding box is **x -1545.32..-1494.48, y -1107.62..-922.00,
  z 13.40..26.25**.  The wall at the old pitch centre is the bridge's south end
  (triangles 65/66): **x -1524.46..-1518.53, y -1090.83..-1090.52,
  z 13.73..17.16**; the corridor's east wall (triangles 67/68) is x
  -1519.26..-1517.97, y -1104.81..-1090.83, z 13.73..17.22.
- The apron ground there is `ap_rland04` (model 959) at z 13.83.  Model 959 is
  the terrain mesh, which is why it appears in the ball's ordinary ground
  contact records too.  The Caddy's own collision in `models/coll/vehicles.col`
  is a box x -0.888..0.914, y -1.304..1.306, z -0.398..1.360 plus 12 spheres.
  Seated on flat ground its origin is at ground + 0.64 (z 14.47); at the
  obstructed centre it sat at z 14.83, base 14.19, 0.36 m above the ground,
  wedged against the south wall.
- **Why the line-of-sight probe said clear.**  `PitchBallSpot` probed four
  horizontal lines at ground + 1 m with
  `GetIsLineOfSightClear(at, to, true, false, false, true, false, true)` --
  the last argument is `ignoreSomeObjects = true`.
  `CWorld::GetIsLineOfSightSectorListClear` then calls
  `CWorld::CameraToIgnoreThisObject` (World.cpp:159-163), which casts the
  entity to `CObject` and reads `m_bCameraToAvoidThisObject`.  A `CBuilding`
  (every map model, ap_gatesA included) is much smaller than a `CObject`, so
  that read is not 1 and the building is skipped: the probe reports clear.
  `AreaOpen` does not pass `ignoreSomeObjects`, but it only tests the
  horizontal ring at ground + 1.2, so `ResolveMenuVenue` accepted the ring-1
  candidate (-1524.3, -1090.5) whose centre is inside the bridge footprint.

The fix:

- **Caddy football has its own venue on the open apron.**  `kCaddyMenu` is now
  `(-1524, -1135, 14)` instead of the shared `kAirportMenu` (-1540, -1110),
  whose 19.5 m ring search moved to (-1524.3, -1090.5).  The whole ring is
  clear of map collision there (ap_gatesA's south edge is y -1107.62, 8 m
  beyond the ring), the ground is flat at 13.83, and the loaners spawn 4 m to
  the right of their peds so the pitch centre is **(-1520, -1135)**, goal 1
  is (-1520, -1121) and the pushing car is placed at (-1520, -1141).
- **The ball-spot probe uses solid collision.**  `PitchSolidClear` calls
  `CWorld::GetIsLineOfSightClear(from, to, true, false, false, true, false,
  false, false)` (buildings and objects, not see-through, ignoreSomeObjects =
  false), and `PitchFootprintClear` probes a 3x3 grid over the footprint
  vertically from ground + 0.25 to ground + 2.4.  `PitchBallSpot` uses it for
  every candidate spot, records the chosen index back in `s_pitchBallShift`,
  and logs `pitch ball spot <index> at <x> <y>`.
- **`PitchClearCentre` rejects solid-blocked corridors too**, not only spots
  whose overhead ground query differs: the 8 m behind the centre to 14 m ahead
  is probed at car height for every candidate.  Its log line now ends with
  `solid blocked <n>`.
- The seven-candidate rules (`PitchSpotIndex`, `PitchSpotOffset`) are in
  `src/core/PitchSpot.h`, shared by `CoopModes.cpp` and the new host test
  `tests/wii_pitch_spot_test.cpp`.

Host tests, both exit 0:

```
g++ -std=c++17 -I src/core tests/wii_pitch_spot_test.cpp -o pitch_spot_test && ./pitch_spot_test
g++ -std=c++17 -I src/wii-port tests/wii_memguard_test.cpp -o memguard_test && ./memguard_test
```

Measured results, final build, two consecutive hidden Dolphin runs.  Each was
a 4-player autotest (`autotest.txt` `4 100`, temporarily patched from `4 400`
and restored to `4 400` afterwards), Caddy football started from the menu
route, `Dolphin.exe -b -e build-wii/src/reVC.elf -u dolphin-profile-revc27`
(hidden, detached; profile `Config/Dolphin.ini` has `SIDevice0..3 = 6`,
`WiiSDCardPath = F:/opencode_tmp/reVC-sd-39.img`), debug build with
`REVC_WII_MEMSET_GUARD=ON`, log slices
`dolphin-profile-revc27/Logs/dolphin-revc44-final1.log` and
`dolphin-revc44-final2.log`:

```
final1:
  dol 5ab7248419324fd5540614c3dcba982aa4fd7b79   built Dec 23 2026 20:22:10 UTC
  WII autotest: 4 player(s), 100 s of free roam, then quit
  WII coop dbg: pitch centre moved -1520.0 -1135.0 -> -1520.0 -1135.0 (worst overhead 0.00, solid blocked 0)
  WII coop: caddy football on (4 players)
  WII coop dbg: pitch ball spot 0 at -1520.0 -1135.0
  WII coop dbg: pitch car behind the ball at -1520.0 -1141.0 facing -0 (seat 0: 6.0/0.0, ground 13.83)
  WII pitch trace: ball -1520.00 -1135.00 14.47 v 0.000 still 0 stk 0 safe 1 | car -1520.00 -1141.00 v 0.000 db 6.0 dg0 14.0 dg1 14.0
  WII coop: pitch goal to team 1 (score 1-0)
  WII coop dbg: pitch ball spot 0 at -1520.0 -1135.0
  WII coop: pitch goal to team 1 (score 2-0)
  WII coop dbg: pitch ball spot 0 at -1520.0 -1135.0
  WII coop: pitch goal to team 1 (score 3-0)
  WII coop: caddy football to team 1, +$1000
  WII coop: caddy football off (over)
  WII autotest: 100 s played, quitting
final2:
  dol 5ab7248419324fd5540614c3dcba982aa4fd7b79   built Dec 23 2026 20:22:10 UTC
  WII autotest: 4 player(s), 100 s of free roam, then quit
  WII coop dbg: pitch centre moved -1520.0 -1135.0 -> -1520.0 -1135.0 (worst overhead 0.00, solid blocked 0)
  WII coop: caddy football on (4 players)
  WII coop dbg: pitch ball spot 0 at -1520.0 -1135.0
  WII coop dbg: pitch car behind the ball at -1520.0 -1141.0 facing -0 (seat 0: 6.0/0.0, ground 13.83)
  WII pitch trace: ball -1520.00 -1135.00 14.47 v 0.000 still 0 stk 0 safe 1 | car -1520.00 -1141.00 v 0.000 db 6.0 dg0 14.0 dg1 14.0
  WII coop: pitch goal to team 1 (score 1-0)
  WII coop dbg: pitch ball spot 0 at -1520.0 -1135.0
  WII coop: pitch goal to team 1 (score 2-0)
  WII coop dbg: pitch ball spot 0 at -1520.0 -1135.0
  WII coop: pitch goal to team 1 (score 3-0)
  WII coop: caddy football to team 1, +$1000
  WII coop: caddy football off (over)
  WII autotest: 100 s played, quitting
```

Kickoff and post-goal resets in those logs:

- Kickoff: the first pitch trace shows the ball at (-1520.00, -1135.00, 14.47)
  with `stk 0 safe 1`; the periodic ball line shows `recs 0 hits
  -1,-1,-1,-1`.  It starts rolling on the first push (`final1` trace t 16723
  ball -1519.85 -1132.04 14.48 v 0.133; `final2` trace t 16720 ball
  -1519.83 -1131.81 14.48 v 0.137).  There is no stuck reset at all: zero
  `the ball was stuck` lines in both logs, and zero collision records naming
  model 868.
- Post-goal resets: each `pitch goal` line is immediately followed by
  `pitch ball spot 0 at -1520.0 -1135.0` and `pitch car behind the ball at
  -1520.0 -1141.0`; the next trace has `stk 0 safe 1` and the ball is pushed
  into goal 1 again within the next trace (`final1` goal 1 at 23:37:696,
  trace t 18725 ball -1519.83 -1131.93 v 0.135; goal 2 at 23:39:520, goal 3
  at 23:41:226).  The only models in the ball's post-kickoff collision records
  are 234 (player 1's car) and 959 (`ap_rland04`, the terrain).
- No invalid memory access appeared in any REVC-44 run log (0 lines matching
  `Invalid read`/`Invalid write`), so `ADDRESS-ERRORS.md` has no new record.

Release identity at REVC-44: with `REVC_WII_MEMSET_GUARD` OFF (the default),
the release ELF has 0 `__wrap_` symbols and no "WII memguard" string.  Built
from commit `5ab72484` with
`cmake -S . -B build-wii-release -G Ninja -DCMAKE_TOOLCHAIN_FILE=${DEVKITPRO}/cmake/Wii.cmake -DREVC_VENDORED_LIBRW=ON -DWII_GAME_BOOT=ON`
then `cmake --build build-wii-release -j4`:

- raw ELF SHA256: `90509ca12ff89c281a1f9ddf43dcfe61529e5de9388f1618a5b6522b1767eb43`
- raw loadable image SHA256: `eb36518e325f0b5fa363541e1b58d698b47a3ea46099032a806179dd77023651`
- **normalized loadable image SHA256: `339b9d1e059e51fbdb5d5770e0106af16d909862e8f3b7f25d114c2ec876f306`**

The loadable image is the concatenation of the PT_LOAD segments with
`p_filesz > 0` in program-header order: offset 16128 size 4660832 and offset
4676960 size 759248 (5,420,080 bytes).  The normalization replaces the exact
24-byte build stamp string (`Dec 23 2026 20:22:20 UTC`) and the exact 40-byte
`g_GIT_SHA1` string (`5ab7248419324fd5540614c3dcba982aa4fd7b79`) with NUL bytes
of the same length.  The raw hashes change with the build stamp and commit; the
normalized image does not.

### The toy race and King of the Hill, and two defects the toy race exposed (REVC-45)

Only two minigames had real hidden-Dolphin 4-player evidence before this work:
the Bloodring derby (menu route; a round rolled over after the 90 s cap) and
Caddy football (REVC-27..44).  The other six had never been started under
Dolphin in this project.  Two were run now, both from the menu route, in the
same 4-player autotest setup (`autotest.txt` patched in place to `4 200` for
King of the Hill and `4 240` for the toy race, then put back to `4 400`):
`Dolphin.exe -b -e build-wii/src/reVC.elf -u dolphin-profile-revc27` (hidden,
detached; profile `Config/Dolphin.ini` has `SIDevice0..3 = 6`,
`WiiSDCardPath = F:/opencode_tmp/reVC-sd-39.img`), debug build with
`REVC_WII_MEMSET_GUARD=ON`.

**King of the Hill (mode 7) passes end to end.**  Script
`input-script-koth.txt`: the same menu route as Caddy football, 8 downs on
the Minigames page (row 8), then A, with no input after the row.  Log
`dolphin-profile-revc27/Logs/dolphin-revc45-koth-final1.log`, ELF banner
`dol 57710894726eefc3574239aead1539c4b011f7c8   built Dec 23 2026 21:07:24 UTC`:

```
WII coop: menu minigame 7 armed
WII coop: lobby armed for mode 7
WII coop: king of the hill on at -1150 -400
WII coop: the party wall stands aside for the mode
WII coop: player 3 has won 1 mode(s)
WII coop: king of the hill to player 3, +$1000 (89990 ms held)
WII coop: king of the hill off (over)
WII coop: the party wall is back
WII autotest: 240 s played, quitting
```

The docks venue resolved at (-1150, -400) and all four players were placed on
foot around it; player 3 was the player nearest the hill point, held it for
89,990 ms of the 90 s round and was paid $1,000 (4 players = 2 x $500) with
one trophy.  The mode ended cleanly after the 5 s result linger.

**The toy race (mode 3) exposed two defects on its first run.**  Script:
`input-script-rc-race.txt` (the menu route to row 4 and no input after it).
Before the fix, log `dolphin-revc45-rc-explore1.log`, ELF banner
`dol 5ab7248419324fd5540614c3dcba982aa4fd7b79   built Dec 23 2026 20:22:10 UTC`:

```
WII coop: menu minigame 3 armed
WII coop: no open ground near STADIUM CAR PARK, using the airport
WII coop: lobby armed for mode 3
WII coop: rc race armed (toy model loaded)
WII coop: rc car 1 at -1544 -1112 14
WII coop: player 1 seated in rc car
WII coop: rc car 2 at -1536 -1112 14
WII coop: player 2 seated in rc car
WII coop: rc car 3 at -1544 -1104 16
WII coop: player 3 seated in rc car
WII coop: rc car 4 at -1536 -1104 14
WII coop: player 4 seated in rc car
WII coop: the party wall stands aside for the mode
WII coop: rc race on
WII coop: player 1 has won 1 mode(s)
WII coop: rc race over on time, +$1000
WII coop: rc race off (over)
WII coop: the party wall is back
```

1. **A race nobody raced gave player 1 the trophy and the whole pot.**
   `UpdateRc`'s match-cap block (`kRcMatchCapMs` = 150,000 ms) kept
   `progress = lap*kRcGates + nextGate` and took the first racer with
   `progress > bestProgress`.  With all four still at gate 0 (progress 0), the
   first racer was player 1: `player 1 has won 1 mode(s)` and
   `rc race over on time, +$1000`.  This is the defect the seventh pass fixed
   in the other matches (a tied match used to be won by player one, and a
   match nobody scored in is nobody playing and pays nothing), but the toy race
   still had it.  A genuine tie at the cap also went to the lower player index.
2. **The airport fallback put a racer on the ap_gatesA jet bridge.**  Player
   3's toy spawned at z 16 while the other three were at z 14; (-1544, -1104)
   is on model 868, `ap_gatesA` (the same structure REVC-44 identified).  The
   stadium car park never resolves a clear 16 m ring within the four-scene-load
   budget (`no open ground near STADIUM CAR PARK, using the airport`), so the
   toy race always used the airport fallback; `kAirportMenu` was still the
   shared square (-1540, -1110), 27 m from the bridge.

The fixes (`src/core/CoopModes.cpp`, new `src/core/RcResult.h`):

- **`RcResultAtTimeCap(progress, count)`** (new header `src/core/RcResult.h`)
  holds the match-cap rule: a unique best progress above 0 wins (trophy and
  pot); a shared best above 0 is a draw (pot, no trophy, winner -1); nobody
  past gate 0 is nobody racing (no pot, no trophy, winner -1).  `UpdateRc`
  fills `progress[i]` from `lap*kRcGates + nextGate` (or -1 for a player not
  racing), passes it to the helper, and logs one of
  `rc race over on time, player %d wins, +$%d`,
  `rc race over on time, draw, +$%d`, or
  `rc race over on time, nobody raced`.
- **`kAirportMenu` moved to (-1524, -1135, 14)**, the flat apron square
  REVC-44 verified has its whole 19.5 m ring clear of map collision
  (`kCaddyMenu` is the same square).  This fixes the airport fallback for the
  toy race and the other airport menu venues (derby, cop shift, default
  fallback) in one place.  The stadium car park search itself is unchanged: it
  still logs `no open ground near STADIUM CAR PARK, using the airport`, so
  the toy race's ready-up card names AIRPORT APRON.

Host tests (standalone, no Wii toolchain), all exit 0:

```
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_rc_result_test.cpp -o rc_result_test && ./rc_result_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_pitch_spot_test.cpp -o pitch_spot_test && ./pitch_spot_test
g++ -std=c++17 -Wall -Wextra -I src/wii-port tests/wii_memguard_test.cpp -o memguard_test && ./memguard_test
```

`tests/wii_rc_result_test.cpp` checks the match-cap rule at its boundaries:
four racers at gate 0 and all -1 (no winner, no pay), a unique leader in seat
1 and seat 3, shared best at 2 and at a lap boundary 4 (draw, pays, no
winner), -1 non-racers ignored, and the two-player cases.

Measured results after the fix.  Two consecutive hidden Dolphin runs of the
toy race, both with the debug build from commit `57710894`
(`dol 57710894726eefc3574239aead1539c4b011f7c8   built Dec 23 2026 21:07:24 UTC`),
the same menu route and no input after the row
(`dolphin-revc45-rc-final1.log`, `dolphin-revc45-rc-final2.log`):

```
rc-final1:
  WII coop: menu minigame 3 armed
  WII coop: no open ground near STADIUM CAR PARK, using the airport
  WII coop: lobby armed for mode 3
  WII coop: rc race armed (toy model loaded)
  WII coop: rc car 1 at -1528 -1136 14
  WII coop: player 1 seated in rc car
  WII coop: rc car 2 at -1520 -1136 14
  WII coop: player 2 seated in rc car
  WII coop: rc car 3 at -1528 -1128 14
  WII coop: player 3 seated in rc car
  WII coop: rc car 4 at -1520 -1128 14
  WII coop: player 4 seated in rc car
  WII coop: the party wall stands aside for the mode
  WII coop: rc race on
  WII coop: rc race over on time, nobody raced
  WII coop: rc race off (over)
  WII coop: the party wall is back
rc-final2:
  WII coop: menu minigame 3 armed
  WII coop: no open ground near STADIUM CAR PARK, using the airport
  WII coop: lobby armed for mode 3
  WII coop: rc race armed (toy model loaded)
  WII coop: rc car 1 at -1528 -1136 14
  WII coop: player 1 seated in rc car
  WII coop: rc car 2 at -1520 -1136 14
  WII coop: player 2 seated in rc car
  WII coop: rc car 3 at -1528 -1128 14
  WII coop: player 3 seated in rc car
  WII coop: rc car 4 at -1520 -1128 14
  WII coop: player 4 seated in rc car
  WII coop: the party wall stands aside for the mode
  WII coop: rc race on
  WII coop: rc race over on time, nobody raced
  WII coop: rc race off (over)
  WII coop: the party wall is back
```

All four toys now spawn at z 14 on the cleared apron square (centre
(-1524, -1135), toys at -1528/-1520 by -1136/-1128), and a race nobody moved
in ends with `rc race over on time, nobody raced`: no trophy line, no money
line, and the exit and wall restore are the same as before.

And one run where player 1 drove toy 1 across gate 0 after the lights (the
same menu route plus `38000 3000 1 a`; `dolphin-revc45-rc-drive3.log`,
same committed debug build), to show the winner branch still pays when a racer
is ahead:

```
  WII coop: rc race on
  WII coop: player 1 has won 1 mode(s)
  WII coop: rc race over on time, player 1 wins, +$1000
  WII coop: rc race off (over)
```

No invalid memory access appeared in any REVC-45 run log (0 lines matching
`Invalid read`/`Invalid write`), and the armed memguard probes logged only
their boot line (0 further "WII memguard:" lines), so `ADDRESS-ERRORS.md` has
no new record.  The pre-existing Dolphin `ISI exception at 0x00000000` at
shutdown (after `ES: Close`) appears as in the REVC-43/44 logs.

Release identity at REVC-45: with `REVC_WII_MEMSET_GUARD` OFF (the default),
the release ELF has 0 `__wrap_` symbols and no "WII memguard" string.  Built
from commit `57710894` with
`cmake -S . -B build-wii-release -G Ninja -DCMAKE_TOOLCHAIN_FILE=${DEVKITPRO}/cmake/Wii.cmake -DREVC_VENDORED_LIBRW=ON -DWII_GAME_BOOT=ON`
then `cmake --build build-wii-release -j4`:

- raw ELF SHA256: `76a731dd99eb86f581db01fa594ce581b448634a93c6d0fe45c8bea19a222555`
- raw loadable image SHA256: `ade88715ca08351607116f630c8cb1c9b1b67494bdc227d5dbc1b6b75837f0fd`
- **normalized loadable image SHA256: `f2b681f87af706d271ba47911cc39db87de2a3766b31b22c0127020171d90c18`**

The loadable image is the concatenation of the PT_LOAD segments with
`p_filesz > 0` in program-header order: offset 16128 size 4661032 and offset
4677184 size 759344 (5,420,376 bytes).  The normalization replaces the exact
24-byte build stamp string (`Dec 23 2026 21:04:57 UTC`) and the exact 40-byte
`g_GIT_SHA1` string (`57710894726eefc3574239aead1539c4b011f7c8`) with NUL bytes
of the same length.  The raw hashes change with the build stamp and commit; the
normalized image does not.

### The dance-off, cops & robbers, the stadium venue, and the cop shift's flying cruiser (REVC-46)

The next two minigames with no hidden-Dolphin evidence were run end to end
(the dance-off and cops & robbers), the toy race was re-run at the stadium,
and the cop shift and smuggling run were opened for the first time.  Every
run used the 4-player autotest setup of REVC-45: debug build with
`REVC_WII_MEMSET_GUARD=ON`, `Dolphin.exe -b -e build-wii/src/reVC.elf -u
dolphin-profile-revc27` (hidden, detached; profile `Config/Dolphin.ini` has
`SIDevice0..3 = 6`, `WiiSDCardPath = F:/opencode_tmp/reVC-sd-39.img`),
`autotest.txt` patched on the SD image in place and restored to `4 400`
afterwards, and `input-script.txt` patched in place and restored to the Caddy
script afterwards.  The final runs were made with the debug build from commit
`9976f113` (`dol 9976f11369e8ae7d17afb0db287662f84c007fa5   built Dec 23 2026 22:52:20 UTC`).

**The STADIUM CAR PARK and OCEAN BEACH venues were both in the sea.**  This
was the open STADIUM CAR PARK question from REVC-45, and running the
dance-off showed OCEAN BEACH had the same defect.  The venue table had
`kStadiumMenu = (1250,-950)` and `kBeachMenu = (700,-1450)`.  The stadium is
at about (-1200,1330).  At y -1400 the sand's collision runs out near x 677
and the ground is already below sea level by x 660; there is no collision at
all at (700,-1450).  So both bases failed `MenuVenueOnLand`, the ring search
walked 25 m and 50 m around a point in the water and also found nothing, and
both modes always fell back to the airport.  Before the fix, with the REVC-45
debug build
(`dol 57710894726eefc3574239aead1539c4b011f7c8   built Dec 23 2026 21:07:24 UTC`,
`dolphin-revc46-dance1.log`):

```
WII coop: menu minigame 4 armed
WII coop: no open ground near OCEAN BEACH, using the airport
WII coop: lobby armed for mode 4
WII coop: dance-off on
WII coop: camera players=4 sep=11.3 spread=11.3 framing=0 dist=17.3 fov=74 clear=1.00 yaw=0 turn=0 lead=0.0 target=-1524,-1135,15 reticle=-0.00,0.00 frame=16ms
WII coop: dance-off, 0 hits
WII coop: dance-off, nobody hit a chip
WII coop: dance-off off (over)
```

and for the toy race, the REVC-45 lines already in this file
(`dolphin-revc45-rc-explore1.log`):

```
WII coop: menu minigame 3 armed
WII coop: no open ground near STADIUM CAR PARK, using the airport
```

The fixes are in `src/core/CoopModes.cpp` and the new header
`src/core/VenueSearch.h`:

- `kStadiumMenu` is **(-1120, 1230, 7.7)**: `dt_stadiumland_a`'s open plaza
  south of the stadium entrance canopy, ground 7.70, 16 m ring clear.  The
  stadium's actual building is at about (-1200,1330) and its entrance faces
  east at (-1086,1331).
- `kBeachMenu` is **(540, -1400, 11.5)**: on the sand (`miamiland_kb02`),
  ground 11.52, 12 m ring clear (enough for cops & robbers' 12 m and the
  dance-off's 8 m).
- `ResolveMenuVenue` and `StartMenuFoot` now keep the **ground height** that
  `MenuVenueOnLand` finds and test `AreaOpen` 1.2 m above that, instead of
  1.2 m above the table's guessed z.  `AreaOpen` uses `VenueProbeZ(ground)`
  (`VenueSearch.h`).
- The ring search's vertical ground query starts at `VenueRingQueryZ`
  (base ground + 5 m, or the stored z + 5 m when the base is not on land)
  instead of the old stored z + 60 m.
- A base that passes the clearance test now logs
  `WII coop: <name> venue at <x> <y>` like a ring candidate does, so the log
  shows which branch was taken.

Two attempts are recorded because the first exposed how the search could put a
party on a roof.  With the first candidate, `kStadiumMenu = (-1110,1240)`, the
base was on the stadium plaza but the 16 m ring hit the stadium wall
(`dolphin-revc46-rc1.log`, `dolphin-revc46-rc3.log`):

```
WII coop dbg: venue base STADIUM CAR PARK at -1110.0 1240.0 7.7 -> ground 7.70 onLand 1 open 0
WII coop dbg: venue spoke 0 blocked by dt_stadiumland_a at -1104.9 1240.0 8.9
WII coop dbg: venue spoke 1 blocked by dt_stadiumland_a at -1100.9 1245.3 8.9
```

and the old `+ 60 m` ground query selected the stadium's canopy roof at
(-1094,1259) (ground 33.2), which put all four toys at z 33
(`dolphin-revc46-rc1.log`):

```
WII coop: STADIUM CAR PARK venue at -1094 1259
WII coop: rc car 1 at -1098 1258 33
WII coop: rc car 2 at -1090 1258 33
WII coop: rc car 3 at -1098 1266 33
WII coop: rc car 4 at -1090 1266 33
WII coop: camera players=4 sep=31.5 spread=31.5 framing=0 dist=43.8 fov=84 clear=1.00 yaw=-0 turn=0 lead=0.0 target=-1094,1259,34 reticle=-0.00,0.00 frame=16ms
```

After the roof-safe query height was added, that same (-1110,1240) base still
had `open 0` on all four ring candidates and fell back to the airport
(`dolphin-revc46-rc2.log`, `dolphin-revc46-rc3.log`):

```
WII coop: no open ground near STADIUM CAR PARK, using the airport
WII coop: rc car 1 at -1528 -1136 14
```

With the base moved to (-1120,1230), the final runs log
`STADIUM CAR PARK venue at -1120 1230` and all four toys at z 8.

**The cop shift's menu start launched its cruiser 500 m into the sky and
killed player 1.**  This was the first time the cop shift was run under
Dolphin.  The first two runs (`dolphin-revc46-shift1.log`,
`dolphin-revc46-shift2.log`, ELF `947eeaf7`):

```
WII coop: menu minigame 0 armed
WII coop: AIRPORT APRON venue at -1524 -1135
WII coop: lobby armed for mode 0
WII coop: cop shift on
WII coop: the party wall stands aside for the mode
WII coop: case open
WII coop: session off: player 1 down
WII coop: cop shift off (session)
```

The drive debug for the player's police car (model 156) shows it rising from
the apron with no collision record (`dolphin-revc46-shift1.log`):

```
WII drive geo: base=0.870 z=14.698 colz=-14.70,-14.70,-14.70,-14.70 nz=0.00,0.00,0.00,0.00 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=10588
WII drive geo: base=0.870 z=212.156 colz=-198.33,-198.33,-198.33,-198.33 nz=1.00,1.00,1.00,1.00 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=11603
WII drive geo: base=0.870 z=327.200 colz=-313.37,-313.37,-313.37,-313.37 nz=1.00,1.00,1.00,1.00 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=12605
WII drive geo: base=0.870 z=454.090 colz=-440.26,-440.26,-440.26,-440.26 nz=1.00,1.00,1.00,1.00 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=14606
WII drive geo: base=0.870 z=483.180 colz=-469.35,-469.35,-469.35,-469.35 nz=1.00,1.00,1.00,1.00 ratio=1.00,1.00,1.00,1.00 spring=0.45 line=0.80 t=15607
```

The collision map at (-1547,-1138) (the nearest car path node the shift picks)
is flat `ap_rland04` at ground 13.83, clear from z 14 to 20.  The car was
placed with its base exactly on the surface; on the first physics frames its
wheel probe had no contact and the suspension then launched it.  The fix is in
`MenuSpawnPolice`: `pos.z += car->GetDistanceFromCentreOfMassToBaseOfModel() +
0.75f`, a drop onto the ground.  In the final runs the cruiser settles with
four wheels on the ground:

```
WII drive geo: base=0.870 z=14.375 colz=-0.55,-0.55,-0.55,-0.55 nz=1.00,1.00,1.00,1.00 ratio=0.29,0.28,0.28,0.27 spring=0.45 line=0.80 t=11601
WII drive geo: base=0.870 z=14.622 colz=-0.79,-0.79,-0.79,-0.79 nz=1.00,1.00,1.00,1.00 ratio=0.83,0.83,0.83,0.83 spring=0.45 line=0.80 t=12602
WII drive geo: base=0.870 z=14.622 colz=-0.79,-0.79,-0.79,-0.79 nz=1.00,1.00,1.00,1.00 ratio=0.83,0.83,0.83,0.83 spring=0.45 line=0.80 t=13603
```

The cop shift's case loop then runs.  Two consecutive final runs
(`dolphin-revc46-shift-final1.log`, `dolphin-revc46-shift-final2.log`, both
with the `input-script-cop-shift.txt` route: one down, then all four press
Triangle at 90 s).  Complete mode lines, with the periodic camera lines left
out:

```
shift-final1:
  WII coop: menu minigame 0 armed
  WII coop: AIRPORT APRON venue at -1524 -1135
  WII coop: lobby armed for mode 0
  WII coop: cop shift on
  WII coop: the party wall stands aside for the mode
  WII coop: player 2 out (player 1 was moved)
  WII coop: player 3 out (player 1 was moved)
  WII coop: player 4 out (player 1 was moved)
  WII coop: player 2 in (riding along)
  WII coop: player 3 in (riding along)
  WII coop: player 4 in (riding along)
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case lost
  WII coop: cop shift off (no crew)
  WII coop: the party wall is back
shift-final2:
  WII coop: menu minigame 0 armed
  WII coop: AIRPORT APRON venue at -1524 -1135
  WII coop: lobby armed for mode 0
  WII coop: cop shift on
  WII coop: the party wall stands aside for the mode
  WII coop: player 2 out (player 1 was moved)
  WII coop: player 3 out (player 1 was moved)
  WII coop: player 4 out (player 1 was moved)
  WII coop: player 2 in (riding along)
  WII coop: player 3 in (riding along)
  WII coop: player 4 in (riding along)
  WII coop: case open
  WII coop: case open
  WII coop: case lost
  WII coop: case open
  WII coop: case open
  WII coop: case lost
  WII coop: case open
  WII coop: case open
  WII coop: case open
  WII coop: case lost
  WII coop: cop shift off (no crew)
  WII coop: the party wall is back
```

The repeated `case open` lines before a chase mean `SpawnSuspect` returned false
several times (the other callers of case open are not reached while a case is
active); the suspect spawn was not instrumented further.  No takedown was
attempted because the script drives nobody, and the shift was ended by the
crew leaving the cruisers (`no crew`).  So the cop shift now starts, seats,
runs cases and ends cleanly, but a chase, takedown and payout are still
unverified under Dolphin.

**Dance-off: validated end to end, no defect in the round itself.**  Two
consecutive final runs (`dolphin-revc46-dance-final1.log`,
`dolphin-revc46-dance-final2.log`, `input-script-dance-off.txt`, `autotest.txt`
`4 140`):

```
dance-final1:
  WII coop: menu minigame 4 armed
  WII coop: OCEAN BEACH venue at 540 -1400
  WII coop: lobby armed for mode 4
  WII coop: dance-off on
  WII coop: camera players=4 sep=11.3 spread=11.3 framing=0 dist=17.3 fov=74 clear=1.00 yaw=0 turn=0 lead=0.0 target=540,-1400,13 reticle=-0.00,0.00 frame=16ms
  WII coop: dance-off, 0 hits
  WII coop: dance-off, nobody hit a chip
  WII coop: dance-off off (over)
  WII autotest: 140 s played, quitting
dance-final2:
  WII coop: menu minigame 4 armed
  WII coop: OCEAN BEACH venue at 540 -1400
  WII coop: lobby armed for mode 4
  WII coop: dance-off on
  WII coop: camera players=4 sep=11.3 spread=11.3 framing=0 dist=17.3 fov=74 clear=1.00 yaw=0 turn=0 lead=0.0 target=540,-1400,13 reticle=-0.00,0.00 frame=16ms
  WII coop: dance-off, 0 hits
  WII coop: dance-off, nobody hit a chip
  WII coop: dance-off off (over)
  WII autotest: 140 s played, quitting
```

The 60 s round ran at the beach, all four players were placed on the 8 m
floor (camera target 540,-1400), and a round with no input ended with no hits,
no trophy, no pot and the mode off.  A round with chip hits and a winner has
since been scripted under Dolphin in REVC-50 (66 hits, winner and payout).

**Cops & robbers: validated end to end, including one case delivered.**  The
cap run (`dolphin-revc46-cnr-final1.log`, `input-script-cnr.txt`, `autotest.txt`
`4 360`):

```
WII coop: menu minigame 5 armed
WII coop: OCEAN BEACH venue at 540 -1400
WII coop: lobby armed for mode 5
WII coop: cops & robbers on
WII coop: the party wall stands aside for the mode
WII coop: camera players=4 sep=11.3 spread=11.3 framing=0 dist=17.3 fov=74 clear=1.00 yaw=0 turn=0 lead=0.0 target=540,-1400,13 reticle=-0.00,0.00 frame=16ms
WII coop: cops & robbers, nobody scored
WII coop: cops & robbers off (over)
WII coop: the party wall is back
WII autotest: 360 s played, quitting
```

The match ran from 01:30.560 to the 300 s cap and ended with `cops & robbers,
nobody scored` (no pot, no trophy) at 04:06.483, then `off (over)` at 04:08.254.
A scripted run (`dolphin-revc46-cnr-play-final1.log`,
`input-script-cnr-play.txt`, `autotest.txt` `4 100`) has player 1 run from the
slot into the case and then north to the getaway:

```
WII coop: menu minigame 5 armed
WII coop: OCEAN BEACH venue at 540 -1400
WII coop: lobby armed for mode 5
WII coop: cops & robbers on
WII coop: the party wall stands aside for the mode
WII coop: case to player 1
WII coop: case delivered by player 1
```

A first-to-three match with a winner has not been scripted under Dolphin.

**Toy race at the stadium: validated end to end at STADIUM CAR PARK.**  Two
consecutive final runs (`dolphin-revc46-rc-final1.log`,
`dolphin-revc46-rc-final2.log`, `input-script-rc-race.txt`, `autotest.txt`
`4 200`):

```
rc-final1:
  WII coop: menu minigame 3 armed
  WII coop: STADIUM CAR PARK venue at -1120 1230
  WII coop: lobby armed for mode 3
  WII coop: rc race armed (toy model loaded)
  WII coop: rc car 1 at -1124 1228 8
  WII coop: player 1 seated in rc car
  WII coop: rc car 2 at -1116 1228 8
  WII coop: player 2 seated in rc car
  WII coop: rc car 3 at -1124 1236 8
  WII coop: player 3 seated in rc car
  WII coop: rc car 4 at -1116 1236 8
  WII coop: player 4 seated in rc car
  WII coop: the party wall stands aside for the mode
  WII coop: rc race on
  WII coop: rc race over on time, nobody raced
  WII coop: player 1 leaving rc car
  WII coop: player 1 left rc car
  WII coop: player 2 leaving rc car
  WII coop: player 2 left rc car
  WII coop: player 3 leaving rc car
  WII coop: player 3 left rc car
  WII coop: player 4 leaving rc car
  WII coop: player 4 left rc car
  WII coop: rc race off (over)
  WII coop: the party wall is back
  WII autotest: 200 s played, quitting
rc-final2:
  WII coop: menu minigame 3 armed
  WII coop: STADIUM CAR PARK venue at -1120 1230
  WII coop: lobby armed for mode 3
  WII coop: rc race armed (toy model loaded)
  WII coop: rc car 1 at -1124 1228 8
  WII coop: player 1 seated in rc car
  WII coop: rc car 2 at -1116 1228 8
  WII coop: player 2 seated in rc car
  WII coop: rc car 3 at -1124 1236 8
  WII coop: player 3 seated in rc car
  WII coop: rc car 4 at -1116 1236 8
  WII coop: player 4 seated in rc car
  WII coop: the party wall stands aside for the mode
  WII coop: rc race on
  WII coop: rc race over on time, nobody raced
  WII coop: player 1 leaving rc car
  WII coop: player 1 left rc car
  WII coop: player 2 leaving rc car
  WII coop: player 2 left rc car
  WII coop: player 3 leaving rc car
  WII coop: player 3 left rc car
  WII coop: player 4 leaving rc car
  WII coop: player 4 left rc car
  WII coop: rc race off (over)
  WII coop: the party wall is back
  WII autotest: 200 s played, quitting
```

Each run had `camera ... target=-1120,1230,9`, all four toys at z 8, a race
with nobody moving, `nobody raced` at the 150 s cap, and the party wall back.
The fallback line `no open ground near STADIUM CAR PARK, using the airport` is
absent from both logs (0 occurrences).

**Smuggling run: opened and partially exercised, not completed.**  With
`input-script-smuggling-run.txt` (two downs, then all four leave at 90 s) and
`autotest.txt` `4 140`, `dolphin-revc46-run-final1.log` shows:

```
WII coop: menu minigame 1 armed
WII coop: lobby armed for mode 1
WII coop: smuggling run on
WII coop: escort boat for player 2
WII coop: escort boat for player 3
WII coop: escort boat for player 4
WII coop: drop 1, 4 crates
WII coop: heat on the water
WII coop: player 4's boat brought back (too far from player 1)
WII coop: player 1 lost their boat, and their cargo
WII coop: player 2's boat brought back (too far from player 1)
WII autotest: 140 s played, quitting
```

The run starts, seats four boats, lays out four crates for drop 1 and spawns the
first Predator.  Nobody was scripted to sail or pick up a crate, so the run did
not complete a leg, reach drops 2 or 3, or end naturally; the autotest quit
ended it.  A completed smuggling run is still open.

**Memory checks.**  Across every REVC-46 Dolphin log (including the
intermediate ones), there were 0 lines matching `Invalid read` or `Invalid
write`, and the armed memguard logged only its boot line (1 `WII memguard`
line per log, 0 further probe lines).  `ADDRESS-ERRORS.md` has no new
record.  The pre-existing Dolphin `ISI exception at 0x00000000` after
`ES: Close` at shutdown appears as in REVC-43/44/45.

Host tests, all four exit 0:

```
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_rc_result_test.cpp -o rc_result_test && ./rc_result_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_pitch_spot_test.cpp -o pitch_spot_test && ./pitch_spot_test
g++ -std=c++17 -Wall -Wextra -I src/wii-port tests/wii_memguard_test.cpp -o memguard_test && ./memguard_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_venue_search_test.cpp -o venue_search_test && ./venue_search_test
```

`tests/wii_venue_search_test.cpp` checks `VenueProbeZ` (1.2 m above ground:
7.7 -> 8.9, 11.52 -> 12.72, 13.83 -> 15.03) and `VenueRingQueryZ` (base
ground + 5 m: stadium 7.7 -> 12.7, below the 31 m canopy; beach 11.52 -> 16.52;
not-on-land stored z 10 -> 15; a base z below its terrain still uses the real
ground).

Release identity at REVC-46: with `REVC_WII_MEMSET_GUARD` OFF (verified
`REVC_WII_MEMSET_GUARD:BOOL=OFF` in the release cache), the release ELF has 0
`__wrap_` symbols and no "WII memguard" string.  Built from commit
`9976f113` with:

```
cmake -S . -B build-wii-release -G Ninja -DCMAKE_TOOLCHAIN_FILE=${DEVKITPRO}/cmake/Wii.cmake -DREVC_VENDORED_LIBRW=ON -DWII_GAME_BOOT=ON
cmake --build build-wii-release -j4
```

- raw ELF SHA256: `18d3511fb891f9af0f19f289028dd1ae995f7d0a7019afb70fc3d407fa7190a4`
- raw loadable image SHA256: `708c6865f5aa74160c3ea1f0fb3227246e338d170311edc18ac23003f5978089`
- **normalized loadable image SHA256: `ebcd9233fdaf822da341acfea1575cbd5eb37228201ebaf4dc20b05257031faf`**

The loadable image is the concatenation of the PT_LOAD segments with
`p_filesz > 0` in program-header order: offset 16128 size 4661356 and offset
4677504 size 759376 (5,420,732 bytes).  The normalization replaces the exact
24-byte build stamp string (`Dec 23 2026 23:12:03 UTC`) and the exact 40-byte
`g_GIT_SHA1` string (`9976f11369e8ae7d17afb0db287662f84c007fa5`) with NUL bytes
of the same length.  The raw hashes change with the build stamp and commit; the
normalized image does not.

### The smuggling run, end to end under fire, and the crash and dead heat it exposed (REVC-48)

The smuggling run was the last minigame without a completed hidden-Dolphin run.
REVC-47 added the per-boat unload points and the `seekrun` script step
(`input-script-smuggling-run-sail.txt`, four `seekrun` lines) that let the
scripted boats fetch their own crates and unload them.  Running it exposed
three real defects, all fixed here, and the run then completed all three drops.

Setup: the debug build with `REVC_WII_MEMSET_GUARD=ON`, Dolphin hidden and
muted (`Dolphin.exe -b -e build-wii/src/reVC.elf -u
dolphin-profile-revc27`, profile `Config/Dolphin.ini` with `SIDevice0..3 = 6`,
`Backend = No Audio Output`, `Muted = True`, `Volume = 0`, `ConfirmStop =
False`, `WiiSDCardPath = F:/opencode_tmp/reVC-sd-39.img`), `autotest.txt` on
the SD image `4 600`, and `input-script.txt` = `input-script-smuggling-run-sail.txt`
(SHA256 `C5C92572EC8CBF3DD095768285155D3C7B718BE5D9ECB03158458CC34D0C2FDB`).
The two final runs were made with the debug build from commit
`d2d9fae1a9e187a5481b2656751fe8d092d976c8` (`dol
d2d9fae1a9e187a5481b2656751fe8d092d976c8   built Dec 24 2026 05:07:30 UTC`):

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc48-run.ps1 -Name final1 -MaxSeconds 450
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc48-run.ps1 -Name final2 -MaxSeconds 450
```

**Three defects fixed.**

1. **The 50 m party leash teleported partner boats during the run.**  The
   REVC-47 final runs (the debug build of `07fc841b`) completed, but logged
   **31** (`dolphin-revc47-final1.log`) and **29**
   (`dolphin-revc47-final2.log`) `player N's boat brought back (too far from
   player 1)` lines in about 153 s of run.  The four boats work a 42 m crate
   line and a 35 m drop ring; while waiting for the whole crew to pick up
   their crates, and while turning for the ring, legitimate boats crossed the
   50 m `kLeashDriving` and were teleported behind player 1, resetting their
   approach and unloading time.  `CCoopModes::FreeRoam()` already stands the
   party wall and leash aside for the cop shift, cops & robbers, toy race,
   King of the Hill and Caddy football; the smuggling run was deliberately
   left out on the theory that its crates and ring kept the party together.
   It is now included through `RunStandsPartyWallAside(s_run.active)` in
   `src/core/RunFormation.h`.  The final runs logged `WII coop: the party
   wall stands aside for the mode` when the run started, `WII coop: the party
   wall is back` when it ended, and **0** `brought back` lines.

2. **The first Predator could spawn on top of a crew boat and crash the run.**
   `SpawnPursuer` aims 130 m from the crew (`kPursuerDistance`) but searches a
   200 m radius for a water node, so near a sparse coast the nearest node can
   be the one the crew is sitting on.  On unmodified `07fc841b`
   (`dolphin-revc48-base1.log`, route with drop 1 at `-322 -1111`):

   ```
   WII coop: drop 1 at -322 -1111
   WII coop: heat on the water
   Warning: Invalid read from 0xbf7f8783, PC = 0x801941fc.
   ```

   The PC is `CPhysical::ProcessShiftSectorList+0xd4` (`lwzu r27,4(r30)` reading
   a `CEntryInfoNode`'s sector's list).  A seed-1 diagnostic boot
   (`dolphin-revc48-seed1.log`) showed the Predator spawned at `-604 -1280 6`,
   exactly player 1's boat, with `ClearSpace` finding the player's Squalo
   (model 176) and a ped there, then `ISI exception at 0x3d76c704` and
   `Invalid read from 0xbceb26d1`.  Fixed in `SpawnPursuer`: up to 8 headings
   are tried and a candidate within `kPursuerMinDistance` (80 m) of **any**
   crew boat is rejected (`RunSpawnClearOfCrew`, host-tested).  The successful
   spawn now logs its position and distance, e.g. `WII coop: police boat 1 at
   -633 -1132, 150 m from the crew` and `police boat 2 at -633 -1132, 163 m
   from the crew`.  Both final runs spawned both Predators at 150 m and 163 m.

3. **The Predators never fired.**  `FirePursuer` returns immediately if
   `predator->pDriver == nil`, and it always was.  `SpawnPursuer` gave the
   `CCopPed` `OBJECTIVE_ENTER_CAR_AS_DRIVER` and called `WarpPedIntoCar`;
   `CPed::SetObjective` refuses that order for a non-player on a boat unless
   `m_pCurrentPhysSurface == entity` (`PedAI.cpp`, the boat guard in the
   `OBJECTIVE_ENTER_CAR_AS_DRIVER` case), so it restored the cop's previous
   objective, and `WarpPedIntoCar` set `bInVehicle`/`PED_DRIVING` but returned
   before `car->SetDriver(this)`.  The Predator's autopilot still sailed, so
   the run looked alive, but the cop was not its driver.  The diagnostic
   (`dolphin-revc48-heatdiag1.log`, temporary instrumentation) logged 0
   `police boat N fires` lines and `driver=0` for every 3 s sample while the
   Predator closed to 5 m.  `SpawnPursuer` now sets the cop's
   `m_pCurrentPhysSurface` to the Predator for the `SetObjective` call and
   restores it before `WarpPedIntoCar`, so the cop is the driver.  Each final
   run logged **36** `WII coop dbg: police boat N fires at ... from ... m`
   lines and **2** `player N sank a police boat, +$100` lines.

**Final runs.**  `dolphin-revc48-final1.log` and `dolphin-revc48-final2.log`
were consecutive runs of the same build and script; both gave the same result.
From `final1`:

```
08:25:746 WII coop: smuggling run on
08:25:751 WII coop: drop 1, 4 crates
08:25:751 WII coop: drop 1 at -720 -984
08:25:752 WII coop: crate for player 1 at -689 -1051, unload at -722 -991
08:25:752 WII coop: crate for player 2 at -676 -1046, unload at -713 -988
08:25:752 WII coop: crate for player 3 at -702 -1056, unload at -731 -995
08:25:752 WII coop: crate for player 4 at -663 -1041, unload at -704 -984
08:25:753 WII coop: the party wall stands aside for the mode
08:25:806 WII coop: heat on the water
08:25:807 WII coop: police boat 1 at -633 -1132, 150 m from the crew
...
08:47:401 WII coop: player 2 unloaded
08:47:401 WII coop: drop pay +$100, money $100
08:50:104 WII coop: player 1 unloaded
08:50:104 WII coop: drop pay +$100, money $200
08:50:235 WII coop: player 3 unloaded
08:50:235 WII coop: drop pay +$100, money $300
08:53:673 WII coop: player 4 unloaded
08:53:673 WII coop: drop pay +$100, money $400
08:53:673 WII coop: drop 1 of 3
08:53:681 WII coop: heat on the water
08:53:681 WII coop: police boat 2 at -633 -1132, 163 m from the crew
08:53:681 WII coop: drop 2, 4 crates
08:53:681 WII coop: drop 2 at -709 -726
...
09:00:655 WII coop: player 4 lost their boat, and their cargo
09:04:381 WII coop: player 4 out (wasted)
09:04:382 WII coop: player 4 in (escort boat)
...
09:11:322 WII coop: drop 2 of 3
09:11:333 WII coop: drop 3, 4 crates
09:11:333 WII coop: drop 3 at -744 -530
...
09:48:190 WII coop: drop 3 of 3
09:48:190 WII coop: smuggling cache +$300, money $1600
09:48:191 WII coop: player 2 out (smuggling run over)
09:48:191 WII coop: player 3 out (smuggling run over)
09:48:191 WII coop: player 4 out (smuggling run over)
09:48:192 WII coop: smuggling run off (delivered)
09:48:193 WII coop: the party wall is back
12:17:683 WII autotest: 600 s played, quitting
```

Player 4 lost their boat and cargo on drop 2 while the Predators were firing,
was wasted, came back in an escort boat, and took a crate on drop 3; the run
went on and paid.  Counts in both final logs (identical):

| line | final1 | final2 |
|---|---|---|
| `player N unloaded` / `drop pay +$100` | 11 | 11 |
| `sank a police boat, +$100` | 2 | 2 |
| `police boat N fires at` | 36 | 36 |
| `brought back (too far from player 1)` | 0 | 0 |
| `drop 1 of 3` / `drop 2 of 3` / `drop 3 of 3` | 1 each | 1 each |
| `smuggling cache +$300` (final money `$1600`) | 1 | 1 |
| `smuggling run off (delivered)` | 1 | 1 |
| `Invalid read` / `Invalid write` | 0 / 0 | 0 / 0 |
| `WII memguard` lines | 1 | 1 |
| `ISI exception` | 0 | 0 |

Both runs ended with a clean Dolphin shutdown (`ES: Close` then `Shutdown
complete`), and the armed memguard logged only its boot line, so
`ADDRESS-ERRORS.md` has one new, fixed gameplay finding (the Predator spawn
invalid read) and no new shutdown-cluster finding.

Host tests (standalone, all exit 0):

```
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_rc_result_test.cpp -o rc_result_test && ./rc_result_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_pitch_spot_test.cpp -o pitch_spot_test && ./pitch_spot_test
g++ -std=c++17 -Wall -Wextra -I src/wii-port tests/wii_memguard_test.cpp -o memguard_test && ./memguard_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_venue_search_test.cpp -o venue_search_test && ./venue_search_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_run_target_test.cpp -o run_target_test && ./run_target_test
```

`tests/wii_run_target_test.cpp` now also checks `RunStandsPartyWallAside` (true
while the run is on, false after) and `RunSpawnClearOfCrew` (same spot
rejected, 79.9 m rejected, exactly 80 m accepted, near any of the four crew
boats rejected, 130 m aim point accepted, zero crew accepted).

Release identity at REVC-48: built from commit
`d2d9fae1a9e187a5481b2656751fe8d092d976c8` with `REVC_WII_MEMSET_GUARD` OFF
(`REVC_WII_MEMSET_GUARD:BOOL=OFF` in the release cache), 0 `__wrap_` symbols,
no "WII memguard" string.  Loadable segments: offset 16128 size 4663080 and
offset 4679232 size 759696 (5,422,776 bytes).

- raw ELF SHA256: `3c0d31f110ae8f2745c9dab55651cc55a3d02478efb687a9abadff1e261fd1c1`
- raw loadable image SHA256: `311f8c15f159c2ea436d861b3861a48f68f1715ec94ec2d24b626c3347f97ace`
- **normalized loadable image SHA256: `562594d872dd2bc60eb39288e2c0af90ac2ae7b4171e16405c69065091cabc42`**

The normalization replaces the exact 24-byte build stamp string (`Dec 24 2026
05:07:36 UTC`) and the exact 40-byte `g_GIT_SHA1` string
(`d2d9fae1a9e187a5481b2656751fe8d092d976c8`) with NUL bytes of the same length.

### The cop shift takedown and payout, and the suspect that never spawned (REVC-49)

The cop shift was the last job without a completed hidden-Dolphin run.  REVC-46
got it to start, seat the party, open cases and end cleanly, but never
attempted a takedown; re-running its route showed why.

Setup: the debug build with `REVC_WII_MEMSET_GUARD=ON`, Dolphin hidden and
muted (`Dolphin.exe -b -e build-wii/src/reVC.elf -u
dolphin-profile-revc27`, profile `Config/Dolphin.ini` with `SIDevice0..3 = 6`,
`Backend = No Audio Output`, `Muted = True`, `Volume = 0`, `ConfirmStop =
False`, `WiiSDCardPath = F:/opencode_tmp/reVC-sd-39.img`), `autotest.txt` on
the SD image `4 200`, and `input-script.txt` =
`input-script-cop-shift-takedown.txt` (SHA256
`AC8E559BF0DD9496DDAF4228587143DE7860F30ECB395D57E41B4D7D5533D52F`).
The two final runs were made with the debug build from commit
`c2fd3528f9c9b9190dd3c00a556a614750304848` (`dol
c2fd3528f9c9b9190dd3c00a556a614750304848   built Dec 24 2026 08:43:12 UTC`):

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc49-run.ps1 -Name final1 -MaxSeconds 400
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc49-run.ps1 -Name final2 -MaxSeconds 400
```

**The defect: the suspect never spawned.**  Running the REVC-46 route again
with the debug build from `d2d9fae1` (`dolphin-revc49-base1.log`, `autotest.txt`
`4 200`, `input-script.txt` = the old `input-script-cop-shift.txt`) logged
**13** `WII coop: case open` lines in 27 s, **0** `case lost`, **0** `case
closed` and no suspect at all:

```
46:18:896 WII coop: cop shift on
46:18:896 WII coop: the party wall stands aside for the mode
46:20:598 WII coop: case open
46:23:167 WII coop: case open
46:25:545 WII coop: case open
46:27:680 WII coop: case open
46:29:801 WII coop: case open
...
46:44:967 WII coop: case open
46:47:637 WII coop: case open
46:52:380 WII coop: cop shift off (no crew)
```

`StartCase` called `CStreaming::RequestModel(model, 0)` for the random case car
and `MI_MALE01`, and `UpdateSpawnRequest` waited 4 s for both to be
`STREAMSTATE_LOADED`, then gave up and retried after the cooldown.  But
`CStreaming::Update` (`src/core/Streaming.cpp`, the loop just before the end of
the function) drops every request still queued at the end of the frame unless
it carries `STREAMFLAGS_KEEP_IN_MEMORY` or `STREAMFLAGS_PRIORITY`:

```cpp
for(si = ms_endRequestedList.m_prev; si != &ms_startRequestedList; si = prev){
	prev = si->m_prev;
	if((si->m_flags & (STREAMFLAGS_KEEP_IN_MEMORY|STREAMFLAGS_PRIORITY)) == 0)
		RemoveModel(si - ms_aInfoForModel);
}
```

`LoadRequestedModels` starts at most one channel read per frame, and
`RequestModel` requests a model's TXD and anim file before queuing the model
itself, so the ped dff, the car's TXD and the anim requests were cancelled
before they could load.  A case therefore only ever spawned when the random
case car model happened to be loaded already by traffic, which is why the
REVC-46 logs showed a `case lost` after a dozen `case open` lines
occasionally.  `StartCase` now requests both models with
`STREAMFLAGS_PRIORITY`, which keeps them in the queue and reads them first.
After the fix the first `case open` is followed one frame later by the
scripted seek finding the suspect at d=90.7.  No host test covers this: it is
the engine's streaming queue.

**Other things added so the takedown and payout can be seen in a log.**

- `CloseCase` now logs what ended a case and what a catch paid.  It used to log
  only `case closed, streak N` / `case lost`; the pay and wallet were drawn on
  screen and never printed:
  - `WII coop: case closed (cornered), streak 1, pay +$100, money $100`
    (or `wrecked`, `ped down`, `cornered on foot`),
  - `WII coop: case lost (timeout)` / `(leash)` / `(gone)`.
- A new scripted-input step `seekcase <start_ms> <player> [max_ms] [catches]`
  in `src/wii-port/WiiPad.cpp` chases the open case: the suspect car, or the
  runner on foot, read through the new `CCoopModes::GetShiftTarget` (with its
  speed, heading, health and status) and `CCoopModes::GetShiftStreak`.  Beyond
  45 m it follows the car path network to the suspect (`CPathFind::DoPathSearch`)
  at up to 30 m/s; inside 45 m it aims straight, offset 4 m to the suspect's
  right while still behind it so the cruiser pulls alongside instead of
  tailgating its bumper; inside the 12 m takedown range it brakes when level
  or ahead of the suspect, and when the suspect is already below the 5 m/s
  takedown speed.  With `[catches]` it stops and brakes once the shift's streak
  reaches that count.  The rules are in `src/core/ShiftChase.h` and checked by
  the new host test `tests/wii_shift_chase_test.cpp`.  The script parser also
  gained an `l2` button token (`LeftShoulder2`) next to the existing `zr`
  (`RightShoulder2`).
- `input-script-cop-shift-takedown.txt` is the REVC-46 menu route followed by
  `seekcase 31000 1 999999 1`, four window-fire inputs from 32 s to 60 s
  (player 1 firing out of the right window with `b,zr`, players 2-4 with
  `b`), and a 40 ms horn tap at 120 s.  On the Wii the horn is `LeftShoulder1`
  (`r`); a short tap toggles the siren (a held horn does not), and the siren
  going off is what stands the shift down (`cop shift off (siren off)`).

**Final runs.**  `dolphin-revc49-final1.log` and `dolphin-revc49-final2.log`
were consecutive runs of the same build and script; both took down the first
suspect and paid out.  Complete mode lines from `final1` (final2 is identical
in content, timestamps 50:06-51:15):

```
48:48:758 Booting from executable: C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii/src/reVC.elf
48:49:013 dol c2fd3528f9c9b9190dd3c00a556a614750304848   built Dec 24 2026 08:43:12 UTC
48:49:194 WII memguard: live (memset, _sbrk_r, _malloc_r wrapped)
48:49:305 WII autotest: 4 player(s), 200 s of free roam, then quit
48:50:347 WII coop: session on
48:51:145 WII coop: player 2 in
48:51:146 WII coop: player 3 in
48:51:147 WII coop: player 4 in
48:55:544 WII coop: menu minigame 0 armed
48:55:619 WII coop: AIRPORT APRON venue at -1524 -1135
48:55:619 WII coop: lobby armed for mode 0
48:56:952 WII coop: cop shift on
48:56:953 WII coop: the party wall stands aside for the mode
48:57:217 WII coop: player 2 out (player 1 was moved)
48:57:219 WII coop: player 3 out (player 1 was moved)
48:57:219 WII coop: player 4 out (player 1 was moved)
48:57:220 WII coop: player 2 in (riding along)
48:57:221 WII coop: player 3 in (riding along)
48:57:221 WII coop: player 4 in (riding along)
48:57:840 WII coop: case open
49:09:464 WII seek: case p1 d=7.5 ahead=4.1 suspect=0.02 speed=0.05 health=865 status=3 car=974 fire=0 path=0 tx=-1353.5 ty=-1075.1 cap=0.00 at t=60040
49:09:788 WII coop: case closed (cornered), streak 1, pay +$100, money $100
49:09:796 WII seek: case p1 caught 1 at t=60857
49:10:771 WII coop: case open
49:26:497 WII coop: case lost (timeout)
49:26:836 WII coop: case open
49:30:682 WII coop: cop shift off (siren off)
49:30:682 WII coop: the party wall is back
49:56:530 WII autotest: 200 s played, quitting
49:56:543 ES: Close
49:56:863 Stop		---- Shutdown complete ----
```

The takedown line in context: the seek line at `t=60040` is the frame before the
close, with the suspect at 7.5 m (`ahead=4.1`) moving at 0.02 game speed
(well under the 5 m/s = 0.1 threshold), the cruiser braking (`cap=0.00`,
handbrake), and the suspect car at health 865 after the window fire.  The
payout is `$100` (first streak step: `100 + 50 * (streak - 1)`), added to
`$0` for `money $100`.

Counts in both final logs (identical):

| line | final1 | final2 |
|---|---|---|
| `WII coop: case open` | 3 | 3 |
| `WII coop: case closed (cornered)` | 1 | 1 |
| `pay +$100, money $100` | 1 | 1 |
| `WII seek: case p1 caught 1 at t=60857` | 1 | 1 |
| `WII coop: case lost (timeout)` | 1 | 1 |
| `WII coop: cop shift off (siren off)` | 1 | 1 |
| `WII coop: the party wall is back` | 1 | 1 |
| `WII autotest: 200 s played, quitting` | 1 | 1 |
| `Invalid read` / `Invalid write` | 0 / 0 | 0 / 0 |
| `WII memguard` lines | 1 | 1 |
| `ISI exception` (Dolphin JIT64, after `ES: Close`) | 0 | 2 |
| `player 1 down` | 0 | 0 |
| `the party is wanted` | 0 | 0 |
| `Stop		---- Shutdown complete ----` | 1 | 1 |

Both runs exited with code 0 and no kill.  The two `ISI exception at
0x00000000` lines in final2 are Dolphin's `Jit64\Jit.cpp:839` warning printed
after `ES: Close` during emulator shutdown; the same pair appears in most of
the archived logs from REVC-40 on, and final1 had none of them.  There was no
`Invalid read`, `Invalid write` or gameplay exception in either run, so
`ADDRESS-ERRORS.md` has no new entry.  The two `Error reading MO file` lines in
each log are DolphinQt's own translation files at startup, not the game.

The scripted chase is not deterministic: the suspect spawns at a random road
node 90 m out and flees directly away from the crew, so whether the scripted
cruiser pins it within the 45 s case clock depends on the spawn direction and
when it gets in front.  Of the six runs of this final build and script, four
(`clean1`, `clean3`, `clean5`, `clean6`) took down the first suspect; the two
failures (`clean2`, `clean4`) had no invalid memory access and shut down
cleanly.  The two final runs are the consecutive successes `clean5` and
`clean6`.  They also show the takedown does not need the suspect to be
wrecked: it is the `cornered` hold (within 12 m, under 5 m/s, for 1.2 s) that
closed both cases, with the cruiser braking in front of it.

Host tests (standalone, all exit 0):

```
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_rc_result_test.cpp -o rc_result_test && ./rc_result_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_pitch_spot_test.cpp -o pitch_spot_test && ./pitch_spot_test
g++ -std=c++17 -Wall -Wextra -I src/wii-port tests/wii_memguard_test.cpp -o memguard_test && ./memguard_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_venue_search_test.cpp -o venue_search_test && ./venue_search_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_run_target_test.cpp -o run_target_test && ./run_target_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_shift_chase_test.cpp -o shift_chase_test && ./shift_chase_test
```

`tests/wii_shift_chase_test.cpp` checks the cop shift chase rules in
`src/core/ShiftChase.h`: the takedown numbers (12 m, 0.1 game speed); the speed
cap outside 12 m (full throttle, or `kShiftPathSpeed` while following the path
network) and inside it (brake when the suspect is below 0.1, brake when the
cruiser is in front, full throttle otherwise); the path range (path only beyond
45 m); and the aim offset in the suspect's frame (right offset while behind,
straight once at or ahead of `kShiftInFront`, and the world-space conversion
with `Right = (forward.y, -forward.x)` for north and east headings).

Release identity at REVC-49: built from commit
`c2fd3528f9c9b9190dd3c00a556a614750304848` with `REVC_WII_MEMSET_GUARD` OFF
(`REVC_WII_MEMSET_GUARD:BOOL=OFF` in the release cache), 0 `__wrap_` symbols,
no "WII memguard" string.  ELF 37,358,600 bytes; loadable segments: offset
16128 size 4666312 and offset 4682464 size 760016 (5,426,328 bytes).  The
converted DOL is 5,426,640 bytes (MD5 `DFE2F1BA7FF50BA12FB4C6CF56082C3F`,
SHA256 `1FCC23F4CB40F6A313E599D66B4CB603C987F5BE82BEC9603680AC03F95F461D`).

- raw ELF SHA256: `737c1c9e00e48c8010d59fddcffff1455e4c8b315d6f6cd28996f3605d820787`
- raw loadable image SHA256: `7fd17e9742ca2e8b2f1347673599e192f3b57f17f64e24701587cda7e3ee61d1`
- **normalized loadable image SHA256: `6408761386aa582ccc6899ce154516ea65c228e0045dc601cb7e0897cc6eeaac`**

The normalization replaces the exact 24-byte build stamp string (`Dec 24 2026
08:43:18 UTC`) and the exact 40-byte `g_GIT_SHA1` string
(`c2fd3528f9c9b9190dd3c00a556a614750304848`) with NUL bytes of the same length.

### The dance-off with chip hits, and the chip that was never asked for (REVC-50)

The dance-off had a completed round in REVC-46 but with 0 hits.  This run
plays the chips: player 1 taps the prompt every 120 ms, and the round ends
with 66 hits, a winner, a trophy and a payout.

Setup: the debug build with `REVC_WII_MEMSET_GUARD=ON`, Dolphin hidden and
muted (`Dolphin.exe -b -e build-wii/src/reVC.elf -u
dolphin-profile-revc27`, profile `Config/Dolphin.ini` with `SIDevice0..3 = 6`,
`Backend = No Audio Output`, `Muted = True`, `Volume = 0`, `ConfirmStop =
False`, `WiiSDCardPath = F:/opencode_tmp/reVC-sd-39.img`), `autotest.txt` on
the SD image `4 140`, and `input-script.txt` =
`input-script-dance-off-hits.txt` (SHA256
`B1CC33D024AC99A74E3F1FAF22E75BDFE54E03EE62BD95A376E58FD2202FE829`).
The two final runs were made with the debug build from commit
`a22d0d5b9a5eded0db36ed0e97f692ef87f3333a` (`dol
a22d0d5b9a5eded0db36ed0e97f692ef87f3333a   built Dec 24 2026 10:23:16 UTC`,
`WII memguard: live (memset, _sbrk_r, _malloc_r wrapped)`):

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc50-run.ps1 -Name final1 -MaxSeconds 400
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc50-run.ps1 -Name final2 -MaxSeconds 400
```

**The defect: the prompt picker never offered the last free chip.**  In
`DancePickPrompt` (`src/core/CoopModes.cpp`), after counting the free prompts
it did:

```cpp
int pick = CGeneral::GetRandomNumberInRange(0, count - 1);
```

`CGeneral::GetRandomNumberInRange(low, high)` (`src/core/General.h`) returns
`low + (high - low)*(GetRandomNumber()/float(MYRAND_MAX + 1))` truncated.
`GetRandomNumber()` is in `0..MYRAND_MAX` (32767), so the factor is in
`[0, 1)` and the high bound is never returned -- the same exclusive-high
convention every other caller relies on (`GetRandomNumberInRange(0,
ARRAY_SIZE(kCaseCars))` in the cop shift, for example).  With `count - 1`
as the high bound:

- with all three prompts free (`count = 3`), `pick` could only be 0 or 1:
  **the nod (`DANCE_TWO`) was never asked for on a clean pad**;
- with two free (`count = 2`), `pick` was always 0: only the first free
  prompt was ever asked for;
- with one free it was still 0, which hid the bug.

The fix moves the choice into `src/core/DancePrompt.h`
(`DancePickPromptFromRandom(free, randomValue, randomMax)`): the roll is
count-wide, `(randomValue/(randomMax + 1))*count`, so a uniform value over
`0..32767` covers all `count` prompts evenly.  `DancePickPrompt` now calls it
with `CGeneral::GetRandomNumber()` and `MYRAND_MAX`, and `FinishDance` logs
the round's prompts by kind:

```
WII coop: dance-off prompts jump=%d duck=%d nod=%d
```

The new host test `tests/wii_dance_prompt_test.cpp` checks every free mask and
the boundaries of the roll over the whole `0..32767` range, including that
the top roll chooses the nod and that all three prompts come up about a third
of the time.

**Scripted input support.**  `src/wii-port/WiiPad.cpp` gained the
`taps <start_ms> <end_ms> <player> <period_ms> <on_ms> <buttons>` step (a
repeating press) and the `dancehit <start_ms> <end_ms> <player> <period_ms>
<on_ms>` step.  `dancehit` reads the chip currently shown to the player through
the new `CCoopModes::GetDancePrompt(player)` and presses only that button
(`Square` for jump, `LeftShock` for duck, `Triangle` for the nod), so the run
plays the prompt the game actually asks for.  `input-script-dance-off-hits.txt`
is the REVC-46 menu route plus `dancehit 29000 96000 1 120 30`.

**Final runs.**  `dolphin-revc50-final1.log` and `dolphin-revc50-final2.log`
were consecutive hidden muted runs of the same build and script; both exited 0
and are identical in content (timestamps `24:07-24:43` and `25:04-25:42`).
Complete mode lines from `final1` (`final2` the same, with its own timestamps):

```
24:07:169 dol a22d0d5b9a5eded0db36ed0e97f692ef87f3333a   built Dec 24 2026 10:23:16 UTC
24:07:340 WII memguard: live (memset, _sbrk_r, _malloc_r wrapped)
24:07:442 WII autotest: 4 player(s), 140 s of free roam, then quit
24:08:380 WII input: script loaded, 24 steps
24:08:397 WII coop: session on
24:09:162 WII coop: player 2 in
24:09:163 WII coop: player 3 in
24:09:164 WII coop: player 4 in
24:14:056 WII coop: menu minigame 4 armed
24:14:098 WII coop: OCEAN BEACH venue at 540 -1400
24:14:099 WII coop: lobby armed for mode 4
24:15:318 WII coop: dance-off on
24:15:334 WII input: step 23 (player 1) at t=29260
24:16:632 WII coop: camera players=4 sep=11.3 spread=11.3 framing=0 dist=17.3 fov=74 clear=1.00 yaw=0 turn=0 lead=0.0 target=540,-1400,13 reticle=-0.00,0.00 frame=16ms
24:31:533 WII coop: dance-off, 66 hits
24:31:533 WII coop: dance-off prompts jump=94 duck=94 nod=108
24:31:533 WII coop: player 1 has won 1 mode(s)
24:31:533 WII coop: dance-off to player 1, +$1132
24:32:627 WII coop: dance-off off (over)
24:43:206 WII autotest: 140 s played, quitting
24:43:206 WII game boot: exiting
24:43:217 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
24:43:504 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

Counts in each final log: `WII coop: dance-off on` 1, `WII coop: dance-off, 66
hits` 1, `WII coop: dance-off prompts jump=94 duck=94 nod=108` 1, `WII coop:
player 1 has won 1 mode(s)` 1, `WII coop: dance-off to player 1, +$1132` 1,
`WII coop: dance-off off (over)` 1, `Invalid read` 0, `Invalid write` 0,
`PANIC`/`CoreTiming.*assert` 0, exit code 0.  The 296 offered chips are 74
beats times 4 players, and `nod=108` (over a third) is the direct evidence
that the fixed picker offers the nod.  66 hits at $2 each is $132, plus the
4-player pot $500 + 2*$250 = $1000, which is the `+$1132` logged.  The prompt
sequence is random and the hit count depends on frame timing, but the two
consecutive final runs produced identical counts (66 hits, jump=94 duck=94
nod=108).

**Host tests.**  Built with `g++ -std=c++17 -Wall -Wextra`; all seven tests
exit 0: `wii_rc_result_test`, `wii_pitch_spot_test`, `wii_memguard_test`,
`wii_venue_search_test`, `wii_run_target_test`, `wii_shift_chase_test` and
the new `wii_dance_prompt_test` (prints `dance prompt tests: all passed`).

**Release identity at REVC-50.**  Built from commit
`a22d0d5b9a5eded0db36ed0e97f692ef87f3333a` with `REVC_WII_MEMSET_GUARD` OFF
(`REVC_WII_MEMSET_GUARD:BOOL=OFF` in the release cache), 0 `__wrap_` symbols,
no "WII memguard" string.  ELF 37,364,204 bytes; loadable segments: offset
16128 size 4667664 and offset 4683808 size 760144 (5,427,808 bytes).  The
converted DOL is 5,428,112 bytes (MD5 `5D9DB564AA7027D4C52D2B52A77320AF`,
SHA256 `AA09D55D1E0126111F649017A03D5B50135E1FD04F00BF1FAD8DE755CBBF2389`).

- raw ELF SHA256: `1c34b69653e34092bae1a006adc215ba6a9bc89a395f09466b0e6030e5e11a07`
- raw loadable image SHA256: `874166c2f4672897e6cac50236e0be9351ff52ca9e9b5c27e7622b72b3459b3f`
- **normalized loadable image SHA256: `c2593a99b0fd06c6509c4f5012dd1d0769feaf2269fbe08b8a76b2f64a28dc93`**

The normalization replaces the exact 24-byte build stamp string (`Dec 24 2026
10:22:02 UTC`) and the exact 40-byte `g_GIT_SHA1` string
(`a22d0d5b9a5eded0db36ed0e97f692ef87f3333a`) with NUL bytes of the same length.

### Clearing the minigame arena (REVC-51)

A minigame played in the middle of the city had the city in it: ordinary
traffic and pedestrians stood inside the ring.  When one of the six arena
modes starts, the ordinary vehicles and pedestrians inside its ring are now
removed; the game's population manager keeps running and puts new ones back
outside the ring and after the mode ends.

**The rule.**  `src/core/ArenaClear.h` holds the shared rule, tested by the
new host test `tests/wii_arena_clear_test.cpp`:

- `ArenaClearRadius(mode)` (matching `CCoopModes::eMenuMode`, tied by
  `static_assert`s in `CoopModes.cpp` lines 84-91): derby 14 m, RC race 16 m,
  dance-off 8 m, cops & robbers 34 m, Caddy football 19.5 m, King of the Hill
  12 m; cop shift and smuggling run 0 m (whole-city jobs, nothing cleared).
- `ArenaInRing(x, y, cx, cy, r)`: 2D, centre and the edge itself inside.
- `ArenaShouldRemoveVehicle(inRing, isModeVehicle, hasPlayer,
  hasMissionOccupant, canBeDeleted)`: never a mode vehicle
  (`MISSION_VEHICLE`, `PERMANENT_VEHICLE`, `CCoopModes::IsModeVehicle`), never
  a player's vehicle, never a vehicle with a `MISSION_CHAR` / `UNK_CHAR`
  occupant, and the engine's `CVehicle::CanBeDeleted()` must agree.
- `ArenaShouldRemovePed(inRing, isPlayer, isMissionPed, inKeptVehicle,
  canBeDeleted)`: never a player, never a mission ped, never anyone riding in a
  kept vehicle, and `CPed::CanBeDeleted()` must agree.

**The runtime seam** in `src/core/CoopModes.cpp`:

- `ClearArena(centre, radius)` (line 1229) logs the before counts, walks
  `CPools::GetVehiclePool()` and removes an allowed vehicle by taking out its
  ordinary driver/passengers with `CPopulation::RemovePed`, then
  `CCarCtrl::RemoveFromInterestingVehicleList`,
  `CWorld::Remove`, `CWorld::RemoveReferencesToDeletedObject`, `delete`
  (`~CVehicle` calls `CCarCtrl::UpdateCarCount`); then it walks
  `CPools::GetPedPool()` and removes allowed peds with
  `CPopulation::RemovePed` (`~CPed` calls `CPopulation::UpdatePedCount`).  It
  logs `WII coop: arena cleared cars=%d peds=%d` and the after counts.
- `ClearArenaForMode(mode, centre)` (line 1318) is called at the end of
  `StartDerby` (3748), `StartPitch` (4606), `StartKothAt` (5264), `StartRc`
  (5917), `StartDance` (6406) and `StartCnR` (6759) -- so it uses the final
  ring centre for both the world-gesture path (through the lobby) and the menu
  path (after the venue teleport), and a cancelled lobby leaves the world
  untouched.
- `ArenaModeEnded(now)` (line 1331), called from `EndDerby` (3927),
  `EndPitch` (4782), `EndKoth` (5487), `EndRc` (5766), `EndDance` (6310) and
  `EndCnR` (6680) logs the counters at mode end; `UpdateArenaRefill(now)`
  (line 1340), called from `CCoopModes::Update` (line 8988), logs them again
  5 s later (`kArenaRefillLogMs = 5000`, line 1189).  `CCoopModes::Init`
  resets the arena state (line 8969).

**Host tests.**  Built with `g++ -std=c++17 -Wall -Wextra`; all eight exit 0.
The new test:

```
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_arena_clear_test.cpp -o arena_clear_test.exe
./arena_clear_test.exe
arena clear tests: all passed
```

The other seven (`wii_rc_result_test`, `wii_pitch_spot_test`,
`wii_memguard_test`, `wii_venue_search_test`, `wii_run_target_test`,
`wii_shift_chase_test`, `wii_dance_prompt_test`) also built and exited 0.

**Dolphin setup and commands.**  Same 4-player setup as REVC-45..50: debug
build with `REVC_WII_MEMSET_GUARD=ON`, hidden and muted Dolphin
(`Dolphin.exe -b -e build-wii/src/reVC.elf -u dolphin-profile-revc27`, profile
`Config/Dolphin.ini` with `SIDevice0..3 = 6`, `Backend = No Audio Output`,
`Muted = True`, `Volume = 0`, `ConfirmStop = False`,
`WiiSDCardPath = F:/opencode_tmp/reVC-sd-39.img`), SD files patched in place
with pyfatfs and restored afterwards.  The originals were restored and
verified: `input-script.txt` 1088 bytes SHA256
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
`autotest.txt` 5 bytes `4 400` SHA256
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
Runs were launched with
`powershell -NoProfile -ExecutionPolicy Bypass -File
C:/Users/sherv/AppData/Local/Temp/opencode/revc51-run.ps1 -Name <name>
-MaxSeconds 400` (Start-Process `-WindowStyle Hidden`, 500 ms poll, stops only
that child PID on a fault).  All four final logs were made with the build from
code commit `044a91cea2474be389ee7d7650f6bd866c164a00`:

```
dol 044a91cea2474be389ee7d7650f6bd866c164a00   built Dec 24 2026 15:34:27 UTC
WII memguard: live (memset, _sbrk_r, _malloc_r wrapped)
```

**Final runs of the existing dance-off route** (`input-script.txt` =
`input-script-dance-off-hits.txt` SHA256
`B1CC33D024AC99A74E3F1FAF22E75BDFE54E03EE62BD95A376E58FD2202FE829`,
`autotest.txt` = `4 140`; `dolphin-revc51-final1.log` and
`dolphin-revc51-final2.log`, both exit 0).  The OCEAN BEACH venue had nothing
inside its 8 m ring at the start, so the clear logs 0/0; the mode plays the
whole round, wins, ends, and logs the counters:

```
35:06:906 WII coop: dance-off on
35:06:906 WII coop: arena before clear cars=9 peds=18 (traffic random=4 parked=1 mission=1 law=0, total peds=11)
35:06:906 WII coop: arena cleared cars=0 peds=0
35:06:907 WII coop: arena after clear cars=9 peds=18 (traffic random=4 parked=1 mission=1 law=0, total peds=11)
35:06:974 WII input: step 23 (player 1) at t=29242
35:30:986 WII coop: dance-off, 61 hits
35:30:986 WII coop: dance-off prompts jump=110 duck=98 nod=88
35:30:986 WII coop: player 1 has won 1 mode(s)
35:30:986 WII coop: dance-off to player 1, +$1122
35:32:545 WII coop: dance-off off (over)
35:32:545 WII coop: arena at mode end cars=4 peds=4 (traffic random=0 parked=0 mission=1 law=0, total peds=0)
35:34:649 WII coop: arena refilled cars=4 peds=4 (traffic random=0 parked=0 mission=1 law=0, total peds=0)
35:49:878 WII autotest: 140 s played, quitting
35:49:878 WII game boot: exiting
35:49:894 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
35:50:328 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

`final2` has the same lines and counts with its own timestamps
(`dance-off, 61 hits`, `jump=110 duck=98 nod=88`, `+$1122`, clear 0/0, end
4/4, refill 4/4, exit 0).  Counts in each: `arena before clear` 1,
`arena cleared cars=0 peds=0` 1, `arena after clear` 1, `arena at mode end`
1, `arena refilled` 1, `Invalid read` 0, `Invalid write` 0,
`PANIC`/`CoreTiming.*assert` 0, 1 `WII memguard` boot line, exit 0.  At the
beach the pool drops to the party and the mode's mission car when the menu
teleports them there (the distant city population is culled) and the beach has
no ped path nodes in range, so the counters are stable (mission=1) rather than
climbing.

**The city run: the arena is actually cleared.**  `input-script-dance-off-city.txt`
(SHA256
`0e532dac6159f5b10830448b14a7a388d5d0fb78e466f5814853a69436a4645e`) lets
the street populate for 40 s, has all four players duck together to nominate
the dance-off, all four press A, and player 1 play the chips;
`autotest.txt` = `4 160`; `dolphin-revc51-finalcity1.log`, exit 0:

```
38:48:719 WII coop: lobby armed for mode 4
38:52:920 WII coop: dance-off on
38:52:920 WII coop: arena before clear cars=9 peds=14 (traffic random=4 parked=1 mission=1 law=1, total peds=10)
38:52:923 WII coop: arena cleared cars=1 peds=1
38:52:924 WII coop: arena after clear cars=8 peds=13 (traffic random=4 parked=0 mission=1 law=1, total peds=10)
39:45:579 WII coop: dance-off, 2 hits
39:45:579 WII coop: dance-off prompts jump=133 duck=104 nod=0
39:45:579 WII coop: player 1 has won 1 mode(s)
39:45:580 WII coop: dance-off to player 1, +$1004
39:49:793 WII coop: dance-off off (over)
39:49:793 WII coop: arena at mode end cars=8 peds=14 (traffic random=4 parked=0 mission=1 law=0, total peds=10)
39:53:922 WII coop: arena refilled cars=8 peds=13 (traffic random=4 parked=0 mission=1 law=0, total peds=9)
40:27:204 WII autotest: 160 s played, quitting
40:27:205 WII game boot: exiting
40:27:312 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
40:28:036 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

The one car was the parked car (`parked` 1 -> 0, pool cars 9 -> 8) and the
one ped was an ordinary pedestrian in the ring (pool peds 14 -> 13).  The
mission car, the four players and the party's vehicles stayed.  `random` stayed
4, the ped pool rose from 13 just after the clear to 14 at mode end (the
population manager kept spawning during the round), and no counter went
negative; exit 0, 0 `Invalid read`/`Invalid write`.

**Another mode and the mode-vehicle protection.**  King of the Hill from the
menu (`input-script-koth.txt`, `autotest.txt` `4 140`,
`dolphin-revc51-finalkoth1.log`, exit 0):

```
41:19:384 WII coop: king of the hill on at -1524 -1135
41:19:385 WII coop: arena before clear cars=9 peds=18 (traffic random=4 parked=1 mission=1 law=0, total peds=11)
41:19:385 WII coop: arena cleared cars=0 peds=0
41:19:385 WII coop: arena after clear cars=9 peds=18 (traffic random=4 parked=1 mission=1 law=0, total peds=11)
41:19:387 WII coop: the party wall stands aside for the mode
41:59:405 WII coop: player 1 has won 1 mode(s)
41:59:405 WII coop: king of the hill to player 1, +$1000 (89990 ms held)
42:01:927 WII coop: king of the hill off (over)
42:01:927 WII coop: arena at mode end cars=5 peds=5 (traffic random=1 parked=0 mission=1 law=0, total peds=1)
42:01:928 WII coop: the party wall is back
42:04:827 WII coop: arena refilled cars=5 peds=5 (traffic random=1 parked=0 mission=1 law=0, total peds=1)
42:05:139 WII autotest: 140 s played, quitting
42:06:181 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

Bloodring derby from the menu (`dolphin-revc51-derbymenu1.log`, exit 0) has
four Bloodring Bangers and the party inside the 14 m ring at start and clears
none of them:

```
45:14:325 WII coop: derby on
45:14:326 WII coop: arena before clear cars=13 peds=17 (traffic random=4 parked=1 mission=5 law=0, total peds=11)
45:14:327 WII coop: arena cleared cars=0 peds=0
45:14:327 WII coop: arena after clear cars=13 peds=17 (traffic random=4 parked=1 mission=5 law=0, total peds=11)
45:17:143 WII coop: derby round 1
45:26:290 WII coop: derby off (forfeit)
45:26:290 WII coop: arena at mode end cars=8 peds=4 (traffic random=4 parked=0 mission=5 law=0, total peds=0)
45:29:731 WII coop: arena refilled cars=8 peds=4 (traffic random=4 parked=0 mission=5 law=0, total peds=0)
46:25:384 WII autotest: 140 s played, quitting
46:26:617 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

**Release identity at REVC-51.**  Built from code commit
`044a91cea2474be389ee7d7650f6bd866c164a00` with `REVC_WII_MEMSET_GUARD`
OFF (`REVC_WII_MEMSET_GUARD:BOOL=OFF` in the release cache), 0 `__wrap_`
symbols, no "WII memguard" string.  Gate output
(`revc44-release-gate.py build-wii-release/src/reVC.elf build-wii-release`):

```
file build-wii-release/src/reVC.elf bytes 37376428
raw sha256 d3ca4e20b4e3189674541658a6f12347aa141494093c0fdc46a5f1f809af6ecf
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4669692 memsz=4669692 flags=5
PT_LOAD[2] off=4685824 vaddr=0x80478000 filesz=760336 memsz=760336 flags=6
PT_LOAD[3] off=6672 vaddr=0x80531a10 filesz=0 memsz=3947680 flags=6
loadable bytes 5430028
raw loadable sha256 58292e94b12d473664796e18a524ef3f31813f922b862aeb594067bf6aa78292
stamp 'Dec 24 2026 15:34:27 UTC' git sha '044a91cea2474be389ee7d7650f6bd866c164a00'
normalizing stamp: 1 occurrence(s) of 'Dec 24 2026 15:34:27 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '044a91cea2474be389ee7d7650f6bd866c164a00' -> NUL bytes
normalized loadable sha256 e166d9e3636f69b1d79d55f4a07c75ce71c6f5116a00c48ca26019884a0dc677
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

Converted DOL `build-wii-release/src/reVC.dol`: 5,430,288 bytes, MD5
`3525F98B34C3A04BAB8C040BC230F72F`, SHA256
`6F37C459AE93AD59387C83980BCF027CA013942536A3E4A591EB8CE8FAD7B195`.

### The garage sees the whole party (REVC-52)

The Pay'n'Spray and the bomb shop already picked whichever of the party's cars
was inside (`CGarage::CarToWorkOn`, commit `6df35296`), but the rest of the
garage still asked player 1.  With partner 2's car inside the Ocean Beach
Pay'n'Spray and player 1 on foot outside, `CGarage::IsPlayerOutsideGarage()`
returned true the moment the door opened, so `GS_OPENEDCONTAINSCAR` went back
to `GS_OPENED` and restarted the respray again and again; the controls frozen
were player 1's, not the driver's; and `CGarage::CenterCarInGarage` excepted
player 1's car and ped instead of the car being worked on.

**The rule and its host test.**  `src/core/GarageParty.h` has
`GaragePlayerPlace` (line 24), `GaragePlayerOutside` (line 34),
`GaragePlayerInside` (line 40), `GaragePartyOutside` (line 49) and
`GaragePartyInside` (line 61).  A player in a vehicle counts as their vehicle;
the party is outside only when every present player is outside, and inside
only when at least one is present and every one is inside.
`src/control/Garages.cpp` uses it in `PartyGaragePlaces` (line 71),
`IsPlayerOutsideGarage` (line 1438) and `IsPlayerEntirelyInsideGarage` (line
2735).  `CenterCarInGarage` (line 2363) now excepts `pVehicle` and
`PedInCarToWorkOn()` through `GarageCentreException` (GarageParty.h:77-82).
Respray and the bomb shop freeze the driver's pad
(`CPad::GetPad(GarageFrozenPadSlot(driverSlot))`, GarageParty.h:88-96, lines
491 and 680) and release `PLAYERCONTROL_GARAGE` on every player (lines 552 and
762).  The REVC-54 sweep added host-test coverage for the centre and pad rules
(see below).

The new test `tests/wii_garage_party_test.cpp` was first compiled against the
stock single-player rule in the helper (it only asked `places[0]`):

```
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_garage_party_test.cpp -o garage_party_test
./garage_party_test
garage party tests: 4 failure(s)
exit=1
```

The four failures are the partner-inside cases (player 1 outside and partner's
car inside; partner on foot inside; four players with one inside; and
`GaragePartyInside` with one player outside).  With the party rule:

```
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_garage_party_test.cpp -o garage_party_test
./garage_party_test
garage party tests: all passed
exit=0
```

All nine host tests (`wii_rc_result_test`, `wii_pitch_spot_test`,
`wii_memguard_test`, `wii_venue_search_test`, `wii_run_target_test`,
`wii_shift_chase_test`, `wii_dance_prompt_test`, `wii_arena_clear_test`,
`wii_garage_party_test`) built with `g++ -std=c++17 -Wall -Wextra` (with
`-I src/wii-port` for the memguard test) and exited 0.  The printing ones
printed `shift chase tests: all passed`, `dance prompt tests: all passed`,
`arena clear tests: all passed`, `garage party tests: all passed`.

**The hidden Dolphin route.**  `input-script-coop-garage.txt` has partner 2
press the enter button to take the car at the spawn point at 12 s, add $2,000
to the party's wallet at 20 s, put player 1 on foot outside the Ocean Beach
Pay'n'Spray (`idx=4`, box `-7.6..2.6, -1261.2..-1253.7, 9.3..14.4`) at 25 s and
warp partner 2's car inside it at 28 s.  The `warp` and `money` steps are the
REVC-52 additions to `src/wii-port/WiiPad.cpp` (parser lines 2941-2948, step
kinds at 3023-3045, `ApplyWarp` at 3095, dispatch at 3201-3238; the REVC-54
`down`/`arrest` forms live in the same spots).
`autotest.txt` was `2 55`.  The SD files were patched in place with
`revc52-work/sdput.py`, and the originals were restored and verified afterwards:
`input-script.txt` 1088 bytes SHA256
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
`autotest.txt` 5 bytes `4 400` SHA256
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.

Runs used the same hidden, muted private profile as REVC-45..51
(`dolphin-profile-revc27`, `DSP.Backend=No Audio Output`, `Muted=True`,
`Volume=0`, `ConfirmStop=False`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`):

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc52-run.ps1 -Name before-garage -MaxSeconds 180
name=before-garage killed=False exitCode=0 elapsed=58s
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc52-run.ps1 -Name after-garage1 -MaxSeconds 180
name=after-garage1 killed=False exitCode=0 elapsed=75.3s
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc52-run.ps1 -Name after-garage2 -MaxSeconds 180
name=after-garage2 killed=False exitCode=0 elapsed=45.2s
```

**Before the fix** (`dolphin-revc52-before-garage.log`, built from `b3e0ebcf`
plus the REVC-52 logging and warp/money harness, before the garage party rule
was applied; banner
`dol b3e0ebcf576319bd3c0eea744856927dbe335e8e-dirty   built Dec 24 2026 16:43:07 UTC`,
`WII memguard: live (memset, _sbrk_r, _malloc_r wrapped)`):

```
44:18:333 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 2 player(s), 55 s of free roam, then quit
44:30:567 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 (player 2) at t=12008
44:36:907 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 1 money +2000 = 2000 at t=20000
44:41:122 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 2 (player 1) warp to -2.5 -1238.0 at t=25005
44:41:123 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 3 (player 2) warp to -2.5 -1245.0 at t=25005
44:43:536 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 4 (player 2) warp to -2.5 -1257.4 at t=28008
44:43:541 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray on player 2's car
44:43:542 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray froze player 1's controls
44:46:999 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: garage released controls
44:49:068 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray on player 2's car
44:49:068 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray froze player 1's controls
44:52:352 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: garage released controls
44:54:506 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray on player 2's car
44:54:506 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray froze player 1's controls
44:57:801 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: garage released controls
44:59:891 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 55 s played, quitting
44:59:891 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII game boot: exiting
44:59:919 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
45:00:721 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

Counts in that log: `respray on player 2` 3, `respray froze player 1` 3,
`respray froze player 2` 0, `garage released controls` 3, `Invalid read` 0,
`Invalid write` 0, `PANIC` 0, `CoreTiming.*assert` 0, exit 0.

**After the fix** (`dolphin-revc52-after-garage1.log` and
`dolphin-revc52-after-garage2.log`, built from code commit `89870b1d`; banner
`dol 89870b1d52a77b5502b27c422c11f0ee56f2118b   built Dec 24 2026 16:59:22 UTC`,
`WII memguard: live (memset, _sbrk_r, _malloc_r wrapped)`).  Both logs have
the same lines and counts; run 1:

```
00:30:186 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 2 player(s), 55 s of free roam, then quit
00:47:745 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 (player 2) at t=12008
00:54:926 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 1 money +2000 = 2000 at t=20000
00:58:942 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 2 (player 1) warp to -2.5 -1238.0 at t=25005
00:58:943 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 3 (player 2) warp to -2.5 -1245.0 at t=25005
01:01:672 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 4 (player 2) warp to -2.5 -1257.4 at t=28008
01:01:676 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray on player 2's car
01:01:677 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray froze player 2's controls
01:05:331 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: garage released controls
01:17:975 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 55 s played, quitting
01:17:975 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII game boot: exiting
01:18:054 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
01:19:106 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

Counts in both after logs: `respray on player 2` 1, `respray froze player 1`
0, `respray froze player 2` 1, `garage released controls` 1, `Invalid read` 0,
`Invalid write` 0, `PANIC` 0, `CoreTiming.*assert` 0, exit 0.  Run 2 has the
same lines at timestamps
`01:53:660 respray on player 2's car`, `01:53:660 respray froze player 2's
controls`, `01:56:121 garage released controls`, `02:05:953 autotest: 55 s
played, quitting`, `02:05:974 ES: Close`, `02:06:498 Shutdown complete`.

**Release identity at REVC-52.**  Built from code commit
`89870b1d52a77b5502b27c422c11f0ee56f2118b` with `REVC_WII_MEMSET_GUARD` OFF
(`REVC_WII_MEMSET_GUARD:BOOL=OFF` in `build-wii-release/CMakeCache.txt`), 0
`__wrap_` symbols, no "WII memguard" string.  Build command:

```
cmake --build build-wii-release -j4
```

Gate output (`python revc44-release-gate.py build-wii-release/src/reVC.elf build-wii-release`):

```
file build-wii-release/src/reVC.elf bytes 37390900
raw sha256 233963de3256338d22f60f9d3ddb148ace343298b69b3abbffee58e6435989e1
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4671340 memsz=4671340 flags=5
PT_LOAD[2] off=4687488 vaddr=0x80478680 filesz=760592 memsz=760592 flags=6
PT_LOAD[3] off=8592 vaddr=0x80532190 filesz=0 memsz=3948192 flags=6
loadable bytes 5431932
raw loadable sha256 47842e5bb1cec194d01528ca83993e8006659f1a3d9f539d8a3cb2e246f66a88
stamp 'Dec 24 2026 17:03:16 UTC' git sha '89870b1d52a77b5502b27c422c11f0ee56f2118b'
normalizing stamp: 1 occurrence(s) of 'Dec 24 2026 17:03:16 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '89870b1d52a77b5502b27c422c11f0ee56f2118b' -> NUL bytes
normalized loadable sha256 51e7d2f01675c5e7b140f79470aac052eeec65343a35f299e793fe9d99cfd14c
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

Converted DOL `build-wii-release/src/reVC.dol`: 5,432,208 bytes, MD5
`3F1D9B726EF66E4EFB8A298D5D9B9463`, SHA256
`EEF8A379D8B535DD48E672C38E9B8D58F8438980562A98B7FAA89F2D931AAB63`.

### The party's own pads in car entry and combat (REVC-53)

The REVC-52 `IsPlayer()` audit left six player-1 pad reads in the party's
car-entry and combat callbacks: `PedAnimDoorOpenCB` (the seated player's
controls-disabled test), `PedAnimGetInCB` (the quick jump-in
accelerate/brake test), `KillCharOnFootArmed` and `KillCharOnFootMelee` (the
target player's controls-disabled test), and `PedFight.cpp` (the colliding
player's controls-disabled test).  It also listed minor player-1 reads in the
same callbacks.  Partner 2 was ignored while holding accelerate/brake on their
own pad, and player 1's pad could trigger partner 2's quick jump-in.

**The rule and its host test.**  `src/core/PartyPad.h` has
`PartyPadSlot` (line 23: slot 0 -> pad 0, slots 1..3 ->
`PAD_COOP..PAD_COOP3` (2..4), non-player -1), mirroring
`GetPadIndexFromPlayer` in `src/peds/PlayerPed.cpp` lines 68-79.
`PedAI.cpp` line 44 statically asserts `PAD_COOP == 2`.  The pure decisions are
`PartyDoorOpenAborts` (line 36), `PartyQuickJumpIn` (line 45),
`PartyTargetControlsDisabled` (line 58), `PartyLeaveCarCanExit` (line 66),
`PartyEnterCarCanRestore` (line 74), `PartyPlayerInfoSlot` (line 83) and
`PartyFirstPlayerSlot` (line 95).

The code seams are in `PedAI.cpp`: `PedAnimDoorOpenCB` lines 2628-2633 now
reads `GetPadFromPlayer((CPlayerPed*)pedInSeat)` through
`PartyDoorOpenAborts`; `PedAnimGetInCB` lines 2907-2913 reads
`GetPadFromPlayer((CPlayerPed*)ped)` through `PartyQuickJumpIn` and logs
`WII coop: quick jump-in player=%d` at line 2913;
`KillCharOnFootArmed` line 6501 and `KillCharOnFootMelee` line 6817 use the
objective player's own pad; `PedFight.cpp` line 3493 does the same for
`collideWith`.  The minor sites fixed are the leader's own speed
(`PedAI.cpp` 1132), the entering player's controls (`PedAI.cpp` 1296), the
leaving player's own accelerate (`PedAI.cpp` 1883-1885), the mission
passenger's driver pad (`PedAI.cpp` 368-374), the cop bike-drag flag for any
player (`PedAI.cpp` 2481), bus fare for any player in the bus (`PedAI.cpp`
2018-2027, `Ped.cpp` 4386-4398), `AnyPlayerWantsCar` for the NPC steal check
(`PedAI.cpp` 51, 5126, 5230), the per-player bump timer (`Ped.cpp` 2214-2239),
this player's own walk-around speed (`Ped.cpp` 3586-3590), and the
sunbather/hooker player detection (`Ped.cpp` 53, 78, 8893, 8966, 9059).
Shared wallet/hooker `PlayerInFocus` reads, law/wanted reads and the non-player
pad-0 fallbacks were kept as player 1 by design.

The new test was first run against the stock single-player mapping in
`PartyPadSlot` (always 0):

```
g++ -std=c++17 -Wall -Wextra -I <stock PartyPad.h> -I src/core tests/wii_party_pad_test.cpp -o party_pad_stock_test
./party_pad_stock_test
FAIL: pad slot of player 2 is PAD_COOP (2)
FAIL: pad slot of player 3 is PAD_COOP2 (3)
FAIL: pad slot of player 4 is PAD_COOP3 (4)
FAIL: no pad slot for non-player -1
FAIL: no pad slot for slot 4
FAIL: door open: partner 4 disabled in the seat aborts
FAIL: quick jump-in: partner 2 accelerate on own pad triggers
FAIL: quick jump-in: partner 3 brake on own pad triggers
FAIL: quick jump-in: player 1 accelerate does not trigger partner 2
FAIL: target controls-disabled: partner 4 disabled is seen
FAIL: target controls-disabled: player 1 disabled does not affect partner 2
FAIL: leave car: partner 2 holding accelerate waits
FAIL: enter car restore: partner 4 disabled waits
party pad tests: 13 failure(s)
exit=1
```

With the fix:

```
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_party_pad_test.cpp -o party_pad_test
./party_pad_test
party pad tests: all passed
exit=0
```

All ten host tests (`wii_rc_result_test`, `wii_pitch_spot_test`,
`wii_memguard_test`, `wii_venue_search_test`, `wii_run_target_test`,
`wii_shift_chase_test`, `wii_dance_prompt_test`, `wii_arena_clear_test`,
`wii_garage_party_test`, `wii_party_pad_test`) built with
`g++ -std=c++17 -Wall -Wextra` (with `-I src/wii-port` for the memguard test)
and exited 0.

**The hidden Dolphin route.**  The spawn car is at `81.3,-871.8` facing
`-0.84,0.54`, so its left-front (driver) door is on the `-x/-y` side.  The
scripts `input-script-coop-quickjump.txt` (partner 2 holds Cross/accelerate)
and `input-script-coop-quickjump-player1.txt` (player 1 holds Cross) first
`warp` partner 2 to `79.9,-873.9`, then press Triangle (`y`) on partner 2 at
12 s while holding accelerate (`a`) from 11.8 s for 12 s.  `autotest.txt` was
`2 30`.  The SD files were patched in place with `revc52-work/sdput.py`, and
restored afterwards and verified: `input-script.txt` 1088 bytes SHA256
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
`autotest.txt` 5 bytes `4 400` SHA256
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
The brake token (`l` = `RightShoulder1`) could not be held while entering in a
live run because on foot it is the aim button and blocks entry; the host test
covers both the accelerate and brake branches of `PartyQuickJumpIn`.

Before the fix, the debug ELF had the new log line but the stock `Pads[0]`
condition.  The four runs used the hidden, muted private profile
(`dolphin-profile-revc27`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`):

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc53-run.ps1 -Name before-jump-p2accel -MaxSeconds 180 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/revc53-work/reVC-before.elf
name=before-jump-p2accel killed=False exitCode=0 elapsed=27.7s 
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc53-before-jump-p2accel.log bytes=884030
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc53-run.ps1 -Name before-jump-p1accel -MaxSeconds 180 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/revc53-work/reVC-before.elf
name=before-jump-p1accel killed=False exitCode=0 elapsed=40.7s 
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc53-before-jump-p1accel.log bytes=839540
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc53-run.ps1 -Name after-jump-p2accel -MaxSeconds 180
name=after-jump-p2accel killed=False exitCode=0 elapsed=41s 
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc53-after-jump-p2accel.log bytes=890812
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc53-run.ps1 -Name after-jump-p1accel -MaxSeconds 180
name=after-jump-p1accel killed=False exitCode=0 elapsed=27.3s 
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc53-after-jump-p1accel.log bytes=831221
```

**Before the fix, partner 2's accelerate is ignored**
(`dolphin-revc53-before-jump-p2accel.log`, banner
`dol e63c1810db4cdb4dcbdbf58c87ac0c468bd774bb-dirty   built Dec 24 2026 17:47:24 UTC`):

```
47:49:219 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: dol e63c1810db4cdb4dcbdbf58c87ac0c468bd774bb-dirty   built Dec 24 2026 17:47:24 UTC
47:49:652 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 2 player(s), 30 s of free roam, then quit
47:54:207 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
47:54:207 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=80,-866 veh=0
47:56:434 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 (player 2) warp to 79.9 -873.9 at t=9005
47:57:037 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
47:57:037 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=80,-874 veh=0
47:58:108 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 2 (player 2) at t=11808
47:58:219 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 1 (player 2) at t=12008
47:59:855 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
47:59:855 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=79,-871 veh=1
48:03:010 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
48:03:010 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=62,-832 veh=1
48:06:130 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 30 s played, quitting
48:06:130 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII game boot: exiting
48:06:152 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
48:06:760 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

**Before the fix, player 1's accelerate triggers partner 2's quick jump-in**
(`dolphin-revc53-before-jump-p1accel.log`):

```
48:30:650 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: dol e63c1810db4cdb4dcbdbf58c87ac0c468bd774bb-dirty   built Dec 24 2026 17:47:24 UTC
48:31:243 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 2 player(s), 30 s of free roam, then quit
48:37:852 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
48:37:852 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=80,-866 veh=0
48:41:511 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 (player 2) warp to 79.9 -873.9 at t=9005
48:42:388 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
48:42:388 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=80,-874 veh=0
48:44:067 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 1 (player 1) at t=11808
48:44:255 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 2 (player 2) at t=12008
48:45:944 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: quick jump-in player=2
48:46:860 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
48:46:860 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=81,-872 veh=1
48:51:861 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
48:51:861 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=81,-872 veh=1
48:55:873 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 30 s played, quitting
48:55:873 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII game boot: exiting
48:55:905 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
48:56:745 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

**After the fix, partner 2's own accelerate triggers the quick jump-in**
(`dolphin-revc53-after-jump-p2accel.log`, banner
`dol 7e6a45c6fb1addcf0097824eb3261e6662a61b45   built Dec 24 2026 17:57:10 UTC`):

```
58:17:996 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: dol 7e6a45c6fb1addcf0097824eb3261e6662a61b45   built Dec 24 2026 17:57:10 UTC
58:18:603 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 2 player(s), 30 s of free roam, then quit
58:25:358 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
58:25:358 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=80,-866 veh=0
58:28:797 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 (player 2) warp to 79.9 -873.9 at t=9005
58:29:682 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
58:29:682 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=80,-874 veh=0
58:31:423 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 2 (player 2) at t=11808
58:31:598 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 1 (player 2) at t=12008
58:33:161 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: quick jump-in player=2
58:34:138 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
58:34:138 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=75,-868 veh=1
58:38:855 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
58:38:855 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=53,-826 veh=1
58:42:866 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 30 s played, quitting
58:42:866 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII game boot: exiting
58:42:891 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
58:43:584 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

**After the fix, player 1's accelerate does not trigger partner 2's quick
jump-in** (`dolphin-revc53-after-jump-p1accel.log`):

```
59:10:979 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: dol 7e6a45c6fb1addcf0097824eb3261e6662a61b45   built Dec 24 2026 17:57:10 UTC
59:11:377 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 2 player(s), 30 s of free roam, then quit
59:15:870 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
59:15:870 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=80,-866 veh=0
59:18:085 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 (player 2) warp to 79.9 -873.9 at t=9005
59:18:634 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
59:18:634 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=80,-874 veh=0
59:19:697 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 1 (player 1) at t=11808
59:19:821 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 2 (player 2) at t=12008
59:21:643 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
59:21:643 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=81,-872 veh=1
59:24:365 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p1 pos=80,-867 veh=0
59:24:365 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input:   p2 pos=81,-872 veh=1
59:27:134 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 30 s played, quitting
59:27:134 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII game boot: exiting
59:27:164 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
59:27:806 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

Counts across the four logs: `quick jump-in` was 0 (partner 2 accelerate) and 1
(`player=2`, player 1 accelerate) before the fix; after the fix it was 1
(`player=2`, partner 2 accelerate) and 0 (player 1 accelerate).  Every log has
`Invalid read` 0, `Invalid write` 0, `PANIC` 0, `CoreTiming.*assert` 0, and
every run exited 0.

**Release identity at REVC-53.**  Built from code commit
`7e6a45c6fb1addcf0097824eb3261e6662a61b45` with `REVC_WII_MEMSET_GUARD` OFF
(`REVC_WII_MEMSET_GUARD:BOOL=OFF` in `build-wii-release/CMakeCache.txt`), 0
`__wrap_` symbols, no "WII memguard" string.  Build command:

```
cmake --build build-wii-release -j4
```

Gate output (`python revc44-release-gate.py build-wii-release/src/reVC.elf build-wii-release`):

```
file C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf bytes 37400680
raw sha256 dd78c6979bd9c9fd90117ef9dbdb54887262ab8665ae3eaeda66c404e3f23636
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4672676 memsz=4672676 flags=5
PT_LOAD[2] off=4688832 vaddr=0x80478bc0 filesz=760624 memsz=760624 flags=6
PT_LOAD[3] off=9968 vaddr=0x805326f0 filesz=0 memsz=3948192 flags=6
loadable bytes 5433300
raw loadable sha256 8e1d26f4ba991e95c747cc49b988bbf935a55d61cb98cf8b61512b8ff9b06f5d
stamp 'Dec 24 2026 17:55:22 UTC' git sha '7e6a45c6fb1addcf0097824eb3261e6662a61b45'
normalizing stamp: 1 occurrence(s) of 'Dec 24 2026 17:55:22 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '7e6a45c6fb1addcf0097824eb3261e6662a61b45' -> NUL bytes
normalized loadable sha256 f0c4f132355289ae50d0d7b9f4542a2468315506e9be0021d8c639832110ad13
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

Converted DOL `build-wii-release/src/reVC.dol`: 5,433,584 bytes, MD5
`90B222F37056455B27702101DB072934`, SHA256
`7F03E3F6C7A61247E663ACE210C3C376706698E1DBEBE43581BEE760F54BBFAC`.

### The co-op death/arrest flow and the post-REVC-53 sweep (REVC-54)

**The death/arrest audit.**  Every death and arrest path was read and recorded
in `COOP-REVIEW.md`, "REVC-54: the co-op death/arrest flow, and the
post-REVC-53 sweep": player 1 wasted/busted in free roam, in each minigame
(especially King of the Hill), in a vehicle and in a mission; partner
wasted/busted in the same cases; the engine's `CGameLogic`/`CPlayerInfo` flow;
`CCoop::SessionBlocker`, `RemovePartner`, `SomeoneCanRevive`,
`ReviveDownedPlayer`; `CCoopModes::KothLeadDown`, `ReviveKothLead`,
`UpdateKoth`; `Camera.cpp` arrest camera; `CCopPed::SetArrestPlayer`.

**Item 1 -- "the arrest path still ends the hill": stale.**  Commit
`74a21ec2` already made `CCoopModes::KothLeadDown()` true for `PED_ARRESTED`
as well as death (`CoopModes.cpp:9304-9317`, `DeathFlow.h:23-29`),
`CGameLogic::Update` holds off `ArrestPlayer()` (`GameLogic.cpp:187-196`),
`SessionBlocker` keeps the session on (`Coop.cpp:1555-1558`) and `Camera.cpp`
skips the arrest camera (`1418-1419`).  The old "Still to look at" line is now
marked settled in `COOP-REVIEW.md`, and the hidden run below exercised both
player 1 death and player 1 arrest in the hill.

**Item 3 -- arming gestures: a real issue remained, fixed.**  The 600 ms horn
hold (`kDerbyHornHoldMs`, `CoopModes.cpp:327`) and 1000 ms brake hold
(`kPitchHoldMs`, `382`) still let a press that began while driving become
valid when the car stopped at a light.  `src/core/ArmGesture.h` now provides
`ArmHoldEligible` (line 24), `ArmTapEligible` (line 37) and
`ArmGestureHoldStep` (line 52): a held press must begin while the party is
already parked and gathered and is spent until released; a tap (RC jump,
dance duck) is read only from a settled, at-rest party (`kGestureRestSpeed`,
`CoopModes.cpp:368`; `TryStartRc` 5923-5975; `TryStartDance` 6412-6468).
The ready-up card still waits for both players to press A.

**Real bugs fixed in REVC-54 (details and code seams in COOP-REVIEW.md):**

1. King of the Hill's partner revive was preempted by the generic bleed-out
   because both clocks were 4 s and `CCoop::Update` runs before
   `CCoopModes::Update`.  `death/arrest tests` and the hidden logs below show
   the difference.
2. An arrested partner was counted as somebody who could revive a teammate
   (`SomeoneCanRevive` / `DeathFlowCanReviveOther`).
3. Downed/arrested players still competed in the derby, the toy race and the
   dance-off (`DeathFlowPlayerCompetes`).
4. A partner arrested as a passenger froze the driver's car for the whole
   bleed-out (`DeathFlowReleaseArrestedPassengerCar`, released on first
   observation in `CCoop::Update` as well as in `RemovePartner`).
5. The REVC-52 host test had no coverage for the centring exception or the
   driver's pad; `GarageCentreException` / `GarageFrozenPadSlot` and new test
   assertions close that gap.

**Host tests at REVC-54.**  All twelve exit 0 with `g++ -std=c++17 -Wall
-Wextra` (`-I src/core`, plus `-I src/wii-port` for the memguard test):

```
wii_rc_result_test : exit=0 :
wii_pitch_spot_test : exit=0 :
wii_venue_search_test : exit=0 :
wii_run_target_test : exit=0 :
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_dance_prompt_test : exit=0 : dance prompt tests: all passed
wii_arena_clear_test : exit=0 : arena clear tests: all passed
wii_garage_party_test : exit=0 : garage party tests: all passed
wii_party_pad_test : exit=0 : party pad tests: all passed
wii_death_arrest_test : exit=0 : death/arrest tests: all passed
wii_arm_gesture_test : exit=0 : arm gesture tests: all passed
wii_memguard_test : exit=0
```

The new tests were written first against the old behaviour and failed:
`death/arrest tests: 5 failure(s)` (exit 1) and `arm gesture tests: 5
failure(s)` (exit 1).  The 40-row mutation audit of REVC-50..53 and REVC-54 is
in `COOP-REVIEW.md`; every reverted fix produced exit 1, and the combined
stock garage rule reproduced the documented `garage party tests: 4 failure(s)`.

**Scripted input for the death/arrest evidence.**  `src/wii-port/WiiPad.cpp`
gained two debug-only steps: `down <ms> <player>` (calls `CPed::SetDie()`
once; parser line 2946, dispatch 3217-3226) and `arrest <ms> <player>` (sets
`PED_ARRESTED` once; parser line 2948, dispatch 3227-3236).
`input-script-coop-koth-down.txt` (SHA256
`2C7720B1832840E925FE7C18BFD14B522AC7D9A34446F65891F44277E5227D4C`) is the
King of the Hill menu route plus partner 2 down at 45 s, player 1 down at
55 s, partner 2 arrested at 63 s, player 1 arrested at 73 s; `autotest.txt` was
`4 100`.  The SD originals were restored and verified afterwards:
`input-script.txt` 1088 bytes SHA256
`37F041C29074EFD60587B289A39157720307101D1909A59156598F86A8864F49`,
`autotest.txt` 5 bytes `4 400` SHA256
`BA4D818237ECEEE8CBD43D241F7A97617E1C142961627296C42816885AEE2CE1`.

**Hidden muted Dolphin commands.**  Private profile `dolphin-profile-revc27`
with `[DSP] Backend = No Audio Output`, `Muted = True`, `Volume = 0`,
`[Interface] ConfirmStop = False`, SD image
`F:/opencode_tmp/reVC-sd-39.img`; `Start-Process -WindowStyle Hidden`:

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc54-run.ps1 -Name before-koth-down -MaxSeconds 240 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/revc54-work/reVC-before.elf
name=before-koth-down killed=False exitCode=0 elapsed=70.3s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc54-before-koth-down.log bytes=1647198

powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc54-run.ps1 -Name after-koth-down -MaxSeconds 240 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
name=after-koth-down killed=False exitCode=0 elapsed=85.8s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc54-after-koth-down.log bytes=1645150
```

**Before** (`dolphin-revc54-before-koth-down.log`, REVC-53 code plus the
debug steps; banner `dol 7df4f27e1ced468eb56b74e9bea32c5754f31c2c-dirty   built
Dec 24 2026 18:41:37 UTC`):

```
42:41:619 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: king of the hill on at -1524 -1135
42:49:577 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 26 (player 2) down at t=45011
42:51:732 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 out (wasted)
42:51:734 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
42:54:969 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 27 (player 1) down at t=55004
42:57:176 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: king of the hill player 1 back
42:59:285 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 28 (player 2) arrested at t=63012
43:01:486 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 out (busted)
43:01:487 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
43:04:722 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 29 (player 1) arrested at t=73006
43:07:006 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: king of the hill player 1 back
43:16:474 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 100 s played, quitting
```

Counts: `session off` 0, `out (wasted)` 1, `out (busted)` 1,
`out (king of the hill)` 0, `player 1 back` 2, `Invalid read` 0,
`Invalid write` 0, `PANIC` 0, exit 0.

**After** (`dolphin-revc54-after-koth-down.log`, commit `f834684d`; banner
`dol f834684d6e55d444727d1f0bb36f9738a2472408   built Dec 24 2026 18:52:33
UTC`):

```
53:45:863 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: king of the hill on at -1524 -1135
53:55:222 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 26 (player 2) down at t=45013
53:58:246 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 out (king of the hill)
53:58:258 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
54:01:849 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 27 (player 1) down at t=55007
54:04:052 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: king of the hill player 1 back
54:06:064 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 28 (player 2) arrested at t=63014
54:08:108 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 out (king of the hill)
54:08:116 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
54:11:258 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 29 (player 1) arrested at t=73007
54:13:525 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: king of the hill player 1 back
54:25:176 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 100 s played, quitting
```

Counts: `session off` 0, `out (wasted)` 0, `out (busted)` 0,
`out (king of the hill)` 2, `player 1 back` 2, `Invalid read` 0,
`Invalid write` 0, `PANIC` 0, `CoreTiming.*assert` 0, exit 0.

**Gesture regression run.**  `dolphin-revc54-gesture-dance.log` (same release
ELF, `input-script-dance-off-city.txt`, `autotest.txt` `4 70`) confirmed the
settled-party tap rule still arms the dance-off:

```
57:38:522 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: dance-off on
57:38:523 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: arena before clear cars=10 peds=15 (traffic random=5 parked=1 mission=1 law=0, total peds=10)
57:38:525 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: arena cleared cars=1 peds=0
57:38:526 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: arena after clear cars=9 peds=15 (traffic random=5 parked=0 mission=1 law=0, total peds=10)
57:59:877 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 70 s played, quitting
```

`Invalid read` 0, `Invalid write` 0, `PANIC` 0, exit 0.

**Release identity at REVC-54.**  Built from code commit
`f834684d6e55d444727d1f0bb36f9738a2472408` with
`REVC_WII_MEMSET_GUARD:BOOL=OFF` (0 `__wrap_` symbols, no "WII memguard"
string), `cmake --build build-wii-release -j4`.  Gate output
(`python revc44-release-gate.py build-wii-release/src/reVC.elf
build-wii-release`):

```
file build-wii-release/src/reVC.elf bytes 37425624
raw sha256 281b30a60ed12bd941e2ee8030364c37837ff57303ab11cf813b43b6e50097d4
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4675624 memsz=4675624 flags=5
PT_LOAD[2] off=4691776 vaddr=0x80479740 filesz=760784 memsz=760784 flags=6
PT_LOAD[3] off=13072 vaddr=0x80533310 filesz=0 memsz=3948224 flags=6
loadable bytes 5436408
raw loadable sha256 27fc5466c2228a6b70db81df305f388568c4cc7224bb62297aacdd695a9d6759
stamp 'Dec 24 2026 18:52:33 UTC' git sha 'f834684d6e55d444727d1f0bb36f9738a2472408'
normalizing stamp: 1 occurrence(s) of 'Dec 24 2026 18:52:33 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of 'f834684d6e55d444727d1f0bb36f9738a2472408' -> NUL bytes
normalized loadable sha256 cb703e3293d8c6f0183c566ee9478c3b2ae1bdcfa3a78dc061559a234014ccd1
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

Converted DOL `build-wii-release/src/reVC.dol`: 5,436,688 bytes, MD5
`0B169966FCB6726D4984588D3DFDF3D7`, SHA256
`CC9829F8E712B6229CB5B64114150F4BBFD1385BB85166D98CED0C247DCC9545`.

### Ped type relationships and the everybody-attacks check (REVC-55)

**The data.**  `DATA/PED.DAT` was extracted read-only from the SD image
`F:/opencode_tmp/reVC-sd-39.img` (`/APPS/REVC/DATA/PED.DAT`, 2,066 bytes,
cluster 291832) and is byte-identical to the host copy
`C:/Users/sherv/Desktop/Projects/reVC-Wii/dist/apps/reVC/data/ped.dat` and to
the published PC file: SHA256
`b11b8fe3f062b6cf317b9e08fd8ff3978f08f45e92e7720e897dbeec34167f25`.  It
contains all four player lines (`PLAYER1..PLAYER4`, flags `0x1`, `0x2`,
`0x4`, `0x8`); CIVMALE and CIVFEMALE have `Threat GUN EXPLOSION DEADPEDS`
and `Avoid PLAYER1 PLAYER2 PLAYER3 PLAYER4 CIVMALE CIVFEMALE COP GANG1..9
CRIMINAL SPECIAL`; COP has `Threat GUN EXPLOSION DEADPEDS`, `Avoid CIVMALE
CIVFEMALE COP`; GANG1..9 have `Threat GUN <other gangs> EXPLOSION`; no
`Threat` line names a player.  The parser was compiled on the host against
that file and the Dolphin run printed the same table.

**The code path.**  `CPedType::Initialise` (`src/peds/PedType.cpp:25-74`)
seeds 23 records with `m_flag = PED_FLAG_PLAYER1`, `m_threats = m_avoid = 0`
and calls `CPedType::LoadPedData` (`PedType.cpp:118-198`), which parses
`Threat`/`Avoid` lines into the last type line via `FindPedType`/`FindPedFlag`
(`PedType.cpp:201-257`).  Consumers:

- `CPed::CPed` caches `m_fearFlags = CPedType::GetThreats(m_nPedType)`
  (`src/peds/Ped.cpp:371`); `CPed::ScanForThreats` (`Ped.cpp:892-1049`) tests
  that against `CPedType::GetFlag` of the shooter/nearby ped/driver (lines 912,
  917, 948, 1018, 1042); `CPed::Avoid` (`Ped.cpp:6317`, test 6332) tests
  `GetAvoid(m_nPedType) & GetFlag(nearestPed->m_nPedType)`.
- `CPed::RegisterThreatWithGangPeds` (`src/peds/PedAI.cpp:5465-5495`, line
  5489) ORs `GetFlag(attackerPed->m_nPedType)` into nearby same-gang peds'
  `m_fearFlags`; a partner is `PED_FLAG_PLAYER2..4`.
- `CPed::IsPlayer()` (`Ped.cpp:7808-7818`) is true for `PEDTYPE_PLAYER1..4`.
  `ReactToAttack`/`ReactToPointGun` (`PedAI.cpp:2267`/`2179`) use it; the 159
  `IsPlayer()` sites were audited in REVC-52.
- Cops still read `FindPlayerPed()`/`FindPlayerVehicle()`/player 1's
  `m_pWanted` (`src/peds/CopPed.cpp:315`, `597`): the anchor rule in
  `COUCH-COOP-DESIGN.md`, not a pedtype gap.
- `CCoop::SpawnPartner` (`src/core/Coop.cpp:1265`, type at 1415) sets
  `partner->m_nPedType = PEDTYPE_PLAYER2 + (player - 1)`; `CPlayerPed::CPlayerPed`
  (`src/peds/PlayerPed.cpp:94`) had constructed the ped as `PEDTYPE_PLAYER1`.

**Defects fixed.**  (1) `EverybodyAttacksPlayerCheat` (`src/core/Pad.cpp:514`)
added only `PED_FLAG_PLAYER1`, so peds attacked player 1 and never the
partners.  It now uses `PedTypeEverybodyAttacksMask()` (`src/core/PedTypeMask.h`,
value `0x0000000f`); `MayhemCheat` uses `PedTypeAllPlayerFlags()`.  (2)
`src/core/PedTypeMask.h` (`PedTypeMissingPlayerFlags`, `PedTypeWidenPlayerMask`)
plus `CPedType::Initialise` (`PedType.cpp:47-71`) fills in any partner missing
from PED.DAT (own flag, player 1's speed values, and PLAYER1-naming masks
widened to the missing players).  On the shipped data `missing players=0x00000000`,
so nothing is changed.  (3) `CCoop::SpawnPartner` refreshes
`partner->m_fearFlags = CPedType::GetThreats(partner->m_nPedType)` at
`Coop.cpp:1420` because the constructor had cached PLAYER1's mask.  (4)
`CPedType::LogPlayerRelationships` (`PedType.cpp:77-105`) logs the live
player/relationship table; the hidden-check step `attacks <ms>`
(`src/wii-port/WiiPad.cpp`, enum 2412, parser 2913/2951/3050, dispatch 3244)
calls the cheat once.

**Host tests at REVC-55.**  `tests/wii_pedtype_test.cpp` was written first and
failed against the pre-fix stub with `pedtype tests: 12 failure(s)` (exit 1);
with the real header it prints `pedtype tests: all passed` (exit 0).  All 13
host tests pass with `g++ -std=c++17 -Wall -Wextra` (`-I src/core`, plus
`-I src/wii-port` for `wii_memguard_test`): `wii_rc_result_test`,
`wii_pitch_spot_test`, `wii_memguard_test`, `wii_venue_search_test`,
`wii_run_target_test`, `wii_shift_chase_test`, `wii_dance_prompt_test`,
`wii_arena_clear_test`, `wii_garage_party_test`, `wii_party_pad_test`,
`wii_death_arrest_test`, `wii_arm_gesture_test`, `wii_pedtype_test`.

**Hidden muted Dolphin commands.**  Private profile `dolphin-profile-revc27`
with `[DSP] Backend = No Audio Output`, `Muted = True`, `Volume = 0`,
`[Interface] ConfirmStop = False`; SD image `F:/opencode_tmp/reVC-sd-39.img`;
`Start-Process -WindowStyle Hidden`.  The SD `input-script.txt` was the
1,088-byte script with `attacks 12000` (comments padded to the original size)
and `autotest.txt` was `4 030`; both were restored and verified afterwards
(`input-script.txt` SHA256
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
`autotest.txt` SHA256
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`).

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc55-run.ps1 -Name before-attacks -MaxSeconds 150 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/revc55-work/reVC-before.elf
name=before-attacks killed=False exitCode=0 elapsed=56s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc55-before-attacks.log bytes=848030

powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc55-run.ps1 -Name after-attacks -MaxSeconds 150 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
name=after-attacks killed=False exitCode=0 elapsed=28.6s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc55-after-attacks.log bytes=830037
```

**Before** (`dolphin-revc55-before-attacks.log`, HEAD `30c1bdeb` with only the
pedtype log and `attacks` step; banner `dol
30c1bdebb75a5ad8aca7b734407d1e1e6c5317e0-dirty   built Dec 24 2026 19:44:36
UTC`):

```
48:53:010 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype PLAYER1 flag=0x00000001 threats=0x00000000 avoid=0x00000000
48:53:010 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype PLAYER2 flag=0x00000002 threats=0x00000000 avoid=0x00000000
48:53:010 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype PLAYER3 flag=0x00000004 threats=0x00000000 avoid=0x00000000
48:53:010 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype PLAYER4 flag=0x00000008 threats=0x00000000 avoid=0x00000000
48:53:010 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype CIVMALE flag=0x00000010 threats=0x02900000 avoid=0x000cffff
48:53:010 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype CIVFEMALE flag=0x00000020 threats=0x02900000 avoid=0x000cffff
48:53:010 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype COP flag=0x00000040 threats=0x02900000 avoid=0x00000070
48:53:010 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype GANG1 flag=0x00000080 threats=0x0090ff00 avoid=0x00000080
48:53:011 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype missing players=0x00000000
49:04:703 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype everybody attacks players=0x00000001 PLAYER2=0 PLAYER3=0 PLAYER4=0 CIVMALE threats=0x02900001
49:04:703 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 attacks at t=12008
```

**After** (`dolphin-revc55-after-attacks.log`, code commit `26a535f3`; banner
`dol 26a535f3024177e3da3026c607e29a35de07efb3   built Dec 24 2026 19:55:07
UTC`):

```
56:17:181 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype PLAYER1 flag=0x00000001 threats=0x00000000 avoid=0x00000000
56:17:182 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype PLAYER2 flag=0x00000002 threats=0x00000000 avoid=0x00000000
56:17:182 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype PLAYER3 flag=0x00000004 threats=0x00000000 avoid=0x00000000
56:17:182 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype PLAYER4 flag=0x00000008 threats=0x00000000 avoid=0x00000000
56:17:182 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype CIVMALE flag=0x00000010 threats=0x02900000 avoid=0x000cffff
56:17:182 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype CIVFEMALE flag=0x00000020 threats=0x02900000 avoid=0x000cffff
56:17:182 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype COP flag=0x00000040 threats=0x02900000 avoid=0x00000070
56:17:182 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype GANG1 flag=0x00000080 threats=0x0090ff00 avoid=0x00000080
56:17:182 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype missing players=0x00000000
56:18:385 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: partner 2 joined
56:19:019 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype CIVMALE flag=0x00000010 threats=0x0290000f avoid=0x000cffff
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype CIVFEMALE flag=0x00000020 threats=0x0290000f avoid=0x000cffff
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype COP flag=0x00000040 threats=0x0290000f avoid=0x00000070
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype GANG1 flag=0x00000080 threats=0x0090ff0f avoid=0x00000080
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype everybody attacks players=0x0000000f PLAYER2=1 PLAYER3=1 PLAYER4=1 CIVMALE threats=0x0290000f
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 attacks at t=12008
56:31:690 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 30 s played, quitting
```

Counts: both logs have `Invalid read` 0, `Invalid write` 0, `PANIC` 0,
`CoreTiming.*assert` 0 and exit 0.  The data table is identical before and
after (missing=0, PLAYER2..4 flags `0x2/0x4/0x8`, CIVMALE/CIVFEMALE Avoid
`0x000cffff` naming all four players); the cheat now puts all four player bits
into every ped type's Threat mask instead of only PLAYER1.  The full audit is
in `COOP-REVIEW.md`, section "REVC-55: ped type relationships for PLAYER2-4".

**Release identity at REVC-55.**  Built from code commit
`26a535f3024177e3da3026c607e29a35de07efb3` with `REVC_WII_MEMSET_GUARD:BOOL=OFF`
(0 `__wrap_` symbols, no "WII memguard" string):

```
file build-wii-release/src/reVC.elf bytes 37433452
raw sha256 b6af0c7f6ef228e8370c2b6afcd3b96c5ab7bc093d634f660f7507054d3eccea
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4676596 memsz=4676596 flags=5
PT_LOAD[2] off=4692736 vaddr=0x80479b00 filesz=761296 memsz=761296 flags=6
PT_LOAD[3] off=14544 vaddr=0x805338d0 filesz=0 memsz=3948224 flags=6
loadable bytes 5437892
raw loadable sha256 9efc6620670ecc8201b0405589c0e8c0e702731c14f3fea4d20a077a0520da46
stamp 'Dec 24 2026 19:55:07 UTC' git sha '26a535f3024177e3da3026c607e29a35de07efb3'
normalized loadable sha256 ce9a272970681625b0f60725ee15cb2adcc8fec182ca903fbfc25d8ade97922e
__wrap_ symbols: 0
contains "WII memguard": False
```

Converted DOL `build-wii-release/src/reVC.dol`: 5,438,160 bytes, MD5
`4F4D396F0E2F81106C30EE037F754EC7`, SHA256
`FF9F650C3EC1989BFD959036C019978D0A0D4E38F609D3BE7C1E7485DC05CF6A`.

### Party-wide cheats and the REVC-56 source audit

**What was added for the hidden check.**  `src/wii-port/WiiPad.cpp` gained two
debug-only input-script steps: `hurt <start_ms> <player> <amount>` (enum line
2417, parser 2964, step setup 3073, dispatch 3285), which lowers that player's
health (never below 1) and armour and reports the result; and
`cheat <start_ms> health|armour` (enum 2417, parser 2966, step setup 3077-3086,
dispatch 3299), which calls `HealthCheat` or `ArmourCheat` once.

`input-script-coop-cheats.txt` (1,088 bytes, SHA256
`c7373d77c7ae53b5f0a0a94323d1aa86838d3aa3b598dede3d6d5a89c084f5aa`)
hurts players 1 and 2 by 40 at 12 s, then runs the health cheat at 14 s and the
armour cheat at 18 s.  `autotest.txt` was `4 030`.  Both SD files were
restored afterwards and verified: `input-script.txt` 1,088 bytes SHA256
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
`autotest.txt` 5 bytes `4 400` SHA256
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.

The runner used the private profile `dolphin-profile-revc27` (`[DSP] Backend =
No Audio Output`, `Muted = True`, `Volume = 0`; `[Interface] ConfirmStop =
False`), SD image `F:/opencode_tmp/reVC-sd-39.img`, and `Start-Process
-WindowStyle Hidden`:

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc56-run.ps1 -Name before-cheats -MaxSeconds 150 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/revc56-work/reVC-before.elf
name=before-cheats killed=False exitCode=0 elapsed=32.8s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-before-cheats.log bytes=862290

powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc56-run.ps1 -Name after-cheats -MaxSeconds 150 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
name=after-cheats killed=False exitCode=0 elapsed=51s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-after-cheats.log bytes=859866
```

**Before** (`dolphin-revc56-before-cheats.log`, HEAD `1be2690f` plus only the
hurt/cheat steps and the cheat logs, with the pre-fix helper; banner
`dol 1be2690f6fd5de6f0d8e8f954349e76e516df6d4-dirty   built Dec 24 2026 21:02:21 UTC`,
raw ELF SHA256
`251d7561fecfe987f8758eacb429dfca7bd91c8bcba4913ca14705146a1a8648`):

```
05:30:894 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 (player 1) hurt 40 -> health=60 armour=0 at t=12010
05:30:894 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 1 (player 2) hurt 40 -> health=60 armour=0 at t=12010
05:32:039 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: health cheat healed=0x1 health=100,60,100,100
05:32:039 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 2 cheat health at t=14012
05:33:948 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: armour cheat armoured=0x1 armour=100,0,0,0
05:33:948 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 3 cheat armour at t=18016
05:37:301 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 30 s played, quitting
```

**After** (`dolphin-revc56-after-cheats.log`, code commit `3b358f7a`; banner
`dol 3b358f7ad86a814d489529af5339bf68cceee511   built Dec 24 2026 21:33:06 UTC`):

```
34:47:568 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 (player 1) hurt 40 -> health=60 armour=0 at t=12010
34:47:568 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 1 (player 2) hurt 40 -> health=60 armour=0 at t=12010
34:49:432 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: health cheat healed=0xf health=100,100,100,100
34:49:432 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 2 cheat health at t=14012
34:53:071 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: armour cheat armoured=0xf armour=100,100,100,100
34:53:071 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 3 cheat armour at t=18016
34:59:478 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 30 s played, quitting
```

Counts: both logs have `Invalid read` 0, `Invalid write` 0, `PANIC` 0,
`CoreTiming.*assert` 0, `session off` 0 and exit 0.  Before: health cheat
`healed=0x1` (player 1 only), player 2 left at 60 health / 0 armour; armour
cheat `armoured=0x1`, player 2 left at 0.  After: `healed=0xf` with everyone at
100 health and `armoured=0xf` with everyone at 100 armour (players 3 and 4 were
present in the four-player autotest too).  Before log 8,823 lines, SHA256
`021476567301b411eb92bb0b41651bc9518eb8606cce072440ccd5561e0b2c60`;
after log 8,802 lines, SHA256
`87499a9896af238311f3dcfaae1ebd7dac17332bd5f8ee8bb7cd5ee8c97c9737`.

**Host test.**  `tests/wii_party_source_test.cpp` pins the pure rules in
`src/core/PartySource.h`.  Against the pre-fix stub it exited 1 with
`party source tests: 21 failure(s)`; with the fix it prints
`party source tests: all passed` (exit 0).  All fourteen host tests pass with
`g++ -std=c++17 -Wall -Wextra` (`-I src/core`, plus `-I src/wii-port` for the
memguard test): `wii_rc_result_test`, `wii_pitch_spot_test`,
`wii_memguard_test`, `wii_venue_search_test`, `wii_run_target_test`,
`wii_shift_chase_test`, `wii_dance_prompt_test`, `wii_arena_clear_test`,
`wii_garage_party_test`, `wii_party_pad_test`, `wii_death_arrest_test`,
`wii_arm_gesture_test`, `wii_pedtype_test`, `wii_party_source_test`.

**What was fixed.**  Health/armour/kangaroo cheats now reach every present
player (and health repairs each present player's vehicle); partner
`CWorld::Players[]` profile values are copied from player 1; Hunter/Sea
Sparrow/Sparrow gun auto-aim uses the actual pilot; the bike ram bonus and
crash sound recognise partner vehicles; timed car bombs credit the driver then
the rigger and register the culprit reference; script fires keep any player in
control and tear gas affects partners; the beachball and collision bookkeeping
recognise every player; the disabled-controls vehicle clears around its real
driver and the car gear door/force gate is party-wide; an NPC boat reacts to
any player on board; and the wall-climb cheat applies to any player-driven car.
The complete 104-file enumeration and the by-design classifications are in
`COOP-REVIEW.md`, section "REVC-56: the party as the source and target of
gameplay actions".

**Release identity at REVC-56.**  Built from code commit
`3b358f7ad86a814d489529af5339bf68cceee511` with
`REVC_WII_MEMSET_GUARD:BOOL=OFF` (0 `__wrap_` symbols, no "WII memguard"
string):

```
file build-wii-release/src/reVC.elf bytes 37451488
raw sha256 ebd7deed63c1974d35ba5cbb550ca230d040de5e382633f89711780d77165af3
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4679124 memsz=4679124 flags=5
PT_LOAD[2] off=4695264 vaddr=0x8047a4e0 filesz=761872 memsz=761872 flags=6
PT_LOAD[3] off=17648 vaddr=0x805344f0 filesz=0 memsz=3948480 flags=6
loadable bytes 5440996
raw loadable sha256 4c3f80c73f316f8cfdb247d2cc1abb1b6a3c419b2e6254582e2f7f4206691e56
stamp 'Dec 24 2026 21:33:06 UTC' git sha '3b358f7ad86a814d489529af5339bf68cceee511'
normalizing stamp: 1 occurrence(s) of 'Dec 24 2026 21:33:06 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '3b358f7ad86a814d489529af5339bf68cceee511' -> NUL bytes
normalized loadable sha256 35028d0761a96af5b0e2abb5641435033285249cf09bf3963bc45ee8716a6604
__wrap_ symbols: 0
contains "WII memguard": False
```

Converted DOL `build-wii-release/src/reVC.dol`: 5,441,296 bytes, MD5
`7A75206F005B68B90B988FAC68AB4365`, SHA256
`4006352FE785E4A0597886D7BF5F8AAE8565888EB25784A625F1A1FD6C6FFC73`.

**REVC-57 sweep.**  No runtime source changed in REVC-57, so the REVC-56
hidden muted Dolphin logs above remain the runtime evidence and the REVC-56
release ELF/DOL remain current; no new Dolphin run was made.  The host test
`tests/wii_party_source_test.cpp` was strengthened from 168 lines / 51 checks
to 215 lines / 70 checks after a mutation audit of `src/core/PartySource.h`
(50 single-condition mutations: 16 escaped the old test, 0 escape the new
one).  Three REVC-56 documentation line-number claims (`Pad.cpp` `DoCheats`,
`KangarooCheat` old range, old `ProcessCollisionSectorList` line) were
corrected.  The SD image files were re-read read-only and still match the
restored REVC-56 state: `input-script.txt` 1,088 bytes SHA256
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
`autotest.txt` 5 bytes `4 400` SHA256
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
The full mutation table and sweep record are in `COOP-REVIEW.md`, section
"REVC-57: post-unit sweep over the REVC-56 party source/target rules".

## What remains

- Minigames under Dolphin: the dance-off, cops & robbers and toy race ran end
  to end in REVC-46 (dance-off with 0 hits; cops & robbers to the 300 s cap
  and one scripted delivery; toy race to its cap at STADIUM CAR PARK).  The
  smuggling run completed all three drops under fire in REVC-48.  The cop
  shift took down a suspect and paid out in REVC-49.  The dance-off completed
  a full round with 66 chip hits, a winner and a payout in REVC-50.  Still
  without a completed run: a cops & robbers match to three.
- The 4.9 s first frame itself: emulator speed at the initial load. Removing it
  would mean profiling inside the frame (streaming update vs model parsing),
  not changing the watchdog.
- Wii Remote extension detection under Dolphin: if Dolphin ever reports
  emulated extensions to libogc, the Wiimote partner path becomes testable
  again; `wpad.elf` is the reproduction to re-run.
- The exact PPC PC of the DOL wedge: it needs a working GDB stub (the stub
  blocks in `accept()` before the CPU starts, and gdb could not connect in
  this setup).
