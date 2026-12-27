# Co-op review: coop (2026-10-18)

Scope: everything the multiplayer work changed since 352ca4b4 (about 8,600 added lines).
Nothing was built or run. Five reviewers read the code, one area each, and I read the menu,
HUD and text changes myself.

**Third pass (2026-10-21, an audit of the co-op paths for cases, interactions and physics;
read from the code, nothing seen on a TV).** Four reviewers read the shared camera
(`Cam.cpp`), the minigame vehicles and props (`CoopModes.cpp`), the session and player
interactions (`Coop.cpp`) and the engine's treatment of a partner (`PedFight.cpp`,
`PedAI.cpp`, `Vehicle.cpp`, `Weapon.cpp`, `Script5.cpp`). Every finding below was re-read
and confirmed in the source before it was fixed; two claims in the audit were wrong and
were dropped (the "partner's boat takes double the damage" is backwards — it takes half;
and the "race arms itself after a save load" does not reproduce, because the clock is only
zeroed at start-up). Fixed in this pass, none of it run on a console:

- **The cop shift never opened a case.** [V] `caseActive`, `spawnPending` and
  `UpdateSpawnRequest` formed a closed cycle: the request was only run from `UpdateCase`,
  which only ran when a case was already open, and a case was only open once the suspect
  existed, which only happened when the request ran. The shift armed, and then did nothing,
  for ever — no suspect, no clock, no pay. The structure has been there since the shift was
  written (`3231e712`), so every later shift change was untested. `Update` now drives the
  request. The shift also had no re-arm timer, so forfeiting it re-armed it in the same
  frame; it has one now, like every other mode.
- **A barrel blast was player 1's blast.** [V] `CWeapon::BlowUpExplosiveThings` named
  `FindPlayerPed()` as the culprit, so with friendly fire off a partner's barrel hurt
  player 1 — the culprit and the victim were the same ped, which the rule cannot block —
  and spared the partner. The shooter is the culprit now, in the bullet path, the shotgun
  path and the chain reaction.
- **The Rhino's turret followed the wrong player.** [V] It keyed off
  `FindPlayerVehicle()`, which is the vehicle player 1 is *in*: with player 1 riding along
  in a partner's Rhino the turret was driven by player 1's pad. It is the driver's now.
- **A partner's shotgun turned the victim on player 1.** [V] `FireShotgun` said
  `ReactToAttack(FindPlayerPed())` where the instant-hit path says `shooter`.
- **A partner's boat was twice as tough as a party car.** [V] `CBoat::ProcessControl`
  keyed off `FindPlayerVehicle()` where the car uses `IsPartyVehicle`: a partner's hull
  took half the collision damage player 1's did, while a party car takes the same as
  player 1's, and the driver the engine let complain about the noise was the partner's.
- **The derby and the RC race could not end.** [V] The derby capped a round but not a
  match, and a round that ran out of time awarded nobody, so it looped for ever; the race
  capped the grid but not the racing. Both have a match cap now.
- **A partner's skin that would not stream made them late to every arrival.** [V] The
  give-up cleared the wait, which is the same value as "not waiting at all", so the next
  arrival began the whole six seconds again — and the one after that.
- **The camera framed the dead.** [V] A downed partner's body was in the centroid and in
  the separation that sets how far back the camera sits, so the view centred on a corpse
  and the two players who could still act became specks.
- **The party could spread further than the camera can show.** [V] The wall was a star
  and the camera zooms out to 40 m: two partners on opposite sides of player 1 could be
  48 m apart and one of them went off the screen. Partners are held to each other now, by
  a wider band.
- Smaller: a camera focus outlived the partner who asked for it; a revive put a partner
  back at the raw coordinate where they died, with none of the checks every other
  placement uses; a bike beside a partner cancelled the whole "take a car of your own"
  search; the HUD's down bar counted a different clock from the bleed-out; an RC racer
  who never had a toy was given a gate and a lap bar; a partner's katana could never
  decapitate; a gang-7 ped did not put its hands up at a partner's gun; a partner's mugging
  produced no money; a partner's bat had no motion trail; a partner's Rhino registered no
  explosion events; and a mode's own vehicles were handed to the traffic system when the
  mode ended — which also left the traffic counters wrong, because those cars were never
  in the traffic system to begin with.

**Fourth pass (2026-10-21, the rest of the list from the third pass).** Fixed here, none of it
run on a console:

- **The camera's wall-clip room was measured in the wrong frame.** [V] The room behind the
  camera was measured from each player and the loosest answer won, but the camera hangs off
  the middle of the party: with the party strung out along the view, the front player's
  generous answer put the camera ten metres inside a building. The room is now measured from
  the middle and each player's answer is shifted by how far along the view they stand.
- **A player above the camera aimed behind it.** [V] The reticle's level plane is the
  player's own chest; when the player is above the camera the distance to that plane is
  negative, the ray was traced backwards out of the back of the view, and the shot left the
  muzzle pointing away from the screen. The ray is now followed only as far as it goes in
  front, and the shot goes the way the reticle points.
- **A partner's ram did a fraction of player 1's.** [V] The 1.5x ram bonus was keyed on
  `FindPlayerVehicle()`, so a car rammed by a partner took a fraction of the damage one
  rammed by player 1 took. The crash voice line was keyed on it the other way round: a
  partner's car announced every shunt and player 1's did not. Both are the party's now.
- **A mode's payout was invisible.** [V] The money goes to the party's one wallet, as the
  wanted level and the arsenal do, and the result said only `P2 WINS` — which read as a
  win that paid nothing. The result says what it paid: `P2 WINS   PARTY +$500`.
- **The second Predator turned up a leg late.** [V] The index was the leg that had just
  finished, which was the slot the first Predator had already taken, so the second boat
  only ever appeared for the last drop.
- **Two RC toys could be dropped on the same square.** [V] The toy goes 2.5 m in front of
  its racer, and two racers in a knot had toys shorter apart than a toy is long: the
  collision resolver threw them apart on the first physics step and the grid never
  settled. A toy whose square is taken is put to one side of it.
- **Player 1's controller dying did not stop the game.** [V] The pause button, the HOME
  button and the Quit in the pause menu are all on that controller, so a game that carried
  on without it was a game somebody had to stop at the wall while the world kept going.
  Three seconds of silence now pauses it; the pause is the recovery, not a punishment.

Three items from the third pass turned out to be already fixed and were dropped: friendly
fire through vehicle explosions (`SparedByFriendlyFire` in `KillPedsInVehicle`, added in
`25906e4d`), the pips for a player in a vehicle (the co-op work marks over the vehicle), and
the camera's "keep the heading it already had" branch (entering the shared camera is a
transition, and a transition sets `ResetStatics`, so the branch is reached).

**Fifth pass (2026-10-21, the last of the redesign's content).** Fixed here, none of it
run on a console:

- **The modes had one venue.** [V] Every mode but the dance-off and the run started on the
  airport apron, so the party learned one place and every mode felt like the same
  afternoon. The venues are now named and different: the airport (the derby, the cop
  shift), the golf course (the Caddy), the stadium car park (the toy race), the docks
  (the hill), Ocean Beach (the dance-off, cops and robbers), the dockyard (the run).
  The airport and the beach are known spots; the others are bases the game walks out
  from in rings, taking the first square that is dry, flat and clear of the size the
  mode needs, with the airport as the fallback for anything it cannot find. The
  ready-up card names the venue before anybody has moved.
- **The camera's collision tests are not done every frame.** [V] Measuring the room
  behind the camera is up to four line-of-sight tests of forty metres, every frame --
  the most expensive thing the shared camera does. The camera eases towards the
  answer anyway, so it is measured every third frame now and held in between, and
  measured at once whenever the view moves to a new place.
- **The cop shift's whole path was read again now that it runs.** [V] The vehicle and
  ped clean-ups use the engine's own order -- `CWorld::Remove` before the delete, or
  the deleted vehicle stays in the world's lists -- and the suspect's spawn no longer
  deletes a player who is driving nearby.

**Status (2026-10-18):** everything below is fixed except the list under "Still open". All of it
compiles (`-fsyntax-only`, the Wii build's flags, all 250 game sources, no warnings); none of it has
been run on a console, and the PC build was not compiled. Item 3 turned out to be wrong and needed
no fix. A few fixes chose between two readings of the intent; the commit messages say which.

**Still open**
- 12: player 1's controller dying does not pause the game (not built). `updateFlick` and
  `NunchukLean` still read `exp.type`, on purpose (the probe could feed them zeros).
- 18: two RC toys are still placed per party member, not per jumper (a design call), and money
  from a mode still goes to player 1 whoever wins.
- 33: the shared camera's four line-of-sight tests per frame are not throttled (no way to see a
  pop without hardware).
- 28: a partner killed while driving leaves the car in `STATUS_PLAYER` (`PedFight.cpp` ~3236).
- Vehicles: the crash voice line and the 1/1.5 ram bonus still treat only player 1's car as the
  player's.
- `Ped.cpp` ~9318 (NPC jump heading under pointer controls) differs from stock on purpose; it is a
  bug fix, not co-op.
- Camera/HUD layout of the new mode headlines, countdowns and bars, and every timing constant the
  fixes introduced (wall hold 2.5 s, 5 s on foot before a new RC toy, 20-scan controller grace,
  6 s skin wait, 40 m regroup cutoff), want a look on a console.

**Second pass (2026-10-18, a UX and polish audit; read from the code, nothing seen on a TV)**
Done: notices that stay up long enough to read, "press A to join", the pause menu from joined
pads only, a note for a bare Wiimote, a join buzz, messages for being brought back / waiting for a
seat / the wall / the mission pause, per-controller camera and leave tips, the GameCube Z+R chord
masked, low battery and a "?" for a lost controller; badges with numbers, outlined reticles that
keep their colour on a target, a luminance spread in the four colours, a DOWN bar and a revive bar;
the cops & robbers bust lockout, the cop shift's streak and result, readable dance chips and a
slower beat, lane tags and cells, first-time explainers, the derby's "ramming only" announced.
Open, and not for code alone:
- Design calls left to the owner: friendly fire defaults on; every partner defaults to player 1's
  skin; co-op is reachable only from the pause menu; the smuggling run can never start
  (`FindCrewBoat(2)` needs two players in one boat and partners cannot board boats). Settled since:
  the Shared Wanted toggle did almost nothing (both settings put a partner's crime on player 1 and
  followed player 1's drops), so it is gone and the party always shares one wanted level, the one
  player 1 holds (design doc, "Smaller rules"). The menu row, its ini key and its text are removed;
  a stale `SharedWanted` line in an existing `reVC.ini` is never read.
- Minigame arming had no guard against an accident, and a glued pair could trade busts for about
  7.5 s a round. Settled since (code only, nothing run): the toy race, the dance-off and cops &
  robbers do not arm while anyone in the party is wanted; cops & robbers needs the nod held 0.6 s
  (a tap, or a press with a car in reach, starts nothing); whoever picks the case up cannot be
  busted for 2 s, beside the 2 s lockout on the busted player.
- The smuggling run, settled since the same way (code only, nothing run): it arms on player 1 at
  the wheel of a boat and the horn, and the rest of the party are given boats to drive beside the
  lead (`CCoopModes::EscortBoat`, seated by `SeatPartnerAsDriver` in `SpawnPartner`), because a boat
  has one passenger seat at most, drawn on top of the driver's, and a boat passenger has no exit.
  Unverified on a console: the seating, the regroup keeping passive escorts near a fast lead boat,
  and the hand-back at the end (`CCoop::Suspend`). Design doc, "Minigames".
- The GameCube chord's first button still fires its own action for a frame or two.
- The battery flag is the remote's own status flag and may lag; nobody has watched it.
- The explainer flags reset whenever the session pauses (a mission, a cutscene), so one returns
  afterwards.
- HUD badges can overlap other things when the party spreads out, and nothing clamps them. At
  640x448 (4:3): the top-right cluster of clock, money, health, stars and weapon is x 392-605, y
  20-105; the radar x 34-128, y 328-418; the help box x 30-234, y 26-100; subtitles x 148-612, y
  348-391. A badge stack reaches about 26 left, 12 right, 14 above and 22-31 below its anchor, and
  the HUD proper draws over it.
- Everything above that is a size, a colour, a position or a pace needs the real TV.

Tags: **[V]** the code was re-read a second time to check the claim. **[R]** one reviewer
traced it and it was not re-checked. **[S]** suspected: plausible but not closed.

## A. Crashes and states that break the game

1. **A partner deleted while driving leaves a driverless vehicle that is still a player's.** [V for the boat] **FIXED**
   (`RemovePartner` now abandons the car it was driving, as the engine's own removal does)
   `Coop.cpp:709-752` (`RemovePartner`) does a bare `delete`; `~CPed` (`Ped.cpp:382`) only nils
   `pDriver` and never sets `STATUS_ABANDONED`.
   - Boat: `Boat.cpp:186-194` runs `DoDriveByShootings` in `STATUS_PLAYER`, which casts a nil driver
     and calls `GetPlayerInfoForThisPlayerPed()` (`Boat.cpp:1417`). Crash.
   - Car: gas and steering stay at their last values, so it runs away (`Automobile.cpp:545-556`).
   - Heli or bike: `GetPadFromVehicleDriver` returns pad 0, so player 1's sticks fly it.
   - Triggers: a mission or cutscene starting, player 1 wasted or busted, the controller gone 6 s,
     a revive, a regroup with no free spot.
   - Fix: call `RemoveDriver()` and zero the controls (or `FlagToDestroyWhenNextProcessed`) before
     the delete. Guard `CBoat` `STATUS_PLAYER` on `pDriver != nil`.

2. **Voodoo hydraulics crash after a partner gets out.** [V by reading] **FIXED**
   (`SpecialColModelOwner` finds the player the car is registered to when it has no driver)
   `Automobile.cpp:268-273` `SpecialColModelOwner(nil)` falls back to player 1's special collision
   model. A partner steals a Voodoo and leaves; the car is abandoned but still flagged
   `bUsingSpecialColModel`; `HydraulicControl` (`:3504`, also `:807`, `:834`) reads `lines[i]` from
   player 1's empty model. Wrong model if player 1 has used hydraulics, null read if not.
   Fix: find the owner by scanning `Players[i].m_pVehicleEx == this`.

3. **Cops and Robbers: radar dereferences a deleted ped.** [R] **WRONG, no fix needed.** `~CPed`
   (`Ped.cpp:373`) calls `CRadar::ClearBlipForEntity(BLIP_CHAR, ...)` for the ped being deleted, so the
   case blip is already gone when `CCoop::Update` deletes the carrier. The original text follows.
   `CoopModes.cpp:1941-1953` clears the carrier's blip only if the ped still exists;
   `Radar.cpp:478-505` (`Draw3dMarkers`) has no nil check. A partner carrying the case whose pad
   drops, whose skin changes, or when a mission starts gets deleted by `CCoop::Update` before
   `DropCase` clears the blip. Fix: keep the blip id and `ClearBlip(id)`.

4. **Any Wiimote's POWER button quits the whole game.** [V] **FIXED**
   (only player 1's remote quits; anyone else's is switched off from `WiiPadScan`)
   `wii_game.cpp:599` `onWiimotePowerButton(s32)` ignores the channel and calls `HandleExit()`. A
   partner holding POWER to turn their remote off ends everyone's session, with no prompt (HOME has
   one). Fix: ignore other channels, and send player 1's through `RequestQuitPrompt()`.

5. **PC build break.** [V] **FIXED** (the constant is now outside the ifdef; not compiled on a non-Wii target here)
   `Weapon.cpp:2744` uses `kDriveByAimCone`, declared only under `#ifdef NINTENDO_WII` (`:49`). The
   preprocessor depth at that line is 0. Fix: move the constant out of the ifdef.

## B. Controller assignment and input

6. **Players follow connection order, not the controller.** [V + R] **FIXED**
   (a partner keeps their controller's slot; a controller gone for 20 scans is released; GameCube port
   bits get the same grace; new controllers take the first free slot)
   `WiiPad.cpp:1095-1129` repacks partners every scan. P2's remote dying or its Nunchuk being pulled
   moves P3's controller into P2's ped; 6 s later P4's ped is deleted with "player 4 left" while
   everyone is playing. A GameCube pad plugged in mid-game shifts every Wiimote partner down a slot.
   Player 1 is welded to channel 0. One glitched `PAD_ScanPads` frame swaps player 1 [S].
   Coop's per-index `s_joined` / `s_padHere` / colour assume a stable index (`Coop.cpp:1635-1660`).
   Fix: bind each device to a slot when it joins, keep the binding while present, debounce ~0.5 s.

7. **`FrontEndPad()` swallows pauses and ignores partners' sticks.** [V]
   `Pad.cpp:132-140` returns the first partner pad with any fresh press, including fire, jump and
   weapon cycle. `SwitchMenuOnAndOff` then asks that pad about Start, so player 1's one-frame Start
   is lost whenever a partner has an edge, and partners win simultaneous presses. In menus,
   `CPad::GetAnaloguePadUp/Down` are static and read pad 0 (`Pad.cpp:3282`), so a partner's stick
   never moves the menu and player 1's stick can.
   Fix: in game check Start on every pad; in menus switch only on a menu-relevant edge, prefer pad 0.

8. **GameCube rumble is overwritten by a partner's STOP.** [R, read from libogc disassembly]
   `WiiPad.cpp:1809-1810` calls `PAD_ControlMotor(device.channel, STOP)` for Wiimote players using
   the Wiimote channel as a GC port; last write wins. Player 1 on a GC pad in port 0 plus a partner
   remote on channel 0 loses rumble every frame. Fix: `WPAD_Rumble` only for Wiimotes,
   `PAD_ControlMotor` only for GC.

9. **Rumble leaks.** [R] `ShakeDur` doesn't decay in pause and `StopPadsShaking()` zeroes pad 0 only,
   so a partner buzzes through the whole pause (`WiiPad.cpp:1782`). A player whose device vanishes
   never gets `WPAD_Rumble(ch, 0)` (`:1806`). Unjoined partner remotes are rumbled, and
   `Explosion.cpp:360` / `Weather.cpp:209` shake every coop pad even with co-op off.

10. **Fixed: the remote speaker is no longer player 1's channel 0 for everything.** [R]
    `WiiPadSpeakerChannel()` picks player 1's remote (or the first partner remote when player 1
    is on a GameCube pad). `WiiSpeaker.cpp` gates all clip entry points with
    `speakerIsPlayerOnes()` (not `WiiPadRemoteIsPartners()`), gates calls with
    `speakerCanPhone()` (calls may use a partner's remote), and enforces ownership in
    `WiiSpeakerService` every frame. See `docs/WII-SPEAKER.md`.

11. **A GameCube pad has no Select.** [R] `captureGameCube` (`WiiPad.cpp:590-645`) never sets it, so
    a GC player 1 can't cycle the shared camera framings and a GC partner can't claim camera focus
    (`Coop.cpp:1594`, `:1612`).

12. Low: `WiiPad.cpp:1636` and `:1149` test `exp.type` while capture uses the probe, so they disagree
    for a frame at a Nunchuk hot-plug. Nothing pauses the game if player 1's controller dies.

## C. Minigames (`CoopModes.cpp`)

13. **Dance-off beat is broken.** [V] `:1738-1744`: `kDanceBeatFastMs - kDanceBeatSlowMs` is
    `uint32` (420 - 700), which wraps to ~4.29e9. After the first beat the interval is ~5e7 ms: one
    prompt per player, then nothing for the rest of the 60 s round. Fix: compute as float or signed.

14. **RC race spawns a car every frame for a racer on foot.** [V] `:1502-1514` calls `RespawnRcCar`
    each frame while `car == nil`; it releases last frame's toy and spawns a new Bandit. Dozens per
    second until the racer sits in one; hitches and drains the vehicle pool. Fix: respawn once, then
    wait for entry or a timer.

15. **Speed thresholds are in the wrong units.** [V for the units] `GetMoveSpeed()` is game units,
    1.0 = 50 m/s (`CarCtrl.h:7`). `kStopSpeed = 0.6` is ~108 km/h, `kDropSpeed = 4.0` is 200 m/s,
    and the RC "still" check is 0.6 too. A suspect fleeing at cruise (0.42) counts as "cornered" after
    2 s within 12 m; smuggling drops complete at full speed; the derby arms from a moving convoy.
    Fix: multiply by 50 or use ~0.012 and ~0.08.

16. **"The nod" is also the enter-vehicle button.** [R] Cops and Robbers starts on any press while
    everyone's on foot within 12 m (`:2054-2106`), and the dance-off's "2" prompt walks players into
    nearby cars. Fix: arm on a chord or a button that does nothing on foot.

17. **No on-screen feedback for most modes.** [R] The derby ring is never drawn although the header
    says it is (players are eliminated after 3 s outside an invisible 14 m circle). Countdowns, lap
    counts, drops remaining, dance scores and winners aren't shown; the only text is a one-word help
    title that is skipped if the help box is busy. Money goes to player 1 whoever wins.
    `SetCoordBlip` / `SetEntityBlip` ignore colour (`Radar.cpp:1154-1175`), so the case and getaway
    blips look the same.

18. Other: [R]
    - `RemoveSuspect` deletes the suspect car without checking who's in it (`:530-546`) [S].
    - A wrecked locked loaner never gets replaced (`:1117`).
    - `StartCase` isn't gated by `CoopMinigames`, so turning it off mid-shift keeps spawning
      suspects (`:2344`).
    - Two players jumping within 1.5 s raise four RC Bandits (`TryStartRc`, ~`:1573`).
    - Empty `MISSION_VEHICLE` RC cars and loaners get written into saves (`Pools.cpp:268-281`) [S].
    - Smuggling drops can spawn under the boat and pay out in 2 s (`:804-830`) [S].
    - The boat route claim is false: `DoPathSearch` never reads `vehicle` (`PathFind.cpp:1669`) [S for
      the on-water effect].

## D. Party and session logic

19. **Shared wanted never copies a drop.** [V] `Coop.cpp:333-381` only syncs when a level rises, and
    stars above 1 don't decay (`Wanted.cpp:406`). Party at 4 stars, player 1 sprays and clears, the
    partners stay at 4, and the next small crime puts everyone back to 4. Also makes each partner
    run `FindNewAttackPoints` every frame (about 4x chase cost) [S]. Fix: lower partners when
    player 1 falls, or stop mirroring onto partners.

20. **Friendly-fire off still kills through explosions.** [V for the caller list] The only caller of
    `FriendlyFireBlocked` is `PedFight.cpp:2701` (`CPed::InflictDamage`). A rocket or grenade on a
    partner's car goes `CVehicle::InflictDamage`, then `BlowUpCar`, then `KillPedsInVehicle`
    (`Vehicle.cpp:2419`), which calls `SetDead()`. The design doc's "every path ends up there" is false.

21. **Leash and wall.** [R] A passenger in another partner's car gets the 28 m leash while the driver
    gets 50, so they are deleted and respawned beside player 1 (`Coop.cpp:1172`). The wall holds
    player 1 at 24 m to every on-foot partner, so an AFK or stuck partner pins them (`:1957-1986`).
    The regroup of a driven car can re-fire every frame on a node farther than the leash (`:1797-1862`) [S].

22. **Hitch on every skinned-partner spawn.** [S] `LoadAllRequestedModels(false)` blocks on the whole
    streaming queue (`Coop.cpp:861-866`), on every regroup, hop-in, revive and mission return.

23. Smaller [R]:
    - Carried weapons return at 0 ammo even if player 1 no longer holds that type (`:911-924`).
    - `Init()` doesn't reset `ms_nCameraFocus` (`:1409-1454`).
    - A spawning partner only counts player 1 as a possible driver (`:817-829`).
    - `RegisterReference` returns silently when the 800-entry pool runs dry (`:899`, `:1914`) [S].

## E. Partners treated as second-class in the original code

24. **Bribe and shop pickups don't work for a partner.** [R] A bribe lowers only the partner's wanted
    level, and cops read player 1's (`Pickups.cpp:815`). Armour, health and adrenaline in a shop are
    charged to the partner's `m_nMoney`, always 0 (`:450`).
25. **A cuffed partner can still be killed**, and gang-7 immunity and fireproofing apply only to
    player 1 (`PedFight.cpp:2715`, `Ped.cpp:7100`). [R]
26. **Partners walk through fire** (`Fire.cpp:108`). A partner's bat or fist on a car skips the driver
    reaction, and their flamethrower doesn't scare bystanders (`Weapon.cpp:856, 2361`). [R]
27. **Crimes are judged at player 1's position**, not the criminal's (`EventList.cpp:246`) [S]. Killing
    a partner still adds havoc and media heat, and an NPC killing one bumps `PeopleKilledByOthers`
    (`PedFight.cpp:3179`). [R]
28. Player 1's pickup redirect forces their weapon slot (`Pickups.cpp:458,474,510`). In a burning
    partner-driven car player 1 gets the on-foot flee order (`CarAI.cpp:636`) [S]. Being busted
    in a car may leave player 1's car frozen (`CopPed.cpp:109`) [S].

## F. Vehicles and camera

29. **Rhino turret fires off by the tank's yaw** under the reticle: world heading used where
    hull-relative is expected (`Automobile.cpp:3382-3396`). [R]
30. **With the FreeCam option on, the turret and fire hose freeze in co-op** (`Cam.cpp:65-71`). [R]
31. **Fire truck hose follows the passenger**, not the driver (`Automobile.cpp:3285`). [R]
32. **Player-1-only protections skip partners' cars.** A flipped car loses 4 HP per tick unless it's
    player 1's (`Automobile.cpp:4360`); only player 1's vehicle takes half collision damage
    (`:4526`, `Bike.cpp:2311`). [R]
33. Camera line of sight: up to four `ProcessLineOfSight` calls of 40 m every frame (`Cam.cpp:1392`) [S].

## G. Single-player behaviour that changed with co-op off

The reviewers found no unguarded camera, renderer or shadow change. These are the exceptions: [R]
- `IsAnyPlayerAttack` replaced `damagedBy == FindPlayerPed()` (`PedFight.cpp:2712, 3179`): a
  player-driven vehicle hitting or killing now adds havoc/media; `bOnlyDamagedByPlayer` refuses
  nil-source damage (`:2737`). Fixed machine guns pass the vehicle as `damagedBy`, so a player-flown
  Hunter or Sea Sparrow earns kill credit (`Weapon.cpp:3248`).
- `Automobile.cpp:4073` `if (IsRealHeli() || IsRealPlane()) return;` is unguarded: single-player
  pilots with AIM IN CAR or Drive-By Weapons can't shoot from a Maverick or Dodo.
- `PlayerPed.cpp:1871`: a passenger no longer shuts the driver's door. `Ped.cpp:9318`: NPC jump heading.

## H. UI/UX (my own read)

34. **Vehicles cheat page runs off the bottom.** [V by arithmetic, not seen on screen]
    14 rows from y=78 on a 25 px line puts Back at y=428; the menu frame ends at 426 (398 on the
    right) and the screen is 448. A previous layout was moved up because ~431 was judged off-screen.
    World page (11 rows) puts Back at 353 and is fine.
35. **Pips vanish in vehicles.** `Hud.cpp` `DrawCoopMarks` skips any player with `bInVehicle`, so a
    driving partner's health and ammo are shown nowhere (the HUD is player 1's).
36. **Restore Defaults is half-done.** `Frontend.cpp:5038` resets the pointer toggles and partner
    skins but not Friendly Fire, Minigames or the co-op toggle (it also missed the Shared Wanted
    toggle, which has since been removed).
37. **One help box for every notice.** Join, leave, down, revived, framing and tether messages all use
    `CHud::SetHelpMessage`; simultaneous events overwrite each other.
38. Text: all 106 `WII_*` keys used by the co-op code resolve (fallback table or GXT). Only 10 are in
    `american.txt`. The tether message wording differs between `american.txt` and `Text.cpp`.
    The `PAD_COOP2/3` comment in `Pad.h` is stale.

## I. Where the design doc is wrong

- "Every path ends up in `CPed::InflictDamage`" (friendly fire): false, see 20.
- "Drops decay on their own" (wanted): false above 1 star, see 19.
- "Everything past the 28 m leash comes back": a passenger in a partner's car hits it while its driver
  doesn't, see 21.
- "One partner leaving is nobody else's business": see 6.
- "No partner ever takes a boat, and one can ride in a boat": `FindCarToSteal` (`Coop.cpp:1003`) offers
  boats and `CanRideAlong` (`:668`) excludes them.
- "Rumble works for everyone": false for GC, see 8.
- The RC toy is replaced "at the middle" (header): the code puts it beside the driver. The header
  cites `COOP-4-PLAN.md`, which isn't in the repo. The "path search is handed the vehicle" claim in
  the smuggling header is false.

## J. The sixth pass: the minigames' own state, and the world asking for player 1

Two audits, one of `CoopModes.cpp` against itself and one of the engine against the co-op
design. What they found, and what was done about it.

### Fixed, in the minigames

- **The dance-off's nod was never let go of between rounds.** `s_dance.triangleHeld[]` is written
  only while a round is running (`CoopModes.cpp:4722-4723`) and never reset, so it kept the last
  round's value: a player still holding the nod at the bell started the next round with it stale,
  and every nod prompt read as a miss while the button was down. Reset in `StartDance` and
  `EndDance`.
- **The dance-off's headline said the pot alone.** Every hit pays as well (`kDanceHitPay` a hit),
  so a round that banked hundreds of dollars of hits read on screen as the two hundred it won.
  The pot is now what the round actually paid.
- **Forfeiting a mode in the four seconds after it was decided wiped the result.** `EndDerby` and
  its five siblings clear `finished`, and `AbortActiveMode` reaches them. There is nothing left to
  forfeit then, so the forfeit is refused (`ModeLingering`).
- **The cop shift ate the city's traffic budget.** The suspect's car was cleaned up through
  `CTheScripts::CleanUpThisVehicle`, which takes a mission car off the count; the shift's car was
  never on that count, only the script's `CREATE_CAR` puts one there. Every closed case took a step
  off the mission-car budget and put the random count up, and the traffic system's own clamp made
  the loss permanent. The counters are put back where they belong now.
- **Three menu starts could fail half way and leave the party moved to the venue in cars of the
  mode's making** -- the shift with a police cruiser whose siren was still on (which is also a
  shift waiting to arm itself), the run with its boat, the football with its Bloodring Bangers.
  They are given back now, and the siren goes with the badge.

### Fixed, in the engine

- **The payphone stood the whole session down.** The letterbox the call puts up is the camera's,
  not a cutscene's, so a partner standing at the payphone while player 1 talks on it was taken out
  of the world for the length of the call, with nothing said. They stay now; the things that do
  stand the party down -- a cutscene, the train -- say so (`WII_CCW`).
- **The Pay'n'Spray and the bomb shop are player 1's.** They ask for player 1's car throughout, so
  a partner's own car standing in the garage was not resprayed, not repaired and not even noticed.
  They work on whichever of the party's cars is inside, player 1's first (`CGarage::CarToWorkOn`).
- **The safehouse took the cars inside it and deleted them, and deleting a car destroys whoever is
  riding in it** -- so a partner's car parked there went from under them at the next save. The
  collector took a car's passengers with it, and only ever accepted player 1's car.
- **The garage shoved every car touching it away but the one it was working on**, and the party's
  other car is a car somebody is sitting in.
- **The traffic system was told to keep two stolen cars** (`MAX_CARS_TO_KEEP`), and it is told for
  any player, so a party of four had two of its cars turned back into traffic.
- **A partner walking over a weapon was refused it** for a second and a half after player 1
  pressed anything: the guard read player 1's button and not the body on the pickup. A pickup the
  partner took also stayed gone while player 1 stood near the spot.
- **The crane gave up on a car somebody was climbing into**, and only ever asked about player 1.

### Looked at and left alone

- **"A menu derby leaves a row of Bloodring Bangers in the street."** It does not: the party is
  sitting in them, so the car is handed back to the world with them in it and they drive off. A
  random vehicle is not saved, so the save does not keep it either.
- **"`CCoopModes::Init` forgets the mode's vehicles."** All three of its call sites -- the level
  init, the load and the restart -- are places where the world is rebuilt or torn down, which takes
  the vehicles with it, and the radar is re-initialised on the same paths. Nothing is orphaned.
- **The cheat string is read from pad 0 only.** A developer tool, and the partners' controllers
  are not where cheats are wanted.

### Still to look at

- The minigames' arming gestures are ordinary driving buttons. The football's
  brake and the derby's horn will arm them in traffic. It is never a mode that
  starts by itself -- the card waits for both players to press A -- but the
  card on the screen is an interruption.
  Settled since (REVC-54, below): held gestures must begin while the party is
  parked, gathered, not wanted and out of cooldown; tap gestures (the toy
  race's jump, the dance-off's duck) are read only from a settled, at-rest
  party; a press begun while moving or ineligible is spent until released.
- Nothing clears the arena of traffic or pedestrians, so a mode played in the
  middle of the city has the city in it. The police no longer come for it.
  Settled since (REVC-51, below): when an arena mode starts, ordinary vehicles
  and pedestrians inside its ring are removed, and the game's population
  manager refills outside it and after it ends.
- The pay'n'Spray and the bomb shop are player 1's, and the design says so.
  What it does not say is that the party is more than one person.
  Settled since (REVC-52, below): the garage's outside, centring and frozen
  controls rules ask the whole party, and the driver's pad is the one frozen.
- The arrest path still ends the hill, where the death path does not: the
  busted sequence is the engine's and it takes player 1 away.
  Settled (fixed earlier by commit `74a21ec2`, verified again in REVC-54,
  below): `CCoopModes::KothLeadDown()` covers `PED_ARRESTED` too, so
  `CGameLogic` holds off the busted sequence, `CCoop::SessionBlocker` keeps
  the session on, `CCamera::CamControl` drops the arrest camera, and
  `UpdateKoth` brings player 1 back at the hill after 4 s.

### The modes, played properly

A critique of the eight minigames -- their objective, their fun, and what
Vice City gives them that another game would not -- and what came out of it.

- **The pot now scales with the party.** It did not: five hundred dollars
  whether two people or four, so a four-player game was worth less for each of
  them and a party would pick the two-player game. Two get the base, three get
  one and a half times it, four get twice it.
- **King of the Hill could not be taken.** Two people in the ring made it a
  deadlock, so the only way to play was to sit on the point; the challenger's
  best move was to stand in the ring and refuse to fight, which cost the
  holder nothing. And the score was the *total* time held, which the first
  arrival cannot lose -- the challenger's only way in was the four seconds a
  knocked-down player spends on the ground. The hill is a point now, the
  player nearest it holds it, and the hold is lost when the hill changes hands
  or is left empty, so the bell decides.
- **Caddy football could deadlock on a wedged ball.** Ramming only, and a
  ball under a car is a ball nobody can free. A ball that has not moved for
  six seconds goes back to the middle.
- **Cops & robbers had two rules where one would do.** After a bust the case
  now lies dead for three seconds: nobody picks it up and nobody is pinned.
- **Winning had nothing to show for it.** The money goes into the party's one
  wallet, so there is now a count that is the winner's alone: how many modes
  each player has won, on the ready-up card and the result line. It lasts the
  session, so a loaded game starts a new one.

  The six modes with a winner are the matches; the cop shift and the
  smuggling run are jobs -- they have no winner, they pay per case and per
  drop, and they win no trophy. That is a real gap rather than a design: a
  shift that goes well and a run that delivers all three drops deserve
  something, and the honest answer is that a job's reward is the pay and the
  heat it brings, not a crown.

### The seventh pass: five modes that were not games

The critique above asked whether each mode was fun. It answered, mostly, in
terms of the *rules* -- could the hill be taken, could the ball deadlock, was
the pot worth playing for. Reading the code for those answers missed the
worse problem, which is not that the rules were bad but that in five of the
eight the rules did not decide anything. A mode whose outcome is decided by
the game rather than by the players is a waiting room.

- **The dance-off was not a rhythm game.** The chip came up on the beat and
  stayed up until the next one, and any press of the right button in that
  time was a hit. There was no window and no beat to land on, so the fastest
  way to win was to hold every button down -- except that the dance is armed
  by ducking, so a player holding duck was auto-missing a third of the
  prompts. It also paid up to $1,660 for a minute of button pressing, three
  to five times any other mode, and a round nobody touched paid nothing at
  all.

  The chip now comes up a beat early, a bar inside it drains towards the
  beat, and a press has to land within a window of it that closes as the
  tempo climbs. The press is graded -- perfect, good, early, late -- and the
  grade is on screen for a moment, because without it a missed beat is just a
  missed beat. The game never asks for a button the player is already
  holding, so a mash scores nothing. The hit money is a participation fee and
  the pot matches the other modes.

  There is no music. The port's audio is the game's own stream, and there is
  no sound effect this side of the engine that a minigame can fire on cue, so
  the screen has to be the metronome. A rhythm game that cannot show the beat
  is a guessing game, and that is the ceiling on this mode until the audio
  can be had.
- **Cops & robbers had fixed roles.** The case dropped at the carrier's feet
  and the lock on it was global, so the busted player was the nearest player
  by definition and took it straight back: the same player was the robber for
  the whole match, and the other could win 3-0 without doing anything
  interesting. The busted player is now stood off the case for six seconds
  and the cop takes it, so the sides swap on every bust. The getaway is
  closer (18 m), the grace longer (3 s) and the hold shorter (1.2 s), so the
  robber's job is possible rather than arithmetic.
- **The derby ended a match over a fumble.** Six seconds to find a loaner,
  open a door and drive to the ring, and missing it ended the first-to-two
  match. The round waits now. A tied match used to be won by player one --
  the code took the first player with the best score -- and a match nobody
  won a round of paid nobody anything; a tie is a tie, and a draw pays the
  pot into the wallet without a trophy.
- **The toy race hid the course.** The gates were drawn only once the race
  was running, so the players saw the track at the word GO. They are drawn
  from the grid now. The race was also capped at five minutes and paid
  $300, the least of any mode: it is capped at two and a half and pays $500
  like the rest.
- **The cop shift had eight seconds of nothing between every case**, a
  ninety-second chase with an unarmed suspect in it, and a bust that had to
  be made by stopping a car doing 25 m/s within two metres of you, which was
  not a thing anybody could do. The gap is two and a half seconds, the case
  is forty-five, and the screen says how far off the suspect is.
- **The smuggling run gave the escort nothing to do.** The Predators only
  ever shot the carrier, so the other boat could sit in a corner and still
  deliver all three drops, and a police boat that went down was worth
  nothing. Sinking one now pays, and the screen says so. The escort bonus
  was measured against the lead boat while the screen told the escort to
  hold the carrier's boat, so the two numbers disagreed; it is measured
  against the carrier now. The second police boat was spawned on one frame
  and never retried, so it often never came at all. The crate no longer
  dies with the boat carrying it, and the run no longer ends because the
  skipper climbed into the other boat.

Two rules came out of all of this and now apply everywhere: **a draw pays
the pot into the party's wallet but wins no trophy** -- the money is what the
round earned by being played, the trophy is the prize for winning it -- and
**every match now pays the same $500**, so the party size is the only thing
that decides what a game is worth.

### The eighth pass: what a Wii party game has that these do not

The question worth asking of a set of minigames is what another game would
have to take away from you to replace them. The honest answer, mode by mode,
is that five of the eight are genre-generic and could be transplanted whole:
the hill is a capture point, the toy race is laps around gates, the dance-off
is a rhythm game, the football is football with the joke removed, and the cop
shift is a chase. The two that could not be lifted into another game at all
are the derby -- a brawl in the Bloodring's own car -- and the smuggling run,
which needs a city with water and a coast. The cop shift and cops & robbers
need a world with a police force in it.

What no Wii game has is the combination: the Wii has co-op games and
open-world games and never both. Mario Party gets four people onto a sofa;
GTA gets a whole city. Nothing on the console puts two people in one city,
and the closest thing ever shipped -- San Andreas on the PlayStation 2, which
this design is modelled on -- was never on the Wii.

So the modes are not minigames. Each one is a system that already exists in
Vice City with the rules turned up: the police AI and the wanted level, the
boat traffic and the Predators, the Bloodring, the RC Bandit, the Caddy and
Leaf Links, the ped-on-ped combat and the case. And they happen where the
party already is, in the car they own, with the money and the record they
have -- no loading screen, no lobby, no reskin of the world they were driving
through. The comparison with Mario Party is the wrong one: Mario Party is a
better minigame collection and a worse place to be. The bet here is that the
party keeps playing Vice City.

That left three things to do about it.

- **The dance-off was the weakest mode and it is now the best defended.**
  Just Dance beats it on any console that has Just Dance, and the reason was
  that it had no beat you could hear. There is still no music -- the audio is
  the game's own radio stream and the sound effects are one-shots -- but a
  one-shot is enough: the game's own clock tick, once a beat, through the
  front end, so it comes from the screen and both players hear it at once.
  The bar that drains towards the beat and the tick that sounds it were made
  together, because a player who can hear the beat does not have to watch
  the bar to find it.
- **The modes are heard, not just seen.** A mode that counts down counts
  down out loud, with the game's own three-two-one-go: the derby, the toy
  race, the football and the hill. The moments that matter have sounds: the
  money for a case caught, the chime for a goal, the arrest for a bust, the
  pay for a drop. They go through the front-end entity, so they come from the
  screen and not from anybody's feet.
- **The arming gestures are deliberate where they can be.** The horn that
  arms the derby is now held for 0.6 s, like the nod that arms cops &
  robbers, because the horn is an ordinary driving button and a tap on it at
  a traffic light used to put a ready-up card on the screen. The jump and the
  duck cannot be held -- a jump is a hop -- so those are still taps, and the
  card still waits for both players to say yes.

### An arrest is not the end of a round

The hill was the one mode that could be ended by somebody else's decision.
Being shot got a four-second revive; being arrested did not, and the arrest
started the game's busted sequence, which switched the co-op session off and
took the round and the partners with it. That is the wrong way round: the
hill is a fight on a public street with the police invited by the fight
itself, so an arrest is the likeliest thing that can happen in it, and the
whole point of the mode is that the round is ninety seconds long and one
bell decides it.

It is now the same as being shot, in all four places where it matters: the
hill's revive clock counts an arrest, the game's busted sequence is held off
while the hill owes that clock, the arrest camera does not take the shared
view away from the party for the seconds it lasts, and the resurrection
clears the arrest, which it did not do for the dead.

### The polish: what the screen and the log were still getting wrong

Small things, and they add up.

- **A draw said NO WINNER.** The rule had already changed -- a draw pays the
  pot into the party's wallet and wins no trophy -- but the banner still said
  NO WINNER, which reads as a mode that went wrong rather than one that ended
  level. It says DRAW and the pot now.
- **The pot leaked between modes.** What the last mode paid was never
  forgotten, so a football abandoned because the party walked away from it
  showed the derby's $500. The pot is cleared when a mode arms.
- **The hill did not pay on a draw.** Three of the six matches did; the hill
  did not, so a round that ended with nobody on the point paid nothing at
  all. It pays now, like the rest.
- **The log said the wrong money.** The toy race logged the base pot rather
  than the pot the party was paid, and an abandoned football logged "to
  player 0". The log is the evidence a session is read from; it should say
  what happened.
- **There is a sound for a mode won.** The game's own mission-complete sting,
  on the one place every match goes through, so all six end on the same
  sound and the two jobs never reach it, because they have no winner.
- **The front end ignores the volume it is given.** The first version of the
  sound helper had a volume argument and a comment about turning it down; the
  engine queues a front-end sample in the centre at its own level and never
  looks at the number. The argument was a lie about what the code could do,
  so it is gone: the loudness of a sound here is the loudness the game gives
  it.

### The advantage of Vice City, honestly

The advantage is the props and the places, not the mechanics. Every objective
here -- last one running, hold the ring, chase the carrier, deliver the crate
-- is genre-generic and would survive a transplant to any open-world game.
What Vice City contributes is a specific toybox: the Bloodring, the Caddy (a
golf cart used as a ball, on a golf course that is a real map), the RC Bandit
(a remote-controlled toy you sit inside, with the driver-not-drawn gag), the
SQUALO and the Predator for a smuggling lane across an island city, the
Cruiser and the helicopter for the police, and six named venues that are each
a short drive apart -- which matters, because the leash is 28 m and a small
map is a precondition for the leash working at all.

The uncomfortable part: the modes that use those props *as their mechanic* are
the ones with a reason to be in Vice City. The modes that could be in any
game -- the derby as "last one running", the hill as "hold the circle" -- are
the ones that would be better if they were more Vice City. The set leans on
rules and treats the toy as the skin, which is backwards. Caddy football gets
it right: the object *is* the joke and the rules are nearly incidental. There
is a mismatch there too -- the football's menu venue is the golf course, which
is perfect, but the in-world gesture builds the pitch wherever the party
stopped, which is a car park.

### The ninth pass: the money, and the newest code (2026-10-22)

A read of everything added since the critique commit `7ed0b093` (about 670 lines), and a
compile of all 50 changed sources with `-Wall -Wextra` at the game's own optimisation level --
the game's build passes `-w`, which hides every warning -- keeping only the warnings that land
on lines this branch added. Nothing uninitialised, nothing out of bounds. Nothing was run on a
console. Fixed:

- **A mode nobody played paid its whole pot.** [V] The draw branches added in the seventh pass
  paid whenever the winner was `-1`, and `-1` is also what a zero-to-zero result looks like. King
  of the Hill nobody held, a dance-off where no chip was hit, a derby nobody won a round of and a
  cops & robbers match nobody scored in each paid $500 or more into the wallet: arm the hill, stand
  still for 90 seconds, collect. A draw now has to be a tie -- somebody scored and the best score is
  shared -- and a mode nobody played pays nothing, which the result line already says (NO WINNER).
- **The cop shift's pay grew without end.** [V] `100 + 50 x (streak - 1)` with no ceiling, and the
  seventh pass shortened the cases, so a long streak was an income. The bonus stops at eight
  catches in a row, $500 a catch; the streak itself still counts.
- **A countdown walked away from part-way made the next one's first number silent.** [V]
  `CountdownBeep` remembered the last step it had said, and a three-second countdown begins on the
  step the last abandoned one stopped at. Each countdown is now told apart by its bell.
- **Hardening.** The King of the Hill status lines and the partner ammo readout were `sprintf`
  into small buffers, which the compiler could not prove safe; they are `snprintf` now. A stray
  seven-tab indent in the bust handler.

Looked at and left alone:

- A paid Predator when the boat is gone rather than wrecked (`UpdatePursuers`): the run's Predators
  are mission vehicles, which nothing culls, and a sunk one is removed after the run has paid it.
- `GiveDerbyLoaners` every ten seconds while a round waits for a car: `SpawnLoaner` returns when the
  player already has one, so it does not pile up.

## REVC-45: the toy race and King of the Hill, run end to end

Two of the minigames that had no hidden-Dolphin evidence were run in the
4-player autotest setup (menu route, debug build with the memset guard on).
The full logs, commands and release hashes are in `DOLPHIN-DEBUGGING.md`,
"The toy race and King of the Hill, and two defects the toy race exposed
(REVC-45)".

- **King of the Hill** completed a 90 s round from the docks venue
  (-1150, -400): all four players placed on foot, player 3 held the point for
  89,990 ms, won $1,000 and a trophy, and the mode turned off cleanly.
- **The toy race** started, seated all four players in RC Bandits, ran to its
  150 s match cap and ended cleanly, and the run exposed two defects, both
  fixed in `57710894`:
  1. **A race nobody raced paid player 1.** With all four racers at gate 0
     (progress 0), the match-cap loop took the first racer with the best
     progress, so player 1 got the trophy and $1,000.  A genuine tie also went
     to the lower index.  The rule now lives in `src/core/RcResult.h`
     (`RcResultAtTimeCap`) and matches the other matches: a unique best above
     zero wins, a shared best above zero draws the pot without a trophy, and
     nobody past gate 0 pays nothing.  `tests/wii_rc_result_test.cpp` checks
     the boundaries.
  2. **The airport fallback put a racer on the ap_gatesA jet bridge.** The
     stadium car park never resolved, and the shared `kAirportMenu` square at
     (-1540, -1110) put player 3's toy at z 16 (model 868, `ap_gatesA`).
     `kAirportMenu` now uses the cleared apron square at (-1524, -1135) that
     REVC-44 verified; all four toys spawn at z 14.

The remaining minigames without a hidden-Dolphin 4-player run are the cop
shift, the smuggling run, the dance-off and cops & robbers.  The toy race's
STADIUM CAR PARK venue still does not resolve and falls back to the airport.

## REVC-46: dance-off and cops & robbers run end to end, the stadium and beach venues fixed, and the cop shift's flying cruiser

The next two unverified minigames were run in the same 4-player hidden-Dolphin
setup (menu route, debug build with the memset guard on).  Full logs, commands
and release hashes are in `DOLPHIN-DEBUGGING.md`, "The dance-off, cops &
robbers, the stadium venue, and the cop shift's flying cruiser (REVC-46)".
The final runs use the debug build from commit `9976f113` (`dol
9976f11369e8ae7d17afb0db287662f84c007fa5   built Dec 23 2026 22:52:20 UTC`).

- **The STADIUM CAR PARK and OCEAN BEACH menu venues were in the sea.**
  `kStadiumMenu` was (1250,-950) and `kBeachMenu` was (700,-1450); the stadium
  is at about (-1200,1330), and at y -1400 the sand's collision ends near x 677
  and the ground is below sea level by x 660.  Every toy race and every
  dance-off / cops & robbers logged `no open ground near <venue>, using the
  airport` and played at the airport.  Fixed in `947eeaf7`: `kStadiumMenu` is
  (-1120,1230,7.7) on `dt_stadiumland_a`'s open plaza (ground 7.70, 16 m ring
  clear) and `kBeachMenu` is (540,-1400,11.5) on the sand (`miamiland_kb02`,
  ground 11.52, 12 m ring clear).  `ResolveMenuVenue`/`StartMenuFoot` now keep
  the ground height that `MenuVenueOnLand` finds and test clearance 1.2 m above
  that (the old code probed at the table's guessed z, which could be
  underground).  The ring search's vertical query now starts at base ground +
  5 m (`VenueRingQueryZ` in the new `src/core/VenueSearch.h`) instead of stored
  z + 60 m -- the old +60 query found the stadium canopy roof at z 31..33 and
  put the party on the roof (`dolphin-revc46-rc1.log`: `STADIUM CAR PARK venue
  at -1094 1259`, `rc car 1 at -1098 1258 33`).  An accepted base now logs
  `WII coop: <name> venue at <x> <y>`.
- **The cop shift's menu start launched its cruiser 500 m into the sky and
  killed player 1.**  First runs of the cop shift under Dolphin
  (`dolphin-revc46-shift1.log`, `dolphin-revc46-shift2.log`, ELF `947eeaf7`):
  `cop shift on`, `case open`, then `session off: player 1 down` and `cop shift
  off (session)`.  The drive debug shows model 156 at z 14.698 rising to
  212.156, 327.200, 454.090, 483.180 with zero collision records while the
  collision map at (-1547,-1138) is flat `ap_rland04` at ground 13.83.  The
  cruiser was seated with its base exactly on the surface and its suspension
  launched it on the first physics frames.  Fixed in `44a43a7e`:
  `MenuSpawnPolice` lifts it by 0.75 m so it drops onto the ground; the final
  logs show it stable at z 14.622 with `wheels=4 drive=4 ratio=0.83`.  The
  case loop then runs (`case open` retried while the suspect spawn returns
  false, then `case lost`), and when the crew leaves at 90 s the shift logs
  `cop shift off (no crew)` and `the party wall is back`.  A takedown and its
  payout are still unverified because the script drives nobody.
- **Dance-off: validated end to end, no defect in the round.**
  `dolphin-revc46-dance-final1.log` and `dance-final2.log`, both with
  `input-script-dance-off.txt` (5 downs) and `autotest.txt` `4 140`:
  `dance-off on`, camera target `540,-1400,13` (the beach), `dance-off, 0 hits`,
  `dance-off, nobody hit a chip`, `dance-off off (over)`; no trophy or pot was
  paid.  A round with chip hits and a winner was not scripted then; it was completed in REVC-50 (66 hits, winner and payout).
- **Cops & robbers: validated end to end, including one case delivered.**
  `dolphin-revc46-cnr-final1.log` (`input-script-cnr.txt`, 6 downs, autotest
  `4 360`): `cops & robbers on` at OCEAN BEACH (540,-1400), `cops & robbers,
  nobody scored` at the 300 s cap, `cops & robbers off (over)`, party wall
  back.  `dolphin-revc46-cnr-play-final1.log` (`input-script-cnr-play.txt`,
  autotest `4 100`) has player 1 run to the case and then through the getaway:
  `case to player 1` then `case delivered by player 1`.  A match to three
  points was not scripted.
- **Toy race: validated end to end at STADIUM CAR PARK.** Two consecutive
  final runs (`dolphin-revc46-rc-final1.log`, `rc-final2.log`,
  `input-script-rc-race.txt`, autotest `4 200`): `STADIUM CAR PARK venue at
  -1120 1230`, all four toys at z 8 (`rc car 1 at -1124 1228 8` ...
  `rc car 4 at -1116 1236 8`), `rc race on`, `rc race over on time, nobody
  raced`, all four leave their toys, `rc race off (over)`, party wall back.
  Zero `no open ground near STADIUM CAR PARK` lines in either final log.
- **Smuggling run: opened, not completed.** `dolphin-revc46-run-final1.log`
  (`input-script-smuggling-run.txt`, 2 downs, autotest `4 140`): `smuggling run
  on`, escort boats for players 2-4, `drop 1, 4 crates`, `heat on the water`,
  then boats brought back / player 1 lost their boat and cargo; the autotest
  quit ended it.  No crate was picked up and no drop was delivered; drops 2-3
  and a natural end are still open.

Host tests (standalone, all exit 0), including the new
`tests/wii_venue_search_test.cpp` for `VenueSearch.h`:

```
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_rc_result_test.cpp -o rc_result_test && ./rc_result_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_pitch_spot_test.cpp -o pitch_spot_test && ./pitch_spot_test
g++ -std=c++17 -Wall -Wextra -I src/wii-port tests/wii_memguard_test.cpp -o memguard_test && ./memguard_test
g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_venue_search_test.cpp -o venue_search_test && ./venue_search_test
```

No invalid memory access appeared in any REVC-46 log (0 lines matching
`Invalid read`/`Invalid write`), and each armed memguard log had only its boot
line (1 `WII memguard` line, 0 probe lines), so `ADDRESS-ERRORS.md` has no new
record.  The pre-existing Dolphin `ISI exception at 0x00000000` at shutdown
(after `ES: Close`) appears as in REVC-43/44/45.

Release identity at REVC-46: built from commit `9976f113` with
`REVC_WII_MEMSET_GUARD` OFF (`REVC_WII_MEMSET_GUARD:BOOL=OFF`), 0 `__wrap_`
symbols, no "WII memguard" string.  Raw ELF SHA256
`18d3511fb891f9af0f19f289028dd1ae995f7d0a7019afb70fc3d407fa7190a4`; raw
loadable image SHA256
`708c6865f5aa74160c3ea1f0fb3227246e338d170311edc18ac23003f5978089`;
**normalized loadable image SHA256
`ebcd9233fdaf822da341acfea1575cbd5eb37228201ebaf4dc20b05257031faf`** (loadable
segments: offset 16128 size 4661356 and offset 4677504 size 759376, 5,420,732
bytes; stamp `Dec 23 2026 23:12:03 UTC` and `g_GIT_SHA1`
`9976f11369e8ae7d17afb0db287662f84c007fa5` replaced with NULs for the
normalized hash).

## REVC-48: the smuggling run completed end to end under fire

The last minigame without a completed hidden-Dolphin run was the smuggling run.
REVC-47 added the per-boat unload points and the `seekrun` script step; running
`input-script-smuggling-run-sail.txt` with the four `seekrun` lines exposed
three defects and then delivered all three drops in two consecutive runs.
Full logs, commands and release hashes are in `DOLPHIN-DEBUGGING.md`, "The
smuggling run, end to end under fire, and the crash and dead heat it exposed
(REVC-48)".

- **The 50 m party leash teleported partner boats mid-run.**  The REVC-47
  final runs (debug `07fc841b`) logged 31 and 29 `player N's boat brought back
  (too far from player 1)` lines in about 153 s: the four boats work a 42 m
  crate line and a 35 m drop ring, and waiting for the whole crew pushed
  legitimate boats past `kLeashDriving`.  `CCoopModes::FreeRoam()` now includes
  `s_run.active` through `RunStandsPartyWallAside` (`src/core/RunFormation.h`),
  as it already did for the other minigames.  Final runs: 0 `brought back`
  lines, `the party wall stands aside for the mode` at start and `the party
  wall is back` at end.
- **The first Predator could spawn on the crew and crash the run.**  On
  unmodified `07fc841b`, a route with drop 1 at `-322 -1111` hit
  `WII coop: heat on the water` and then `Invalid read from
  0xbf7f8783, PC = 0x801941fc` (`CPhysical::ProcessShiftSectorList+0xd4`,
  `dolphin-revc48-base1.log`).  A seed-1 diagnostic boot put the Predator at
  `-604 -1280`, exactly player 1's boat, and crashed in the same window.  The
  200 m water-node search radius (`SpawnPursuer`) is wider than the 130 m aim
  distance, so it could return the crew's own node.  `SpawnPursuer` now tries
  up to 8 headings and rejects any node within 80 m (`kPursuerMinDistance`) of
  any crew boat via `RunSpawnClearOfCrew`.  Final runs spawned the two
  Predators 150 m and 163 m from the crew.
- **The heat never fired.**  `FirePursuer` requires `predator->pDriver`, but
  the copied-in `CCopPed` was never made driver: `CPed::SetObjective` refuses a
  non-player's `OBJECTIVE_ENTER_CAR_AS_DRIVER` for a boat unless the ped is
  already on it (`PedAI.cpp`), restored its old objective, and `WarpPedIntoCar`
  stopped before `SetDriver`.  The Predator's autopilot still sailed, hiding it.
  `SpawnPursuer` now stands the cop on the Predator for the `SetObjective`
  call and restores its surface before `WarpPedIntoCar`.  Final runs: 36
  `police boat N fires at ...` lines each, 2 police boats sunk each, and player
  4 lost their boat/cargo, was wasted, returned in an escort boat, and still
  finished the run.

Final evidence (`dolphin-revc48-final1.log` and `final2.log`, debug build from
`d2d9fae1`): 11 unloads and `drop pay +$100`, 2 `sank a police boat, +$100`,
`drop 1 of 3`, `drop 2 of 3`, `drop 3 of 3`, `smuggling cache +$300, money
$1600`, `smuggling run off (delivered)`; 0 `Invalid read`, 0 `Invalid write`,
1 `WII memguard` boot line, 0 `ISI exception`, clean shutdown.  Host tests
(`wii_run_target_test`, `wii_rc_result_test`, `wii_pitch_spot_test`,
`wii_memguard_test`, `wii_venue_search_test`) all exit 0.  Release build from
`d2d9fae1` with `REVC_WII_MEMSET_GUARD=OFF`: raw ELF SHA256
`3c0d31f110ae8f2745c9dab55651cc55a3d02478efb687a9abadff1e261fd1c1`, raw
loadable image `311f8c15f159c2ea436d861b3861a48f68f1715ec94ec2d24b626c3347f97ace`,
**normalized loadable image
`562594d872dd2bc60eb39288e2c0af90ac2ae7b4171e16405c69065091cabc42`**.

## REVC-49: the cop shift takes down a suspect and pays out

The cop shift was the last job without a completed hidden-Dolphin run.  REVC-46
got it to start and seat the party, but every case it opened waited for a
suspect that never came.  Full logs, commands and release hashes are in
`DOLPHIN-DEBUGGING.md`, "The cop shift takedown and payout, and the suspect
that never spawned (REVC-49)".

- **The suspect never spawned: the case models were requested with flags 0
  and dropped the same frame.**  `StartCase` in `src/core/CoopModes.cpp`
  called `CStreaming::RequestModel(model, 0)` for the random case car and
  `MI_MALE01`, and `UpdateSpawnRequest` waited 4 s for both to load, then
  retried.  `CStreaming::Update` (`src/core/Streaming.cpp`) removes every
  request still queued at the end of the frame unless it has
  `STREAMFLAGS_KEEP_IN_MEMORY` or `STREAMFLAGS_PRIORITY`, and only one
  channel read starts per frame, so the ped dff, the car's TXD and its anim
  were cancelled before they could load.  A case only spawned when the random
  car model happened to be resident already from traffic, which is why the
  REVC-46 logs occasionally show a `case lost` after a dozen `case open`
  lines.  Re-running the REVC-46 route on the unmodified build
  (`dolphin-revc49-base1.log`, `autotest.txt` `4 200`) logged **13** `case
  open` lines in 27 s, **0** `case lost`, **0** `case closed` and no suspect.
  Fixed by requesting both models with `STREAMFLAGS_PRIORITY`; the first case
  then spawns on the first request (suspect at d=90.7 one frame after `case
  open`).
- **The takedown and payout were not in the log.**  `CloseCase` logged only
  `case closed, streak N` / `case lost`; the pay and wallet were drawn on
  screen.  It now logs `case closed (cornered), streak 1, pay +$100, money
  $100` (with `wrecked`, `ped down` or `cornered on foot` as the reason) and
  `case lost (timeout)` / `(leash)` / `(gone)`.
- **Scripted chase support.**  `src/wii-port/WiiPad.cpp` gained the `seekcase
  <start_ms> <player> [max_ms] [catches]` step and an `l2` button token;
  `CCoopModes::GetShiftTarget` and `CCoopModes::GetShiftStreak` expose the open
  case and streak to it.  The chase rules live in `src/core/ShiftChase.h`
  (host-tested in `tests/wii_shift_chase_test.cpp`): follow the car path
  network beyond 45 m at up to 0.6 game speed, aim 4 m to the suspect's right
  while behind so the cruiser pulls alongside instead of tailgating, and
  brake when level or ahead of the suspect inside the 12 m takedown range, or
  when the suspect is already below the 5 m/s takedown speed.  With a
  `catches` count it stops and brakes after the shift's streak reaches it.
- `input-script-cop-shift-takedown.txt` (SHA256
  `AC8E559BF0DD9496DDAF4228587143DE7860F30ECB395D57E41B4D7D5533D52F`) is the
  REVC-46 menu route, `seekcase 31000 1 999999 1`, window fire from 32 s to
  60 s, and a 40 ms horn tap at 120 s.  On the Wii a short horn tap toggles the
  cruiser's siren; the siren going off stands the shift down.

Final evidence (`dolphin-revc49-final1.log` and `dolphin-revc49-final2.log`,
two consecutive hidden muted Dolphin runs of the debug build from `c2fd3528`,
`autotest.txt` `4 200`, both exit 0): `cop shift on`, `case open`, `WII seek:
case p1 d=7.5 ahead=4.1 suspect=0.02 speed=0.05 ... cap=0.00 at t=60040`,
`WII coop: case closed (cornered), streak 1, pay +$100, money $100`, `WII
seek: case p1 caught 1 at t=60857`, `case open` / `case lost (timeout)` /
`case open`, `cop shift off (siren off)`, `the party wall is back`, `WII
autotest: 200 s played, quitting`, `ES: Close`, `Shutdown complete`; 0
`Invalid read`, 0 `Invalid write`, 1 `WII memguard` boot line per run, 0
`player 1 down`, 0 `the party is wanted`.  The scripted chase is not
deterministic (4 of 6 runs of this build took down the first suspect); the two
final runs are the consecutive successes.  Host tests (`wii_shift_chase_test`
and the five REVC-48 tests) all exit 0.  Release build from `c2fd3528` with
`REVC_WII_MEMSET_GUARD=OFF` and 0 `__wrap_` symbols: raw ELF SHA256
`737c1c9e00e48c8010d59fddcffff1455e4c8b315d6f6cd28996f3605d820787`, raw
loadable image
`7fd17e9742ca2e8b2f1347673599e192f3b57f17f64e24701587cda7e3ee61d1`,
**normalized loadable image
`6408761386aa582ccc6899ce154516ea65c228e0045dc601cb7e0897cc6eeaac`**.

## REVC-50: the dance-off plays with chip hits, and the chip picker offers every prompt

The last documented dance-off gap was a round with chip hits and a winner.
It now completes end to end under hidden muted Dolphin: 66 hits, player 1
wins, a trophy and a payout.  Full logs, commands and release hashes are in
`DOLPHIN-DEBUGGING.md`, "The dance-off with chip hits, and the chip that was
never asked for (REVC-50)".

- **The chip picker could never ask for the nod.**  `DancePickPrompt` in
  `src/core/CoopModes.cpp` called `CGeneral::GetRandomNumberInRange(0, count -
  1)`.  That helper (`src/core/General.h`) returns `low + (high -
  low)*(GetRandomNumber()/float(MYRAND_MAX + 1))` truncated, so its high
  bound is never returned -- the convention every other caller relies on (the
  cop shift asks for `(0, ARRAY_SIZE(kCaseCars))`).  With all three prompts
  free (`count = 3`) the roll could only be 0 or 1, so the nod (`DANCE_TWO`)
  was never offered on a clean pad; with two free (`count = 2`) only the first
  free prompt was ever offered.  The choice now lives in
  `src/core/DancePrompt.h` (`DancePickPromptFromRandom`), which maps the raw
  random value over `0..MYRAND_MAX` across all `count` free prompts.  A
  host test, `tests/wii_dance_prompt_test.cpp`, checks every free mask, the
  roll boundaries and the full random range (including that the top roll
  picks the nod).  `FinishDance` now also logs
  `WII coop: dance-off prompts jump=%d duck=%d nod=%d`; the final runs show
  `jump=94 duck=94 nod=108` (74 beats times 4 players).
- **Scripted input support for a rhythm round.**  `src/wii-port/WiiPad.cpp`
  gained the `taps <start_ms> <end_ms> <player> <period_ms> <on_ms>
  <buttons>` step and the `dancehit <start_ms> <end_ms> <player> <period_ms>
  <on_ms>` step; `CCoopModes::GetDancePrompt(player)` returns the chip a player
  is being shown so `dancehit` presses only that button (jump = `Square`,
  duck = `LeftShock`, the nod = `Triangle`).  `input-script-dance-off-hits.txt`
  (SHA256
  `B1CC33D024AC99A74E3F1FAF22E75BDFE54E03EE62BD95A376E58FD2202FE829`) is
  the REVC-46 menu route plus `dancehit 29000 96000 1 120 30`.

Final evidence (`dolphin-revc50-final1.log` and
`dolphin-revc50-final2.log`, two consecutive hidden muted Dolphin runs of the
debug build from `a22d0d5b`, `autotest.txt` `4 140`, both exit 0):
`menu minigame 4 armed`, `OCEAN BEACH venue at 540 -1400`, `lobby armed for
mode 4`, `dance-off on`,
`WII input: step 23 (player 1) at t=29260`,
`camera players=4 sep=11.3 ... target=540,-1400,13`,
`WII coop: dance-off, 66 hits`,
`WII coop: dance-off prompts jump=94 duck=94 nod=108`,
`WII coop: player 1 has won 1 mode(s)`,
`WII coop: dance-off to player 1, +$1132`,
`WII coop: dance-off off (over)`, `WII autotest: 140 s played, quitting`,
`WII game boot: exiting`, `ES: Close`, `Shutdown complete`; 0 `Invalid read`,
0 `Invalid write`, 0 `PANIC`/`CoreTiming.*assert`.  The 66 hits at $2 each are
$132 plus the 4-player pot of $1000, which is the logged `+$1132`.  Both
final runs gave identical counts; the prompt sequence is random and the hit
count depends on frame timing in general.  All seven host tests
(`wii_rc_result_test`, `wii_pitch_spot_test`, `wii_memguard_test`,
`wii_venue_search_test`, `wii_run_target_test`, `wii_shift_chase_test`,
`wii_dance_prompt_test`) exit 0.  Release build from `a22d0d5b` with
`REVC_WII_MEMSET_GUARD=OFF` and 0 `__wrap_` symbols: raw ELF SHA256
`1c34b69653e34092bae1a006adc215ba6a9bc89a395f09466b0e6030e5e11a07`, raw
loadable image
`874166c2f4672897e6cac50236e0be9351ff52ca9e9b5c27e7622b72b3459b3f`,
**normalized loadable image
`c2593a99b0fd06c6509c4f5012dd1d0769feaf2269fbe08b8a76b2f64a28dc93`**.

## REVC-51: the minigame arena is cleared of traffic and pedestrians

The sixth-pass "Still to look at" item: a mode played in the middle of the
city had the city in it.  When one of the six arena modes starts, the ordinary
vehicles and pedestrians inside its ring are removed; the game's population
manager keeps running and puts new ones back outside the ring and after the
mode ends.  Full logs, commands and release hashes are in
`DOLPHIN-DEBUGGING.md`, "Clearing the minigame arena (REVC-51)".

- **The rule lives in `src/core/ArenaClear.h`, host-tested in
  `tests/wii_arena_clear_test.cpp`.**  `ArenaClearRadius(mode)` returns the
  mode's own ring: Bloodring derby `kDerbyRadius` 14 m, toy race `kRcRadius`
  16 m, dance-off `kDanceFloor` 8 m, cops & robbers `kCnRArena` 34 m, Caddy
  football `kPitchRingRadius` 19.5 m, King of the Hill `kKothRadius` 12 m.
  The cop shift and the smuggling run are whole-city jobs with no ring and
  clear nothing (radius 0).  `ArenaInRing(x, y, ...)` is a 2D circle with the
  centre and the edge itself inside.  `ArenaShouldRemoveVehicle` removes a
  vehicle only when it is inside the ring, is not a mode vehicle
  (`MISSION_VEHICLE`, `PERMANENT_VEHICLE`, `CCoopModes::IsModeVehicle`), is not
  a player's vehicle (occupied or being entered), has no `MISSION_CHAR` /
  `UNK_CHAR` occupant, and `CVehicle::CanBeDeleted()` agrees.
  `ArenaShouldRemovePed` removes a ped only when it is inside the ring, is not
  a player, is not a `MISSION_CHAR` / `UNK_CHAR` ped, is not riding in a kept
  vehicle, and `CPed::CanBeDeleted()` agrees.
- **Code seams in `src/core/CoopModes.cpp`.**  `ClearArena(centre, radius)`
  (line 1229) logs the before counts, walks the vehicle pool and then the ped
  pool, removes only what the rule allows through `CPopulation::RemovePed` and
  `CWorld::Remove` + `CWorld::RemoveReferencesToDeletedObject` + `delete` (the
  engine's destructors, so `CCarCtrl::UpdateCarCount` and
  `CPopulation::UpdatePedCount` keep the counters exact), logs
  `WII coop: arena cleared cars=%d peds=%d` and the after counts.
  `ClearArenaForMode(mode, centre)` (line 1318) maps the mode to its ring;
  `ArenaModeEnded(now)` (line 1331) logs the counters when the mode turns off
  and `UpdateArenaRefill(now)` (line 1340, called from `CCoopModes::Update` at
  line 8988) logs them again 5 s later.  `static_assert`s at lines 84-91 tie
  the helper's mode numbers to `CCoopModes::eMenuMode`.  The clear is called at
  the end of `StartDerby`, `StartPitch`, `StartKothAt`, `StartRc`, `StartDance`
  and `StartCnR`, so it uses the final ring centre on both the world-gesture
  path (through the lobby) and the menu path (after the venue teleport), and a
  cancelled or timed-out lobby leaves the world untouched.  The end of each of
  those six modes calls `ArenaModeEnded`; `CCoopModes::Init` resets the arena
  state.
- **What the final runs showed.**  The two consecutive final runs of the
  existing dance-off route (`input-script-dance-off-hits.txt`, `autotest.txt`
  `4 140`, debug build from `044a91ce`) start, clear (0 cars, 0 peds at the
  empty Ocean Beach venue), play the whole round with 61 hits, player 1 wins
  and gets +$1,132, then end and log the counters at mode end and 5 s later;
  both exit 0 with 0 `Invalid read` / `Invalid write`.
- **The city run cleared the parked car and one pedestrian, and the mode then
  played normally.**  The gesture-started dance-off in the city
  (`input-script-dance-off-city.txt`, `autotest.txt` `4 160`,
  `dolphin-revc51-finalcity1.log`) logged
  `WII coop: dance-off on`,
  `WII coop: arena before clear cars=9 peds=14 (traffic random=4 parked=1 mission=1 law=1, total peds=10)`,
  `WII coop: arena cleared cars=1 peds=1`,
  `WII coop: arena after clear cars=8 peds=13 (traffic random=4 parked=0 mission=1 law=1, total peds=10)`,
  `WII coop: dance-off, 2 hits`, `WII coop: dance-off to player 1, +$1004`,
  `WII coop: dance-off off (over)`,
  `WII coop: arena at mode end cars=8 peds=14 (traffic random=4 parked=0 mission=1 law=0, total peds=10)`,
  `WII coop: arena refilled cars=8 peds=13 (traffic random=4 parked=0 mission=1 law=0, total peds=9)`.
  The removed vehicle was the parked one (`parked` 1 -> 0); random traffic
  stayed at 4 and the ped pool went from 13 to 14 during the round (the
  population manager spawned a ped after the clear).  Exit 0.
- **Another mode and the mode-vehicle protection.**  King of the Hill from the
  menu (`input-script-koth.txt`, `dolphin-revc51-finalkoth1.log`) logged
  `WII coop: arena before clear cars=9 peds=18 (traffic random=4 parked=1 mission=1 law=0, total peds=11)`,
  `WII coop: arena cleared cars=0 peds=0` on the empty airport apron, completed
  the 90 s round (`WII coop: king of the hill to player 1, +$1000 (89990 ms held)`),
  and ended with `WII coop: king of the hill off (over)` and the end/refill
  logs; exit 0.  The Bloodring derby from the menu
  (`dolphin-revc51-derbymenu1.log`) has four Bloodring Bangers plus the party
  inside the 14 m ring at start and logged
  `WII coop: arena before clear cars=13 peds=17 (traffic random=4 parked=1 mission=5 law=0, total peds=11)`
  and `WII coop: arena cleared cars=0 peds=0`: the mode's loaners and the
  party's peds were left alone.  Exit 0.
- **Host tests.**  All eight pass, including the new
  `tests/wii_arena_clear_test.cpp` (`arena clear tests: all passed`).
  Compiled with `g++ -std=c++17 -Wall -Wextra`.

Release identity at REVC-51, built from code commit `044a91ce` with
`REVC_WII_MEMSET_GUARD=OFF`, 0 `__wrap_` symbols and no "WII memguard" string:
ELF 37,376,428 bytes, raw ELF SHA256
`d3ca4e20b4e3189674541658a6f12347aa141494093c0fdc46a5f1f809af6ecf`;
raw loadable image SHA256
`58292e94b12d473664796e18a524ef3f31813f922b862aeb594067bf6aa78292`;
**normalized loadable image SHA256
`e166d9e3636f69b1d79d55f4a07c75ce71c6f5116a00c48ca26019884a0dc677`**
(5,430,028 bytes); converted DOL 5,430,288 bytes, MD5
`3525F98B34C3A04BAB8C040BC230F72F`, SHA256
`6F37C459AE93AD59387C83980BCF027CA013942536A3E4A591EB8CE8FAD7B195`.

## REVC-52: the Pay'n'Spray and the bomb shop see the whole party

The "Still to look at" item: the Pay'n'Spray and the bomb shop were player
1's, and the party is more than one person.  The garages already chose
whichever of the party's cars was inside (`CGarage::CarToWorkOn`, commit
`6df35296`), but the rest of the garage still asked player 1: whether the
player was outside, which pad to freeze, and which car and ped to except from
centring.  A partner sitting in a Pay'n'Spray with player 1 on foot outside
therefore looked, to the garage, empty the moment the door opened:
`GS_OPENEDCONTAINSCAR` went straight back to `GS_OPENED` and started the
respray again, over and over, freezing player 1's controls and never the
driver's.  Full logs, commands and release hashes are in
`DOLPHIN-DEBUGGING.md`, "The garage sees the whole party (REVC-52)".

- **The party rule lives in `src/core/GarageParty.h`, host-tested in
  `tests/wii_garage_party_test.cpp`.**  `GaragePlayerPlace` (line 24) records
  one present player: whether they are in a vehicle, and the
  `IsEntityEntirelyOutside` / `IsEntityEntirelyInside3D` answers for their
  vehicle or body.  `GaragePlayerOutside` (line 34) and `GaragePlayerInside`
  (line 40) use the vehicle when the player is in one.  `GaragePartyOutside`
  (line 49) is true only when every present player is outside; with one player
  it is the stock test.  `GaragePartyInside` (line 61) requires at least one
  player and every one entirely inside.
- **Code seams in `src/control/Garages.cpp`.**  `PartyGaragePlaces` (line 71)
  collects one place per non-nil `CWorld::Players[]` slot.
  `CGarage::IsPlayerOutsideGarage` (line 1438) and
  `CGarage::IsPlayerEntirelyInsideGarage` (line 2735) ask the helper instead of
  `FindPlayerVehicle()`/`FindPlayerPed()`.  `CGarage::CenterCarInGarage` (line
  2363) now excepts the car being worked on (`pVehicle`) and its driver
  (`PedInCarToWorkOn()`), not player 1's.  When a respray starts (line 491) or
  a bomb is fitted (line 680) the pad that is disabled is the driver's
  (`GarageFrozenPadSlot(driverSlot)` -> `CPad::GetPad`), and when the work
  finishes (lines 552 and 762) every present player's `PLAYERCONTROL_GARAGE`
  is cleared.  The wallet check and `FindPlayerPed()->m_pWanted` stay player
  1's: the wallet is the party's one wallet and the police read player 1, as
  `COUCH-COOP-DESIGN.md` says.
- **What the final runs showed.**  The script `input-script-coop-garage.txt`
  has partner 2 take the car at the spawn point, adds $2,000 to the party's
  wallet, puts player 1 on foot outside the Ocean Beach Pay'n'Spray
  (`idx=4`, `x -7.6..2.6`, `y -1261.2..-1253.7`) and warps partner 2's car
  inside it; `autotest.txt` is `2 55`.  Before the fix
  (`dolphin-revc52-before-garage.log`, ELF `b3e0ebcf...-dirty`), the garage
  restarted three times in 27 s and froze player 1 each time:

```
44:43:541 WII coop: respray on player 2's car
44:43:542 WII coop: respray froze player 1's controls
44:46:999 WII coop: garage released controls
44:49:068 WII coop: respray on player 2's car
44:49:068 WII coop: respray froze player 1's controls
44:52:352 WII coop: garage released controls
44:54:506 WII coop: respray on player 2's car
44:54:506 WII coop: respray froze player 1's controls
44:57:801 WII coop: garage released controls
```

  After the fix (`dolphin-revc52-after-garage1.log` and
  `dolphin-revc52-after-garage2.log`, ELF `89870b1d...`) there is one respray,
  the driver's controls are frozen, and the garage stays on that car with no
  further cycle while partner 2 remains inside:

```
01:01:676 WII coop: respray on player 2's car
01:01:677 WII coop: respray froze player 2's controls
01:05:331 WII coop: garage released controls
```

  Both after runs have `Invalid read` 0, `Invalid write` 0, `PANIC` 0,
  `CoreTiming.*assert` 0 and exit 0; so does the before run.
- **Host tests.**  All nine pass with `g++ -std=c++17 -Wall -Wextra`; the new
  test printed `garage party tests: all passed`.  Written first against the
  stock single-player rule in the helper, it printed
  `garage party tests: 4 failure(s)` (the partner-inside cases), then passed
  once `GaragePartyOutside`/`GaragePartyInside` asked every player.

### The IsPlayer() audit (REVC-52)

All 159 `IsPlayer()` occurrences were checked: 98 in `src/peds/Ped.cpp` and 61
in `src/peds/PedAI.cpp` (one of the 98, Ped.cpp line 2645, is a comment).
Every row below lists the exact line numbers; the counts add up to the 159.
`CPed::IsPlayer()` returns true for `PEDTYPE_PLAYER1..4`, and the player-side
code uses `GetPadFromPlayer(ped)` / `GetPlayerInfoForThisPlayerPed()`, so the
sites marked OK behave the same for every member of the party.  "Player 1 by
design" is the anchor rule in `COUCH-COOP-DESIGN.md`: the wallet is player 1's
and the police read player 1's wanted level.

**Ped.cpp (98 occurrences)**

| Function | Lines | Count | Verdict |
|---|---|---|---|
| `CPed::SetMoveAnim` | 652 | 1 | OK: leader is a player |
| `CPed::RestorePreviousState` | 807 | 1 | OK: self |
| `CPed::ScanForThreats` | 894 | 1 | OK: excludes player peds |
| `CPed::ClearLookFlag` | 1090 | 1 | OK: self |
| `CPed::MoveHeadToLook` | 1143 | 1 | OK: self |
| `CPed::ClearAimFlag` | 1237 | 1 | OK: self |
| `CPed::AimGun` | 1250, 1260, 1269 | 3 | OK: self |
| `CPed::RestoreGunPosition` | 1286 | 1 | OK: self |
| `CPed::WillChat` | 1408 | 1 | OK: stranger is a player |
| `CPed::WorkOutHeadingForMovingFirstPerson` | 1519 | 1 | OK: self, own pad (`GetPadFromPlayer` at 1522) |
| `CPed::UpdatePosition` | 1567, 1575 | 2 | OK: self (party leash / boat surface) |
| `CPed::ProcessControl` | 1833, 1906, 1937, 1942, 1970, 2159, 2166, 2199, 2223, 2236, 2330, 2385, 2449, 2481, 2497, 2569, 2645, 2653, 2771, 2818, 2860, 2914, 2931 | 23 | OK: self/target; 2645 is a comment; 2818 is under `#ifdef CAR_AIRBREAK` (not compiled); 2172-2182 use the shared `PlayerInFocus` bump timer; jump reads own pad (2386); 2653 is the per-player cancel-jack latch |
| `CPed::ProcessEntityCollision` | 2970, 3092, 3123 | 3 | OK: self |
| `CPed::PlayFootSteps` | 3324, 3334 | 2 | OK: self |
| `CPed::SetDirectionToWalkAroundObject` | 3528, 3553 | 2 | 3553 OK; 3528-3532 reads `FindPlayerPed()->m_fMoveSpeed` for any player's walk-around timer (minor; not fixed) |
| `CPed::PedSetOutCarCB` | 4108, 4118, 4135, 4186, 4197 | 5 | OK: 4135 hooker uses the shared `PlayerInFocus` wallet (player 1 by design) |
| `CPed::PedSetDraggedOutCarCB` | 4263 | 1 | OK: self |
| `CPed::PedSetInCarCB` | 4303, 4340, 4354, 4358, 4384, 4531, 4533 | 7 | OK: self; 4340 hooker uses the shared wallet (player 1 by design) |
| `CPed::AddWeaponModel` | 4589 | 1 | OK: self |
| `CPed::RemoveWeaponModel` | 4620 | 1 | OK: self |
| `CPed::SetCurrentWeapon` | 4727 | 1 | OK: self's selected slot |
| `CPed::RemoveWeaponWhenEnteringVehicle` | 4811, 4817 | 2 | OK: self's `CPlayerInfo` |
| `CPed::ReplaceWeaponWhenExitingVehicle` | 4832 | 1 | OK: self |
| `CPed::PreRender` | 4855, 4932 | 2 | OK: self |
| `CPed::Render` | 5083, 5100 | 2 | OK: self |
| `CPed::Idle` | 5194 | 1 | OK: self |
| `CPed::SetFall` | 5229, 5253 | 2 | OK: self |
| `CPed::Fall` | 5294, 5330 | 2 | OK: self |
| `CPed::SetLanding` | 5422 | 1 | OK: self |
| `CPed::SetGetUp` | 5469 | 1 | OK: self (pad 0 only in the non-player branch) |
| `CPed::SetWanderPath` | 6100 | 1 | OK: players do not wander |
| `CPed::SetEvasiveStep` | 6867, 6885 | 2 | OK: self |
| `CPed::SetEvasiveDive` | 6950, 6966, 7024, 7049 | 4 | OK: self; 7049-7050 register the crime on `FindPlayerPed()` -- law reads player 1 by design |
| `CPed::SetDie` | 7117 | 1 | OK: self |
| `CPed::AnswerMobile` | 7436 | 1 | Commented out |
| `CPed::SeekCar` | 7544, 7546, 7549, 7631, 7641 | 5 | OK: self |
| `CPed::FlagToDestroyWhenNextProcessed` | 8948 | 1 | OK: self |
| `CPed::FinishLaunchCB` | 9296, 9335 | 2 | OK: self/target |
| `CPed::SetRadioStation` | 9435 | 1 | OK: players keep their station |
| `CPed::WarpPedIntoCar` | 9481 | 1 | OK: self |
| `CPed::AttachPedToEntity` | 9554, 9560, 9572 | 3 | OK: self (mission attach; the camera mode is player 1's) |
| `CPed::PositionAttachedPed` | 9624 | 1 | OK: self |
| `CPed::Undress` | 9681 | 1 | OK: self (player 1's model change suspends the party) |

**PedAI.cpp (61 occurrences)**

| Function | Lines | Count | Verdict |
|---|---|---|---|
| `CPed::SetObjective` | 139, 327 | 2 | OK: non-player states |
| `CPed::ClearObjective` | 563 | 1 | OK: non-player wander flag |
| `CPed::UpdateFromLeader` | 657, 678 | 2 | OK: leader is a player |
| `CPed::ProcessObjective` | 897, 1100, 1226, 1265, 1544, 1745, 2001, 2015 | 8 | 897/1226/1544/1745/2001/2015 OK; 1100-1101 reads `FindPlayerPed()->m_fMoveSpeed` and 1265 uses `CPad::GetPad(0)->ArePlayerControlsDisabled()` for any player (minor; not fixed) |
| `CPed::ReactToPointGun` | 2148, 2155, 2181, 2192, 2210 | 5 | OK: self/target; 2181 sets the gun holder's own wanted level |
| `CPed::ReactToAttack` | 2233, 2240 | 2 | OK: self/attacker |
| `CPed::PedAnimDoorOpenCB` | 2592, 2602, 2705 | 3 | 2602/2705 OK; 2592 reads pad 0's controls-disabled for any player in the seat (minor; not fixed) |
| `CPed::PedAnimPullPedOutCB` | 2789 | 1 | OK: own pad (`GetPadFromPlayer` at 2794) |
| `CPed::PedAnimGetInCB` | 2856, 2869, 2919, 2935, 2946 | 5 | 2856/2919/2935 OK; 2869 reads `Pads[0]` for the accelerate/brake quick jump-in (minor; not fixed); 2946 sets wanted on `FindPlayerPed()` (law reads player 1 by design) |
| `CPed::PedAnimDoorCloseCB` | 3045 | 1 | OK: non-player |
| `CPed::PedAnimStepOutCarCB` | 3208 | 1 | OK: own pad |
| `CPed::SetCarJack` | 3684 | 1 | OK: self |
| `CPed::SetBeingDraggedFromCar` | 3759 | 1 | OK: driver is a player |
| `CPed::SetExitCar` | 4131, 4140, 4145, 4252, 4326, 4349, 4506 | 7 | OK: self/vehicle player (door callbacks read the ped's own pad) |
| `CPed::ExitCar` | 4578 | 1 | OK: player exception |
| `CPed::GetNearestDoor` | 4698, 4699 | 2 | OK: self |
| `CPed::PedSetQuickDraggedOutCarPositionCB` | 5067, 5079 | 2 | OK: driver is a player |
| `CPed::PedSetDraggedOutCarPositionCB` | 5156, 5172, 5184 | 3 | 5156/5172 OK; 5184 reads `FindPlayerPed()->m_carInObjective` for an NPC stealing the car (minor; not fixed) |
| `CPed::SetEnterTrain` | 5311 | 1 | OK: self |
| `CPed::RegisterThreatWithGangPeds` | 5443, 5455 | 2 | OK: attacker is a player (the 5427/5429 `FindPlayerPed()` tests are mission-friend/gang-7 anchor checks) |
| `CPed::Duck` | 5925 | 1 | OK: self |
| `CPed::KillCharOnFootArmed` | 6405, 6428, 6441, 6460, 6524 | 5 | 6405/6441/6524 OK; 6428-6442 read `FindPlayerPed()->m_pWanted` (law reads player 1 by design); 6460 uses pad 0 for controls-disabled (minor; not fixed) |
| `CPed::KillCharOnFootMelee` | 6681, 6742, 6775, 6814 | 4 | 6681/6742/6814 OK; 6710-6723 read `FindPlayerPed()->m_pWanted` (by design); 6775 uses pad 0 for controls-disabled (minor; not fixed) |

**Garage checks (`src/control/Garages.cpp`, the fixed seam)**

| Check | Lines | Before | REVC-52 |
|---|---|---|---|
| `CGarage::IsPlayerOutsideGarage` | 1436 | `FindPlayerVehicle()`/`FindPlayerPed()` -- player 1 only | **Fixed:** `PartyGaragePlaces` + `GaragePartyOutside` ask every present player (vehicle if in one) |
| `CGarage::IsPlayerEntirelyInsideGarage` | 2733 | player 1's vehicle/body only (no callers in `src/`) | **Fixed:** `PartyGaragePlaces` + `GaragePartyInside` |
| `CGarage::CenterCarInGarage` | 2361 | excepted `FindPlayerVehicle()` / `FindPlayerPed()` | **Fixed:** excepts `pVehicle` and `PedInCarToWorkOn()` |
| respray freeze / release | 491, 552 | `CPad::GetPad(0)` | **Fixed:** freezes the driver's pad; releases `PLAYERCONTROL_GARAGE` on every player |
| bomb shop freeze / release | 679, 762 | `CPad::GetPad(0)` | **Fixed:** freezes the driver's pad; releases `PLAYERCONTROL_GARAGE` on every player |
| respray/bomb shop money and ignored-by-cops | 485, 668, 492, 680 | `CWorld::Players[PlayerInFocus].m_nMoney`, `FindPlayerPed()->m_pWanted` | Player 1 by design: shared wallet, police read player 1 |
| garage camera / rotated-door collision | 412-420, 435-450 | `FindPlayerVehicle()` / `FindPlayerPed()` | Cosmetic only; not changed |
| `CGarage::IsStaticPlayerCarEntirelyInside` | 1273 (used at 1007) | player 1's car | Used by `GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR` (mission garage), not the Pay'n'Spray or bomb shop; not changed |

Related non-`IsPlayer()` player-1 reads left alone (same audit): `Ped.cpp`
2172-2182 (shared bump-car timer), 4330-4331 (bus fare credited to the shared
wallet), 8827/8909/8995 (sunbathers and the hooker solicit read
`FindPlayerPed()`).  And `PedFight.cpp:3492` has the same pad-0
controls-disabled read outside the two files audited here.

Release identity at REVC-52, built from code commit `89870b1d` with
`REVC_WII_MEMSET_GUARD=OFF`, 0 `__wrap_` symbols and no "WII memguard" string:
ELF 37,390,900 bytes, raw ELF SHA256
`233963de3256338d22f60f9d3ddb148ace343298b69b3abbffee58e6435989e1`;
raw loadable image SHA256
`47842e5bb1cec194d01528ca83993e8006659f1a3d9f539d8a3cb2e246f66a88`;
**normalized loadable image SHA256
`51e7d2f01675c5e7b140f79470aac052eeec65343a35f299e793fe9d99cfd14c`**
(5,431,932 bytes); converted DOL 5,432,208 bytes, MD5
`3F1D9B726EF66E4EFB8A298D5D9B9463`, SHA256
`EEF8A379D8B535DD48E672C38E9B8D58F8438980562A98B7FAA89F2D931AAB63`.

## REVC-53: the party's own pads in car entry and combat

The REVC-52 `IsPlayer()` audit left six player-1 pad reads in the car-entry and
combat callbacks, plus several minor player-1 state reads.  In a party, a
partner's car entry read player 1's controls and player 1's accelerate/brake,
and a combat callback watching a partner read player 1's controls.  Full logs,
commands and release hashes are in `DOLPHIN-DEBUGGING.md`, "The party's own
pads in car entry and combat (REVC-53)".

- **The party rule lives in `src/core/PartyPad.h`, host-tested in
  `tests/wii_party_pad_test.cpp`.**  `PartyPadSlot` (line 23) is the mapping the
  engine already has in `GetPadIndexFromPlayer` (`src/peds/PlayerPed.cpp` lines
  68-79): player slot 0 (player 1, `PEDTYPE_PLAYER1`) is pad 0, player slots
  1..3 (`PEDTYPE_PLAYER2..4`) are `PAD_COOP..PAD_COOP3` (2..4), and a
  non-player is -1.  Pad 1 is the engine's debug pad (`PAD2`) and belongs to no
  player.  `PedAI.cpp` line 44 has
  `static_assert(PAD_COOP == 2, "PartyPad.h expects PAD_COOP to be pad slot 2")`
  so the helper and the engine cannot drift.  The pure decisions are
  `PartyDoorOpenAborts` (line 36), `PartyQuickJumpIn` (line 45),
  `PartyTargetControlsDisabled` (line 58), `PartyLeaveCarCanExit` (line 66),
  `PartyEnterCarCanRestore` (line 74), `PartyPlayerInfoSlot` (line 83) and
  `PartyFirstPlayerSlot` (line 95).
- **The six reported pad-0 reads, fixed with the engine's own lookup
  (`GetPadFromPlayer`).**
  - `PedAI.cpp` `CPed::PedAnimDoorOpenCB` lines 2628-2633: the seated player's
    own pad (`GetPadFromPlayer((CPlayerPed*)pedInSeat)`) is read through
    `PartyDoorOpenAborts`, instead of `CPad::GetPad(0)`.
  - `PedAI.cpp` `CPed::PedAnimGetInCB` lines 2907-2913: the entering player's
    own pad (`GetPadFromPlayer((CPlayerPed*)ped)`) is read through
    `PartyQuickJumpIn`, instead of `Pads[0]`.  A successful quick jump-in logs
    `WII coop: quick jump-in player=%d` (1-based player number from
    `CCoop::GetPlayerIndex(ped) + 1`).
  - `PedAI.cpp` `CPed::KillCharOnFootArmed` line 6501 and
    `CPed::KillCharOnFootMelee` line 6817: `m_pedInObjective`'s own pad through
    `PartyTargetControlsDisabled`, instead of `CPad::GetPad(0)`.
  - `PedFight.cpp` `CPed::ProcessEntityCollision` line 3493: `collideWith`'s own
    pad through `PartyTargetControlsDisabled`, instead of `CPad::GetPad(0)`.
- **The other minor player-1 reads, fixed where the player was the wrong one.**
  - `PedAI.cpp` line 1132 (`ProcessObjective`, follower speed): the leader's own
    `m_fMoveSpeed` instead of `FindPlayerPed()->m_fMoveSpeed`.
  - `PedAI.cpp` line 1296 (`OBJECTIVE_ENTER_CAR` at range): the entering
    player's own controls-disabled via `PartyEnterCarCanRestore` instead of pad
    0.
  - `PedAI.cpp` lines 1883-1885 (`OBJECTIVE_LEAVE_CAR`): the player's own
    accelerate via `PartyLeaveCarCanExit`, instead of `FindPlayerPed() != this
    || !CPad::GetPad(0)->GetAccelerate()` (which let a partner leave while
    holding accelerate and held player 1 on a partner's pad).
  - `PedAI.cpp` lines 368-374 (`SetObjective`, mission passenger enter-car
    timer): the vehicle driver's pad when the driver is a player, else pad 0,
    instead of `CPad::GetPad(CWorld::PlayerInFocus)`.
  - `PedAI.cpp` line 2481 (`PedAnimAlignCB`, cop pulling a rider off a bike):
    any player (`pedToDragOut->IsPlayer()`), not just `FindPlayerPed()`.
  - `PedAI.cpp` lines 2018-2027 and `Ped.cpp` lines 4386-4398 (bus fare): the
    bus check looks at every present player and the fare is credited to the
    player actually in the bus, not always player 1.
  - `PedAI.cpp` `AnyPlayerWantsCar` (line 51, used at lines 5126 and 5230): an
    NPC deciding whether a player is trying to enter a car checks every
    player's `m_carInObjective`, not only player 1's.
  - `Ped.cpp` lines 2214-2239 (car-bump timer): the `CPlayerInfo` of the bumping
    player, or of a player in the bumped car, instead of always
    `CWorld::Players[CWorld::PlayerInFocus]`.
  - `Ped.cpp` lines 3586-3590 (`SetDirectionToWalkAroundObject`): this
    player's own `m_fMoveSpeed`, not `FindPlayerPed()->m_fMoveSpeed`.
  - `Ped.cpp` helpers `FindPlayerVehicleApproaching` (line 53) and
    `NearestPlayerPed` (line 78), used at lines 8893, 8966 and 9059: sunbathers
    watch every player's car and threaten the nearest player; the hooker says
    her line to the player in the car, not only player 1.
- **Seat entry audited for partners.**  `PedSetInCarCB` (`Ped.cpp` 4346-4600),
  `SeekCar` (`Ped.cpp` 7553-7680), `PedAnimDoorOpenCB`, `PedAnimGetInCB`,
  `PedAnimStepOutCarCB` and `PedAnimAlignCB` were checked for player-1 reads.
  The fixes above cover the pad reads, the bus fare, the cop bike-drag flag and
  the NPC steal check; the remaining player-1 reads in these functions are
  shared wallet/hooker state (`PlayerInFocus` at `Ped.cpp` 4194-4199,
  4407-4410, 9089; `PedFight.cpp` 1035, 2733, 2746, 3151, 3164, 3217-3218,
  3261-3262), the shared wanted level/law reads (`PedAI.cpp` 6471-6483, 6700,
  6753-6765), the non-player branch of `SetGetUp` (`Ped.cpp` 5537) and the
  "no player driver" fallbacks (`PedAI.cpp` 374, `PedFight.cpp` 3755).  The
  `PedSetInCarCB` random-char check at `Ped.cpp` 4500 (`ped !=
  FindPlayerPed()`) only runs for `RANDOM_CHAR`; partner peds are set
  `CharCreatedBy = MISSION_CHAR` in `Coop.cpp` line 1410.  These shared
  reads are kept as player 1 by design (the wallet and the police are player
  1's, as `COUCH-COOP-DESIGN.md` says).
- **What the final runs showed.**  The hidden Dolphin runs used the existing
  `warp` step to put partner 2 on the driver's side of the spawn car
  (`79.9,-873.9`; the car is at `81.3,-871.8`), then pressed Triangle on
  partner 2.  Before the fix (`dolphin-revc53-before-jump-p2accel.log` and
  `dolphin-revc53-before-jump-p1accel.log`, ELF banner
  `e63c1810db4cdb4dcbdbf58c87ac0c468bd774bb-dirty`, stock quick jump-in plus the
  new log line): partner 2 holding accelerate produced **no**
  `quick jump-in` line, while player 1 holding accelerate produced
  `WII coop: quick jump-in player=2` for partner 2's entry.  After the fix
  (`dolphin-revc53-after-jump-p2accel.log` and
  `dolphin-revc53-after-jump-p1accel.log`, ELF banner
  `7e6a45c6fb1addcf0097824eb3261e6662a61b45`): partner 2 holding accelerate
  produced `WII coop: quick jump-in player=2`, and player 1 holding accelerate
  produced no quick jump-in (partner 2 still entered normally, `veh=1`).  All
  four logs have `Invalid read` 0, `Invalid write` 0, `PANIC` 0,
  `CoreTiming.*assert` 0 and exit 0.
- **Host tests.**  All ten pass with `g++ -std=c++17 -Wall -Wextra`
  (`-I src/core`, plus `-I src/wii-port` for the memguard test); the new test
  printed `party pad tests: all passed`.  Against the stock single-player
  mapping (`PartyPadSlot` always 0) the new test printed
  `party pad tests: 13 failure(s)` and exited 1.

Release identity at REVC-53, built from code commit `7e6a45c6` with
`REVC_WII_MEMSET_GUARD=OFF`, 0 `__wrap_` symbols and no "WII memguard" string:
ELF 37,400,680 bytes, raw ELF SHA256
`dd78c6979bd9c9fd90117ef9dbdb54887262ab8665ae3eaeda66c404e3f23636`;
raw loadable image SHA256
`8e1d26f4ba991e95c747cc49b988bbf935a55d61cb98cf8b61512b8ff9b06f5d`;
**normalized loadable image SHA256
`f0c4f132355289ae50d0d7b9f4542a2468315506e9be0021d8c639832110ad13`**
(5,433,300 bytes); converted DOL 5,433,584 bytes, MD5
`90B222F37056455B27702101DB072934`, SHA256
`7F03E3F6C7A61247E663ACE210C3C376706698E1DBEBE43581BEE760F54BBFAC`.

## REVC-54: the co-op death/arrest flow, and the post-REVC-53 sweep

The last "Not covered" item was the co-op death/arrest flow.  This audit read
every case (player 1 and partner, wasted and busted, free roam, each minigame,
in a vehicle, in a mission), re-checked the two open "Still to look at" items
(the arrest path in King of the Hill, and the minigames' arming gestures), and
ran the standing post-unit sweep over REVC-50..REVC-53 (mutation audit of the
four new host tests, cross-check of every numeric claim, and a look for more
partner-hostile sites).

### What happens on death and arrest

| Case | What the code does |
|---|---|
| **Player 1 wasted, free roam** | `CGameLogic::Update` `WBSTATE_PLAYING` (GameLogic.cpp:179-186) calls `CPlayerInfo::KillPlayer()` (PlayerInfo.cpp:814-823) -> `WBSTATE_WASTED`, 4 s (`0x1000`), `- $100` and clear weapons unless hospital-free, eject from vehicle (`GameLogic.cpp:221-231`), hospital respawn via `RestorePlayerStuffDuringResurrection` (`GameLogic.cpp:425-479`).  The co-op session is switched off for the 4 s: `CCoop::SessionBlocker` returns "player 1 down" (`Coop.cpp:1526-1563`), `CCoop::Update` logs `WII coop: session off: player 1 down` (2299-2301) and removes every partner with `reset = true` (2371-2373) so their arsenal resets to player 1's now-empty one.  On respawn the session comes back on and partners respawn beside player 1 (2818-2825). |
| **Player 1 busted, free roam** | Same session shutdown: `CGameLogic` calls `CPlayerInfo::ArrestPlayer()` (PlayerInfo.cpp:826-836) -> `WBSTATE_BUSTED`, 4 s, money taken by wanted level (GameLogic.cpp:301-327), clear weapons, eject from vehicle (329-340), police-station respawn.  Partners are removed and return beside player 1 with player 1's weapons. |
| **Player 1 wasted/busted, any minigame except Koth** | `SessionBlocker` "player 1 down" -> `ms_bRunning = false` -> each mode's `if(!CCoop::PairActive()) End*("session")` (CoopModes.cpp:2861-2862 run, 4015-4016 derby, 4904-4905 pitch, 6016-6017 RC, 6475-6476 dance, 6845-6846 CnR, 9027-9028 shift).  The mode's own cleanup runs, the engine respawns player 1 and the session comes back without the mode. |
| **Player 1 wasted/busted, King of the Hill** | Suppressed while the hill is active and unfinished: `CGameLogic` only calls `KillPlayer()`/`ArrestPlayer()` when `!CCoopModes::KothLeadDown()` (GameLogic.cpp:184-185, 194-195).  `KothLeadDown()` uses `DeathFlowKothLeadDown` (CoopModes.cpp:9304-9317, DeathFlow.h:23-29) and is true for dead **or** arrested.  `SessionBlocker` keeps the session on (Coop.cpp:1555-1557), the arrest camera is skipped (Camera.cpp:1418-1419), `UpdateKoth` counts 4 s (CoopModes.cpp:5554-5565) and calls `ReviveKothLead()` (5433-5470), which restores the body at a safe spot beside the car or the hill centre, clears the arrest state to `PED_IDLE`, and now also clears the handbrake on a `STATUS_PLAYER_DISABLED` driver car (5454-5456).  The round continues.  After the bell `KothLeadDown()` is false and the ordinary engine flow is back. |
| **Player 1 wasted/busted, in a vehicle** | In free roam or a non-Koth mode the engine's `WBSTATE_WASTED`/`WBSTATE_BUSTED` block ejects player 1 from the vehicle (GameLogic.cpp:221-231, 329-340) and marks it abandoned.  In Koth `ReviveKothLead()` detaches player 1 from the car first (5439-5458). |
| **Player 1 wasted/busted, in a mission or cutscene** | The co-op session is already off (`SessionBlocker` returns "mission"/"cutscene" before the down check); partners were removed with `carry = true`; the engine's ordinary single-player wasted/busted flow runs.  Nothing co-op is left to end. |
| **Partner wasted, free roam** | `CCoop::Update` (Coop.cpp:2512-2592) sets `s_downTime`, tells the down notice, and offers the 2 m / 1 s proximity revive (`SomeoneCanRevive` 1156-1171, hold 2551-2570).  If nobody revives, after 10 s (`kDownedBleedMs`, Coop.cpp:97) `RemovePartner(player, "wasted", false)` deletes the body, and `SpawnPartner` brings them back beside player 1. |
| **Partner busted, free roam** | Same down branch with `busted = true`: no down notice and no proximity revive; after 10 s `RemovePartner(player, "busted", false)` and respawn beside player 1.  A busted driver's vehicle is unfrozen/abandoned on removal (`RemovePartner` 1117-1125); a busted passenger's vehicle is now handed back to another player at the wheel immediately (2538-2552) instead of staying frozen for the whole bleed-out. |
| **Partner wasted/busted, King of the Hill** | `UpdateKoth` calls `CCoop::ReviveDownedPlayer(i)` (CoopModes.cpp:5566-5574; Coop.cpp:3047-3068) at 4 s, bringing them back at the body via `FindReviveSpot`.  Fixed in REVC-54: the generic bleed-out in `CCoop::Update` no longer removes the body first (see below). |
| **Partner wasted/busted, other minigames** | Generic 10 s bleed-out then respawn beside player 1.  Modes now treat downed/arrested players as out of competition: derby (CoopModes.cpp:4066-4069), toy race (6149-6150), dance-off (6493-6496); Cops & Robbers already drops the case from a downed carrier (6837-6841) and skips them in pickup/bust; King of the Hill already skips them in scoring (5611, 5640). |

### The three requested questions

1. **"The arrest path still ends the hill, where the death path does not"** (the old "Still to look at" line): **stale text**, not a live bug.  It was fixed by commit `74a21ec2` ("coop: an arrest is not the end of a round") and is still present at HEAD: `KothLeadDown()` covers `PED_ARRESTED` through `DeathFlowKothLeadDown` (CoopModes.cpp:9304-9317, DeathFlow.h:23-29), `CGameLogic` suppresses both `KillPlayer` and `ArrestPlayer` (GameLogic.cpp:184-185, 194-195), `SessionBlocker` exempts it (Coop.cpp:1555-1557), `Camera.cpp:1418-1419` suppresses the arrest camera, and `UpdateKoth`/`ReviveKothLead` bring player 1 back (CoopModes.cpp:5433-5470, 5554-5565).  Fresh hidden Dolphin evidence in `dolphin-revc54-before-koth-down.log` and `dolphin-revc54-after-koth-down.log`: player 1 down at t≈55 s and arrested at t≈73 s both logged `WII coop: king of the hill player 1 back`, with 0 `session off`, 0 `Invalid read/write`, 0 `PANIC`, exit 0.  The line is now marked settled in "Still to look at".
2. **"Not covered: death/arrest flow"**: audited in the table above.  Real bugs found are below; all fixed with pure helpers and host tests.
3. **Arming gestures in traffic**: **a real issue remained** even after the 0.6 s horn / 1.0 s brake holds.  The press clock started while the car was still moving, so braking to a stop at a light and keeping the brake down (or honking while coasting to a stop) armed the card; the derby also lacked a spent latch.  The toy race's jump and the dance-off's duck were plain taps, so two players hopping/running together near each other armed them.  Fixed: `src/core/ArmGesture.h` (`ArmHoldEligible`, `ArmGestureHoldStep`, `ArmTapEligible`), used by `UpdatePitch` (CoopModes.cpp:4836-4910), `TryStartDerby` (3931-4010), `TryStartRc` (5923-5975) and `TryStartDance` (6412-6468).  A held press now has to begin while the party is already parked and gathered and is spent until released; a tap is only read from a party standing on foot, at rest (`kGestureRestSpeed`, 1.5 m/s, line 368), gathered, not wanted and out of cooldown.  The ready-up card still waits for both players to press A.

### Real bugs found and fixed in REVC-54

1. **King of the Hill's partner revive was preempted by the generic bleed-out.**  `CCoopModes::DownedBleedMs` makes the generic partner clock 4 s in the hill, the same as `kKothReviveMs`, and `CCoop::Update` (Game.cpp:1101) runs before `CCoopModes::Update` (1105).  At 4 s the generic branch removed the partner with `RemovePartner(player, "wasted" or "busted")` and respawned them beside player 1 before `UpdateKoth` could call `ReviveDownedPlayer` at the body.  Evidence before: `WII coop: player 2 out (wasted)` and `WII coop: player 2 out (busted)` in `dolphin-revc54-before-koth-down.log`; after: both are `WII coop: player 2 out (king of the hill)` in `dolphin-revc54-after-koth-down.log`.  Fixed with `DeathFlowDownedPartnerTick` (DeathFlow.h:45-56), `CCoopModes::ModeOwnsDownedRevive()` (CoopModes.cpp:9319-9326), `CCoop::Update` down branch (Coop.cpp:2573-2591) and `UpdateKoth` only clearing `downSince` when `ReviveDownedPlayer` succeeds (CoopModes.cpp:5569-5571).
2. **An arrested partner counted as somebody who could revive a downed teammate.**  `SomeoneCanRevive` (Coop.cpp:1156-1171) skipped `DyingOrDead()` but not `PED_ARRESTED`.  Fixed with `DeathFlowCanReviveOther` (DeathFlow.h:60-64) at Coop.cpp:1164.
3. **Downed or arrested players still competed in three modes.**  The derby's `running[]` (`CoopModes.cpp:4066-4069`), the toy race's lap loop (6149-6150) and the dance-off's `onFloor[]` (6493-6496) did not ask whether the player was dying/dead/arrested.  A downed partner could hold a derby round open or win it, advance an RC lap, or be offered dance chips and have their presses scored while lying dead.  Fixed with `DeathFlowPlayerCompetes` (DeathFlow.h:68-72).
4. **A partner arrested as a passenger froze the driver's car for the whole bleed-out.**  `CCopPed::SetArrestPlayer` (CopPed.cpp:109-159) freezes any vehicle an arrested ped is in (`bIsHandbrakeOn`, `STATUS_PLAYER_DISABLED` at 151-156).  The release existed only in `RemovePartner` at the end of the bleed-out (Coop.cpp:1126-1140); another player at the wheel was frozen for 4 s in the hill or 10 s in free roam.  Fixed with `DeathFlowReleaseArrestedPassengerCar` (DeathFlow.h:78-84), called on first observation of the busted partner (Coop.cpp:2538-2552) and in `RemovePartner` (1130-1140).
5. **REVC-52 host-test gap: centre and driver-pad rules had no host test.**  The committed `tests/wii_garage_party_test.cpp` covered `GaragePartyOutside`/`GaragePartyInside` only; reverting `CenterCarInGarage`'s exception or the driver's-pad selection would not have failed any host test.  Strengthened: `GarageCentreException` and `GarageFrozenPadSlot` in `GarageParty.h` (lines 77-96), used in `Garages.cpp` (`CenterCarInGarage` 2365-2367, respray 490-491, bomb shop 679-680), and six new assertions in the test (centre exception car/ped/fallback, frozen pad slots 0..3 plus fallbacks).
6. **Minor stale comments:** `CoopModes.h` KothLeadDown comment said "False for the arrest path" while the code returned true for arrest; corrected in this commit.  `Hud.cpp:457` still says "An arrested partner cannot be brought back" -- left as a comment-only note; in King of the Hill they are brought back by the mode.

### Mutation audit of the REVC-50..53 host tests (and the new REVC-54 tests)

Each mutation was applied one at a time to a temporary copy of `src/core` and `tests` under `C:/Users/sherv/AppData/Local/Temp/opencode/revc54-mut` (the committed tree was not modified) and the corresponding host test was compiled with `g++ -std=c++17 -Wall -Wextra -I src/core` and run.  Every mutation produced an exit code of 1 (FAIL), and every unmutated baseline exited 0.  The "GarageParty stock" row is the combined stock `GaragePartyOutside`+`GaragePartyInside` behaviour and matches the `garage party tests: 4 failure(s)` recorded in REVC-52.

| Mutation (fix reverted) | Test | Result |
|---|---|---|
| baseline | wii_dance_prompt_test | exit=0 \| dance prompt tests: all passed |
| baseline | wii_arena_clear_test | exit=0 \| arena clear tests: all passed |
| baseline | wii_garage_party_test | exit=0 \| garage party tests: all passed |
| baseline | wii_party_pad_test | exit=0 \| party pad tests: all passed |
| baseline | wii_death_arrest_test | exit=0 \| death/arrest tests: all passed |
| baseline | wii_arm_gesture_test | exit=0 \| arm gesture tests: all passed |
| REVC-50 picker: roll over count-1 (stock) | wii_dance_prompt_test | exit=1 \| dance prompt tests: 9 failure(s) |
| REVC-51 ring radius: derby 14 -> 13 | wii_arena_clear_test | exit=1 \| arena clear tests: 1 failure(s) |
| REVC-51 ring boundary: <= -> < | wii_arena_clear_test | exit=1 \| arena clear tests: 8 failure(s) |
| REVC-51 vehicle canBeDeleted guard removed | wii_arena_clear_test | exit=1 \| arena clear tests: 3 failure(s) |
| REVC-51 vehicle isModeVehicle protection removed | wii_arena_clear_test | exit=1 \| arena clear tests: 3 failure(s) |
| REVC-51 vehicle hasPlayer protection removed | wii_arena_clear_test | exit=1 \| arena clear tests: 3 failure(s) |
| REVC-51 vehicle hasMissionOccupant protection removed | wii_arena_clear_test | exit=1 \| arena clear tests: 3 failure(s) |
| REVC-51 ped canBeDeleted guard removed | wii_arena_clear_test | exit=1 \| arena clear tests: 3 failure(s) |
| REVC-51 ped isPlayer protection removed | wii_arena_clear_test | exit=1 \| arena clear tests: 3 failure(s) |
| REVC-51 ped isMissionPed protection removed | wii_arena_clear_test | exit=1 \| arena clear tests: 3 failure(s) |
| REVC-51 ped inKeptVehicle protection removed | wii_arena_clear_test | exit=1 \| arena clear tests: 3 failure(s) |
| REVC-52 GaragePlayerOutside ignores vehicle | wii_garage_party_test | exit=1 \| garage party tests: 6 failure(s) |
| REVC-52 GaragePlayerInside ignores vehicle | wii_garage_party_test | exit=1 \| garage party tests: 3 failure(s) |
| REVC-52 GaragePartyOutside checks only places[0] (stock) | wii_garage_party_test | exit=1 \| garage party tests: 3 failure(s) |
| REVC-52 GaragePartyInside checks only places[0] | wii_garage_party_test | exit=1 \| garage party tests: 1 failure(s) |
| REVC-52 centre exception returns player-1 fallback | wii_garage_party_test | exit=1 \| garage party tests: 2 failure(s) |
| REVC-52 frozen pad always pad 0 | wii_garage_party_test | exit=1 \| garage party tests: 3 failure(s) |
| REVC-53 PartyPadSlot always 0 (stock) | wii_party_pad_test | exit=1 \| FAIL: pad slot of player 2 is PAD_COOP (2)<br>FAIL: pad slot of player 3 is PAD_COOP2 (3)<br>FAIL: pad slot of player 4 is PAD_COOP3 (4)<br>FAIL: no pad slot for non-player -1<br>FAIL: no pad slot for slot 4<br>FAIL: door open: partner 4 disabled in the seat aborts<br>FAIL: quick jump-in: partner 2 accelerate on own pad triggers<br>FAIL: quick jump-in: partner 3 brake on own pad triggers<br>FAIL: quick jump-in: player 1 accelerate does not trigger partner 2<br>FAIL: target controls-disabled: partner 4 disabled is seen<br>FAIL: target controls-disabled: player 1 disabled does not affect partner 2<br>FAIL: leave car: partner 2 holding accelerate waits<br>FAIL: enter car restore: partner 4 disabled waits<br>party pad tests: 13 failure(s) |
| REVC-53 quick jump-in brake branch removed | wii_party_pad_test | exit=1 \| FAIL: quick jump-in: partner 3 brake on own pad triggers<br>party pad tests: 1 failure(s) |
| REVC-53 quick jump-in driverSeatEmpty check removed | wii_party_pad_test | exit=1 \| FAIL: quick jump-in: occupied driver seat does not trigger<br>party pad tests: 1 failure(s) |
| REVC-53 door-open ignores seated player controls | wii_party_pad_test | exit=1 \| FAIL: door open: partner 4 disabled in the seat aborts<br>party pad tests: 1 failure(s) |
| REVC-53 target controls always false | wii_party_pad_test | exit=1 \| FAIL: target controls-disabled: partner 4 disabled is seen<br>FAIL: target controls-disabled: player 1 disabled is seen<br>party pad tests: 2 failure(s) |
| REVC-53 leave-car ignores accelerate | wii_party_pad_test | exit=1 \| FAIL: leave car: partner 3 without accelerate exits<br>FAIL: leave car: player 1 disabled pad has no accelerate, exits<br>party pad tests: 2 failure(s) |
| REVC-53 enter-car ignores controls disabled | wii_party_pad_test | exit=1 \| FAIL: enter car restore: partner 2 enabled restores<br>party pad tests: 1 failure(s) |
| REVC-53 player info slot ignores vehicle occupant | wii_party_pad_test | exit=1 \| FAIL: player info slot: NPC uses player in vehicle<br>party pad tests: 1 failure(s) |
| REVC-53 first player slot always -1 | wii_party_pad_test | exit=1 \| FAIL: first player slot: finds partner 2 in slot 2<br>party pad tests: 1 failure(s) |
| REVC-54 downed partner mode ownership ignored | wii_death_arrest_test | exit=1 \| FAIL: downed partner: past 4 s the mode's revive still owns the body<br>FAIL: downed partner: the mode's revive owns the body however late the frame is<br>death/arrest tests: 2 failure(s) |
| REVC-54 arrested player counted as reviver | wii_death_arrest_test | exit=1 \| FAIL: reviver: an arrested player cannot revive<br>death/arrest tests: 1 failure(s) |
| REVC-54 downed player counted as competitor | wii_death_arrest_test | exit=1 \| FAIL: competitor: a dead player does not compete<br>FAIL: competitor: an arrested player does not compete<br>FAIL: competitor: a dead and arrested player does not compete<br>death/arrest tests: 3 failure(s) |
| REVC-54 KothLeadDown ignores arrest | wii_death_arrest_test | exit=1 \| FAIL: koth lead: arrested player 1 is protected<br>death/arrest tests: 1 failure(s) |
| REVC-54 hold ignores eligibility at press start | wii_arm_gesture_test | exit=1 \| FAIL: traffic: brake pressed while moving is spent at once<br>FAIL: traffic: the same brake press does not become valid when the car stops<br>FAIL: traffic: a brake held at a red light does not arm the football<br>FAIL: mid-hold: car moving again spends the press<br>FAIL: mid-hold: re-stopping while still holding does not arm<br>arm gesture tests: 5 failure(s) |
| REVC-54 ArmHoldEligible ignores parked | wii_arm_gesture_test | exit=1 \| FAIL: eligible: car still moving<br>arm gesture tests: 1 failure(s) |
| REVC-54 ArmTapEligible ignores at-rest | wii_arm_gesture_test | exit=1 \| FAIL: tap eligible: running<br>arm gesture tests: 1 failure(s) |
| REVC-54 ArmTapEligible ignores on-foot | wii_arm_gesture_test | exit=1 \| FAIL: tap eligible: in a vehicle<br>arm gesture tests: 1 failure(s) |
| REVC-54 arrested-passenger car never released | wii_death_arrest_test | exit=1 \| FAIL: arrested passenger: the other player keeps the car<br>death/arrest tests: 1 failure(s) |

Test-gap reported: before this pass the REVC-52 host test passed with the centre
exception and frozen-pad fixes removed (they had no helper or assertion), and
the REVC-50..53 tests print failure counts that the mutation runs now exercise
per rule.  The new REVC-54 tests were also written first against the old
behaviour and failed:
`death/arrest tests: 5 failure(s)` (exit=1) and
`arm gesture tests: 5 failure(s)` (exit=1) before the helpers were fixed.

### Cross-check of the REVC-50..53 records

Checked against the current tree and the logs in
`dolphin-profile-revc27/Logs`:
- **Hashes:** `input-script-dance-off-hits.txt` SHA256 matches `B1CC33D...2FE829`;
  `input-script-dance-off-city.txt` matches `0E532DAC...36A4645E`.
  The SD originals were restored and verified: `input-script.txt` 1088 bytes
  `37F041C2...864F49`, `autotest.txt` 5 bytes `4 400`
  `BA4D8182...EE2CE1`.
- **REVC-50 log counts:** `dolphin-revc50-final1.log` has 1 each of
  `dance-off, 66 hits`, `dance-off prompts jump=94 duck=94 nod=108`,
  `player 1 has won 1 mode(s)`, `dance-off to player 1, +$1132`,
  `dance-off off (over)`; 0 `Invalid read`/`Invalid write`/`PANIC`.  Matches
  the record.
- **REVC-51 log counts:** `dolphin-revc51-final1/2.log` both have
  `dance-off, 61 hits`, `+$1122`, clear 0/0, end 4/4, refill 4/4;
  `finalcity1.log` has the recorded 9/14 -> 8/13, cleared 1/1, 2 hits,
  +$1004, end 8/14, refill 8/13; `finalkoth1.log` has 9/18 clear 0/0 and
  `+$1000 (89990 ms held)`; `derbymenu1.log` has 13/17 clear 0/0 and four
  Bangers kept.  All 0 `Invalid read/write`, 0 `PANIC`.  Matches.
- **REVC-52 log counts:** `before-garage.log` has 3 resprays, 3 `froze player
  1`, 0 `froze player 2`; `after-garage1.log` has 1 respray, 0 `froze player
  1`, 1 `froze player 2`, 1 release.  Matches.
- **REVC-53 log counts:** the four logs have quick jump-in counts 0, 1, 1, 0
  with `player=2` on the two 1s; all 0 `Invalid read/write`, 0 `PANIC`.
  Matches.
- **Mismatches found and fixed:** (a) the stale "arrest path still ends the
  hill" line (above); (b) source line numbers in both docs had shifted due to
  later edits and the REVC-54 additions -- updated here and in
  `DOLPHIN-DEBUGGING.md`: `CoopModes.cpp` arena seams 1225/1314/1327/1336 ->
  1229/1318/1331/1340, arena start callers and end callers listed in
  DOLPHIN-DEBUGGING.md refreshed, `CCoopModes::Update` call 8913 -> 8988,
  `kArenaRefillLogMs` 1185 -> 1189, `Init` reset 8894 -> 8969; `Garages.cpp`
  `IsPlayerOutsideGarage` 1436 -> 1438, `IsPlayerEntirelyInsideGarage`
  2733 -> 2735, `CenterCarInGarage` 2361 -> 2363, bomb-shop freeze 679 -> 680,
  plus the new `GarageCentreException`/`GarageFrozenPadSlot` seams; `WiiPad.cpp`
  parser 2936-2939 -> 2941-2948, step kinds 3009-3021 -> 3023-3045, `ApplyWarp`
  3072 -> 3095, dispatch 3178-3193 -> 3201-3238; (c) historical host-test
  counts (seven/eight/nine/ten in REVC-50..53) are what those commits had;
  HEAD at REVC-54 has twelve, all passing.

### Host tests at REVC-54

Built with `g++ -std=c++17 -Wall -Wextra -I src/core` (and `-I src/wii-port`
for the memguard test), all twelve exit 0:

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

### Hidden Dolphin evidence (REVC-54)

New debug-only input-script steps in `src/wii-port/WiiPad.cpp`: `down <ms>
<player>` (calls the engine's `SetDie()` once) and `arrest <ms> <player>` (sets
`PED_ARRESTED` once); `input-script-coop-koth-down.txt` (SHA256
`2C7720B1832840E925FE7C18BFD14B522AC7D9A34446F65891F44277E5227D4C`) is the
existing King of the Hill menu route plus partner 2 down at 45 s, player 1
down at 55 s, partner 2 arrested at 63 s and player 1 arrested at 73 s, with
`autotest.txt` = `4 100`.

Commands (hidden, muted private profile `dolphin-profile-revc27`,
`DSP.Backend=No Audio Output`, `DSP.Muted=True`, `DSP.Volume=0`,
`Interface.ConfirmStop=False`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`):

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc54-run.ps1 -Name before-koth-down -MaxSeconds 240 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/revc54-work/reVC-before.elf
name=before-koth-down killed=False exitCode=0 elapsed=70.3s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc54-before-koth-down.log bytes=1647198

powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc54-run.ps1 -Name after-koth-down -MaxSeconds 240 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
name=after-koth-down killed=False exitCode=0 elapsed=85.8s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc54-after-koth-down.log bytes=1645150
```

Before (REVC-53 code plus the debug down/arrest steps; banner
`dol 7df4f27e1ced468eb56b74e9bea32c5754f31c2c-dirty   built Dec 24 2026 18:41:37 UTC`):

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

After (commit `f834684d`, banner
`dol f834684d6e55d444727d1f0bb36f9738a2472408   built Dec 24 2026 18:52:33 UTC`):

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
A second run of the city dance-off gesture (`dolphin-revc54-gesture-dance.log`,
banner `f834684d`) confirmed the settled-party tap rule still arms the
dance-off (`WII coop: dance-off on` at `57:38:522`, `arena cleared cars=1
peds=0`, 0 `Invalid read/write`, exit 0).

### Release identity at REVC-54

Built from code commit `f834684d6e55d444727d1f0bb36f9738a2472408` with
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
The SD card's `input-script.txt` and `autotest.txt` were restored and verified
to the originals (above).

## REVC-55: ped type relationships for PLAYER2-4

The last `pedtype.dat` "Not covered" item.  This audit extracted the
`DATA/PED.DAT` the running Dolphin setup actually reads, checked what
`CPedType::LoadPedData` makes of it, walked every consumer of `m_threats` /
`m_avoid` / `m_flag`, and wrote the host test first.

### The game data

`DATA/PED.DAT` was extracted read-only from the SD image
`F:/opencode_tmp/reVC-sd-39.img` (`/APPS/REVC/DATA/PED.DAT`, FAT32 cluster
291832, 2,066 bytes; the image was not modified).  It is byte-identical to the
host copy `C:/Users/sherv/Desktop/Projects/reVC-Wii/dist/apps/reVC/data/ped.dat`
and to the published GTA Wiki / Grand Theft Wiki PC file for Vice City:

- 2,066 bytes, 51 CRLF lines, space+tab between a type name and its numbers
- SHA256 `b11b8fe3f062b6cf317b9e08fd8ff3978f08f45e92e7720e897dbeec34167f25`

```
PLAYER1 	2.0 6.0 6.0 0.0 15.0
PLAYER2 	2.0 6.0 6.0 0.0 15.0
PLAYER3 	2.0 6.0 6.0 0.0 15.0
PLAYER4 	2.0 6.0 6.0 0.0 15.0
SPECIAL 	2.0 6.0 6.0 17.0 7.5
CIVMALE 	2.0 6.0 6.0 17.0 7.5
    Threat GUN EXPLOSION DEADPEDS
	Avoid PLAYER1 PLAYER2 PLAYER3 PLAYER4 CIVMALE CIVFEMALE COP GANG1 GANG2 GANG3 GANG4 GANG5 GANG6 GANG7 GANG8 GANG9 CRIMINAL SPECIAL
CIVFEMALE 	2.0 6.0 6.0 17.0 7.5
    Threat GUN EXPLOSION DEADPEDS
	Avoid PLAYER1 PLAYER2 PLAYER3 PLAYER4 CIVMALE CIVFEMALE COP GANG1 GANG2 GANG3 GANG4 GANG5 GANG6 GANG7 GANG8 GANG9 CRIMINAL SPECIAL
COP 		2.0 2.0 2.0 20.0 7.5
    Threat GUN EXPLOSION DEADPEDS
	Avoid CIVMALE CIVFEMALE COP
GANG1 		2.0 6.0 6.0 17.0 7.5
    Threat GUN GANG2 GANG3 GANG4 GANG5 GANG6 GANG7 GANG8 GANG9 EXPLOSION
	Avoid GANG1
GANG2 		2.0 6.0 6.0 17.0 7.5
    Threat GUN GANG1 GANG3 GANG4 GANG5 GANG6 GANG7 GANG8 GANG9 EXPLOSION
	Avoid GANG2
GANG3 		2.0 6.0 6.0 17.0 7.5
    Threat GUN GANG1 GANG2 GANG4 GANG5 GANG6 GANG7 GANG8 GANG9 EXPLOSION
	Avoid GANG3
GANG4 		2.0 6.0 6.0 17.0 7.5
    Threat GUN GANG1 GANG2 GANG3 GANG5 GANG6 GANG7 GANG8 GANG9 EXPLOSION
	Avoid GANG4
GANG5 		2.0 6.0 6.0 17.0 7.5
    Threat GUN GANG1 GANG2 GANG3 GANG4 GANG6 GANG7 GANG8 GANG9 EXPLOSION
	Avoid GANG5
GANG6 		2.0 6.0 6.0 17.0 7.5
    Threat GUN GANG1 GANG2 GANG3 GANG4 GANG5 GANG7 GANG8 GANG9 EXPLOSION
	Avoid GANG6
GANG7 		2.0 6.0 6.0 17.0 7.5
    Threat GUN GANG1 GANG2 GANG3 GANG4 GANG5 GANG6 GANG8 GANG9 EXPLOSION
	Avoid GANG7
GANG8 		2.0 6.0 6.0 17.0 7.5
    Threat GUN GANG1 GANG2 GANG3 GANG4 GANG5 GANG6 GANG7 GANG9 EXPLOSION
	Avoid GANG8
GANG9 		2.0 6.0 6.0 17.0 7.5
    Threat GUN GANG1 GANG2 GANG3 GANG4 GANG5 GANG6 GANG7 GANG8 EXPLOSION
	Avoid GANG9
EMERGENCY 	2.0 6.0 6.0 20.0 7.5
    Threat EXPLOSION
	Avoid CIVMALE CIVFEMALE COP
CRIMINAL	2.0 6.0 6.0 17.0 7.5
    Threat GUN COP COP_CAR EXPLOSION
	Avoid COP GANG1 GANG2 GANG3 GANG4 GANG5 GANG6 GANG7 GANG8 GANG9
PROSTITUTE	2.0 6.0 6.0 17.0 7.5
    Threat GUN EXPLOSION DEADPEDS
	Avoid COP GANG1 GANG2 GANG3 GANG4 GANG5 GANG6 GANG7 GANG8 GANG9

```

The task's premise that PC `PED.DAT` "normally lists only PLAYER1" is **not
true for Vice City**: the shipped file has all four `PLAYER1..PLAYER4` lines,
the four `Avoid` lines for CIVMALE and CIVFEMALE name all four players, and no
player is in any `Threat` line.  Players are not static threats; peds react to
a player's gunshots, pointed gun and attacks through the engine code below.
`SPECIAL` has no Threat/Avoid lines and `FIREMAN` has no line at all, exactly
as in the PC data.

### The code path and every consumer

| Seam | What it does for PLAYER2..4 |
|---|---|
| `CPedType::Initialise` (`src/peds/PedType.cpp:25-74`) | Allocates 23 `CPedType` records, each with `m_flag = PED_FLAG_PLAYER1` and `m_threats = m_avoid = 0`, then calls `LoadPedData()`.  `LogPlayerRelationships()` (`PedType.cpp:77-105`) now logs the four player records and CIVMALE/CIVFEMALE/COP/GANG1. |
| `CPedType::LoadPedData` (`src/peds/PedType.cpp:118-198`) | Reads `DATA/PED.DAT` (16 KB buffer), replaces `\r`, `,`, tab with spaces, parses `Threat` / `Avoid` lines against the last type line, and parses a type line with `FindPedType(word)` + `FindPedFlag(word)` into `m_flag`, `unknown1..5`.  The exact parser compiled on the host against the extracted file gives the table below; the Dolphin run printed the same values. |
| `CPedType::FindPedType` / `FindPedFlag` (`PedType.cpp:201-257`) | Already know `PLAYER1..4` (types 0..3, flags `1 << 0 .. 1 << 3`). |
| `CPlayerPed::CPlayerPed` (`src/peds/PlayerPed.cpp:94`) | Constructs every player ped as `PEDTYPE_PLAYER1`; `CPed::CPed` (`src/peds/Ped.cpp:371`) caches `m_fearFlags = CPedType::GetThreats(m_nPedType)`. |
| `CCoop::SpawnPartner` (`src/core/Coop.cpp:1265`, type at 1415) | Sets `partner->m_nPedType = PEDTYPE_PLAYER2 + (player - 1)` before `CWorld::Add`.  **Fixed:** now refreshes `m_fearFlags = CPedType::GetThreats(m_nPedType)` at 1420 (the constructor had cached PLAYER1's mask). |
| `CPed::ScanForThreats` (`src/peds/Ped.cpp:892-1049`) | Uses `GetFlag` of the shooter/nearby ped/driver against `m_fearFlags` (lines 912, 917, 948, 1018, 1042).  A partner's flag is `0x2/0x4/0x8`, so any fear mask that names that partner matches only that partner. |
| `CPed::Avoid` (`src/peds/Ped.cpp:6317`, mask test 6332) | `GetAvoid(m_nPedType) & GetFlag(nearestPed->m_nPedType)`: CIVMALE/CIVFEMALE Avoid has `0x000cffff`, which includes PLAYER1..4, so civilians step aside for partners too. |
| `CPed::RegisterThreatWithGangPeds` (`src/peds/PedAI.cpp:5465-5495`, `GetFlag` at 5489) | A player or gang-member attacker ORs `GetFlag(attackerPed->m_nPedType)` into nearby same-gang peds' `m_fearFlags`.  For a partner that is `PED_FLAG_PLAYER2..4`, so the gang then recognises that partner as the threat. |
| `CPed::ReactToAttack` / `ReactToPointGun` (`PedAI.cpp:2267` / `2179`) | Ask `attacker->IsPlayer()` / `pedWithGun->IsPlayer()`, which `CPed::IsPlayer()` (`Ped.cpp:7809-7818`) answers true for PLAYER1..4.  A partner's attack sets KILL_CHAR_ON_FOOT on the partner; pointing a gun at a cop sets the armed player's own wanted level (`m_pWanted->SetWantedLevelNoDrop(2)` at 2218), which `CCoop::ShareWantedLevel` (`Coop.cpp:580`) mirrors to the party. |
| `CPed::IsPlayer` (`src/peds/Ped.cpp:7808-7818`) | Returns true for `PEDTYPE_PLAYER1..4` (the `#if 0` original only checked PLAYER1).  The 159 `IsPlayer()` call sites in `Ped.cpp`/`PedAI.cpp` were audited in REVC-52. |
| `CCopPed::CopAI` / `CCopPed::ProcessControl` (`src/peds/CopPed.cpp:315`, `597`) | The police read `FindPlayerPed()`/`FindPlayerVehicle()` (player 1) and player 1's `m_pWanted`; this is the documented anchor rule in `COUCH-COOP-DESIGN.md` ("the AI and the law still read player 1 alone, by design: they chase and target the anchor"), not a missing pedtype.  A cop attacked by a partner still fights back through `ReactToAttack` and the arrest path handles any player (`SetArrestPlayer` was fixed for partners). |
| `MayhemCheat` (`src/core/Pad.cpp:497-508`) | Used `PED_FLAG_PLAYER1|PLAYER2|PLAYER3|PLAYER4` already; now calls `PedTypeAllPlayerFlags()` (same value `0x0000000f`). |
| `EverybodyAttacksPlayerCheat` (`src/core/Pad.cpp:510-530`) | **Fixed:** it added only `PED_FLAG_PLAYER1`, so peds attacked player 1 and ignored the partners.  Now `CPedType::AddThreat(i, PedTypeEverybodyAttacksMask())` with mask `0x0000000f`, and logs the resulting CIVMALE mask. |
| `PedTypeMask.h` (`src/core/PedTypeMask.h:20-81`) | New pure helpers: `PedTypePlayerFlag`, `PedTypeAllPlayerFlags`, `PedTypeMissingPlayerFlags`, `PedTypeWidenPlayerMask`, `PedTypeMaskNamesPlayer`, `PedTypeEverybodyAttacksMask`. |

### What the shipped data gives the party (host parser and Dolphin log agree)

| Ped type | `m_flag` | `m_threats` | `m_avoid` | Player bits |
|---|---|---|---|---|
| PLAYER1 (0) | `0x00000001` | `0x00000000` | `0x00000000` | own flag |
| PLAYER2 (1) | `0x00000002` | `0x00000000` | `0x00000000` | own flag |
| PLAYER3 (2) | `0x00000004` | `0x00000000` | `0x00000000` | own flag |
| PLAYER4 (3) | `0x00000008` | `0x00000000` | `0x00000000` | own flag |
| CIVMALE (4) | `0x00000010` | `0x02900000` (GUN EXPLOSION DEADPEDS) | `0x000cffff` | Avoid names PLAYER1..4 |
| CIVFEMALE (5) | `0x00000020` | `0x02900000` | `0x000cffff` | Avoid names PLAYER1..4 |
| COP (6) | `0x00000040` | `0x02900000` | `0x00000070` | none |
| GANG1 (7) | `0x00000080` | `0x0090ff00` | `0x00000080` | none |
| EMERGENCY (16) | `0x00010000` | `0x00800000` (EXPLOSION) | `0x00000070` | none |
| CRIMINAL (18) | `0x00040000` | `0x00b00040` | `0x0000ffc0` | none |
| PROSTITUTE (20) | `0x00020000` | `0x02900000` | `0x0000ffc0` | none |
| SPECIAL (21) | `0x00080000` | `0x00000000` | `0x00000000` | none (no lines, stock) |
| FIREMAN (17), UNUSED1 (19), UNUSED2 (22) | `0x00000001` (default) | `0x00000000` | `0x00000000` | no lines in PED.DAT (stock) |

So in the shipped data the partner relationships are **already correct**: PLAYER2..4
are loaded with their own flags, civilians and other living peds avoid all four,
and a mask that names a player names that exact player.  Gangs/civilians attacked by
a partner react to that partner through `m_fearFlags`/`GetFlag`, and cops target
the anchor by design.  No missing-player relationship was found in the running data.

### Real defects found and fixed in REVC-55

1. **The "everybody attacks player" cheat ignored every partner.**
   `EverybodyAttacksPlayerCheat` (`src/core/Pad.cpp:511` before) called
   `CPedType::AddThreat(i, PED_FLAG_PLAYER1)`.  With the cheat active peds would
   attack player 1 and never the partners, because no mask named PLAYER2..4.
   Fixed with `PedTypeEverybodyAttacksMask()` (`PedTypeMask.h:78-82`, value
   `0x0000000f`) at `Pad.cpp:514`; `MayhemCheat` now uses
   `PedTypeAllPlayerFlags()` (`Pad.cpp:501`).  Hidden Dolphin evidence below:
   CIVMALE Threat before `0x02900001` (`players=0x00000001 PLAYER2=0 PLAYER3=0
   PLAYER4=0`), after `0x0290000f` (`players=0x0000000f PLAYER2=1 PLAYER3=1
   PLAYER4=1`).
2. **A PED.DAT without PLAYER2..4 would leave partners unflagged and unmatched.**
   `CPedType::Initialise` seeds every record with `m_flag = PED_FLAG_PLAYER1`, so
   a file that only defines PLAYER1 leaves PLAYER2..4 on PLAYER1's flag and on
   player 1's mask bit.  Added `PedTypeMissingPlayerFlags` and
   `PedTypeWidenPlayerMask` (`PedTypeMask.h:45-66`) and wired them in
   `CPedType::Initialise` (`PedType.cpp:47-71`): missing partners get their own
   flag (and player 1's unknown speed values) and every mask that names PLAYER1
   is widened to name them; masks that do not name PLAYER1 (GANG1 Avoid
   `0x00000080`, COP Avoid `0x00000070`) are untouched.  On the shipped data
   `missing players=0x00000000`, so no stored mask changes.
3. **A partner's `m_fearFlags` was cached as PLAYER1's.**
   `CPlayerPed::CPlayerPed` always constructs `CPed(PEDTYPE_PLAYER1)`, which
   reads `CPedType::GetThreats(PEDTYPE_PLAYER1)` at `Ped.cpp:371`; `SpawnPartner`
   only changed `m_nPedType` afterwards (`Coop.cpp:1415`).  For the shipped data
   both values are 0, but with data that gives PLAYER2..4 a Threat list the
   partner would never have it.  Fixed by refreshing
   `partner->m_fearFlags = CPedType::GetThreats(partner->m_nPedType)` at
   `Coop.cpp:1420`.

### Host tests at REVC-55

`tests/wii_pedtype_test.cpp` was written first.  Against a stub with the
pre-fix rules (`PedTypePlayerFlag` always PLAYER1, no missing-player fallback,
everybody-attacks mask = PLAYER1) it compiled and failed:

```
FAIL: player flag: slot 1 is PLAYER2 (0x2)
FAIL: player flag: slot 2 is PLAYER3 (0x4)
FAIL: player flag: slot 3 is PLAYER4 (0x8)
FAIL: all player flags: PLAYER1..PLAYER4
FAIL: only PLAYER1: PLAYER2..4 are missing (0xE)
FAIL: PLAYER2 only: PLAYER3 and PLAYER4 are missing (0xC)
FAIL: PLAYER2 and PLAYER3: PLAYER4 is missing (0x8)
FAIL: only PLAYER1: CIVMALE Avoid gains PLAYER2..4
FAIL: only PLAYER1: a Threat naming PLAYER1 gains PLAYER2..4
FAIL: PLAYER3 and PLAYER4 missing: mask gains only PLAYER3 and PLAYER4
FAIL: everybody attacks: the mask is PLAYER1..PLAYER4
FAIL: everybody attacks: CIVMALE Threat after the cheat is 0x0290000f
pedtype tests: 12 failure(s)
exit=1
```

With the real `PedTypeMask.h` it prints `pedtype tests: all passed` (exit 0).
All 13 host tests, built with `g++ -std=c++17 -Wall -Wextra` (`-I src/core`,
plus `-I src/wii-port` for the memguard test), pass:

```
wii_rc_result_test : exit=0 :
wii_pitch_spot_test : exit=0 :
wii_memguard_test : exit=0 :
wii_venue_search_test : exit=0 :
wii_run_target_test : exit=0 :
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_dance_prompt_test : exit=0 : dance prompt tests: all passed
wii_arena_clear_test : exit=0 : arena clear tests: all passed
wii_garage_party_test : exit=0 : garage party tests: all passed
wii_party_pad_test : exit=0 : party pad tests: all passed
wii_death_arrest_test : exit=0 : death/arrest tests: all passed
wii_arm_gesture_test : exit=0 : arm gesture tests: all passed
wii_pedtype_test : exit=0 : pedtype tests: all passed
```

### Hidden Dolphin evidence (REVC-55)

Debug-only input-script step `attacks <ms>` (`src/wii-port/WiiPad.cpp`, enum line
2412, parser 2913/2951/3050, dispatch 3244) calls
`EverybodyAttacksPlayerCheat()` once; the run used a 1,088-byte input script
with `attacks 12000` (padded with comments) and `autotest.txt` `4 030`.
Private profile `dolphin-profile-revc27` with `[DSP] Backend = No Audio
Output`, `Muted = True`, `Volume = 0`, `[Interface] ConfirmStop = False`; SD
image `F:/opencode_tmp/reVC-sd-39.img`; `Start-Process -WindowStyle Hidden`:

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc55-run.ps1 -Name before-attacks -MaxSeconds 150 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/revc55-work/reVC-before.elf
name=before-attacks killed=False exitCode=0 elapsed=56s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc55-before-attacks.log bytes=848030

powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc55-run.ps1 -Name after-attacks -MaxSeconds 150 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
name=after-attacks killed=False exitCode=0 elapsed=28.6s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc55-after-attacks.log bytes=830037
```

**Before** (`dolphin-revc55-before-attacks.log`, HEAD `30c1bdeb` plus only the
pedtype log and `attacks` step; banner `dol 30c1bdebb75a5ad8aca7b734407d1e1e6c5317e0-dirty
built Dec 24 2026 19:44:36 UTC`):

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
`dol 26a535f3024177e3da3026c607e29a35de07efb3 built Dec 24 2026 19:55:07 UTC`):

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
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype CIVMALE flag=0x00000010 threats=0x0290000f avoid=0x000cffff
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype CIVFEMALE flag=0x00000020 threats=0x0290000f avoid=0x000cffff
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype COP flag=0x00000040 threats=0x0290000f avoid=0x00000070
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype GANG1 flag=0x00000080 threats=0x0090ff0f avoid=0x00000080
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype missing players=0x00000000
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: pedtype everybody attacks players=0x0000000f PLAYER2=1 PLAYER3=1 PLAYER4=1 CIVMALE threats=0x0290000f
56:25:386 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 attacks at t=12008
56:31:690 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 30 s played, quitting
```

Counts: before-attacks and after-attacks each have `Invalid read` 0,
`Invalid write` 0, `PANIC` 0, `CoreTiming.*assert` 0, exit 0.  The SD card's
`input-script.txt` (1,088 bytes SHA256
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`) and
`autotest.txt` (`4 400`, 5 bytes SHA256
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`) were
restored and verified after the runs.

### Release identity at REVC-55

Built from code commit `26a535f3024177e3da3026c607e29a35de07efb3` with
`REVC_WII_MEMSET_GUARD:BOOL=OFF` (0 `__wrap_` symbols, no "WII memguard"
string), `cmake --build build-wii-release -j4`.  Gate output
(`python revc44-release-gate.py build-wii-release/src/reVC.elf build-wii-release`):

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
normalizing stamp: 1 occurrence(s) of 'Dec 24 2026 19:55:07 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '26a535f3024177e3da3026c607e29a35de07efb3' -> NUL bytes
normalized loadable sha256 ce9a272970681625b0f60725ee15cb2adcc8fec182ca903fbfc25d8ade97922e
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

Converted DOL `build-wii-release/src/reVC.dol`: 5,438,160 bytes, MD5
`4F4D396F0E2F81106C30EE037F754EC7`, SHA256
`FF9F650C3EC1989BFD959036C019978D0A0D4E38F609D3BE7C1E7485DC05CF6A`.

## REVC-56: the party as the source and target of gameplay actions

The REVC-52 `IsPlayer()` audit and the REVC-53 pad-read audit left the
remaining implicit player-1 reads to be checked.  This pass enumerated every
raw occurrence under `src/` of `FindPlayerPed(`, `FindPlayerVehicle(`,
`FindPlayerCoors(`, `FindPlayerHeading(`, `Players[CWorld::PlayerInFocus]`,
`Players[0]`, `GetPad(0)` and `Pads[0]`, classified each file, and fixed every
remaining place in a gameplay system where a partner's action or experience
wrongly used player 1's state, pad or vehicle.  There is no bare `PlayerPed()`
function in the tree (only `FindPlayerPed()` and `CCoop::GetPlayerPed()`).
Single-player is unchanged: every new rule returns the stock answer when only
slot 0 is present.

### Enumeration (src/, 104 files, 1,687 raw matches)

Counts are raw textual matches, including comments and strings, as in the
REVC-52 audit.  Column keys: **FPe** `FindPlayerPed(`, **FVe**
`FindPlayerVehicle(`, **FCo** `FindPlayerCoors(`, **FHe**
`FindPlayerHeading(`, **PIF** `Players[CWorld::PlayerInFocus]`, **P0**
`Players[0]`, **G0** `GetPad(0)`, **Pd0** `Pads[0]`.  Every row is classified;
"by design" means one of the anchor/camera/HUD/script/save/streaming/replay
rules in `COUCH-COOP-DESIGN.md`, or a helper declaration/comment.

| File | FPe | FVe | FCo | FHe | PIF | P0 | G0 | Pd0 | Total | Classification |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `src/animation/CutsceneMgr.cpp` | 5 | 0 | 0 | 0 | 3 | 0 | 8 | 0 | 16 | by design: cutscenes are player 1 / session off |
| `src/audio/AudioLogic.cpp` | 8 | 8 | 0 | 0 | 5 | 1 | 0 | 12 | 34 | by design: player 1 engine/radio/listener audio; cosmetic |
| `src/audio/MusicManager.cpp` | 2 | 0 | 0 | 0 | 0 | 0 | 4 | 0 | 6 | by design: radio/station keys are player 1's; cosmetic |
| `src/audio/PolRadio.cpp` | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 4 | by design: police radio reads player 1 wanted |
| `src/control/CarAI.cpp` | 15 | 28 | 18 | 0 | 6 | 0 | 0 | 0 | 67 | by design: law/traffic anchor on player 1; partner passengers already handled |
| `src/control/CarCtrl.cpp` | 6 | 18 | 16 | 0 | 2 | 0 | 0 | 0 | 42 | by design: traffic/law anchor on player 1 |
| `src/control/Darkel.cpp` | 17 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 19 | reviewed: kills any player (REVC-53/54); rampage weapon/stat on shared profile |
| `src/control/GameLogic.cpp` | 11 | 0 | 2 | 0 | 6 | 0 | 6 | 0 | 25 | by design: player 1 wasted/busted, shortcut taxi, save |
| `src/control/Garages.cpp` | 36 | 28 | 9 | 0 | 9 | 0 | 10 | 0 | 92 | reviewed: Pay'n'Spray/bomb shop party-aware (REVC-52); mission/hideout/camera remain player 1 |
| `src/control/Phones.cpp` | 1 | 2 | 0 | 0 | 1 | 0 | 3 | 0 | 7 | by design: scripted payphones/campaign messages are player 1's |
| `src/control/Pickups.cpp` | 2 | 4 | 4 | 0 | 9 | 0 | 1 | 0 | 20 | reviewed: already party-aware (REVC-52); shared wallet/arsenal routes to player 1; asset/camera anchor |
| `src/control/Remote.cpp` | 0 | 2 | 0 | 0 | 10 | 0 | 0 | 0 | 12 | by design: remote-control mission feature is player 1 (session off in missions) |
| `src/control/Replay.cpp` | 3 | 1 | 1 | 0 | 1 | 2 | 6 | 0 | 14 | by design: replay is player 1's |
| `src/control/RoadBlocks.cpp` | 6 | 2 | 4 | 0 | 0 | 0 | 0 | 0 | 12 | by design: law roadblocks read player 1 anchor |
| `src/control/Script.cpp` | 2 | 0 | 1 | 0 | 2 | 6 | 6 | 0 | 17 | by design: mission script is player 1's |
| `src/control/Script2.cpp` | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 1 | by design: mission script is player 1's |
| `src/control/Script3.cpp` | 4 | 0 | 2 | 0 | 6 | 0 | 2 | 0 | 14 | by design: mission script is player 1's |
| `src/control/Script4.cpp` | 3 | 0 | 0 | 0 | 3 | 0 | 0 | 0 | 6 | by design: mission script is player 1's |
| `src/control/Script5.cpp` | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 1 | by design: mission script is player 1's |
| `src/control/Script6.cpp` | 0 | 0 | 4 | 0 | 1 | 0 | 1 | 0 | 6 | by design: mission script is player 1's |
| `src/control/Script7.cpp` | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 1 | by design: mission script is player 1's |
| `src/control/Script8.cpp` | 0 | 0 | 1 | 0 | 1 | 0 | 1 | 0 | 3 | by design: mission script is player 1's |
| `src/control/SetPieces.cpp` | 7 | 7 | 5 | 0 | 0 | 0 | 0 | 0 | 19 | by design: world set pieces around player 1 anchor |
| `src/core/AnimViewer.cpp` | 0 | 0 | 0 | 0 | 0 | 3 | 1 | 0 | 4 | by design: debug viewer uses Players[0] |
| `src/core/Cam.cpp` | 14 | 10 | 0 | 0 | 6 | 0 | 80 | 0 | 110 | by design: camera follows player 1 / shared camera |
| `src/core/Camera.cpp` | 40 | 78 | 70 | 0 | 2 | 0 | 20 | 0 | 210 | by design: camera follows player 1 |
| `src/core/ControllerConfig.cpp` | 1 | 5 | 0 | 0 | 0 | 0 | 3 | 0 | 9 | by design: controller/menu UI; player 1 pad config |
| `src/core/Coop.cpp` | 1 | 0 | 1 | 0 | 0 | 1 | 1 | 0 | 4 | FIXED: SharePlayerProfile (max health/armour, flags); rest is party helper code |
| `src/core/Coop.h` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | helper comment only (FindPlayerPed stays player 1 by design) |
| `src/core/CoopModes.cpp` | 1 | 0 | 0 | 0 | 20 | 2 | 0 | 0 | 23 | by design: shared wallet/slot 0, Koth player 1 revive; per-player mode logic uses CCoop::GetPlayerPed |
| `src/core/DeathFlow.h` | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 1 | helper comment only |
| `src/core/EventList.cpp` | 8 | 0 | 2 | 0 | 1 | 0 | 0 | 0 | 11 | reviewed: crime location any player; wanted/shared player 1 by design |
| `src/core/Fire.cpp` | 7 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 8 | FIXED: StartScriptFire any player keeps control; ProcessFire already any player; player 1 contact remains |
| `src/core/Frontend.cpp` | 0 | 0 | 0 | 0 | 0 | 8 | 0 | 0 | 8 | by design: frontend/menu; player 1 skin |
| `src/core/FrontendTriggers.h` | 0 | 0 | 0 | 0 | 0 | 0 | 3 | 0 | 3 | by design: frontend/menu |
| `src/core/Frontend_PS2.cpp` | 0 | 0 | 0 | 0 | 1 | 0 | 57 | 0 | 58 | by design: frontend/menu |
| `src/core/Game.cpp` | 1 | 0 | 1 | 0 | 0 | 1 | 0 | 0 | 3 | by design: load/init clears all slots; player 1 debug coords |
| `src/core/GarageParty.h` | 1 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 2 | helper comments only |
| `src/core/Pad.cpp` | 41 | 12 | 1 | 0 | 1 | 4 | 69 | 1 | 129 | FIXED: HealthCheat/ArmourCheat/KangarooCheat party-wide; by design: menu/cheat strings read every pad, ChangePlayer player 1 model, VehicleCheat anchor |
| `src/core/PartySource.h` | 3 | 2 | 0 | 0 | 0 | 0 | 1 | 0 | 6 | HELPER (comments only; no engine site) |
| `src/core/PlayerInfo.cpp` | 9 | 15 | 4 | 1 | 45 | 0 | 5 | 0 | 79 | by design: FindPlayer* definitions; CPlayerInfo::Process only runs for slot 0; save/profile player 1 |
| `src/core/PlayerInfo.h` | 5 | 2 | 1 | 1 | 0 | 0 | 0 | 0 | 9 | by design: declarations; party predicates documented |
| `src/core/Pools.cpp` | 0 | 0 | 0 | 0 | 4 | 2 | 0 | 0 | 6 | by design: save/load is player 1's; partners excluded by pedtype |
| `src/core/Radar.cpp` | 0 | 1 | 0 | 3 | 0 | 0 | 0 | 0 | 4 | by design: HUD radar follows player 1 |
| `src/core/References.cpp` | 5 | 2 | 0 | 0 | 2 | 0 | 0 | 0 | 9 | by design: player 1 references on death/load |
| `src/core/Stats.cpp` | 0 | 0 | 0 | 0 | 3 | 0 | 0 | 0 | 3 | by design: shared profile stats |
| `src/core/Streaming.cpp` | 6 | 0 | 5 | 0 | 0 | 3 | 0 | 0 | 14 | by design: streaming anchor around player 1; remote vehicle slot 0 |
| `src/core/User.cpp` | 0 | 0 | 0 | 0 | 3 | 0 | 0 | 0 | 3 | by design: profile/save slot 0 |
| `src/core/Wanted.cpp` | 0 | 1 | 1 | 0 | 0 | 0 | 0 | 0 | 2 | by design: wanted/law anchor is player 1 |
| `src/core/World.cpp` | 4 | 3 | 0 | 0 | 0 | 0 | 0 | 0 | 7 | FIXED: SetPedsChoking affects partner; by design: streaming/anchor, fall removal and script chase |
| `src/core/ZoneCull.cpp` | 0 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 2 | by design: streaming anchor |
| `src/core/Zones.cpp` | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 1 | by design: anchor |
| `src/core/config.h` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | by design: comment/macro text only |
| `src/core/main.cpp` | 1 | 0 | 1 | 0 | 0 | 0 | 66 | 0 | 68 | by design: frontend/menu pad 0 |
| `src/core/re3.cpp` | 0 | 7 | 1 | 0 | 0 | 0 | 0 | 0 | 8 | by design: debug menu/input |
| `src/entities/Entity.cpp` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | by design: disabled #if 0 skeleton dump |
| `src/entities/Physical.cpp` | 1 | 3 | 0 | 0 | 2 | 0 | 0 | 0 | 6 | FIXED: beachball bounce any player, collision bookkeeping any player, wall-climb cheat party vehicles; shared havoc stats by design |
| `src/extras/custompipes.cpp` | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 1 | by design: renderer effect anchor |
| `src/extras/debugmenu.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 2 | by design: debug menu pad 0 |
| `src/extras/screendroplets.cpp` | 0 | 1 | 0 | 0 | 0 | 0 | 3 | 0 | 4 | by design: screen effect/camera anchor |
| `src/modelinfo/VehicleModelInfo.cpp` | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | by design: traffic colour avoids player 1's car only (cosmetic) |
| `src/objects/Object.cpp` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | FIXED: beachball kick/bounce any player on foot; remaining match is a comment |
| `src/peds/AimAssist.cpp` | 2 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 4 | by design: player 1 camera aim assist; partners have CCoop aim assist |
| `src/peds/CivilianPed.cpp` | 2 | 0 | 0 | 0 | 21 | 2 | 0 | 0 | 25 | reviewed: threat reactions use IsPlayer; shared hooker state/wallet and synced max health work for any driver; cops shared |
| `src/peds/CopPed.cpp` | 13 | 21 | 0 | 0 | 0 | 0 | 0 | 0 | 34 | by design: law echoes player 1 anchor; arrest helpers already fixed REVC-54 |
| `src/peds/Ped.cpp` | 9 | 0 | 0 | 0 | 11 | 0 | 2 | 0 | 22 | FIXED: NPC boat reacts to any player on board; prior REVC-52/53 party fixes stand; rest is shared wanted/dead debug/mission |
| `src/peds/PedAI.cpp` | 13 | 2 | 0 | 0 | 0 | 0 | 1 | 0 | 16 | reviewed: REVC-52/53 party fixes stand; remaining are law/wanted, mission-hostage/leader, NPC reactions |
| `src/peds/PedFight.cpp` | 9 | 3 | 0 | 0 | 9 | 0 | 1 | 0 | 22 | reviewed: REVC-52/53 party fixes stand; remaining are player 1 camera/scope, NPC melee filtering, stats, shared law |
| `src/peds/PlayerPed.cpp` | 1 | 0 | 0 | 0 | 1 | 0 | 1 | 0 | 3 | reviewed: own pad via GetPadFromPlayer; remaining are !PairActive click, shared sprint flag, fallback pad 0 |
| `src/peds/PlayerPed.h` | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 2 | by design: pad helper declarations/comments |
| `src/peds/Population.cpp` | 6 | 2 | 1 | 0 | 1 | 0 | 0 | 0 | 10 | by design: population streaming anchor around player 1 |
| `src/renderer/Credits.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 1 | by design: menu/credits pad 0 |
| `src/renderer/Fluff.cpp` | 3 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 4 | by design: visual anchor |
| `src/renderer/Hud.cpp` | 5 | 0 | 0 | 0 | 14 | 1 | 1 | 0 | 21 | by design: HUD shows player 1; partner pips use slot 0 max health (now synced) |
| `src/renderer/Particle.cpp` | 3 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 3 | by design: visual anchor |
| `src/renderer/PlayerSkin.cpp` | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 1 | by design: player 1 skin texture |
| `src/renderer/Renderer.cpp` | 0 | 3 | 0 | 0 | 0 | 0 | 0 | 0 | 3 | by design: renderer anchor |
| `src/renderer/Shadows.cpp` | 4 | 4 | 1 | 0 | 0 | 0 | 0 | 0 | 9 | by design: shadows/camera anchor |
| `src/renderer/SpecialFX.cpp` | 3 | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 7 | by design: bullet traces/streaks; streak already given to swinger |
| `src/renderer/WaterCreatures.cpp` | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 2 | by design: visual anchor |
| `src/renderer/WaterLevel.cpp` | 3 | 2 | 2 | 0 | 0 | 0 | 0 | 0 | 7 | by design: visual/water anchor |
| `src/renderer/Weather.cpp` | 7 | 2 | 0 | 0 | 0 | 0 | 1 | 0 | 10 | by design: weather visuals; lightning shake pad 0 cosmetic |
| `src/rw/TexRead.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 1 | by design: debug/UI pad 0 |
| `src/rw/VisibilityPlugins.cpp` | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 | 2 | by design: player 1 skin texture |
| `src/save/GenericGameStorage.cpp` | 1 | 0 | 0 | 0 | 2 | 0 | 2 | 0 | 5 | by design: save is player 1's |
| `src/save/MemoryCard.cpp` | 2 | 0 | 0 | 0 | 2 | 0 | 4 | 0 | 8 | by design: save is player 1's |
| `src/skel/android/AndroidMain.cpp` | 1 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 2 | by design: platform skeleton |
| `src/skel/events.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 2 | by design: platform skeleton |
| `src/skel/glfw/glfw.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 13 | 0 | 13 | by design: platform skeleton |
| `src/skel/sdl2/sdl2.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 12 | 0 | 12 | by design: platform skeleton |
| `src/skel/win/win.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 14 | 0 | 14 | by design: platform skeleton |
| `src/vehicles/Automobile.cpp` | 9 | 28 | 1 | 0 | 5 | 0 | 7 | 0 | 50 | FIXED: IsPartyVehicle helper, gear/bus-door gate, disabled-controls clear around driver; by design: remote mission-only, law, lights/camera/debug |
| `src/vehicles/Bike.cpp` | 4 | 11 | 0 | 0 | 2 | 0 | 3 | 0 | 20 | FIXED: IsPartyVehicle helper, ram bonus for party attacker, crash sound for party bike; by design: lights/camera, mission objective |
| `src/vehicles/Boat.cpp` | 4 | 5 | 0 | 0 | 0 | 0 | 0 | 0 | 9 | FIXED: shared IsPartyVehicle helper (boat hull damage was already party-aware); by design: Predator law, camera |
| `src/vehicles/CarGen.cpp` | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 1 | by design: car generator anchor |
| `src/vehicles/Cranes.cpp` | 0 | 0 | 1 | 0 | 1 | 0 | 0 | 0 | 2 | by design: crane camera/anchor; reward to shared wallet |
| `src/vehicles/Heli.cpp` | 3 | 0 | 18 | 0 | 3 | 0 | 0 | 0 | 24 | by design: police heli/wanted/searchlight; cash reward to shared wallet |
| `src/vehicles/Plane.cpp` | 4 | 3 | 0 | 0 | 1 | 0 | 0 | 0 | 8 | by design: AI plane explosions, crime/wanted, camera |
| `src/vehicles/Train.cpp` | 0 | 0 | 1 | 0 | 0 | 0 | 1 | 0 | 2 | by design: train anchor/camera shake |
| `src/vehicles/Vehicle.cpp` | 6 | 3 | 0 | 0 | 3 | 0 | 0 | 0 | 12 | FIXED: ActivateBomb culprit/ref; by design: wanted, shared arsenal, taxi fare, IsAnyPlayerAttack |
| `src/weapons/Explosion.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 1 | reviewed: explosion shake already targets all joined pads; culprit is passed in |
| `src/weapons/Weapon.cpp` | 19 | 1 | 0 | 0 | 2 | 0 | 2 | 0 | 24 | FIXED: Hunter/Sea Sparrow/Sparrow autoaim uses pilot; reviewed: other player checks use IsAnyPlayerPed, remaining are Wii speaker/scope/dead code/shared wanted |
| `src/weapons/WeaponEffects.cpp` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | by design: player 1 crosshair render |
| `src/wii-port/WiiPad.cpp` | 4 | 0 | 0 | 0 | 2 | 0 | 2 | 0 | 8 | FIXED: debug hurt/cheat steps only; by design: player 1 pointer aim/camera, partner pointer via CCoop, autotest logs |
| **Total** | 428 | 342 | 185 | 5 | 237 | 41 | 436 | 13 | 1687 | **104 files** |

### The helper and host test

**`src/core/PartySource.h`** holds the pure decisions, and **`tests/wii_party_source_test.cpp`**
checks them on the host:

| Pure decision | Line | What it decides |
|---|---:|---|
| `PartyCheatApplies` | 20 | a party-wide cheat reaches every present `CWorld::Players` slot 0..3, not only slot 0 |
| `PartyProfile` / `PartyPartnerProfile` | 26-45 | a partner's profile values are player 1's; a non-player slot keeps its own |
| `PartyVehicleIsParty` | 52 | player 1's vehicle, or a vehicle a partner is driving, is a party vehicle (same answer as stock `FindPlayerVehicle()` with one player) |
| `PartyVehicleOperatorSlot` | 62 | the player operating a vehicle is its player driver if any, else the fallback (player 1) |
| `PartyBombCulpritSlot` | 74 | car-bomb culprit is the driver, else the bomb rigger, else player 1 |
| `PartyTearGasAffects` | 90 | a player is affected even when `CharCreatedBy == MISSION_CHAR`; other mission peds stay exempt |
| `PartyScriptFireFlees` | 100 | a script fire attached to any player leaves them in control instead of giving the NPC fire state |
| `PartyBeachballInReach` | 108 | the stock 0..1.5 m ahead / under 1 m horizontally kick test |
| `PartyBeachballCanBounce` | 116 | the stock falling-ball 0.6..1.05 m below / under 0.9 m bounce test |
| `PartyNearestOnFootPlayer` | 123 | the nearest present on-foot player (2D) is the one the beachball reads |
| `PartyCollisionStateApplies` | 145 | stale `m_pCollidingEntity` is cleared for any player, not only player 1 |

The test was written first against the pre-fix stub (only slot 0, own profile,
`FindPlayerVehicle()` only, fallback player 1, skip all `MISSION_CHAR`,
player-1-only beachball).  Against that stub it failed:

```
FAIL: cheat: partner 2 present applies
FAIL: cheat: partner 3 present applies
FAIL: cheat: partner 4 present applies
FAIL: cheat: targets are exactly the players present
FAIL: profile: player 1 keeps the lead's max health and armour
FAIL: profile: partner 2 shares max health and armour
FAIL: profile: partner 3 shares max health and armour
FAIL: profile: partner 4 shares max health and armour
FAIL: profile: partner 2 shares fireproof, fast reload, sprint and drive-by
FAIL: vehicle: a partner's vehicle is the party's
FAIL: operator: partner 2 driving is the operator
FAIL: operator: partner 3 driving is the operator
FAIL: operator: a valid driver wins over a bad fallback
FAIL: bomb: the partner who armed it is the culprit
FAIL: bomb: a remote bomb credits the partner rigger
FAIL: script fire: any player stays in control
FAIL: tear gas: a partner (player + mission char) is affected
FAIL: beachball: a player within a metre ahead kicks it
FAIL: beachball: a falling ball bounces off a player under it
FAIL: beachball: the nearest on-foot player is chosen (partner 2)
FAIL: collision: a partner's stale colliding entity is cleared
party source tests: 21 failure(s)
```

With the final header it prints `party source tests: all passed` (exit 0).

### Real defects found and fixed in REVC-56

1. **Health, armour and body cheats only touched player 1.**
   `HealthCheat` (`src/core/Pad.cpp`, old lines 395-407) did
   `FindPlayerPed()->m_fHealth = CWorld::Players[0].m_nMaxHealth` and repaired
   only `FindPlayerVehicle()`; `ArmourCheat` (old 560-564) did
   `FindPlayerPed()->m_fArmour = CWorld::Players[0].m_nMaxArmour`;
   `KangarooCheat` (old 716-734) changed only `FindPlayerPed()`.  Yet
   `CPad::DoCheats()` (`Pad.cpp:2273-2285`, old 2227-2239) runs every pad's own cheat string
   and the Wii cheat page (`MenuScreensCustom.cpp:533-576`) follows whichever
   pad opened the menu.  So a partner entering Health or Armour healed/armoured
   player 1 and left themselves untouched.  **Fixed:** `HealthCheat`
   (`Pad.cpp:396-429`) and `ArmourCheat` (`Pad.cpp:582-603`) loop every present
   slot through `PartyCheatApplies`; `HealthCheat` also repairs each present
   player's vehicle; `KangarooCheat` (`Pad.cpp:755-780`) applies to every present
   player.  Logs `WII coop: health cheat healed=0x%x health=%.0f,%.0f,%.0f,%.0f`
   (`Pad.cpp:422`) and `WII coop: armour cheat armoured=0x%x armour=...`
   (`Pad.cpp:596`).  `ChangePlayerCheat` still changes player 1's model because
   partners have their own skin setting, and `VehicleCheat` spawns at the shared
   world anchor.

2. **Partner `CWorld::Players[]` profile values were never copied from player
   1.**  Every slot is `Clear()`ed at load (`PlayerInfo.cpp:87-93` defaults:
   max health/armour 100, fireproof/fast reload/infinite sprint false, drive-by
   allowed true).  `CCoop::SpawnPartner` set only
   `partner->m_fHealth = CWorld::Players[LEAD].m_nMaxHealth` (`Coop.cpp:1515`)
   and never the `CPlayerInfo` fields.  The engine reads the collector's own
   max health/armour in `CPickup::CanBePickedUp` (`Pickups.cpp:286-287`),
   `CPickups::GivePlayerGoodiesWithPickUpMI` (`Pickups.cpp:832,839`) and
   `CVehicle::SetDriver` (`Vehicle.cpp:1990,2009`), while the HUD reads slot
   0's.  After the Paramedic/Vigilante max-health/armour upgrades a partner at
   120 health could not even touch a health pickup, and pickups capped them at
   100.  **Fixed:** `SharePlayerProfile` (`Coop.cpp:633-665`) copies
   `m_nMaxHealth`, `m_nMaxArmour`, `m_bFireproof`, `m_bFastReload`,
   `m_bInfiniteSprint` and `m_bDriveByAllowed` from player 1 into every present
   partner slot through `PartyPartnerProfile`, called from `CCoop::Update`
   (`Coop.cpp:2877`).  It logs
   `WII coop: player %d profile maxhealth=%d maxarmour=%d fireproof=%d fastreload=%d infinitesprint=%d driveby=%d`
   only when a value changes (`Coop.cpp:660`).

3. **A partner-flown Hunter/Sea Sparrow/Sparrow auto-aimed with player 1 as
   the operator.**  `CWeapon::FireInstantHit` (old `Weapon.cpp:1128`) called
   `CWeapon::DoDriveByAutoAiming(FindPlayerPed(), (CVehicle*)shooter, ...)` for
   any player-owned helicopter, so the victim filter excluded player 1 instead
   of the actual pilot.  **Fixed:** `Weapon.cpp:1126-1154` resolves the player
   driver with `CCoop::GetPlayerIndex` and `PartyVehicleOperatorSlot`, falls
   back to player 1 only when there is no player driver, and logs
   `WII coop: heli autoaim pilot=%d` (`Weapon.cpp:1148`).

4. **A partner's vehicle got no ram bonus against bikes, and a partner's bike
   lost the crash-sound rule.**  `CBike::VehicleDamage` used
   `this != FindPlayerVehicle()` at old `Bike.cpp:2320` and
   `m_pDamageEntity == FindPlayerVehicle()` at old `Bike.cpp:2329`, while
   `Automobile.cpp:4649` already asked `IsPartyVehicle` about the other car.
   So a partner ramming a bike did one quarter damage instead of the player ram
   bonus (`damage/1.5f`), and a partner's bike did not get the crash reaction.
   **Fixed:** the shared `PartyVehicleIsParty` rule is used by
   `Automobile.cpp:299-307`, `Bike.cpp:2248-2256` and `Boat.cpp:56-64`;
   `Bike.cpp:2326` tests `IsPartyVehicle(this)` and `Bike.cpp:2335-2349` tests
   the attacker too (`WII coop: partner vehicle ram bonus`, `Bike.cpp:2344`).

5. **A partner's timed car bomb was credited to player 1, and could leave a
   dangling culprit pointer.**  `CVehicle::ActivateBomb` (old
   `Vehicle.cpp:1504`) set `m_pBlowUpEntity = FindPlayerPed()` without
   `RegisterReference`, ignoring both the player at the wheel (the bomb is
   armed from that driver's pad in `Automobile.cpp:530` / `Bike.cpp:311`) and
   `m_pBombRigger`, which the bomb shop sets to the driver of the car being
   rigged (`Garages.cpp:717`).  With friendly fire off this also spared the
   partner from their own blast while still hurting player 1.  **Fixed:**
   `PartyBombCulpritSlot` picks driver -> rigger -> player 1;
   `CVehicle::ActivateBomb` (`Vehicle.cpp:1501-1528`) registers the reference
   and logs `WII coop: car bomb armed by player=%d` (`Vehicle.cpp:1525`).

6. **A script fire took a partner's controls, and tear gas skipped partners.**
   `CFireManager::StartScriptFire` (old `Fire.cpp:472`) wrote
   `if (target != FindPlayerPed())`, so a partner attached to a script fire got
   the NPC `SetFlee`/`PED_ON_FIRE` state instead of staying in control like
   player 1.  `CWorld::SetPedsChoking` (old `World.cpp:1865`) skipped every
   `MISSION_CHAR`, and partners are `MISSION_CHAR` (`Coop.cpp:1468`), so a
   partner stood in tear gas unharmed.  **Fixed:** `PartyScriptFireFlees`
   (`PartySource.h:100`) used at `Fire.cpp:475`; `PartyTearGasAffects`
   (`PartySource.h:90`) used at `World.cpp:1871`.

7. **The beachball only recognised player 1, and a partner touching it reset
   the bounce score.**  `CObject::ProcessControl` (old `Object.cpp:154-204`)
   read `FindPlayerVehicle()`/`FindPlayerCoors()`/`FindPlayerSpeed()`, and
   `CPhysical::ApplyCollisionAlt` (old `Physical.cpp:952`) compared
   `B != FindPlayerPed()`.  `CPhysical::ProcessCollisionSectorList` (old
   `Physical.cpp:1712`) also cleared stale `m_pCollidingEntity` only for
   player 1.  **Fixed:** `Object.cpp:163-224` uses `PartyNearestOnFootPlayer`,
   `PartyBeachballInReach` and `PartyBeachballCanBounce`, and logs
   `WII coop: beachball kicked by player=%d` (`Object.cpp:210`);
   `Physical.cpp:968` uses `!IsAnyPlayerPed(B)`; `Physical.cpp:1729` uses
   `PartyCollisionStateApplies`.

8. **Remaining per-driver / per-victim player-1 checks.**
   - `Automobile.cpp:921`: `this == FindPlayerVehicle()` became
     `IsPartyVehicle(this)` for the hard-acceleration gear/bus-door/force block,
     so a partner's car behaves like player 1's.
   - `Automobile.cpp:3363-3365`: the controls-disabled `KeepAreaAroundPlayerClear()`
     now uses the actual player driver, not `FindPlayerPed()`.
   - `Ped.cpp:2917-2931`: an NPC driving a boat now sets
     `OBJECTIVE_KILL_CHAR_ON_BOAT` on the first present player standing on it,
     not only player 1.
   - `Physical.cpp:546-558`: the wall-climb cheat applies to any player-driven
     vehicle, not only player 1's.

### Looked at and classified by design (not changed)

- **Law, police, traffic, wanted, roadblocks and set pieces**:
  `src/peds/CopPed.cpp`, `src/control/CarAI.cpp`, `src/control/CarCtrl.cpp`,
  `src/control/RoadBlocks.cpp`, `src/control/SetPieces.cpp`,
  `src/core/Wanted.cpp`, `src/vehicles/Heli.cpp`, `src/vehicles/Plane.cpp`
  and the Predator code in `src/vehicles/Boat.cpp`.  This is the explicit
  anchor rule in `COUCH-COOP-DESIGN.md`: the AI and the law read and target
  player 1.  Partner crimes that reach `CEventList::RegisterEvent` are still
  judged at the partner's position and raise the shared wanted level
  (`EventList.cpp:255-270`), and a partner's vehicle counts in all party damage
  checks fixed here or already in REVC-52/53.  Cop arrest/freeze for partners
  was fixed in REVC-54.
- **Missions, scripts, phones, replay, save, cutscenes**:
  `src/control/Script*.cpp`, `src/control/Phones.cpp`,
  `src/control/GameLogic.cpp`, `src/control/Replay.cpp`, `src/save/*`,
  `src/animation/CutsceneMgr.cpp`.  Co-op is suspended during missions,
  cutscenes and replays (`CCoop::SessionBlocker`, `Coop.cpp:1576-1610`); the
  payphone is scripted campaign content and was made not to suspend the party
  in `6df35296`.
- **Camera, HUD, radar and frontend**: `src/core/Cam.cpp`,
  `src/core/Camera.cpp`, `src/core/Radar.cpp`, `src/renderer/Hud.cpp`,
  `src/core/Frontend*.cpp`, `src/core/ControllerConfig.cpp`,
  `src/core/PlayerInfo.cpp` (`CPlayerInfo::Process` is called only for slot 0
  at `World.cpp:2098`; partner enter/exit is `CCoop::UpdatePartnerVehicle`).
  Camera and HUD are player 1's; partner reticles and pips are drawn by
  `CCoop`/`CHud` separately.
- **World anchor, streaming, population, zones, water, weather, renderer**:
  `src/core/Streaming.cpp`, `src/peds/Population.cpp`, `src/core/Zones.cpp`,
  `src/core/ZoneCull.cpp`, `src/renderer/*`, `src/rw/*`, `src/extras/*`.
  The world is streamed around `FindPlayerCoords()` by design.
- **Audio**: `src/audio/AudioLogic.cpp`, `MusicManager.cpp`, `PolRadio.cpp`.
  Engine/radio/listener follow player 1; partner vehicles use the traffic audio
  path.  No gameplay state is changed by these reads.
- **Pickups**: `src/control/Pickups.cpp` was already made party-aware (REVC-52):
  player 1 is offered first, then partners; weapons/money/packages/property go
  to the shared slot 0, health/armour/adrenaline/bribe stay with the collector.
  The asset-revenue distance and static-camera pickup stay on player 1, who owns
  the wallet and the camera.
- **Ped/combat audits**: `src/peds/Ped.cpp`, `PedAI.cpp`, `PedFight.cpp` keep
  the REVC-52/53 fixes (own pads, own move speeds, any-player predicates,
  party bus fare and bump timers, hooker/sunbather nearest player).  Remaining
  reads are shared wanted/law, mission-only follower/gang7 checks, player-1
  camera/scope state, and stat-only increments (`PedFight.cpp:3271` drowning
  count); the NPC boat read in `Ped.cpp` was fixed above.
- **Garages**: `src/control/Garages.cpp` Pay'n'Spray and bomb shop are party
  aware from REVC-52; mission/collector/hideout garages and the garage camera /
  rotated-door collision still follow player 1 (mission content).  The wallet
  and wanted reads stay player 1's.
- **Cheats not exposed to partners**:
  `CPad::DoCheats()` reads every pad, but `PickUpChicksCheat`,
  `FannyMagnetCheat` and `SuicideCheat` are PC-keyboard/debug only
  (`MenuScreensCustom.cpp` has no row for them).  `ChangePlayerCheat` changes
  player 1's model; partners keep their own skin setting.
- **Remote-controlled car** (`src/control/Remote.cpp`,
  `Automobile.cpp:430-443`, `PlayerInfo.cpp:901-907`): a scripted mission
  feature (`GivePlayerRemoteControlledCar`), and co-op is off in missions; left
  on player 1.  The smoke/fire/train/weather/explosion rumble reads are
  cosmetic pad feedback already fixed for explosions in REVC-52.

### Host tests at REVC-56

Built with `g++ -std=c++17 -Wall -Wextra -I src/core` (and `-I src/wii-port`
for the memguard test), all fourteen exit 0:

```
wii_rc_result_test : exit=0 :
wii_pitch_spot_test : exit=0 :
wii_memguard_test : exit=0 :
wii_venue_search_test : exit=0 :
wii_run_target_test : exit=0 :
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_dance_prompt_test : exit=0 : dance prompt tests: all passed
wii_arena_clear_test : exit=0 : arena clear tests: all passed
wii_garage_party_test : exit=0 : garage party tests: all passed
wii_party_pad_test : exit=0 : party pad tests: all passed
wii_death_arrest_test : exit=0 : death/arrest tests: all passed
wii_arm_gesture_test : exit=0 : arm gesture tests: all passed
wii_pedtype_test : exit=0 : pedtype tests: all passed
wii_party_source_test : exit=0 : party source tests: all passed
```

### Hidden Dolphin evidence (REVC-56)

Debug-only input-script steps in `src/wii-port/WiiPad.cpp`: `hurt <start_ms>
<player> <amount>` (enum line 2417, parser 2964, step setup 3073, dispatch
3285) lowers one player's health (never below 1) and armour and logs the result;
`cheat <start_ms> health|armour` (enum 2417, parser 2966, step setup 3077-3086,
dispatch 3299) calls `HealthCheat` or `ArmourCheat` once.
`input-script-coop-cheats.txt` (1,088 bytes, SHA256
`c7373d77c7ae53b5f0a0a94323d1aa86838d3aa3b598dede3d6d5a89c084f5aa`)
hurts players 1 and 2 by 40 at 12 s, then runs the health cheat at 14 s and the
armour cheat at 18 s, with `autotest.txt` = `4 030`.

Both runs used the hidden runner (`Start-Process -WindowStyle Hidden`), the
private profile `dolphin-profile-revc27` with `[DSP] Backend = No Audio Output`,
`Muted = True`, `Volume = 0` and `[Interface] ConfirmStop = False`, and SD image
`F:/opencode_tmp/reVC-sd-39.img`:

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc56-run.ps1 -Name before-cheats -MaxSeconds 150 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/revc56-work/reVC-before.elf
name=before-cheats killed=False exitCode=0 elapsed=32.8s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-before-cheats.log bytes=862290

powershell -NoProfile -ExecutionPolicy Bypass -File C:/Users/sherv/AppData/Local/Temp/opencode/revc56-run.ps1 -Name after-cheats -MaxSeconds 150 -Elf C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
name=after-cheats killed=False exitCode=0 elapsed=51s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-after-cheats.log bytes=859866
```

**Before** (`dolphin-revc56-before-cheats.log`, HEAD `1be2690f` plus only the
hurt/cheat steps and the cheat logs with the pre-fix helper; banner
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
`CoreTiming.*assert` 0 and exit 0.  Before healed `0x1` (player 1 only) and
left player 2 at 60 health / 0 armour; after healed `0xf` and gave every
present player 100 health / 100 armour (players 3 and 4 were present too).
Before log SHA256
`021476567301b411eb92bb0b41651bc9518eb8606cce072440ccd5561e0b2c60`;
after log SHA256
`87499a9896af238311f3dcfaae1ebd7dac17332bd5f8ee8bb7cd5ee8c97c9737`.
The SD card's `input-script.txt` and `autotest.txt` were restored afterwards and
verified: 1,088 bytes SHA256
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`
and `4 400` SHA256
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.

### Release identity at REVC-56

Built from code commit `3b358f7ad86a814d489529af5339bf68cceee511` with
`REVC_WII_MEMSET_GUARD:BOOL=OFF` (0 `__wrap_` symbols, no "WII memguard"
string).  Gate output (`python revc44-release-gate.py build-wii-release/src/reVC.elf
build-wii-release`):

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
contains "WII memguard guard" etc: []
```

Converted DOL `build-wii-release/src/reVC.dol`: 5,441,296 bytes, MD5
`7A75206F005B68B90B988FAC68AB4365`, SHA256
`4006352FE785E4A0597886D7BF5F8AAE8565888EB25784A625F1A1FD6C6FFC73`.

## REVC-57: post-unit sweep over the REVC-56 party source/target rules

REVC-57 is the standing post-unit sweep over the REVC-56 work and the
REVC-52..56 party source/target area.  It re-ran the host tests, mutation-
audited every pure decision in `src/core/PartySource.h` in a temporary copy of
the worktree, cross-checked every numeric claim in the REVC-56 documentation
and commit message against the current tree and fresh outputs, and reviewed the
engine wiring and the items in the sweep brief.

**Result:** no runtime defect was found in the REVC-56 code, so no runtime
source was changed and the REVC-56 release ELF/DOL remain the current
binaries.  Three documentation line-number claims were wrong and are fixed
in the REVC-56 section above: `CPad::DoCheats` is at `Pad.cpp:2273-2285`
(2227-2239 was the parent commit), `KangarooCheat`'s old range is
`Pad.cpp:716-734` (not 755-773), and the old `ProcessCollisionSectorList`
collision-clear line is `Physical.cpp:1712` (not 1715).  Sixteen helper-
condition mutations passed the old 168-line test; `tests/wii_party_source_test.cpp`
was strengthened (215 lines, 70 checks) to close every one of those gaps, and
all 50 mutations now fail.

### Mutation audit (temporary worktree copy)

Temporary copy: `C:/Users/sherv/AppData/Local/Temp/opencode/revc57-mut`
(copied `src/core`, `src/wii-port`, `tests`; the committed tree was never
edited for a mutation and the copy was removed afterwards).  Compiler:
`C:/devkitPro/msys2/usr/bin/g++.exe -std=c++17 -Wall -Wextra -I <copy>/src/core <copy>/tests/wii_party_source_test.cpp -o <copy>/mut_test.exe`.
Each row reverted one condition in only the copy's `src/core/PartySource.h`,
rebuilt, and ran the test.  The old column is the committed 168-line
`tests/wii_party_source_test.cpp` (51 `Check` calls), the new column the
strengthened 215-line file (70 `Check` calls).  Exact program output lines are
shown (separated by `<br>`); every non-zero exit is exit 1.

| Helper | Condition reverted | Old test (168 lines, 51 checks) | Strengthened test (215 lines, 70 checks) |
|---|---|---|---|
| `PartyCheatApplies` | cheat_partner_slots_only: `slot >= 0 && slot < 4 && present` -> `slot == 0 && present` | exit=1 : FAIL: cheat: partner 2 present applies<br>FAIL: cheat: partner 3 present applies<br>FAIL: cheat: partner 4 present applies<br>FAIL: cheat: targets are exactly the players present<br>party source tests: 4 failure(s) | exit=1 : FAIL: cheat: partner 2 present applies<br>FAIL: cheat: partner 3 present applies<br>FAIL: cheat: partner 4 present applies<br>FAIL: cheat: targets are exactly the players present<br>party source tests: 4 failure(s) |
| `PartyCheatApplies` | cheat_drop_present: drop `present` | exit=1 : FAIL: cheat: absent partner does not apply<br>FAIL: cheat: targets are exactly the players present<br>party source tests: 2 failure(s) | exit=1 : FAIL: cheat: absent partner does not apply<br>FAIL: cheat: targets are exactly the players present<br>party source tests: 2 failure(s) |
| `PartyCheatApplies` | cheat_drop_lower_bound: drop `slot >= 0` | exit=1 : FAIL: cheat: slot -1 does not apply<br>party source tests: 1 failure(s) | exit=1 : FAIL: cheat: slot -1 does not apply<br>party source tests: 1 failure(s) |
| `PartyCheatApplies` | cheat_drop_upper_bound: drop `slot < 4` | exit=1 : FAIL: cheat: slot 4 does not apply<br>party source tests: 1 failure(s) | exit=1 : FAIL: cheat: slot 4 does not apply<br>party source tests: 1 failure(s) |
| `PartyProfile / PartyPartnerProfile` | profile_always_own: return `own` for every slot | exit=1 : FAIL: profile: player 1 keeps the lead's max health and armour<br>FAIL: profile: partner 2 shares max health and armour<br>FAIL: profile: partner 3 shares max health and armour<br>FAIL: profile: partner 4 shares max health and armour<br>FAIL: profile: partner 2 shares fireproof, fast reload, sprint and drive-by<br>party source tests: 5 failure(s) | exit=1 : FAIL: profile: player 1 keeps the lead's max health and armour<br>FAIL: profile: partner 2 shares max health and armour<br>FAIL: profile: partner 3 shares max health and armour<br>FAIL: profile: partner 4 shares max health and armour<br>FAIL: profile: partner 2 shares fireproof, fast reload, sprint and drive-by<br>party source tests: 5 failure(s) |
| `PartyProfile / PartyPartnerProfile` | profile_drop_upper_bound: drop `slot >= 4` guard | exit=1 : FAIL: profile: a non-player slot keeps its own values<br>party source tests: 1 failure(s) | exit=1 : FAIL: profile: a non-player slot keeps its own values<br>party source tests: 1 failure(s) |
| `PartyProfile / PartyPartnerProfile` | profile_drop_lower_bound: drop `slot < 0` guard | exit=0 : party source tests: all passed | exit=1 : FAIL: profile: a negative slot keeps its own values<br>party source tests: 1 failure(s) |
| `PartyVehicleIsParty` | vehicle_no_partner: return only `isPlayer1Vehicle` | exit=1 : FAIL: vehicle: a partner's vehicle is the party's<br>party source tests: 1 failure(s) | exit=1 : FAIL: vehicle: a partner's vehicle is the party's<br>party source tests: 1 failure(s) |
| `PartyVehicleIsParty` | vehicle_allow_player1_driver: return `driverIsPlayer` (drops `!driverIsPlayer1`) | exit=1 : FAIL: vehicle: player 1's vehicle is the party's<br>FAIL: vehicle: a player-1-driven vehicle not in focus is not a partner vehicle<br>party source tests: 2 failure(s) | exit=1 : FAIL: vehicle: player 1's vehicle is the party's<br>FAIL: vehicle: a player-1-driven vehicle not in focus is not a partner vehicle<br>party source tests: 2 failure(s) |
| `PartyVehicleIsParty` | vehicle_no_player1: drop `isPlayer1Vehicle` early true | exit=1 : FAIL: vehicle: player 1's vehicle is the party's<br>FAIL: vehicle: player 1's vehicle is the party's with player 1 driving<br>party source tests: 2 failure(s) | exit=1 : FAIL: vehicle: player 1's vehicle is the party's<br>FAIL: vehicle: player 1's vehicle is the party's with player 1 driving<br>party source tests: 2 failure(s) |
| `PartyVehicleIsParty` | vehicle_always_true: return `true` | exit=1 : FAIL: vehicle: a player-1-driven vehicle not in focus is not a partner vehicle<br>FAIL: vehicle: an NPC or driverless vehicle is not the party's<br>party source tests: 2 failure(s) | exit=1 : FAIL: vehicle: a player-1-driven vehicle not in focus is not a partner vehicle<br>FAIL: vehicle: an NPC or driverless vehicle is not the party's<br>FAIL: vehicle: a non-party vehicle with player 1 flagged is not the party's<br>party source tests: 3 failure(s) |
| `PartyVehicleOperatorSlot` | operator_always_fallback: skip driver branch | exit=1 : FAIL: operator: partner 2 driving is the operator<br>FAIL: operator: partner 3 driving is the operator<br>FAIL: operator: a valid driver wins over a bad fallback<br>party source tests: 3 failure(s) | exit=1 : FAIL: operator: partner 2 driving is the operator<br>FAIL: operator: partner 3 driving is the operator<br>FAIL: operator: a valid driver wins over a bad fallback<br>party source tests: 3 failure(s) |
| `PartyVehicleOperatorSlot` | operator_driver_no_upper_bound: drop `driverSlot < 4` | exit=0 : party source tests: all passed | exit=1 : FAIL: operator: a driver slot above the party uses the fallback<br>party source tests: 1 failure(s) |
| `PartyVehicleOperatorSlot` | operator_driver_no_lower_bound: drop `driverSlot >= 0` | exit=0 : party source tests: all passed | exit=1 : FAIL: operator: an invalid player driver falls back to player 1<br>party source tests: 1 failure(s) |
| `PartyVehicleOperatorSlot` | operator_fallback_no_lower_bound: drop `fallbackSlot >= 0` | exit=0 : party source tests: all passed | exit=1 : FAIL: operator: invalid driver and fallback default to player 1<br>party source tests: 1 failure(s) |
| `PartyVehicleOperatorSlot` | operator_fallback_no_upper_bound: drop `fallbackSlot < 4` | exit=0 : party source tests: all passed | exit=1 : FAIL: operator: a fallback slot above the party defaults to player 1<br>party source tests: 1 failure(s) |
| `PartyVehicleOperatorSlot` | operator_default_neg1: default returns `-1` instead of `0` | exit=0 : party source tests: all passed | exit=1 : FAIL: operator: a fallback slot above the party defaults to player 1<br>FAIL: operator: invalid driver and fallback default to player 1<br>party source tests: 2 failure(s) |
| `PartyBombCulpritSlot` | bomb_driver_loses_to_rigger: driver branch skipped when rigger is a player | exit=1 : FAIL: bomb: a player 1 driver is the culprit<br>party source tests: 1 failure(s) | exit=1 : FAIL: bomb: a player 1 driver is the culprit<br>party source tests: 1 failure(s) |
| `PartyBombCulpritSlot` | bomb_no_driver: skip driver branch | exit=1 : FAIL: bomb: a player 1 driver is the culprit<br>party source tests: 1 failure(s) | exit=1 : FAIL: bomb: a player 1 driver is the culprit<br>party source tests: 1 failure(s) |
| `PartyBombCulpritSlot` | bomb_no_rigger: skip rigger branch | exit=1 : FAIL: bomb: a remote bomb credits the partner rigger<br>party source tests: 1 failure(s) | exit=1 : FAIL: bomb: a remote bomb credits the partner rigger<br>FAIL: bomb: an invalid player driver falls through to the rigger<br>FAIL: bomb: a driver slot above the party falls through to the rigger<br>party source tests: 3 failure(s) |
| `PartyBombCulpritSlot` | bomb_driver_no_upper_bound: drop `driverSlot < 4` | exit=0 : party source tests: all passed | exit=1 : FAIL: bomb: a driver slot above the party falls through to the rigger<br>party source tests: 1 failure(s) |
| `PartyBombCulpritSlot` | bomb_driver_no_lower_bound: drop `driverSlot >= 0` | exit=0 : party source tests: all passed | exit=1 : FAIL: bomb: an invalid player driver falls through to the rigger<br>party source tests: 1 failure(s) |
| `PartyBombCulpritSlot` | bomb_rigger_no_upper_bound: drop `riggerSlot < 4` | exit=1 : FAIL: bomb: an invalid rigger falls back to player 1<br>party source tests: 1 failure(s) | exit=1 : FAIL: bomb: an invalid rigger falls back to player 1<br>party source tests: 1 failure(s) |
| `PartyBombCulpritSlot` | bomb_rigger_no_lower_bound: drop `riggerSlot >= 0` | exit=0 : party source tests: all passed | exit=1 : FAIL: bomb: an invalid player rigger falls through to the fallback<br>party source tests: 1 failure(s) |
| `PartyBombCulpritSlot` | bomb_no_fallback: replace fallback branch with `return 0` | exit=0 : party source tests: all passed | exit=1 : FAIL: bomb: an invalid player rigger falls through to the fallback<br>FAIL: bomb: no player driver or rigger uses the fallback slot<br>party source tests: 2 failure(s) |
| `PartyBombCulpritSlot` | bomb_default_neg1: default returns `-1` instead of `0` | exit=0 : party source tests: all passed | exit=1 : FAIL: bomb: a fallback slot above the party defaults to player 1<br>party source tests: 1 failure(s) |
| `PartyTearGasAffects` | teargas_skip_mission: return `!isMissionChar` (stock) | exit=1 : FAIL: tear gas: a partner (player + mission char) is affected<br>party source tests: 1 failure(s) | exit=1 : FAIL: tear gas: a partner (player + mission char) is affected<br>party source tests: 1 failure(s) |
| `PartyTearGasAffects` | teargas_only_players: return `isPlayer` | exit=1 : FAIL: tear gas: an ordinary ped is affected<br>party source tests: 1 failure(s) | exit=1 : FAIL: tear gas: an ordinary ped is affected<br>party source tests: 1 failure(s) |
| `PartyScriptFireFlees` | fire_player_flees: return `true` | exit=1 : FAIL: script fire: any player stays in control<br>party source tests: 1 failure(s) | exit=1 : FAIL: script fire: any player stays in control<br>party source tests: 1 failure(s) |
| `PartyScriptFireFlees` | fire_npc_stays: return `false` | exit=1 : FAIL: script fire: an NPC gets the AI fire state<br>party source tests: 1 failure(s) | exit=1 : FAIL: script fire: an NPC gets the AI fire state<br>party source tests: 1 failure(s) |
| `PartyBeachballInReach` | kick_allow_level: `dz > 0` -> `dz >= 0` | exit=1 : FAIL: beachball: a player level with the ball does not kick it<br>party source tests: 1 failure(s) | exit=1 : FAIL: beachball: a player level with the ball does not kick it<br>party source tests: 1 failure(s) |
| `PartyBeachballInReach` | kick_allow_above: `dz < 1.5` -> `dz <= 1.5` | exit=1 : FAIL: beachball: a player above the kick height does not kick it<br>party source tests: 1 failure(s) | exit=1 : FAIL: beachball: a player above the kick height does not kick it<br>party source tests: 1 failure(s) |
| `PartyBeachballInReach` | kick_allow_far: `dx*dx + dy*dy < 1.0` -> `<= 1.0` | exit=1 : FAIL: beachball: a player exactly a metre away is out of reach<br>party source tests: 1 failure(s) | exit=1 : FAIL: beachball: a player exactly a metre away is out of reach<br>party source tests: 1 failure(s) |
| `PartyBeachballInReach` | kick_drop_dz_positive: drop `dz > 0` | exit=1 : FAIL: beachball: a player level with the ball does not kick it<br>party source tests: 1 failure(s) | exit=1 : FAIL: beachball: a player level with the ball does not kick it<br>FAIL: beachball: a player behind the ball does not kick it<br>party source tests: 2 failure(s) |
| `PartyBeachballInReach` | kick_drop_radius: drop horizontal radius | exit=1 : FAIL: beachball: a player exactly a metre away is out of reach<br>party source tests: 1 failure(s) | exit=1 : FAIL: beachball: a player exactly a metre away is out of reach<br>party source tests: 1 failure(s) |
| `PartyBeachballCanBounce` | bounce_ignore_moving_down: drop `movingDown` | exit=1 : FAIL: beachball: a rising ball does not bounce off a player<br>party source tests: 1 failure(s) | exit=1 : FAIL: beachball: a rising ball does not bounce off a player<br>party source tests: 1 failure(s) |
| `PartyBeachballCanBounce` | bounce_allow_low_boundary: `dz > -1.05` -> `dz >= -1.05` | exit=0 : party source tests: all passed | exit=1 : FAIL: beachball: a ball at the bottom bounce limit does not bounce<br>party source tests: 1 failure(s) |
| `PartyBeachballCanBounce` | bounce_allow_high_boundary: `dz < -0.6` -> `dz <= -0.6` | exit=0 : party source tests: all passed | exit=1 : FAIL: beachball: a ball at the top bounce limit does not bounce<br>party source tests: 1 failure(s) |
| `PartyBeachballCanBounce` | bounce_drop_low_bound: drop `dz > -1.05` | exit=0 : party source tests: all passed | exit=1 : FAIL: beachball: a ball at the bottom bounce limit does not bounce<br>FAIL: beachball: a ball below the bounce range does not bounce<br>party source tests: 2 failure(s) |
| `PartyBeachballCanBounce` | bounce_drop_high_bound: drop `dz < -0.6` | exit=1 : FAIL: beachball: a ball too low does not bounce<br>party source tests: 1 failure(s) | exit=1 : FAIL: beachball: a ball too low does not bounce<br>FAIL: beachball: a ball at the top bounce limit does not bounce<br>party source tests: 2 failure(s) |
| `PartyBeachballCanBounce` | bounce_radius_1m: radius `0.9*0.9` -> `1.0` | exit=1 : FAIL: beachball: a ball too far to the side does not bounce<br>party source tests: 1 failure(s) | exit=1 : FAIL: beachball: a ball too far to the side does not bounce<br>party source tests: 1 failure(s) |
| `PartyNearestOnFootPlayer` | nearest_ignore_present: drop `!present[slot]` | exit=1 : FAIL: beachball: the nearest on-foot player is chosen (partner 2)<br>FAIL: beachball: a partner in a vehicle is skipped<br>FAIL: beachball: an absent partner is skipped<br>FAIL: beachball: no on-foot player means no kicker<br>party source tests: 4 failure(s) | exit=1 : FAIL: beachball: the nearest on-foot player is chosen (partner 2)<br>FAIL: beachball: a partner in a vehicle is skipped<br>FAIL: beachball: an absent partner is skipped<br>FAIL: beachball: no on-foot player means no kicker<br>FAIL: beachball: partner 4 can be the nearest on-foot player<br>FAIL: beachball: a tie keeps the lower player slot<br>party source tests: 6 failure(s) |
| `PartyNearestOnFootPlayer` | nearest_ignore_inVehicle: drop `inVehicle[slot]` | exit=1 : FAIL: beachball: a partner in a vehicle is skipped<br>party source tests: 1 failure(s) | exit=1 : FAIL: beachball: a partner in a vehicle is skipped<br>party source tests: 1 failure(s) |
| `PartyNearestOnFootPlayer` | nearest_first_not_nearest: pick first present instead of nearest | exit=1 : FAIL: beachball: the nearest on-foot player is chosen (partner 2)<br>party source tests: 1 failure(s) | exit=1 : FAIL: beachball: the nearest on-foot player is chosen (partner 2)<br>party source tests: 1 failure(s) |
| `PartyNearestOnFootPlayer` | nearest_return_0_when_none: `best = 0` instead of `-1` | exit=1 : FAIL: beachball: the nearest on-foot player is chosen (partner 2)<br>FAIL: beachball: no on-foot player means no kicker<br>party source tests: 2 failure(s) | exit=1 : FAIL: beachball: the nearest on-foot player is chosen (partner 2)<br>FAIL: beachball: no on-foot player means no kicker<br>FAIL: beachball: partner 4 can be the nearest on-foot player<br>party source tests: 3 failure(s) |
| `PartyNearestOnFootPlayer` | nearest_highest_on_tie: `dist < bestDist` -> `dist <= bestDist` | exit=0 : party source tests: all passed | exit=1 : FAIL: beachball: a tie keeps the lower player slot<br>party source tests: 1 failure(s) |
| `PartyNearestOnFootPlayer` | nearest_skip_slot3: loop `slot < 3` | exit=0 : party source tests: all passed | exit=1 : FAIL: beachball: partner 4 can be the nearest on-foot player<br>party source tests: 1 failure(s) |
| `PartyCollisionStateApplies` | collision_ignore_player: return `collidingEntityMatches` | exit=1 : FAIL: collision: an NPC is not treated as a player ped<br>party source tests: 1 failure(s) | exit=1 : FAIL: collision: an NPC is not treated as a player ped<br>party source tests: 1 failure(s) |
| `PartyCollisionStateApplies` | collision_ignore_match: return `isAnyPlayer` | exit=1 : FAIL: collision: an unrelated colliding entity is not cleared<br>party source tests: 1 failure(s) | exit=1 : FAIL: collision: an unrelated colliding entity is not cleared<br>party source tests: 1 failure(s) |
| `PartyCollisionStateApplies` | collision_always_true: return `true` | exit=1 : FAIL: collision: an NPC is not treated as a player ped<br>FAIL: collision: an unrelated colliding entity is not cleared<br>party source tests: 2 failure(s) | exit=1 : FAIL: collision: an NPC is not treated as a player ped<br>FAIL: collision: an unrelated colliding entity is not cleared<br>FAIL: collision: an NPC with no matching entity is not cleared<br>party source tests: 3 failure(s) |

Engine wiring is not host-testable: the host test compiles only the pure
header, never the engine.  The wiring of every helper was re-checked by source
reference instead, and every call site passes the intended arguments:

| Helper | Engine call sites (current tree) |
|---|---|
| `PartyCheatApplies` | `src/core/Pad.cpp:407` (HealthCheat), `:590` (ArmourCheat), `:774` (KangarooCheat) |
| `PartyProfile` / `PartyPartnerProfile` | `src/core/Coop.cpp:636`, `:643` (lead/own profiles), `:646` (sync) |
| `PartyVehicleIsParty` | `src/vehicles/Automobile.cpp:304`, `src/vehicles/Bike.cpp:2253`, `src/vehicles/Boat.cpp:61`, `src/entities/Physical.cpp:554` (wall-climb) |
| `PartyVehicleOperatorSlot` | `src/weapons/Weapon.cpp:1138` (Hunter/Sea Sparrow/Sparrow pilot) |
| `PartyBombCulpritSlot` | `src/vehicles/Vehicle.cpp:1515` (timed car bomb culprit) |
| `PartyTearGasAffects` | `src/core/World.cpp:1871` (SetPedsChoking) |
| `PartyScriptFireFlees` | `src/core/Fire.cpp:475` (StartScriptFire) |
| `PartyNearestOnFootPlayer` | `src/objects/Object.cpp:181` |
| `PartyBeachballInReach` | `src/objects/Object.cpp:185` |
| `PartyBeachballCanBounce` | `src/objects/Object.cpp:214` |
| `PartyCollisionStateApplies` | `src/entities/Physical.cpp:1729` (ProcessCollisionSectorList) |
| `PartyFirstPlayerSlot` (`src/core/PartyPad.h:95`) | `src/peds/Ped.cpp:2926` (NPC boat boarder, new in REVC-56); helper tested in `tests/wii_party_pad_test.cpp:158-163` |

### Test gaps found and closed

Before the change the test had 51 checks and 16 of the 50 mutations escaped
(`exit=0 : party source tests: all passed`):

- `PartyPartnerProfile`: negative slot not tested (`profile_drop_lower_bound`).
- `PartyVehicleOperatorSlot`: out-of-range driver slot, invalid fallback and
  default `0` not tested (`operator_driver_no_upper_bound`,
  `operator_driver_no_lower_bound`, `operator_fallback_no_lower_bound`,
  `operator_fallback_no_upper_bound`, `operator_default_neg1`).
- `PartyBombCulpritSlot`: out-of-range driver slot, negative rigger slot, valid
  non-zero fallback and default `0` not tested (`bomb_driver_no_upper_bound`,
  `bomb_driver_no_lower_bound`, `bomb_rigger_no_lower_bound`,
  `bomb_no_fallback`, `bomb_default_neg1`).
- `PartyBeachballCanBounce`: exact `-1.05` / `-0.6` limits and dropping the
  lower bound not tested (`bounce_allow_low_boundary`,
  `bounce_allow_high_boundary`, `bounce_drop_low_bound`).
- `PartyNearestOnFootPlayer`: tie-breaking and slot 3 not tested
  (`nearest_highest_on_tie`, `nearest_skip_slot3`).

`tests/wii_party_source_test.cpp` now adds 19 checks (51 -> 70): negative
profile slot, stray player-1 vehicle flag, operator invalid driver/fallback
limits, bomb invalid driver/rigger/fallback limits, player behind the ball,
bounce limits and below-range, partner 4 and tie-breaking nearest player, and
NPC collision with no matching entity.  It still prints
`party source tests: all passed` (exit 0).

### Cross-check of REVC-56 claims

| Claim | Checked against | Result |
|---|---|---|
| Enumeration: 104 files, 1,687 raw matches; per-file rows and column totals (FPe 428, FVe 342, FCo 185, FHe 5, PIF 237, P0 41, G0 436, Pd0 13) | Python recount of the eight raw patterns over `src/` compared with the table at lines 2039-2142 | **match**: 104 files, 0 mismatched rows, totals identical |
| `PartySource.h` helper line table (20, 26-45, 52, 62, 74, 90, 100, 108, 116, 123, 145) | current `src/core/PartySource.h` | **match** |
| New engine line cites: `Pad.cpp` 396-429, 582-603, 755-780, 422, 596; `Coop.cpp` 633-665, 660, 2877; `Weapon.cpp` 1126-1154, 1148; `Bike.cpp` 2248-2256, 2326, 2335-2349, 2344; `Boat.cpp` 56-64; `Automobile.cpp` 299-307, 921, 3363-3365; `Physical.cpp` 546-558, 968, 1729; `Vehicle.cpp` 1501-1528, 1525; `Fire.cpp` 475; `World.cpp` 1871; `Object.cpp` 163-224, 210; `Ped.cpp` 2917-2931; `WiiPad.cpp` 2417, 2964, 2966, 3073, 3077-3086, 3285, 3299 | current source lines | **match** |
| "old" line cites: `HealthCheat` 395-407, `ArmourCheat` 560-564, `Weapon.cpp` 1128, `Bike.cpp` 2320/2329, `Vehicle.cpp` 1504, `Fire.cpp` 472, `World.cpp` 1865, `Object.cpp` 154-204, `Physical.cpp` 952 | parent commit `1be2690f` | **match** |
| `CPad::DoCheats` at `Pad.cpp:2227-2239` | current `src/core/Pad.cpp` (2273-2285; parent 2227-2239) | **mismatch fixed**: now states both |
| `KangarooCheat` old 755-773 | parent `Pad.cpp` 716-734; current 755-780 | **mismatch fixed** to old 716-734 |
| `ProcessCollisionSectorList` old `Physical.cpp:1715` | parent `src/entities/Physical.cpp` 1712 (current 1728-1729) | **mismatch fixed** to old 1712 |
| `input-script-coop-cheats.txt`: 1,088 bytes, SHA256 `c7373d77c7ae53b5f0a0a94323d1aa86838d3aa3b598dede3d6d5a89c084f5aa`, hurts 1 and 2 by 40 at 12 s, health at 14 s, armour at 18 s | fresh `Get-Item` / `Get-FileHash` / file contents | **match** |
| Release identity: ELF 37,451,488 B raw SHA256 `ebd7deed...65af3`, loadable 5,440,996 B raw loadable SHA256 `4c3f80c7...1e56`, normalized loadable SHA256 `35028d07...6604`, DOL 5,441,296 B MD5 `7A75206F...4365` SHA256 `4006352F...C73` | fresh `revc44-release-gate.py` run and file hashes on `build-wii-release` | **match** (full gate output below) |
| Hidden logs: 862,290 / 859,866 bytes; SHA256 `021476...2c60` / `87499a...9737`; 8,823 / 8,802 lines; 0 Invalid read, Invalid write, PANIC, CoreTiming.*assert, session off | direct file reads and Python `readlines()` | **match** |
| SD restored: `input-script.txt` 1,088 B SHA256 `37f041c2...4f49`; `autotest.txt` 5 B `4 400` SHA256 `ba4d8182...ce1` | read-only FAT chain read of `F:/opencode_tmp/reVC-sd-39.img` | **match** |
| All fourteen host tests exit 0 | fresh rebuild and run | **match** (output below) |
| Commit message "21 failures against the pre-fix stub" | historical 168-line test file from `3b358f7a`/`1be2690f` | **historical, unchanged**: that was the 168-line test; the strengthened 215-line test has 70 checks.  The stub itself was not rerun. |

### Items checked with nothing found

- **WiiPad hurt/cheat steps** (`src/wii-port/WiiPad.cpp`): the `hurt %u %d %u` grammar validates player 1..4 and rejects amount 0, stored in `step.duration` (u32); `cheat %u %31s` accepts only `health`/`armour`; `step = ScriptedStep()` zero-initializes `cheatKind`; dispatch uses `CCoop::GetPlayerPed(step.player - 1)`, which validates 0..3 and therefore works for players 3 and 4; an absent player is a no-op; health is floored at 1, armour at 0; single-shot `step.applied` latch.  Negative amount is read by `%u` as a large unsigned (health -> 1, armour -> 0), debug-only.  **Nothing found**; no runtime change.
- **SharePlayerProfile timing and health** (`src/core/Coop.cpp:632-665`, called at 2877 every `CCoop::Update` after the spawn loop): runs every frame, so mid-game script changes to player 1's max health/armour/upgrade flags (`Script7.cpp:1159`, 1166-1175; `Script4.cpp:272,279`; `Script7.cpp:635`) propagate to every present partner on the next frame.  It writes only `m_nMaxHealth`, `m_nMaxArmour`, `m_bFireproof`, `m_bFastReload`, `m_bInfiniteSprint`, `m_bDriveByAllowed`; it never writes `m_fHealth` or `m_fArmour`, so it cannot overwrite a partner's health/armour.  Absent slots (`m_pPed == nil`) are skipped; the log line runs only on a change.  **Nothing found**; no runtime change.
- **PartyBombCulpritSlot invalid driver/rigger/-1** (`PartySource.h:74-84`, `Vehicle.cpp:1510-1523`): driver and rigger slots are range-checked 0..3, fallback is 0..3 else 0; `Vehicle.cpp` checks `m_pBombRigger->IsPed()`, cleans the previous `m_pBlowUpEntity` reference, falls back to `FindPlayerPed()` if the chosen slot's ped is nil, and registers the reference.  A -1 or out-of-range driver/rigger reaches the next valid source then player 1.  **Nothing found**; no runtime change.
- **Tear gas vs mission chars** (`World.cpp:1863-1875`, `PartyTearGasAffects`): a partner (`isPlayer=true, isMissionChar=true`) is affected; player 1 is affected; a non-player `MISSION_CHAR` stays exempt; an ordinary ped is affected; dead/in-vehicle/on-fire/fireproof checks are unchanged.  **Nothing found**; no runtime change.
- **Script fire vs partners on foot/in vehicles** (`Fire.cpp:470-478`): `PartyScriptFireFlees(ped->IsPlayer())` is false for any player (on foot or in a vehicle), so no `SetFlee`/`SetMoveAnim`; a non-player still flees.  `ProcessFire` was already any-player.  **Nothing found**; no runtime change.
- **Beachball scoring/multi-player** (`Object.cpp:165-225`, `Physical.cpp:965-969`): nearest present on-foot player is selected in 2D (absent and in-vehicle skipped; tie keeps the lower slot; slots 0..3 all reachable); kick and bounce use the stock thresholds; bounces/score/`RegisterHighestScore` stay on the shared ball; the debug log names the kicker; `ApplyCollisionAlt` resets bounces only when `B` is not any player ped (`IsAnyPlayerPed(nil)` is false).  The "nearest player regardless of side" rule is the documented design at `PartySource.h:121-124`, not a defect.  **Nothing found**; no runtime change.
- **Partner vehicle operator slot when shared/empty** (`PartySource.h:62-69`, `Weapon.cpp:1133-1141`): a player driver is recognized in any slot 0..3, a non-player/empty driver falls back to player 1; the selected pilot is nil-checked and falls back to `FindPlayerPed()`.  **Nothing found**; no runtime change.
- **Automobile gear block and KeepAreaAroundPlayerClear** (`Automobile.cpp:921`, `3363-3365`): gear/bus-door/force uses `IsPartyVehicle(this)` (nil-safe, player-1 vehicle or partner-driven vehicle); controls-disabled clears around `pDriver` when it is a player, otherwise player 1, with a nil check.  **Nothing found**; no runtime change.
- **Ped.cpp boat target selection** (`Ped.cpp:2917-2931`): scans all four present player peds for `m_pCurrentPhysSurface == m_pMyVehicle`; `PartyFirstPlayerSlot` returns the first matching slot or -1 (nil-checked, count clamped to 4); only a found boarder sets `OBJECTIVE_KILL_CHAR_ON_BOAT` and plays `SOUND_PED_CAR_JACKED`; the `CharCreatedBy != MISSION_CHAR || !bIsPlayerFriend` gate is unchanged.  **Nothing found**; no runtime change.
- **Physical collision bookkeeping** (`Physical.cpp:1728-1729`, `967-968`): `Aped` is assigned `(CPed*)A` unconditionally at function entry, so evaluating `Aped->m_pCollidingEntity == B` is safe for non-ped `A`; `PartyCollisionStateApplies(IsAnyPlayerPed(A), ...)` requires both any-player and matching entity, otherwise leaves the pointer alone; `IsAnyPlayerPed(nil)` returns false.  **Nothing found**; no runtime change.
- **Health/armour cheat when some slots are absent** (`Pad.cpp:396-429`, `582-603`): loops slots 0..3 with `PartyCheatApplies(slot, player != nil)`, so absent slots are skipped; `healed`/`armoured` bitmasks only mark present players; the log prints 0.0 for absent ones; `HealthCheat` repairs only vehicles actually occupied by present players.  **Nothing found**; no runtime change.
- **`input-script-coop-cheats.txt` at the repo root**: 93 lines, 1,088 bytes, SHA256 `c7373d77...f5aa`; it contains the `hurt 12000 1 40`, `hurt 12000 2 40`, `cheat 14000 health`, `cheat 18000 armour` steps used for the REVC-56 evidence, so it is kept as evidence.  **Nothing found**.
- **Adjacent pre-existing observation (not changed)**: `CVehicle::ActivateBombWhenEntered` (`Vehicle.cpp:1537-1551`) assigns `m_pBlowUpEntity = m_pBombRigger` without the `CleanUpOldReference` that REVC-56 added to `ActivateBomb` (`Vehicle.cpp:1517-1518`).  It is outside the REVC-56 diff and reachable only if `m_pBlowUpEntity` was already set on a still-live entity (the other setter, `Vehicle.cpp:1389-1393`, runs when a vehicle is destroyed by an explosion); recorded here for a future change, not fixed in this sweep.  No runtime change.

### Host tests at REVC-57

Fresh build with `C:/devkitPro/msys2/usr/bin/g++.exe -std=c++17 -Wall -Wextra -I src/core` (plus `-I src/wii-port` for `wii_memguard_test`), 14 tests, all exit 0:

```
count 14
wii_arena_clear_test : exit=0 : arena clear tests: all passed
wii_arm_gesture_test : exit=0 : arm gesture tests: all passed
wii_dance_prompt_test : exit=0 : dance prompt tests: all passed
wii_death_arrest_test : exit=0 : death/arrest tests: all passed
wii_garage_party_test : exit=0 : garage party tests: all passed
wii_memguard_test : exit=0 :
wii_party_pad_test : exit=0 : party pad tests: all passed
wii_party_source_test : exit=0 : party source tests: all passed
wii_pedtype_test : exit=0 : pedtype tests: all passed
wii_pitch_spot_test : exit=0 :
wii_rc_result_test : exit=0 :
wii_run_target_test : exit=0 :
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_venue_search_test : exit=0 :
```

### Runtime and release evidence at REVC-57

No runtime source file changed in REVC-57 (only `tests/wii_party_source_test.cpp` and docs), so there is no new Dolphin run and no rebuild: the REVC-56 hidden muted Dolphin logs in `C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-before-cheats.log` and `dolphin-revc56-after-cheats.log` remain the runtime evidence, and the REVC-56 release ELF/DOL remain the current binaries.  Both log hashes, line counts, error counts and the restored SD image files were re-verified read-only above.  The release gate was re-run fresh on `build-wii-release/src/reVC.elf`:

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
contains "WII memguard guard" etc: []
```

Converted DOL `build-wii-release/src/reVC.dol`: 5,441,296 bytes, MD5 `7A75206F005B68B90B988FAC68AB4365`, SHA256 `4006352FE785E4A0597886D7BF5F8AAE8565888EB25784A625F1A1FD6C6FFC73` (unchanged from REVC-56).

## REVC-61: the Ped/PedAI party audit, and the garage driver

**Result:** ten player-1-only defects (three in `src/peds/PedAI.cpp`, seven in
`src/control/Garages.cpp`) were found and fixed in commit `ee953f3a`
(`src/core/PartyPed.h` + `src/core/GarageParty.h` + `tests/wii_party_ped_test.cpp`).
`src/peds/Ped.cpp` had no remaining real defect beyond sites already covered by
the party-wide `IsPlayer()` predicate or by the shared player-1 wallet/wanted
design, and was not changed.  All 16 host tests pass.  The release was rebuilt
from `ee953f3a`, and both hidden muted Dolphin runs exited 0 with 0 fault
markers.

### Enumeration and classification

Counts are per source line in the current tree (`coop-debug` at `ee953f3a`),
grouped by function.  `CPed::IsPlayer()` (`src/peds/Ped.cpp:7824-7825`) is
true for `PEDTYPE_PLAYER1..4`, so a site whose only question is "is this ped a
player?" is already party-wide.  `CWorld::Players` slots are 0=player 1,
1..3=players 2..4.  Classification: **(a)** correctly player-1-only by design,
**(b)** applies / must apply to every present party member, **(c)** needs a
party-wide rule.

- `src/peds/Ped.cpp`: 99 lines containing `IsPlayer()` / 101 occurrences.
  Three are comments (`2442`, `2702`, `7511`); one code line is in the
  never-defined `#ifdef CAR_AIRBREAK` (`2875`); the mixed line `4802` also
  contains `FindPlayerPed()`.  Direct non-`IsPlayer` reads: 9 `FindPlayerPed`,
  1 `FindPlayerSpeed`, 11 `PlayerInFocus`, 2 `CPad::GetPad(0)`, 2
  `PEDTYPE_PLAYER1` (the `IsPlayer` definition), 0 `FindPlayerEntity`, 0
  `FindPlayerCoors`, 0 `FindPlayerHeading`, 0 `GetPlayer()`, 0
  `m_pPlayerPed`, 0 `Players[0]`, 0 `Pads[0]`; the two `FindPlayerVehicle`
  matches are the `FindPlayerVehicleApproaching` helper name/declaration (lines
  53 and 8902), not a direct `FindPlayerVehicle()` call.
- `src/peds/PedAI.cpp`: 68 `IsPlayer()` lines at `d2a64847`, 71 now because
  the new `PartyAttackPlayerSlot` helper has three.  Direct non-`IsPlayer`
  reads at `d2a64847`: 9 `FindPlayerPed`, 1 `FindPlayerVehicle`, 1
  `CPad::GetPad(0)`, 0 `PlayerInFocus`, 0 `FindPlayerEntity`, 0
  `FindPlayerCoors`, 0 `FindPlayerHeading`, 0 `GetPlayer()`, 0 `m_pPlayerPed`,
  0 `Players[0]`, 0 `Pads[0]` (the new helper also has two comment lines
  naming `FindPlayerPed`/`FindPlayerVehicle`).
- Across the `Ped.cpp` / `PedAI.cpp` audit, excluding the three comment lines
  and counting the mixed `Ped.cpp:4802` once: **33 sites classified (a)**,
  **172 classified (b)**, **2 classified (c)**.

#### `IsPlayer()` sites in `src/peds/Ped.cpp` (99 lines)

Every row below is **(b)**, action **none**, unless noted: the predicate is on
the ped itself, the target, a driver/passenger, or a near ped, and `IsPlayer()`
already covers all four player ped types.  Verified in the current tree.

| Function | Lines | Count | Class | Action |
|---|---|---|---|---|
| `SetMoveAnim` | 700 | 1 | (b) | none; leader `IsPlayer()` covers partners |
| `RestorePreviousState` | 855 | 1 | (b) | none |
| `ScanForThreats` | 942 | 1 | (b) | none; near-player check |
| `ClearLookFlag` | 1138 | 1 | (b) | none |
| `MoveHeadToLook` | 1191 | 1 | (b) | none |
| `ClearAimFlag` | 1285 | 1 | (b) | none |
| `AimGun` | 1298, 1308, 1317 | 3 | (b) | none |
| `RestoreGunPosition` | 1334 | 1 | (b) | none |
| `WillChat` | 1456 | 1 | (b) | none; stranger `IsPlayer()` covers partners |
| `WorkOutHeadingForMovingFirstPerson` | 1567 | 1 | (b) | none; own pad via `GetPadFromPlayer` |
| `UpdatePosition` | 1615, 1623 | 2 | (b) | none |
| `ProcessControl` | 1881, 1954, 1985, 1990, 2018, 2207, 2221, 2223, 2256, 2280, 2293, 2387, 2442, 2506, 2538, 2554, 2626, 2702, 2710, 2828, 2875, 2917, 2980, 2997 | 24 | (b) 21 + (a) 1 + 2 comments | 2875 is under `#ifdef CAR_AIRBREAK` (never defined) — no action; 2442/2702 are comments; 2443/2538/2554/2712 read the ped's own pad; 2917-2931 party-wide boat boarder; 2207-2223 party bump timer |
| `ProcessEntityCollision` | 3036, 3158, 3189 | 3 | (b) | none |
| `PlayFootSteps` | 3390, 3400 | 2 | (b) | none |
| `SetDirectionToWalkAroundObject` | 3594, 3620 | 2 | (b) | none; own move speed fixed in REVC-53 |
| `PedSetOutCarCB` | 4175, 4185, 4202, 4253, 4264 | 5 | (b) | none; 4202 hooker driver `IsPlayer()` covers partners |
| `PedSetDraggedOutCarCB` | 4330 | 1 | (b) | none |
| `PedSetInCarCB` | 4370, 4415, 4429, 4433, 4459, 4606, 4608 | 7 | (b) | none; all seat/entry uses cover partners |
| `AddWeaponModel` | 4664 | 1 | (b) | none |
| `RemoveWeaponModel` | 4695 | 1 | (b) | none |
| `SetCurrentWeapon` | 4802 | 1 | (a)/(b) mixed | `IsPlayer()` updates every player; the `FindPlayerPed()` guard is the stock early-init null check, listed under non-`IsPlayer` reads below. No action. |
| `RemoveWeaponWhenEnteringVehicle` | 4886, 4892 | 2 | (b) | none |
| `ReplaceWeaponWhenExitingVehicle` | 4907 | 1 | (b) | none |
| `PreRender` | 4930, 5007 | 2 | (b) | none |
| `Render` | 5158, 5175 | 2 | (b) | none |
| `Idle` | 5269 | 1 | (b) | none |
| `SetFall` | 5304, 5328 | 2 | (b) | none |
| `Fall` | 5369, 5405 | 2 | (b) | none |
| `SetLanding` | 5497 | 1 | (b) | none |
| `SetGetUp` | 5544 | 1 | (b) | none; partner takes the `IsPlayer()` branch, not pad 0 |
| `SetWanderPath` | 6175 | 1 | (b) | none |
| `SetEvasiveStep` | 6942, 6960 | 2 | (b) | none |
| `SetEvasiveDive` | 7025, 7041, 7099, 7124 | 4 | (b) | none |
| `SetDie` | 7192 | 1 | (b) | none |
| `AnswerMobile` | 7511 | 1 | comment | `// bool unused = IsPlayer();` — not code |
| `SeekCar` | 7619, 7621, 7624, 7706, 7716 | 5 | (b) | none; seat rules identical for partners |
| `FlagToDestroyWhenNextProcessed` | 9016 | 1 | (b) | none |
| `FinishLaunchCB` | 9370, 9409 | 2 | (b) | none; jump launch/party separation for any player |
| `SetRadioStation` | 9509 | 1 | (b) | none |
| `WarpPedIntoCar` | 9555 | 1 | (b) | none |
| `AttachPedToEntity` | 9628, 9634, 9646 | 3 | (b) | none; mission attach uses any player |
| `PositionAttachedPed` | 9698 | 1 | (b) | none |
| `Undress` | 9755 | 1 | (b) | none; model change covers any player |

#### Non-`IsPlayer` player reads in `src/peds/Ped.cpp`

| Site | Class | Why / action |
|---|---|---|
| `CalculateNewVelocity` 1510 `FindPlayerPed() == this` | (a) | Non-reticle fallback; Standard co-op takes `CCoop::UsesReticleAim()` first. Stock player-1 mouse camera path only. No action. |
| `ProcessControl` 2876 `CPad::GetPad(0)` | (a) | Inside `#ifdef CAR_AIRBREAK`, never defined; dead code. No action. |
| `ProcessControl` 2993 `SetLeader(FindPlayerPed())` | (a) | `FANNYMAGNET` keyboard/debug cheat, not exposed on Wii (COOP-REVIEW REVC-56). No action. |
| `PedSetOutCarCB` 4203-4208 `Players[PlayerInFocus]` (6 lines) | (a) | `PlayerInFocus` is left at player 1 by co-op; this is the shared hooker/wallet slot, and the hooker's own `CivilianPed` logic checks `pDriver->IsPlayer()`, so a partner-driven car works. No action. |
| `PedSetInCarCB` 4404 `farePlayer` fallback | (b) | Already party-wide: REVC-53 finds the first present player in the bus; fallback is only the impossible no-ped case. No action. |
| `PedSetInCarCB` 4416-4419 `Players[PlayerInFocus]` (4 lines) | (a) | Same shared hooker slot as above; `PlayerInFocus == 0`. No action. |
| `PedSetInCarCB` 4509 `ped != FindPlayerPed()` | (a) | Inside `CharCreatedBy == RANDOM_CHAR`; partners are `MISSION_CHAR` (`Coop.cpp:1468`), so they never enter it. No action. |
| `SetCurrentWeapon` 4802 `FindPlayerPed() && IsPlayer()` | (a) | Null guard for early initialisation; the `IsPlayer()` branch updates every player. Co-op `SessionBlocker` rejects a nil lead, so no partner runs without player 1. No action. |
| `PreRender` 5114 `FindPlayerSpeed()` | (a) | Cosmetic rain-splash suppression for every ped near the shared camera, using the stock player-1 speed. No gameplay or party identity. No action. |
| `SetGetUp` 5546 `CPad::GetPad(0)` | (a) | Only the `!IsPlayer()` branch; partners take the `if (IsPlayer())` branch at 5544. No action. |
| `SetEvasiveDive` 7125 `FindPlayerPed()->m_pWanted` | (a) | Law reads player 1; `ShareWantedLevel` mirrors a partner's rise to the party. No action. |
| `IsPlayer` 7821, 7824 `PEDTYPE_PLAYER1` | (b) | 7821 is `#if 0`; 7824 is the actual party-wide predicate (`PLAYER1 || PLAYER2 || PLAYER3 || PLAYER4`). Verified. No action. |
| `Wait` 8902 `FindPlayerVehicleApproaching` | (b) | Already party-wide: REVC-53 helper scans all four `CWorld::Players`. No action. |
| `DeleteSunbatheIdleAnimCB` 8976 `FindPlayerPed()` fallback | (b) | Already party-wide: `NearestPlayerPed` scans all four; fallback only if no players. No action. |
| `Solicit` 9098 `Players[PlayerInFocus].m_nMoney` | (a) | Shared wallet, `PlayerInFocus == 0`. No action. |
| `FinishLaunchCB` 9392 `ped == FindPlayerPed()` | (a) | Non-reticle fallback; Standard co-op uses `IsFacingAim` for every player. No action. |
| `Undress` 9751 `this == FindPlayerPed()` | (a) | Scripted change-of-clothes during missions/cutscenes; co-op is suspended there (`SessionBlocker`). No action. |

#### `IsPlayer()` sites in `src/peds/PedAI.cpp` (71 lines)

Every row is **(b)**, action **none**, unless noted: the self/target/driver
checks already cover `PEDTYPE_PLAYER2..4`; the pad reads inside these paths
were fixed in REVC-53.  The three new lines 73/76/79 are in the new
`PartyAttackPlayerSlot` helper added by REVC-61.

| Function | Lines | Count | Class | Action |
|---|---|---|---|---|
| `PartyAttackPlayerSlot` (new) | 73, 76, 79 | 3 | (b) | Added by REVC-61 to find any player slot, driver or passenger; feeds `PartyThreatIgnored` |
| `SetObjective` | 192, 380, 397 | 3 | (b) | none; driver pad fallback is 0 only for non-player drivers |
| `ClearObjective` | 619 | 1 | (b) | none |
| `UpdateFromLeader` | 713, 734 | 2 | (b) | none; leader includes partners |
| `ProcessObjective` | 953, 1156, 1282, 1321, 1600, 1801, 1908, 1910, 2062, 2076 | 10 | (b) | none; REVC-53 own move speed/leave-car/enter-car/AnyPlayerWantsCar verified |
| `ReactToPointGun` | 2209, 2216, 2244, 2255, 2273 | 5 | (b) | none; the leader early-out is fixed below |
| `ReactToAttack` | 2296, 2303 | 2 | (b) | none; the leader guard is fixed below |
| `PedAnimAlignCB` | 2508 | 1 | (b) | none; REVC-53 bike-drag any player verified |
| `PedAnimDoorOpenCB` | 2655, 2667, 2770 | 3 | (b) | none; seat player's own pad fixed REVC-53 |
| `PedAnimPullPedOutCB` | 2854 | 1 | (b) | none; own pad fixed REVC-53 |
| `PedAnimGetInCB` | 2921, 2934, 2935, 2987, 3003, 3014 | 6 | (b) | none; REVC-53 quick jump-in uses entering player's own pad |
| `PedAnimDoorCloseCB` | 3113 | 1 | (b) | none |
| `PedAnimStepOutCarCB` | 3276 | 1 | (b) | none; REVC-53 own pad |
| `SetCarJack` | 3752 | 1 | (b) | none |
| `SetBeingDraggedFromCar` | 3827 | 1 | (b) | none |
| `SetExitCar` | 4199, 4208, 4213, 4320, 4394, 4417, 4574 | 7 | (b) | none; own pads via `GetPadFromPlayer` |
| `ExitCar` | 4646 | 1 | (b) | none |
| `GetNearestDoor` | 4766, 4767 | 2 | (b) | none |
| `PedSetQuickDraggedOutCarPositionCB` | 5135, 5147 | 2 | (b) | none |
| `PedSetDraggedOutCarPositionCB` | 5224, 5240, 5252 | 3 | (b) | none |
| `SetEnterTrain` | 5379 | 1 | (b) | none |
| `RegisterThreatWithGangPeds` | 5514, 5526 | 2 | (b) | none here; the player-attacker early-out is fixed below |
| `Duck` | 5996 | 1 | (b) | none |
| `KillCharOnFootArmed` | 6476, 6499, 6512, 6531, 6532, 6596 | 6 | (b) | none; own target pad fixed REVC-53; wanted reads are player 1 by design |
| `KillCharOnFootMelee` | 6753, 6814, 6847, 6848, 6887 | 5 | (b) | none; own target pad fixed REVC-53; wanted reads are player 1 by design |

#### Non-`IsPlayer` player reads in `src/peds/PedAI.cpp`

| Site | Class | Why / action |
|---|---|---|
| `SetObjective` 399 `CPad::GetPad(0)` | (a) | Only when `m_carInObjective->pDriver` is not a player; a player driver gets their own pad (REVC-53). No action. |
| `ProcessObjective` 954, 968 `FindPlayerPed()->m_pWanted` | (a) | Cop chasing any player reads the shared wanted level; law reads player 1. No action. |
| `ProcessObjective` 1932 `FindPlayerVehicle()` (`bHeldHostageInCar`) | (a) | Only under `CTheScripts::IsPlayerOnAMission()`; co-op is suspended during missions. No action. |
| `ReactToPointGun` 2195 (old) `FindPlayerPed() == m_leader` | (b) | **Fixed (REVC-61):** now `PartyLeaderIsPlayer(CCoop::GetPlayerIndex(m_leader))` at line 2222. |
| `ReactToAttack` 2295 (old) `FindPlayerPed() != m_leader` | (b) | **Fixed (REVC-61):** now any player leader at line 2322. |
| `PedAnimDoorOpenCB` 2670 `FindPlayerPed()->SetWantedLevelNoDrop(1)` | (a) | Shared wanted level; a rise on player 1 is mirrored to the party by `ShareWantedLevel`. No action. |
| `PedAnimGetInCB` 3015 `FindPlayerPed()->SetWantedLevelNoDrop(1)` | (a) | Same shared wanted rule. No action. |
| `RegisterThreatWithGangPeds` 5468-5470 (old) `FindPlayerPed()`/`FindPlayerVehicle()` | (c) | **Fixed (REVC-61):** replaced by `PartyAttackPlayerSlot` + `PartyThreatIgnored` at lines 5495-5504. |
| `KillCharOnFootArmed` 6500, 6513, 6730 `FindPlayerPed()->m_pWanted` | (a) | Target `IsPlayer()` includes partners; the ignored/cops flags are player 1's shared law state. No action. |
| `KillCharOnFootMelee` 6782, 6795 `FindPlayerPed()->m_pWanted` | (a) | Same. No action. |

#### Garage and seat-entry paths

| Site | Class | Action |
|---|---|---|
| `CGarage::PedInCarToWorkOn` (`Garages.cpp:1466`) | (b) | **Fixed (REVC-61):** returned the first player in the car regardless of seat; now driver first via `GarageWorkingPlayerSlot` (`GarageParty.h`).  This fixes the frozen pad, `m_pBombRigger`, `CenterCarInGarage` exception and `WhichPlayersCar` log for partner-driven cars with player 1 aboard. |
| `CGarage::CarAtTheDoor` (`Garages.cpp:1624`) | (c) | **Fixed (REVC-61):** returned player 1's vehicle whenever player 1 was in one, even across the map; now the nearest party vehicle via `GarageNearestVehicleSlot`, so the partner's car at the collector's door is seen. |
| Collector garage distance (`Garages.cpp:962-975`) | (b) | **Fixed (REVC-61):** close test now uses `GaragePartyWithin` over all present players (40 m), not `FindPlayerCoors()` of player 1. |
| Collector garage controls (`Garages.cpp:992-1012`) | (b) | **Fixed (REVC-61):** freeze/release every present player's own pad (`SetPartyControlsDisabledForGarage`), not `CPad::GetPad(0)`. |
| Hideout garage `GS_OPENED` (`Garages.cpp:1224-1255`) | (c) | **Fixed (REVC-61):** close/full/force-close tests now use party members and nearest party vehicle (`GaragePartyWithin`, `GarageNearestVehicleSlot`). |
| Hideout garage `GS_FULLYCLOSED` (`Garages.cpp:1266-1302`) | (c) | **Fixed (REVC-61):** door opens for any present player near the garage (on foot 2.8 m, in vehicle 10 m), and the full-garage message uses the nearest party vehicle at the door, not player 1's. |
| Rotating garage door collision (`Garages.cpp:552-557`) | (b) | **Fixed (REVC-61):** every present player's door/standing state is checked via `GaragePlayerClearsDoor` / `GaragePartyClearsDoor`, not only player 1's. |
| `CGarage::IsPlayerOutsideGarage` / `IsPlayerEntirelyInsideGarage` | (c) | Already fixed REVC-52 via `GaragePartyOutside` / `GaragePartyInside`; re-verified. No action. |
| `CGarage::CarToWorkOn` | (b) | Already fixed REVC-52: chooses a party car inside the garage, player 1 first; re-verified. No action beyond `PedInCarToWorkOn` driver selection. |
| Respray / bomb shop freeze, release and money/wanted (`Garages.cpp:576-625`, `755-786`) | (a)/(b) | Controls: driver pad fixed REVC-52, now the correct driver via `PedInCarToWorkOn`, and release loops over every present player. Wallet/wanted: player 1 by design (shared wallet, law reads player 1). |
| `CGarage::CenterCarInGarage` (`Garages.cpp:2495-2501`) | (b) | Already fixed REVC-52 to except working car/driver; with `PedInCarToWorkOn` fixed it now excepts the actual driver when player 1 rides as passenger. |
| `AnyPlayerInThisVehicle`, `ThrowCarsNearDoorOutOfGarage`, `StoreAndRemoveCarsForThisHideout` | (c) | Already party-wide (6df35296); re-verified. `CancelPlayerEnteringCars` stays player 1 but is guarded by `AnyPlayerInThisVehicle` for every party member. No action. |
| `CGarage::Update` camera (`Garages.cpp:407-420`) | (a) | Player 1's camera by design; cosmetic. No action. |
| Mission/script/hideout-script/keepcar garages (`GARAGE_MISSION*`, `GARAGE_FOR_SCRIPT_*`, `GARAGE_KEEPS_OPENING_FOR_SPECIFIC_CAR`, `GARAGE_MISSION_KEEPCAR`) | (a) | Mission/script content; co-op is suspended during missions (`SessionBlocker`). Left on player 1 as before. |
| `CGarages::GivePlayerDetonator` (`Garages.cpp:2351`) | (a) | Detonator is player 1's; the party's bomb money/detonator stay player 1's by the REVC-52 design. No action. |
| `PedSetInCarCB`, `PedSetOutCarCB`, `SeekCar` (`Ped.cpp:4354-4618`, `7538-7741`) | (b) | Re-audited; every branch that matters to players uses `IsPlayer()` (true for PLAYER1..4), own pad (`GetPadFromPlayer`), and the REVC-53 bus-fare / player-seek rules. No remaining player-1 assumption found. |
| `PedAnimDoorOpenCB`, `PedAnimPullPedOutCB`, `PedAnimGetInCB`, `PedAnimDoorCloseCB`, `PedAnimStepOutCarCB`, `PedAnimAlignCB`, `SetEnterCar`, `SetExitCar`, `ExitCar`, `SetCarJack`, `SetBeingDraggedFromCar`, `WarpPedIntoCar` | (b) | Re-audited; own pads fixed REVC-53, all player branches use `IsPlayer()`/`IsAnyPlayerPed`, no remaining `FindPlayerPed()`/`Pads[0]` seat assumption found. |

### The pure rule module and host test

`src/core/PartyPed.h`:

- `PartyLeaderIsPlayer(int leaderSlot)` — slots 0..3 are human players; -1/out-of-range are no leader or an NPC.
- `PartyThreatIgnored(bool missionChar, bool playerFriend, bool gang7, int attackerPlayerSlot, bool attackerIsPlayerPed, bool attackerIsLeader)` — the party-wide replacement for the `RegisterThreatWithGangPeds` early-outs.  Mission friends ignore any player's attack (ped or vehicle); gang7 ignores any player's ped; a leader is still ignored.

`src/core/GarageParty.h` additions:

- `GarageWorkingPlayerSlot(const GaragePartyDriver*, int count)` — driver of the working vehicle first, then the first present rider, else -1.
- `GarageNearestVehicleSlot(const GaragePartyVehicle*, int count)` — the present player's vehicle nearest the garage, else -1 (ties keep the lower slot; negative distances are ignored).
- `GaragePartyWithin(const GaragePartyMember*, int count, float onFootRadiusSq, float inCarRadiusSq)` — any present player within the on-foot or in-car radius (inclusive; negative radii/distances ignored).
- `GaragePlayerClearsDoor(...)` / `GaragePartyClearsDoor(...)` — whether a player/door needs the rotating door non-solid.

`tests/wii_party_ped_test.cpp` covers all of the above including 0/negative/out-of-range slots, absent players, player 1 not present, `count` clamping at 4, boundary equality, tie-breaking and fallbacks.

Host build and run:

```
C:/devkitPro/msys2/usr/bin/g++.exe -std=c++17 -Wall -Wextra -I src/core tests/wii_party_ped_test.cpp -o wii_party_ped_test
./wii_party_ped_test
```

Before the fix, compiling the same test against temporary copies of the headers with the old player-1-only / first-rider rules gave:

```
FAIL: leader slot range: slot 1 is player 2
FAIL: leader slot range: slot 2 is player 3
FAIL: leader slot range: slot 3 is player 4
FAIL: threat from partner ped: mission friend ignores a partner's attack
FAIL: threat from partner ped: gang7 ignores a partner's attack
FAIL: threat from partner ped: mission friend ignores a partner's vehicle attack
FAIL: threat from partner ped: mission friend gang7 ignores player 3's attack
FAIL: threat non-player: mission friend ignores player 4's ped attack
FAIL: garage working player: partner 2 driving with player 1 passenger picks the driver
FAIL: garage working player: player 3 driving with player 1 and player 4 passengers
FAIL: garage nearest vehicle: partner 2's nearer car beats player 1's far car
FAIL: garage nearest vehicle: partner at the door wins over player 1 across the map
FAIL: garage nearest vehicle: strictly nearer slot wins over an equal-distance lower slot
FAIL: garage nearest vehicle: negative distance is ignored, zero distance is valid
FAIL: garage party within: player 1 absent, partner 2 near
FAIL: garage party within: valid partner distance still matches
FAIL: garage party door clearance: partner 2 under the door clears it
FAIL: garage party door clearance: player 3 under the door clears it
FAIL: garage party door clearance: player 1 absent, partner 2 under the door clears it
party ped tests: 19 failure(s)
```

After the fix:

```
party ped tests: all passed
exit=0
```

### All host tests (16: the 15 existing plus the new one)

Command: `C:/devkitPro/msys2/usr/bin/g++.exe -std=c++17 -Wall -Wextra -I src/core tests/wii_*_test.cpp` with `-I src/wii-port` for `wii_memguard_test` and `-I tests/speaker_stub -I src/wii-port -g` for `wii_speaker_test`, then each executable run directly.  Exact output (`count 16`):

```
wii_arena_clear_test : exit=0 : arena clear tests: all passed
wii_arm_gesture_test : exit=0 : arm gesture tests: all passed
wii_dance_prompt_test : exit=0 : dance prompt tests: all passed
wii_death_arrest_test : exit=0 : death/arrest tests: all passed
wii_garage_party_test : exit=0 : garage party tests: all passed
wii_memguard_test : exit=0 :
wii_party_pad_test : exit=0 : party pad tests: all passed
wii_party_ped_test : exit=0 : party ped tests: all passed
wii_party_source_test : exit=0 : party source tests: all passed
wii_pedtype_test : exit=0 : pedtype tests: all passed
wii_pitch_spot_test : exit=0 :
wii_rc_result_test : exit=0 :
wii_run_target_test : exit=0 :
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_speaker_test : exit=0 : scenario clip_lifecycle         checks=18 failures=0 | scenario warmup_pending_plays   checks=5 failures=0 | scenario priority               checks=5 failures=0 | scenario warmup_timeout         checks=4 failures=0 | scenario call_basic             checks=17 failures=0 | scenario call_resampling        checks=12 failures=0 | scenario call_waits_for_ring    checks=7 failures=0 | scenario call_consecutive       checks=7 failures=0 | scenario ownership              checks=11 failures=0 | scenario channel_switch         checks=6 failures=0 | scenario state_loss_recovery    checks=7 failures=0 | scenario pending_age            checks=5 failures=0 | scenario protocol_constants     checks=20 failures=0 | scenario warmup_deadline        checks=5 failures=0 | scenario powerdown_and_abort    checks=14 failures=0 | scenario call_guards            checks=28 failures=0 | scenario call_encoding          checks=9 failures=0 | scenario call_buffers           checks=13 failures=0 | scenario wake_and_modes         checks=6 failures=0 | scenario partner_handoff        checks=3 failures=0 | scenario priority_refresh       checks=4 failures=0 | scenario pending_age_bounds     checks=6 failures=0 | scenario state_loss_pending     checks=6 failures=0 | scenario linger_after_stream    checks=9 failures=0 | wii_speaker: 227 checks, 0 failures - all tests passed
wii_venue_search_test : exit=0 :
```

### Release identity at REVC-61

Built from code commit `ee953f3a` with `cmake --build build-wii-release --target reVC -j4` (configured `REVC_WII_MEMSET_GUARD=OFF`), run from the MSYS shell because the cache was created there.  Exact `revc44-release-gate.py` output:

```
file build-wii-release/src/reVC.elf bytes 37469284
raw sha256 bfa4749a1e28ae729bf9291d7496c5843e3b8d1ebc5c5d5cef456847a2e8e080
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4681300 memsz=4681300 flags=5
PT_LOAD[2] off=4697440 vaddr=0x8047ad60 filesz=762064 memsz=762064 flags=6
PT_LOAD[3] off=20016 vaddr=0x80534e30 filesz=0 memsz=3949248 flags=6
loadable bytes 5443364
raw loadable sha256 48712adddac544dc41edcc71702d9ec3267644eda0c6f708d674d7bae70cbd2f
stamp 'Dec 25 2026 01:45:19 UTC' git sha 'ee953f3ac0a48e5719ec278261e0bfae885279ed'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 01:45:19 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of 'ee953f3ac0a48e5719ec278261e0bfae885279ed' -> NUL bytes
normalized loadable sha256 0f8df9d0217ca6f6e60f704cdc5030b9057dbfa31ec851f3ac3a79c90d1d3394
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

ELF MD5 `AFC44B1E7077D892BE5A3A2CD629DA38`.  Converted DOL `build-wii-release/src/reVC.dol`: 5,443,664 bytes, MD5 `F7DF3455B065938B3904F256D2F92666`, SHA256 `b89924b4f217918e3eb9b96b201407b66d2243389486fa9ec731ffa0a5119902`.

Baseline before this change was ELF 37,456,300 bytes MD5 `BE3B3A2EB7D34B691266EF8CCFC794A9`, DOL 5,441,680 bytes MD5 `CBF2A716B5B24864487C0FAB6E74F419`.  New ELF is +12,984 bytes, new DOL is +1,984 bytes.

### Hidden muted Dolphin evidence

Runner: `powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\sherv\AppData\Local\Temp\opencode\revc56-run.ps1 -Name 'revc61-garage-passenger' -MaxSeconds 420 -Elf 'C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf'` (with the SD image's `input-script.txt` set to a 1,088-byte script: partner 2 enters the driver seat, player 1 the right-front passenger seat, then partner 2's car is warped into the Ocean Beach Pay'n'Spray).

Log: `C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc61-garage-passenger.log`

```
50:12:859 Core\Boot\Boot.cpp:546 N[BOOT]: Booting from executable: C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
50:13:279 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: build wii libogc gcc 15.2.0
50:13:878 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 4 player(s), 400 s of free roam, then quit
50:17:249 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: base set
50:17:288 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: session on
50:19:587 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
50:19:588 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 3 in
50:19:590 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 4 in
50:32:965 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 5 (player 2) warp to -2.5 -1257.4 at t=22001
50:33:102 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray on player 2's car
50:33:102 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: respray froze player 2's controls
50:35:804 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: garage released controls
53:34:767 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 400 s played, quitting
53:34:958 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
53:35:693 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

Runner result: `name=revc61-garage-passenger killed=False exitCode=0 elapsed=218s`.  Fault markers: `Invalid read` 0, `Invalid write` 0, `VK_ERROR_DEVICE_LOST` 0, `HLE_OS.cpp.*PANIC` 0, `CoreTiming.*assert` 0.

A second smoke run used `input-script-coop-cheats.txt` (the existing co-op cheat script) and the same autotest:

Log: `C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc61-coop-cheats.log`

```
55:24:997 Core\Boot\Boot.cpp:546 N[BOOT]: Booting from executable: C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
55:25:425 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: build wii libogc gcc 15.2.0
55:26:041 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 4 player(s), 400 s of free roam, then quit
55:29:314 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: base set
55:29:347 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: session on
55:31:516 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
55:31:518 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 3 in
55:31:520 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 4 in
55:39:487 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 0 (player 1) hurt 40 -> health=60 armour=0 at t=12010
55:39:487 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 1 (player 2) hurt 40 -> health=60 armour=0 at t=12010
55:40:844 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: health cheat healed=0xf health=100,100,100,100
55:43:490 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: armour cheat armoured=0xf armour=100,100,100,100
00:34:370 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 400 s played, quitting
00:34:408 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
00:35:146 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

Runner result: `name=revc61-coop-cheats killed=False exitCode=0 elapsed=321.8s`.  Fault markers: `Invalid read` 0, `Invalid write` 0, `VK_ERROR_DEVICE_LOST` 0, `HLE_OS.cpp.*PANIC` 0, `CoreTiming.*assert` 0.

After each run the SD image was restored and verified with `python C:\Users\sherv\AppData\Local\Temp\opencode\revc58-check-sd.py`; exact output:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

### Not covered by REVC-61

- Replay playback of a recorded partner (partners are not recorded; co-op suspends during replay via `SessionBlocker`).
- Hardware-only checks: Wii frame cost, librw async-present/skin-ring changes, Wii Remote speaker behaviour, and VRes/remote reconnect behaviour.
- `PedFight.cpp`'s remaining `FindPlayerPed()`/`PlayerInFocus` sites were outside this unit; the seat-entry and combat callbacks named in the brief were checked, and the remaining ones are shared wanted/stat/player-1 camera reads or the REVC-53 pad fix (`PedFight.cpp:3493-3494`).
- Mission/script garages and scripted change-of-clothes (`Undress`) remain player-1-only because co-op is suspended in missions/cutscenes (`CCoop::SessionBlocker`).

## REVC-62: the remaining player-1-only audit, melee targets, vehicle checks and replay peds

**Result:** the audit covered every `FindPlayerPed(`, `FindPlayerVehicle(`,
`FindPlayerCoors(`, `FindPlayerHeading(`, `FindPlayerSpeed(`, `Players[...PlayerInFocus]`,
`CPad::GetPad(0)`, `Pads[0]` and `Players[0]` site under `src/` outside the three
files REVC-61 already audited, at commit `80794e94`: **102 files, 1,394 matching
source lines, 1,550 occurrences**.  Of those, **1,326 lines are correctly
player-1-only by design (a)**, **53 are already party-wide (b)** and **15 lines
across 7 files are real partner defects (c)**.  All 15 (c) lines were fixed in
commit `2287aad6`, together with two non-pattern replay lines (`Replay.cpp:591`
and `Replay.cpp:1053`, both `PEDTYPE_PLAYER1`).  Four new engine-header-free
rule headers and three new host tests were added; all **19** host tests pass.
The release was rebuilt from `2287aad6`, and a hidden muted Dolphin smoke run
exited 0 with 0 fault markers.

### Enumeration and classification

Counts are raw pattern matches per source line in `80794e94` (the REVC-61 docs
commit), excluding `src/peds/Ped.cpp`, `src/peds/PedAI.cpp` and
`src/control/Garages.cpp`.  They include comments and declarations, exactly as
the REVC-56 and REVC-61 audits did.  `CWorld::PlayerInFocus` is a variable that
is kept at 0 for the whole session, so the array reads are counted as **PIF**
(`Players[CWorld::PlayerInFocus]`).  The literal function-call patterns
`PlayerInFocus(`, `m_pPlayerPed` and `GetPlayer(` have **0** matches in `src/`.

| Pattern | Meaning | Lines | Occurrences |
|---|---|---:|---:|
| FPe | `FindPlayerPed(` | 349 | 372 |
| FVe | `FindPlayerVehicle(` | 259 | 313 |
| FCo | `FindPlayerCoors(` | 172 | 176 |
| FHe | `FindPlayerHeading(` | 5 | 5 |
| FSp | `FindPlayerSpeed(` | 52 | 54 |
| PIF | `Players[CWorld::PlayerInFocus]` | 213 | 218 |
| G0 | `CPad::GetPad(0)` | 326 | 358 |
| Pd0 | `Pads[0]` | 11 | 13 |
| P0 | `Players[0]` | 39 | 41 |
| mPP | `m_pPlayerPed` | 0 | 0 |
| GP | `GetPlayer(` | 0 | 0 |
| **Total** | | **1,394 lines** | **1,550** |

Classification of the 1,394 lines: **(a) 1,326**, **(b) 53**, **(c) 15**.
The 15 (c) lines are the 15 rows marked `c` in the table below.  Some files are
mixed; the Class column is `a/b/c` line counts for that file.  Where a file is
marked by design, the classification follows the anchors in
`COUCH-COOP-DESIGN.md`: player 1 owns the shared camera, HUD, save/profile,
wallet, arsenal and wanted level, and the law/AI target and stream around
player 1; co-op is suspended in missions, cutscenes and replay.  `IsPlayer()`
is true for PLAYER1..4 and `GetPadFromPlayer()` selects each player's own pad.

| File | FPe | FVe | FCo | FHe | FSp | PIF | G0 | Pd0 | P0 | Lines | a/b/c | Classification |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| `src/animation/CutsceneMgr.cpp` | 5 | 0 | 0 | 0 | 0 | 3 | 8 | 0 | 0 | 16 | 16/0/0 | by design: cutscene is player 1 / session off |
| `src/audio/AudioLogic.cpp` | 8 | 8 | 0 | 0 | 0 | 5 | 0 | 10 | 1 | 32 | 32/0/0 | by design: player 1 audio listener/engine/radio |
| `src/audio/MusicManager.cpp` | 2 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 | 4 | 4/0/0 | by design: player 1 radio keys |
| `src/audio/PolRadio.cpp` | 3 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 3 | 3/0/0 | by design: police radio reads player 1 wanted |
| `src/control/CarAI.cpp` | 13 | 22 | 18 | 0 | 4 | 6 | 0 | 0 | 0 | 60 | 60/0/0 | by design: law/traffic anchor on player 1 |
| `src/control/CarCtrl.cpp` | 6 | 16 | 13 | 0 | 5 | 2 | 0 | 0 | 0 | 41 | 41/0/0 | by design: traffic/law anchor on player 1 |
| `src/control/Darkel.cpp` | 16 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 18 | 16/2/0 | 2 (b) IsAnyPlayerPed kill guards; 16 (a) shared rampage/arsenal on player 1 |
| `src/control/GameLogic.cpp` | 10 | 0 | 2 | 0 | 0 | 5 | 6 | 0 | 0 | 23 | 23/0/0 | by design: player 1 wasted/busted, shortcut taxi, save |
| `src/control/Phones.cpp` | 1 | 2 | 0 | 0 | 0 | 1 | 3 | 0 | 0 | 7 | 7/0/0 | by design: scripted payphones are player 1 |
| `src/control/Pickups.cpp` | 2 | 4 | 4 | 0 | 0 | 8 | 1 | 0 | 0 | 17 | 15/2/0 | 2 (b) party pickup loop; 15 (a) shared wallet/arsenal redirect and player 1 camera |
| `src/control/Remote.cpp` | 0 | 2 | 0 | 0 | 0 | 9 | 0 | 0 | 0 | 11 | 11/0/0 | by design: remote-control mission feature is player 1 |
| `src/control/Replay.cpp` | 3 | 1 | 1 | 0 | 0 | 1 | 6 | 0 | 2 | 14 | 13/0/1 | 1 (c) fixed move-anim refresh; 13 (a) replay is player 1 (co-op suspended) |
| `src/control/RoadBlocks.cpp` | 6 | 2 | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 11 | 11/0/0 | by design: law anchor on player 1 |
| `src/control/Script.cpp` | 2 | 0 | 1 | 0 | 0 | 2 | 6 | 0 | 6 | 17 | 17/0/0 | by design: mission script is player 1 |
| `src/control/Script2.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1 | 1/0/0 | by design: mission script is player 1 |
| `src/control/Script3.cpp` | 4 | 0 | 2 | 0 | 0 | 6 | 2 | 0 | 0 | 14 | 14/0/0 | by design: mission script is player 1 |
| `src/control/Script4.cpp` | 3 | 0 | 0 | 0 | 0 | 3 | 0 | 0 | 0 | 6 | 6/0/0 | by design: mission script is player 1 |
| `src/control/Script5.cpp` | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 1 | 1/0/0 | by design: mission script is player 1 |
| `src/control/Script6.cpp` | 0 | 0 | 4 | 0 | 0 | 1 | 1 | 0 | 0 | 6 | 6/0/0 | by design: mission script is player 1 |
| `src/control/Script7.cpp` | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 1 | 1/0/0 | by design: mission script is player 1 |
| `src/control/Script8.cpp` | 0 | 0 | 1 | 0 | 0 | 1 | 1 | 0 | 0 | 3 | 3/0/0 | by design: mission script is player 1 |
| `src/control/SetPieces.cpp` | 7 | 7 | 5 | 0 | 4 | 0 | 0 | 0 | 0 | 16 | 16/0/0 | by design: set pieces around player 1 anchor |
| `src/core/AnimViewer.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 3 | 4 | 4/0/0 | by design: debug viewer uses Players[0] |
| `src/core/Cam.cpp` | 11 | 9 | 0 | 0 | 0 | 6 | 73 | 0 | 0 | 99 | 99/0/0 | by design: shared camera follows player 1 |
| `src/core/Camera.cpp` | 38 | 57 | 70 | 0 | 27 | 2 | 16 | 0 | 0 | 210 | 210/0/0 | by design: shared camera follows player 1 |
| `src/core/ControllerConfig.cpp` | 1 | 4 | 0 | 0 | 0 | 0 | 3 | 0 | 0 | 8 | 8/0/0 | by design: controller/menu UI |
| `src/core/Coop.cpp` | 1 | 0 | 1 | 0 | 0 | 0 | 1 | 0 | 1 | 4 | 3/1/0 | 3 (a) comments; 1 (b) lead pad mirrors to partners |
| `src/core/Coop.h` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1/0/0 | by design: helper comment only |
| `src/core/CoopModes.cpp` | 1 | 0 | 0 | 0 | 0 | 20 | 0 | 0 | 2 | 23 | 23/0/0 | by design: shared wallet, player 1 lead/Koth revive; per-player modes use CCoop::GetPlayerPed |
| `src/core/DeathFlow.h` | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1 | 1/0/0 | by design: helper comment only |
| `src/core/EventList.cpp` | 8 | 0 | 2 | 0 | 0 | 1 | 0 | 0 | 0 | 11 | 10/1/0 | 1 (b) partner crime position already fixed; 10 (a) shared wanted/wallet |
| `src/core/Fire.cpp` | 6 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 7 | 1/6/0 | 6 (b) partner fire loop already covers all players; 1 (a) comment |
| `src/core/Frontend.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 8 | 8 | 8/0/0 | by design: frontend/menu |
| `src/core/FrontendTriggers.h` | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 | 2 | 2/0/0 | by design: frontend/menu |
| `src/core/Frontend_PS2.cpp` | 0 | 0 | 0 | 0 | 0 | 1 | 41 | 0 | 0 | 42 | 42/0/0 | by design: frontend/menu |
| `src/core/Game.cpp` | 1 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 1 | 3 | 3/0/0 | by design: init/load uses player 1 |
| `src/core/GarageParty.h` | 1 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1/0/0 | by design: helper comments only |
| `src/core/Pad.cpp` | 40 | 9 | 1 | 0 | 0 | 1 | 4 | 1 | 2 | 57 | 57/0/0 | by design: menus/cheats; health/armour/kangaroo already party-wide (REVC-56) |
| `src/core/PartyPed.h` | 2 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 3 | 3/0/0 | by design: helper comments only |
| `src/core/PartySource.h` | 3 | 2 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 4 | 4/0/0 | by design: helper comments only |
| `src/core/PlayerInfo.cpp` | 9 | 11 | 4 | 1 | 1 | 45 | 5 | 0 | 0 | 76 | 75/0/1 | 1 (c) fixed upside-down car; 75 (a) FindPlayer* definitions, CPlayerInfo::Process slot 0, save/profile |
| `src/core/PlayerInfo.h` | 5 | 2 | 1 | 1 | 1 | 0 | 0 | 0 | 0 | 9 | 9/0/0 | by design: declarations |
| `src/core/Pools.cpp` | 0 | 0 | 0 | 0 | 0 | 4 | 0 | 0 | 2 | 6 | 6/0/0 | by design: save/load is player 1 |
| `src/core/Radar.cpp` | 0 | 1 | 0 | 3 | 1 | 0 | 0 | 0 | 0 | 5 | 5/0/0 | by design: radar/HUD follows player 1 |
| `src/core/References.cpp` | 5 | 2 | 0 | 0 | 0 | 2 | 0 | 0 | 0 | 9 | 9/0/0 | by design: player 1 death/respawn references |
| `src/core/Stats.cpp` | 0 | 0 | 0 | 0 | 0 | 3 | 0 | 0 | 0 | 3 | 3/0/0 | by design: shared profile stats |
| `src/core/Streaming.cpp` | 6 | 0 | 5 | 0 | 0 | 0 | 0 | 0 | 3 | 14 | 13/0/1 | 1 (c) fixed player surface; 13 (a) streaming/wanted anchor on player 1 |
| `src/core/User.cpp` | 0 | 0 | 0 | 0 | 0 | 3 | 0 | 0 | 0 | 3 | 3/0/0 | by design: profile/save slot 0 |
| `src/core/Wanted.cpp` | 0 | 1 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 2/0/0 | by design: wanted/law anchor on player 1 |
| `src/core/World.cpp` | 3 | 3 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 7 | 5/1/1 | 1 (c) fixed ped deletion; 1 (b) RemoveFallenCars party driver; 5 (a) script/law/slot 0 |
| `src/core/ZoneCull.cpp` | 0 | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 2/0/0 | by design: streaming anchor |
| `src/core/Zones.cpp` | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1/0/0 | by design: streaming anchor |
| `src/core/config.h` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1/0/0 | by design: comment only |
| `src/core/main.cpp` | 1 | 0 | 1 | 0 | 0 | 0 | 66 | 0 | 0 | 68 | 68/0/0 | by design: frontend/menu pad 0 |
| `src/core/re3.cpp` | 0 | 5 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 6 | 6/0/0 | by design: debug/menu |
| `src/entities/Entity.cpp` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1/0/0 | by design: #if 0 debug skeleton dump |
| `src/entities/Physical.cpp` | 1 | 3 | 0 | 0 | 0 | 2 | 0 | 0 | 0 | 6 | 4/2/0 | 2 (b) wall-climb party vehicle; 4 (a) shared havoc/debug/comment |
| `src/extras/custompipes.cpp` | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1/0/0 | by design: renderer effect anchor |
| `src/extras/debugmenu.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 | 2 | 2/0/0 | by design: debug menu pad 0 |
| `src/extras/screendroplets.cpp` | 0 | 1 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 2 | 2/0/0 | by design: screen effect/camera |
| `src/modelinfo/VehicleModelInfo.cpp` | 0 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1/0/0 | by design: traffic colour avoids player 1 car (cosmetic) |
| `src/objects/Object.cpp` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1/0/0 | by design: comment only (beachball fixed REVC-56) |
| `src/peds/AimAssist.cpp` | 2 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 | 4 | 4/0/0 | by design: player 1 Standard aim assist; CCoop has partner aim assist |
| `src/peds/CivilianPed.cpp` | 2 | 0 | 0 | 0 | 0 | 21 | 0 | 0 | 2 | 25 | 25/0/0 | by design: shared hooker state/wallet, shared profile, law |
| `src/peds/CopPed.cpp` | 13 | 16 | 0 | 0 | 1 | 0 | 0 | 0 | 0 | 28 | 26/0/2 | 2 (c) fixed car alarm scan; 26 (a) law targeting/anchor on player 1 |
| `src/peds/PedFight.cpp` | 8 | 3 | 0 | 0 | 0 | 9 | 1 | 0 | 0 | 21 | 14/4/3 | 3 (c) fixed melee targeting; 4 (b) already party-wide; 14 (a) camera/shared/HUD/fallback/comment |
| `src/peds/PlayerPed.cpp` | 1 | 0 | 0 | 0 | 0 | 1 | 1 | 0 | 0 | 3 | 2/1/0 | 1 (b) shared profile; 2 (a) own pad fallback, player 1 sound |
| `src/peds/PlayerPed.h` | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 | 2 | 2/0/0 | by design: pad helper declarations/comments |
| `src/peds/Population.cpp` | 6 | 2 | 1 | 0 | 0 | 1 | 0 | 0 | 0 | 10 | 10/0/0 | by design: population streaming anchor around player 1 |
| `src/renderer/Credits.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 1 | 1/0/0 | by design: credits pad 0 |
| `src/renderer/Fluff.cpp` | 3 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 3 | 3/0/0 | by design: visual anchor |
| `src/renderer/Hud.cpp` | 4 | 0 | 0 | 0 | 0 | 12 | 1 | 0 | 1 | 18 | 18/0/0 | by design: HUD and star are player 1 |
| `src/renderer/Particle.cpp` | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 2/0/0 | by design: visual anchor |
| `src/renderer/PlayerSkin.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1 | 1/0/0 | by design: player 1 skin |
| `src/renderer/Renderer.cpp` | 0 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 2/0/0 | by design: renderer anchor |
| `src/renderer/Shadows.cpp` | 4 | 4 | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 9 | 9/0/0 | by design: shadow/camera anchor |
| `src/renderer/SpecialFX.cpp` | 3 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 3 | 3/0/0 | by design: crosshair/traces for player 1 camera |
| `src/renderer/WaterCreatures.cpp` | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 2/0/0 | by design: visual anchor |
| `src/renderer/WaterLevel.cpp` | 3 | 1 | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 6 | 6/0/0 | by design: water visual anchor |
| `src/renderer/Weather.cpp` | 2 | 2 | 0 | 0 | 2 | 0 | 1 | 0 | 0 | 7 | 7/0/0 | by design: weather visuals / pad 0 shake |
| `src/rw/TexRead.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 1 | 1/0/0 | by design: debug/UI pad 0 |
| `src/rw/VisibilityPlugins.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 2 | 2/0/0 | by design: player 1 skin texture |
| `src/save/GenericGameStorage.cpp` | 1 | 0 | 0 | 0 | 0 | 2 | 2 | 0 | 0 | 5 | 5/0/0 | by design: save is player 1 |
| `src/save/MemoryCard.cpp` | 2 | 0 | 0 | 0 | 0 | 2 | 4 | 0 | 0 | 8 | 8/0/0 | by design: save is player 1 |
| `src/skel/android/AndroidMain.cpp` | 1 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 2 | 2/0/0 | by design: platform skeleton |
| `src/skel/events.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 2 | 0 | 0 | 2 | 2/0/0 | by design: platform skeleton |
| `src/skel/glfw/glfw.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 13 | 0 | 0 | 13 | 13/0/0 | by design: platform skeleton |
| `src/skel/sdl2/sdl2.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 12 | 0 | 0 | 12 | 12/0/0 | by design: platform skeleton |
| `src/skel/win/win.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 14 | 0 | 0 | 14 | 14/0/0 | by design: platform skeleton |
| `src/vehicles/Automobile.cpp` | 9 | 25 | 1 | 0 | 3 | 5 | 7 | 0 | 0 | 47 | 28/13/6 | 6 (c) fixed law ram + alarm; 13 (b) already party-wide; 28 (a) law/camera/visual/remote |
| `src/vehicles/Bike.cpp` | 4 | 11 | 0 | 0 | 0 | 2 | 3 | 0 | 0 | 19 | 10/9/0 | 9 (b) own pads/party vehicle/ram; 10 (a) camera/visual/comment |
| `src/vehicles/Boat.cpp` | 3 | 4 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 7 | 5/2/0 | 2 (b) PartyVehicleIsParty; 5 (a) Predator law/camera |
| `src/vehicles/CarGen.cpp` | 0 | 0 | 1 | 0 | 1 | 0 | 0 | 0 | 0 | 2 | 2/0/0 | by design: car generator anchor |
| `src/vehicles/Cranes.cpp` | 0 | 0 | 1 | 0 | 0 | 1 | 0 | 0 | 0 | 2 | 2/0/0 | by design: crane camera/anchor; shared wallet |
| `src/vehicles/Heli.cpp` | 3 | 0 | 17 | 0 | 2 | 3 | 0 | 0 | 0 | 23 | 23/0/0 | by design: police heli/wanted/searchlight anchor |
| `src/vehicles/Plane.cpp` | 4 | 2 | 0 | 0 | 0 | 1 | 0 | 0 | 0 | 7 | 7/0/0 | by design: AI plane explosions/law/camera |
| `src/vehicles/Train.cpp` | 0 | 0 | 1 | 0 | 0 | 0 | 1 | 0 | 0 | 2 | 2/0/0 | by design: train anchor/pad 0 shake |
| `src/vehicles/Vehicle.cpp` | 6 | 3 | 0 | 0 | 0 | 3 | 0 | 0 | 0 | 10 | 7/3/0 | 3 (b) damage filter/culprit already party-wide; 7 (a) shared havoc/wanted/wallet/arsenal/comments |
| `src/weapons/Explosion.cpp` | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 0 | 0 | 1 | 1/0/0 | by design: explosion shakes all joined pads (already party-wide) |
| `src/weapons/Weapon.cpp` | 18 | 1 | 0 | 0 | 0 | 2 | 2 | 0 | 0 | 23 | 17/6/0 | 6 (b) already party-wide; 17 (a) player 1 scope/audio/camera/dead/fallback/shared |
| `src/weapons/WeaponEffects.cpp` | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1 | 1/0/0 | by design: player 1 crosshair render |
| `src/wii-port/WiiPad.cpp` | 4 | 0 | 0 | 0 | 0 | 2 | 2 | 0 | 0 | 8 | 8/0/0 | by design: debug/autotest, player 1 pointer/camera |

### Priority-file site classification

The files named in the REVC-62 brief are broken down here by function/block.
Line numbers are the `80794e94` baseline (the new lines are given in the
before/after section).

#### `src/peds/PedFight.cpp` (21 lines: 14 a, 4 b, 3 c)

| Site (baseline) | Class | Decision / action |
|---|---|---|
| `SetPointGunAt` 387 `this != FindPlayerPed()` | (a)/(b) | `FREE_CAM` free-aim branch: a partner enters the normal aim branch; player 1 free-aim only. Already works for partners. No change. |
| `ClearAttack` 510 `FindPlayerPed() == this && Using1stPersonWeaponMode()` | (a) | Shared camera's first-person weapon mode is player 1's. No change. |
| `Attack` 1035 `CWorld::Players[PlayerInFocus].m_bFastReload` | (b) | `SharePlayerProfile` (REVC-56) copies fast reload to every partner; shared profile. No change. |
| `InflictDamage` 2719 `player = FindPlayerPed()` | (a) | Used only for HUD health/armour loss timers (slot 0's HUD) and the stock fallback; damage filter also uses `IsAnyPlayerAttack`. No change. |
| `InflictDamage` 2733 havoc | (a) | Shared havok/media on slot 0 by design. No change. |
| `InflictDamage` 2746 fireproof | (b) | Shared profile flag from `SharePlayerProfile`. No change. |
| `InflictDamage` 2762/2765 `bOnlyDamagedByPlayer` | (b) | The stock test is kept and followed by `IsAnyPlayerAttack(damagedBy)`, so a partner's gun or car already passes. No change. |
| `InflictDamage` 3235, 3265 threat fallback | (a) | Uses `AttackCulprit` when a player attacked; fallback to player 1 only when no player culprit. No change. |
| `InflictDamage` 3151/3164 HUD loss timers | (a) | HUD is player 1's. No change. |
| `InflictDamage` 3217-3218, 3261-3262 havoc/media | (a) | Shared stats on slot 0. No change. |
| `InflictDamage` 3271 `FindPlayerPed() == this` drowning | (a) | Shared stat increment; REVC-56 explicitly recorded this as stat-only. No change. |
| `FightStrike` 2144 melee target filter | **(c)** | **Fixed:** compared `m_pedInObjective` with `FindPlayerPed()`; an NPC targeting a partner could strike any near ped. Now uses `PartyFightObjectiveMatches` on player slots. |
| `CollideWithPed` 3511 `FindPlayerPed() != m_pedInObjective` | **(c)** | **Fixed:** the special player-objective branch only recognised player 1. Now uses `PartyFightObjectiveMatches`. |
| `CollideWithPed` 3547 `collideWith->m_pedInObjective == FindPlayerPed()` | **(c)** | **Fixed:** melee-list cleanup only ran for player 1's objective. Now uses `PartyFightSamePlayerTarget`. |
| `KillPedWithCar` 3754-3755 car/pad fallback | (a) | When the car has a player driver, lines 3752-3753 already use that driver's own pad; pad 0 is only the non-player-driver fallback. No change. |

#### `src/weapons/Weapon.cpp` (23 lines: 17 a, 6 b, 0 c)

| Site (baseline) | Class | Decision / action |
|---|---|---|
| `Find3rdPersonCamTargetVectorFromCachedVectors` 71, 73 | (a) | `FREE_CAM` look-behind reads pad 0 / player 1; debug camera path, not the co-op reticle path. No change. |
| `Fire` 238, 259 (sniper / M16 first-person scope) | (a) | Player 1's scope modes; with a pair active player 1 also uses instant-hit like partners (line 238). No change. |
| `Fire` 367, `FireFromCar` 507 Wii speaker | (a) | Audio: one Wiimote speaker belongs to player 1 by design. No change. |
| `Fire` 432 `GetPad(0)->Clear(false)` | (a) | Photo-camera mode is player 1's. No change. |
| `Fire` 444, `Update` 3195 fast reload | (b) | Shared profile from `SharePlayerProfile`; audio path is player 1's listener. No change. |
| `DoBulletImpact` 825 wanted on shooting car | (a) | Sets shared wanted on player 1; triggered for any player's melee (`IsAnyPlayerPed(shooterPed)` at 821). No change. |
| `FireInstantHit` 962 `prev_heading` | (a) | Dead local variable (only assigned, never read). No behaviour. No change. |
| `FireInstantHit` 1141 heli pilot fallback | (b) | REVC-56 already selects the actual pilot with `PartyVehicleOperatorSlot`; `FindPlayerPed()` is only the nil fallback. |
| `FireInstantHit` 1197 `bDoomAim` check | (a) | Player 1's non-reticle aim path; co-op reticle aim uses the `IsAnyPlayerPed` branch above it. No change. |
| `FireSniper` 2454, `FireM16_1stPerson` 2628, 2647 | (a) | Scope / first-person camera functions, called only for player 1's camera (see lines 238 and 259). No change. |
| `FireInstantHitFromCar` 2750 Wii pointer aim | (b) | Player 1's Wii pointer path; co-op partners use the `CCoop::UsesReticleAim()` block at 2771. No change. |
| `FireInstantHitFromCar` 2791 drive-by culprit | (b) | REVC-56 already passes the actual player shooter to auto-aim, crime and damage. |
| `BlowUpExplosiveThings` 3468 fallback | (b) | REVC-56 already passes the player who shot the barrel; `FindPlayerPed()` only if nil. |
| `IsPedDoingDriveByShooting` 3518, 3520 | (a) | Wii branch at 3509-3510 already returns for every `IsPlayer()`; this is the non-Wii/classic look-button path. No change. |

#### `src/vehicles/Vehicle.cpp` (10 lines: 7 a, 3 b, 0 c)

| Site (baseline) | Class | Decision / action |
|---|---|---|
| `InflictDamage` 1206, 1209, 1212, 1213-1214 | (a)/(b) | Damage filter and havoc already accept any player's ped or vehicle via `IsAnyPlayerAttack(damagedBy)` (REVC-56); havoc is shared slot 0. No change. |
| `InflictDamage` 1403-1405 wanted for shooting a police car | (a) | `((CPed*)damagedBy)->IsPlayer()` is already party-wide; wanted is player 1's shared level. No change. |
| `ActivateBomb` 1508, 1521 | (b) | REVC-56 already picks driver -> rigger -> player 1 and registers the reference; line 1521 is only the nil fallback. |
| `SetDriver` 1998 taxi +12 | (a) | Shared wallet on slot 0. No change. |
| `RemoveDriver` 2092 arsenal | (a) | Shared arsenal on player 1, mirrored to partners. No change. |

#### `src/control/Pickups.cpp` (17 lines: 15 a, 2 b, 0 c)

| Site (baseline) | Class | Decision / action |
|---|---|---|
| `ModifyStringLabelForControlSetting` 134 pad 0 mode | (a) | Help-text control suffix; shared UI/player 1 pad. No gameplay state. No change. |
| `CPickup::Update` 333 revenue distance; 1025, 1038, 1041 camera pickup | (a) | Asset revenue and photo camera stay on player 1's wallet/camera by design. No change. |
| `CPickup::Update` 410-411, 477, 480, 557, 559, 577, 598, 599 | (a) | Shared wallet/arsenal redirect: partner weapon/money/bribe/property grants are credited to slot 0; health/armour/adrenaline stay with the collector. This is the documented REVC-52/56 design. No change. |
| `GivePlayerGoodiesWithPickUpMI` 822 | (b) | Takes the collector's slot; `<=0` falls back to slot 0. Shared profile makes max health/armour correct for all. |
| `TryPickupForPlayers` 1003 | (b) | Offers each pickup to player 1 then each present partner; each collector's vehicle/ped is passed. |
| `CPed::CreateDeadPedPickupCoors` 1803 | (a) | Keeps the drop 2 m from player 1's location; world anchor. No change. |

#### `src/control/Replay.cpp` (14 matching lines: 13 a, 0 b, 1 c), plus two non-pattern replay sites

| Site (baseline) | Class | Decision / action |
|---|---|---|
| `Update` 273, 288, 292, 294, 296, 299 pad 0; `RecordThisFrame` 339, 340 player pos/remote | (a) | Replay controls, camera focus and remote-car state are player 1's; `CCoop::Suspend("replay")` and `SessionBlocker` "replay" remove partners while replaying. No change. |
| `ProcessPedUpdate` 587 `ped == FindPlayerPed()` | **(c)** | **Fixed (Part B):** move-anim refresh only ran for player 1; now any replay player ped type. |
| `ProcessPedUpdate` 591 `ped->m_nPedType == PEDTYPE_PLAYER1` (extra, not in the pattern list) | **(c)** | **Fixed (Part B):** look-around visibility only forced for player 1; now any replay player ped type. |
| `PlayBackThisFrameInterpolation` 1053 `ph->pedtype != PEDTYPE_PLAYER1` -> `CCivilianPed` (extra, not in the pattern list) | **(c)** | **Fixed (Part B):** a recorded partner was recreated as a `CCivilianPed` (missing `CPlayerPed`'s `m_pWanted`, `m_bCanBeDamaged`, etc.) while `IsPlayer()` still answered true. Now every player ped type creates a `CPlayerPed` of its recorded type. |
| `StoreStuffInMem` 1371-1372, `RestoreStuffFromMem` 1463-1464 | (a) | Replay snapshots/restores one player's `CWanted` and `CPlayerInfo`; partners are suspended before the snapshot and rejoin after playback. By design. |
| `ShouldStandardCameraBeProcessed` 1819 | (a) | Replay camera follows player 1. No change. |

#### `src/core/World.cpp`, `src/core/Streaming.cpp` and the world-removal path

| Site (baseline) | Class | Decision / action |
|---|---|---|
| `World.cpp` 1547 `FindPlayerPed() == ent` in `RemoveEntityInsteadOfProcessingIt` | **(c)** | **Fixed:** only player 1's ped was detached from the world; a partner flagged for removal was `delete`d by `CPopulation::RemovePed` while `CWorld::Players[slot].m_pPed` still pointed at it. Now `PartyWorldPedIsKept(CCoop::GetPlayerIndex(ent))`. |
| `World.cpp` 1482, 1520, 1522-1523 `CallOffChaseForArea` | (a) | Script-cleared pursuit area reads player 1 anchor. No change. |
| `World.cpp` 1588 `RemoveFallenCars` | (b) | Already keeps player 1's vehicle and any vehicle with `pDriver->IsPlayer()` (covers partners). No change. |
| `World.cpp` 2098 `Players[PlayerInFocus].Process()` | (a) | `CPlayerInfo::Process` is run for slot 0 only; partner vehicle enter/exit is `CCoop::UpdatePartnerVehicle`. No change. |
| `Streaming.cpp` 3353 `FindPlayerPed()->m_pCurSurface != e` | **(c)** | **Fixed:** only player 1's current surface was protected from `DeleteRwObject` behind the camera; now any player's surface via `PartyWorldAnyPlayerOnSurface`. |
| `Streaming.cpp` 393, 419-425, 1800-1880 | (a) | Streaming anchor, remote vehicle and shared wanted level are player 1's by design. No change. |

#### `src/core/PlayerInfo.cpp` (76 lines: 75 a, 0 b, 1 c)

| Site (baseline) | Class | Decision / action |
|---|---|---|
| `CPlayerInfo::Process` 441 `FindPlayerVehicle()` (upside-down block 440-462) | **(c)** | **Fixed:** the upside-down engine-fire counter only updated for slot 0; `CAutomobile::VehicleDamage` already skips flipped-car damage for every party vehicle, so a partner's car got neither. Now every present player slot's vehicle is stepped with `PartyUpsideDownCounterStep` and ignited with `PartyUpsideDownIgnites`. |
| `CPlayerInfo::Process` 309, 311, 350 enter/exit pad 0; 433-436 remote car; 463-504 zone/stats/player pos; 555-599 save/load; 676-798 `FindPlayer*` definitions; 865, 885 pad controls; 906 remote bomb | (a) | `CPlayerInfo::Process` is called only for slot 0 (`World.cpp:2098`); player 1 owns save/profile, stats, HUD, camera and remote missions. Partners' enter/exit is `CCoop::UpdatePartnerVehicle`. No change. |

#### `src/entities/Physical.cpp`, `src/peds/Population.cpp`, `src/peds/CopPed.cpp`, `src/vehicles/Automobile.cpp`, `Bike.cpp`, `Boat.cpp`

| Site (baseline) | Class | Decision / action |
|---|---|---|
| `Physical.cpp` 549, 556 wall-climb | (b) | REVC-56 already tests the actual player driver via `PartyVehicleIsParty`. |
| `Physical.cpp` 653, 727 havoc; 2139 `WII_DRIVE_DEBUG` log | (a) | Shared havoc stat; debug log under `#define WII_DRIVE_DEBUG 1` tracks player 1's car only. No gameplay effect. No change. |
| `Population.cpp` 411, 533, 539, 558, 805, 1167, 1443, 1522, 1632, 1713 | (a) | Population streaming/spawn anchor around player 1; `AddPed` switches already list PLAYER1..4. No change. |
| `CopPed.cpp` 288, 294 car-alarm scan | **(c)** | **Fixed:** both `CCopPed::ScanForCrimes` and `CAutomobile::ScanForCrimes` (see Automobile below) only checked `FindPlayerVehicle()`'s alarm. Now every present player's car is tested with `PartyVehicleAlarmNear`. |
| `CopPed.cpp` remaining 26 lines | (a) | Law pursuit/targeting, wanted, doors, pursuit timers and helicopter/roadblock anchor on player 1 by design. The stolen-cop-car check at 298-311 stays on player 1's vehicle. No change. |
| `Automobile.cpp` 4483, 4485-4486 police-ram wanted | **(c)** | **Fixed:** `FindPlayerVehicle() == m_pDamageEntity` became a party attacker-slot lookup (`FindPlayerVehicle` or player driver) passed to `PartyLawRamRaisesWanted`. |
| `Automobile.cpp` 5468, 5469, 5471 car-alarm scan | **(c)** | **Fixed:** scans every present player's car through `PartyVehicleAlarmNear`; wanted is still set on the shared slot 0 ped. |
| `Automobile.cpp` 290, 304, 306, 1769, 3363, 3382-3384, 3605, 4492, 4500, 4649, 5172 | (b) | `IsPartyVehicle`, driver's own pad/shake, disabled-controls clear, damage filters, ram bonus and blow-up culprit are already party-wide from REVC-56. |
| `Automobile.cpp` remaining 28 lines | (a) | Law chase/strong-grip, remote mission bomb, debug logs, headlights/fire/suspension/particle visuals, comments. No change. |
| `Bike.cpp` 1106, 1203, 1950, 2153, 2253, 2255, 2336, 2339, 2562 | (b) | Driver's own horn/shake/controls, `IsPartyVehicle`, ram bonus and blow-up culprit already party-wide. |
| `Bike.cpp` 1121, 1175, 1492, 1495, 2371, 2373, 2765 and comments | (a) | Visuals/camera/lights/particles, mission rider objective. No change. |
| `Boat.cpp` 61-63 | (b) | `PartyVehicleIsParty` already covers partner-driven boats. |
| `Boat.cpp` 54, 158-162, 708 | (a) | Predator law/wanted and camera player 1. No change. |

#### `src/core/Coop.cpp`, `src/core/CoopModes.cpp`, `src/core/Cam.cpp`, `src/core/Camera.cpp`

| Site (baseline) | Class | Decision / action |
|---|---|---|
| `Coop.cpp` 111, 524, 1457 | (a) | Comments only. |
| `Coop.cpp` 2432 `leadPad = CPad::GetPad(0)` | (b) | Deliberately copies lead control mode/disabled mask to every partner; this is the party-wide mirror, not a partner read of player 1's input. |
| `CoopModes.cpp` 1706-6706 `Players[PlayerInFocus].m_nMoney` | (a) | Shared wallet payouts go to slot 0 by design. |
| `CoopModes.cpp` 2821, 5439, 9310 `FindPlayerPed()` / `Players[0]` | (a) | Smuggling run wanted raise and King of the Hill lead revive are player 1's. Per-player mode logic uses `CCoop::GetPlayerPed(i)`. |
| `Cam.cpp` (99 lines) and `Camera.cpp` (210 lines) | (a) | Shared camera, HUD and player-1 view code; `MODE_WII_COOP` and `CCoop::ms_nCameraFocus` in `Cam.cpp`/`Camera.cpp` handle the party framing. `CPad::GetPad(0)` is the shared camera's player-1 input by design. No change. |

### The pure rule modules and host tests

Four new plain C++ headers under `src/core/` (no engine headers) hold the decisions:

- **`src/core/PartyFight.h`**
  - `PartyFightObjectiveMatches(int objectivePlayerSlot, int candidatePlayerSlot)` -
    a non-player objective (slot < 0 or >= 4) keeps the stock "any near ped"
    behaviour; a player objective (0..3) matches only that same player's ped.
    This replaces `m_pedInObjective != FindPlayerPed() || nearPed == FindPlayerPed()`
    at `PedFight.cpp` 2144 and `FindPlayerPed() != m_pedInObjective` at 3511.
  - `PartyFightSamePlayerTarget(int objectivePlayerSlot, int colliderObjectiveSlot)` -
    true only when both slots are the same valid player; replaces
    `collideWith->m_pedInObjective == FindPlayerPed()` at `PedFight.cpp` 3547.
- **`src/core/PartyWorld.h`**
  - `PartyWorldPedIsKept(int playerSlot)` - slots 0..3 are kept as player peds
    by `CWorld::RemoveEntityInsteadOfProcessingIt`.
  - `PartyWorldAnyPlayerOnSurface(const bool *onSurface, int count)` - any of
    the four slots standing on the entity protects its RwObject; null/zero/out-of-range
    entries are false and count is clamped to 4.
- **`src/core/PartyVehicle.h`**
  - `PartyUpsideDownCounterStep(int playerSlot, int previous, bool upsideDown, bool deeplyUpsideDown)` -
    slots 0..3 get the stock `+2` for deeply upside-down (`up.z < -0.5`), `+1`
    otherwise, `0` when upright; slots outside 0..3 keep `previous`.
  - `PartyUpsideDownIgnites(int counter)` - the stock `counter > 6`.
  - `PartyLawRamRaisesWanted(bool isLawEnforcer, int attackerPlayerSlot, bool lawVehicleNotAbandoned, bool attackerFasterThanVictim, bool attackerMoving)` -
    any of slots 0..3 ramming a law vehicle at speed raises wanted.
  - `PartyVehicleAlarmNear(int playerSlot, bool isCar, bool alarmOn, float distanceSq, float radius)` -
    any of slots 0..3 with a car, alarm on, strictly inside the radius.
- **`src/core/PartyReplay.h`**
  - `PartyReplayPedTypeIsPlayer(int pedType)` - ped types 0..3 (`PEDTYPE_PLAYER1..PLAYER4`)
    are replay player peds; 4+ (CIVMALE, CIVFEMALE, COP, ...) and negative values
    are not.

The new host tests are `tests/wii_party_fight_test.cpp` (covers `PartyFight.h`
and `PartyWorld.h`), `tests/wii_party_vehicle_test.cpp` (covers `PartyVehicle.h`)
and `tests/wii_party_replay_test.cpp` (covers `PartyReplay.h`).  They test all
four slots, absent/out-of-range slots, boundary equality, null/zero counts, stock
single-player answers and the exact stock thresholds (`counter > 6`, `up.z < -0.5`,
distance `< 20^2`).

### Before/after demonstration for every new rule

The temporary old headers were written under
`C:/Users/sherv/AppData/Local/Temp/opencode/revc62-old-headers` with the
pre-REVC-62 logic:
`PartyFightObjectiveMatches` = `objectivePlayerSlot != 0 || candidatePlayerSlot == 0`;
`PartyFightSamePlayerTarget` = `objectivePlayerSlot == 0 && colliderObjectiveSlot == 0`;
`PartyWorldPedIsKept` = `playerSlot == 0`;
`PartyWorldAnyPlayerOnSurface` = `onSurface[0]`;
`PartyUpsideDownCounterStep` updates only `playerSlot == 0`;
`PartyLawRamRaisesWanted` and `PartyVehicleAlarmNear` return false for
`playerSlot != 0`; `PartyReplayPedTypeIsPlayer` = `pedType == 0`.
The committed test sources were compiled against those copies with
`g++ -std=c++17 -Wall -Wextra -I C:/Users/sherv/AppData/Local/Temp/opencode/revc62-old-headers -I src/core`.

Old logic - `tests/wii_party_fight_test.cpp` (exit 1):

```
FAIL: fight objective partner 2: partner 2 objective rejects an NPC
FAIL: fight objective partner 2: partner 2 objective rejects player 1
FAIL: fight objective partner 2: partner 2 objective rejects partner 3
FAIL: fight objective partner 2: partner 2 objective rejects partner 4
FAIL: fight objective partners 3 and 4: partner 3 objective rejects player 1
FAIL: fight objective partners 3 and 4: partner 3 objective rejects partner 2
FAIL: fight objective partners 3 and 4: partner 3 objective rejects partner 4
FAIL: fight objective partners 3 and 4: partner 4 objective rejects player 1
FAIL: fight objective partners 3 and 4: partner 4 objective rejects partner 3
FAIL: fight same player target: partner 2 matches partner 2
FAIL: fight same player target: partner 3 matches partner 3
FAIL: fight same player target: partner 4 matches partner 4
FAIL: world ped removal: partner 2's ped is kept
FAIL: world ped removal: partner 3's ped is kept
FAIL: world ped removal: partner 4's ped is kept
FAIL: world surface protection: partner 2 stands on it
FAIL: world surface protection: partner 3 stands on it
FAIL: world surface protection: partner 4 stands on it
party fight tests: 18 failure(s)
```

Old logic - `tests/wii_party_vehicle_test.cpp` (exit 1):

```
FAIL: upside-down counter: partner 2 on its side counts
FAIL: upside-down counter: partner 2 deeply upside down counts
FAIL: upside-down counter: partner 3 accumulates
FAIL: upside-down counter: partner 4 counts
FAIL: upside-down counter: partner 3 resets when upright
FAIL: partner upside-down accumulation: four side frames give four
FAIL: partner upside-down accumulation: one deep frame gives six
FAIL: partner upside-down accumulation: second deep frame gives eight
FAIL: partner upside-down accumulation: eight ignites partner 2's car
FAIL: law ram wanted: partner 2 ramming a police car raises wanted
FAIL: law ram wanted: partner 3 ramming a police car raises wanted
FAIL: law ram wanted: partner 4 ramming a police car raises wanted
FAIL: vehicle alarm near cop: partner 2's alarm within 20 m
FAIL: vehicle alarm near cop: partner 3's alarm at 10 m
FAIL: vehicle alarm near cop: partner 4's alarm just inside 20 m
party vehicle tests: 15 failure(s)
```

Old logic - `tests/wii_party_replay_test.cpp` (exit 1):

```
FAIL: replay player ped types: PLAYER2 is a player ped type
FAIL: replay player ped types: PLAYER3 is a player ped type
FAIL: replay player ped types: PLAYER4 is a player ped type
party replay tests: 3 failure(s)
```

Fixed headers - exact commands and outputs (exit 0):

```
C:/devkitPro/msys2/usr/bin/g++.exe -std=c++17 -Wall -Wextra -I src/core tests/wii_party_fight_test.cpp -o C:/Users/sherv/AppData/Local/Temp/opencode/revc62-tests/wii_party_fight_test.exe
C:/Users/sherv/AppData/Local/Temp/opencode/revc62-tests/wii_party_fight_test.exe
party fight tests: all passed

C:/devkitPro/msys2/usr/bin/g++.exe -std=c++17 -Wall -Wextra -I src/core tests/wii_party_vehicle_test.cpp -o C:/Users/sherv/AppData/Local/Temp/opencode/revc62-tests/wii_party_vehicle_test.exe
C:/Users/sherv/AppData/Local/Temp/opencode/revc62-tests/wii_party_vehicle_test.exe
party vehicle tests: all passed

C:/devkitPro/msys2/usr/bin/g++.exe -std=c++17 -Wall -Wextra -I src/core tests/wii_party_replay_test.cpp -o C:/Users/sherv/AppData/Local/Temp/opencode/revc62-tests/wii_party_replay_test.exe
C:/Users/sherv/AppData/Local/Temp/opencode/revc62-tests/wii_party_replay_test.exe
party replay tests: all passed
```

### Defects found and fixed (with exact code)

1. **Melee target filter only recognised player 1 as a player.**
   `CPed::FightStrike` (`src/peds/PedFight.cpp`, old 2144) used
   `m_pedInObjective != FindPlayerPed() || nearPed == FindPlayerPed()`.  An
   NPC whose `m_pedInObjective` was partner 2..4 was in the "not player 1"
   branch and could hit every ped in reach instead of only its target.
   Old:
   ```cpp
   if ((nearPed->bUsesCollision || nearPed->m_nPedState == PED_DEAD) && (m_pedInObjective != FindPlayerPed() || nearPed == FindPlayerPed())) {
   ```
   New (`PedFight.cpp:2137-2150`):
   ```cpp
   // REVC-62: the attacker's objective may be any player, not only player 1.
   // When it is a player, only that player may be struck; previously a
   // partner objective fell into the "any near ped" branch.
   const int objectiveSlot = CCoop::GetPlayerIndex(m_pedInObjective);
   ...
   if ((nearPed->bUsesCollision || nearPed->m_nPedState == PED_DEAD) &&
       PartyFightObjectiveMatches(objectiveSlot, CCoop::GetPlayerIndex(nearPed))) {
   ```

2. **`CollideWithPed`'s player-objective branch only recognised player 1.**
   `src/peds/PedFight.cpp` old 3511-3513 compared
   `FindPlayerPed() != m_pedInObjective`.  A ped whose objective was a partner
   took the ordinary collision branch.  Old:
   ```cpp
   if (FindPlayerPed() != m_pedInObjective
       || m_objective != OBJECTIVE_KILL_CHAR_ANY_MEANS && m_objective != OBJECTIVE_KILL_CHAR_ON_FOOT
       || collideWith == m_pedInObjective) {
   ```
   New (`PedFight.cpp:3517-3521`):
   ```cpp
   // REVC-62: the objective may be a partner, not only player 1.
   const int objectiveSlot = CCoop::GetPlayerIndex(m_pedInObjective);
   const int colliderSlot = CCoop::GetPlayerIndex(collideWith);
   if (PartyFightObjectiveMatches(objectiveSlot, colliderSlot)
       || m_objective != OBJECTIVE_KILL_CHAR_ANY_MEANS && m_objective != OBJECTIVE_KILL_CHAR_ON_FOOT) {
   ```

3. **Melee-list cleanup only ran for player 1's objective.**
   `src/peds/PedFight.cpp` old 3547 compared
   `collideWith->m_pedInObjective == FindPlayerPed()`.  Old:
   ```cpp
   } else if (collideWith->m_pedInObjective == FindPlayerPed()) {
       ((CPlayerPed*)m_pedInObjective)->RemovePedFromMeleeList(this);
   ```
   New (`PedFight.cpp:3555-3559`):
   ```cpp
   } else if (PartyFightSamePlayerTarget(objectiveSlot,
       CCoop::GetPlayerIndex(collideWith->m_pedInObjective))) {
       // REVC-62: the collider targets the same player as
       // this attacker's objective, whichever player it is.
       ((CPlayerPed*)m_pedInObjective)->RemovePedFromMeleeList(this);
   ```

4. **World removal could delete a partner ped and leave a dangling player slot.**
   `CWorld::RemoveEntityInsteadOfProcessingIt` (`src/core/World.cpp`, old
   1547) only kept `FindPlayerPed()`.  A partner flagged with
   `bRemoveFromWorld` (for example by a vehicle destructor or a script) was
   passed to `CPopulation::RemovePed` and deleted while
   `CWorld::Players[slot].m_pPed` still pointed to it.  Old:
   ```cpp
   if(ent->IsPed()) {
       if(FindPlayerPed() == ent)
           Remove(ent);
       else
           CPopulation::RemovePed((CPed *)ent);
   ```
   New (`World.cpp:1548-1555`):
   ```cpp
   if(ent->IsPed()) {
       // REVC-62: any player's ped is only detached from the world; deleting a
       // partner here left CWorld::Players[slot].m_pPed dangling.
       if(PartyWorldPedIsKept(CCoop::GetPlayerIndex(ent)))
           Remove(ent);
       else
           CPopulation::RemovePed((CPed *)ent);
   ```

5. **Streaming only protected the surface player 1 stood on.**
   `CStreaming::DeleteRwObjectsBehindCameraInSectorList`
   (`src/core/Streaming.cpp`, old 3353) checked
   `FindPlayerPed()->m_pCurSurface != e`, so a building/dummy/object under a
   partner could have its `RwObject` deleted behind the camera.  Old:
   ```cpp
   if(!e->bStreamingDontDelete && !e->bImBeingRendered &&
      e->m_rwObject && ms_aInfoForModel[e->GetModelIndex()].m_next &&
      FindPlayerPed()->m_pCurSurface != e){
   ```
   New (`Streaming.cpp:3352-3361`):
   ```cpp
   // REVC-62: the surface under any player, not only FindPlayerPed()'s, must
   // keep its RwObject.
   bool onSurface[NUMPLAYERS];
   for(int i = 0; i < NUMPLAYERS; i++){
       CPlayerPed *player = CWorld::Players[i].m_pPed;
       onSurface[i] = player != nil && player->m_pCurSurface == e;
   }
   if(!e->bStreamingDontDelete && !e->bImBeingRendered &&
      e->m_rwObject && ms_aInfoForModel[e->GetModelIndex()].m_next &&
      !PartyWorldAnyPlayerOnSurface(onSurface, NUMPLAYERS)){
   ```

6. **Upside-down engine fire only worked for player 1's car.**
   `CPlayerInfo::Process` (`src/core/PlayerInfo.cpp`, old 440-462) is called only
   for slot 0 and used `FindPlayerVehicle()`.  `CAutomobile::VehicleDamage`
   already skips flipped-car damage for every party vehicle (`!IsPartyVehicle(this)`),
   so a partner's flipped car got neither the tick damage nor the engine fire.
   Old:
   ```cpp
   if (!(CTimer::GetFrameCounter() & 31)) {
       CVehicle *veh = FindPlayerVehicle();
       if (veh && m_pPed->bInVehicle && veh->GetUp().z < 0.0f
           && veh->m_vecMoveSpeed.Magnitude() < 0.05f && (veh->IsCar() || veh->IsBoat()) && !veh->bIsInWater) {
           if (veh->GetUp().z < -0.5f) {
               m_nUpsideDownCounter += 2;
           } else {
               m_nUpsideDownCounter++;
           }
       } else {
           m_nUpsideDownCounter = 0;
       }

       if (m_nUpsideDownCounter > 6 && veh->bCanBeDamaged) {
           veh->m_fHealth = 249.0f < veh->m_fHealth ? 249.0f : veh->m_fHealth;
           if (veh->IsCar()) {
               CAutomobile* car = (CAutomobile*)veh;
               car->Damage.SetEngineStatus(225);
               car->m_pSetOnFireEntity = nil;
           }
       }
   }
   ```
   New (`PlayerInfo.cpp:441-466`):
   ```cpp
   if (!(CTimer::GetFrameCounter() & 31)) {
       // REVC-62: the upside-down engine fire belongs to every player's car,
       // not only FindPlayerVehicle() (player 1's).  This function is called
       // only for slot 0, so walk the present player slots here.
       for (int slot = 0; slot < NUMPLAYERS; slot++) {
           CPlayerInfo &info = CWorld::Players[slot];
           CPlayerPed *player = info.m_pPed;
           CVehicle *veh = player != nil && player->bInVehicle ? player->m_pMyVehicle : nil;
           const bool upsideDown = veh != nil && veh->GetUp().z < 0.0f
               && veh->m_vecMoveSpeed.Magnitude() < 0.05f
               && (veh->IsCar() || veh->IsBoat()) && !veh->bIsInWater;
           info.m_nUpsideDownCounter = PartyUpsideDownCounterStep(slot,
               info.m_nUpsideDownCounter, upsideDown,
               upsideDown && veh->GetUp().z < -0.5f);

           if (PartyUpsideDownIgnites(info.m_nUpsideDownCounter) &&
               veh != nil && veh->bCanBeDamaged) {
               veh->m_fHealth = 249.0f < veh->m_fHealth ? 249.0f : veh->m_fHealth;
               if (veh->IsCar()) {
                   CAutomobile* car = (CAutomobile*)veh;
                   car->Damage.SetEngineStatus(225);
                   car->m_pSetOnFireEntity = nil;
               }
           }
       }
   }
   ```

7. **Ramming a police car only raised wanted for player 1's car.**
   `CAutomobile::VehicleDamage` (`src/vehicles/Automobile.cpp`, old 4483-4487)
   compared `FindPlayerVehicle() == m_pDamageEntity`.  Old:
   ```cpp
   if(bIsLawEnforcer &&
      FindPlayerVehicle() && FindPlayerVehicle() == m_pDamageEntity &&
      GetStatus() != STATUS_ABANDONED &&
      FindPlayerVehicle()->m_vecMoveSpeed.Magnitude() >= m_vecMoveSpeed.Magnitude() &&
      FindPlayerVehicle()->m_vecMoveSpeed.Magnitude() > 0.1f)
       FindPlayerPed()->SetWantedLevelNoDrop(1);
   ```
   New (`Automobile.cpp:4483-4498`):
   ```cpp
   // REVC-62: any party vehicle ramming a law-enforcement vehicle raises the
   // party's wanted level, not only player 1's FindPlayerVehicle().
   if(m_pDamageEntity != nil && m_pDamageEntity->IsVehicle()){
       CVehicle *attacker = (CVehicle*)m_pDamageEntity;
       int attackerSlot = -1;
       if(attacker == FindPlayerVehicle())
           attackerSlot = CWorld::PlayerInFocus;
       else if(attacker->pDriver != nil && attacker->pDriver->IsPlayer())
           attackerSlot = CCoop::GetPlayerIndex(attacker->pDriver);
       const float attackerSpeed = attacker->m_vecMoveSpeed.Magnitude();
       if(PartyLawRamRaisesWanted(bIsLawEnforcer, attackerSlot,
                                   GetStatus() != STATUS_ABANDONED,
                                   attackerSpeed >= m_vecMoveSpeed.Magnitude(),
                                   attackerSpeed > 0.1f))
           FindPlayerPed()->SetWantedLevelNoDrop(1);
   }
   ```

8. **Car-alarm scans only checked player 1's car.**
   `CAutomobile::ScanForCrimes` (`src/vehicles/Automobile.cpp`, old 5468-5472)
   and `CCopPed::ScanForCrimes` (`src/peds/CopPed.cpp`, old 288-294) both used
   `FindPlayerVehicle()`.  Old (`Automobile.cpp`):
   ```cpp
   if(FindPlayerVehicle() && FindPlayerVehicle()->IsCar())
       if(FindPlayerVehicle()->IsAlarmOn())
           // if player's alarm is on, increase wanted level
           if((FindPlayerVehicle()->GetPosition() - GetPosition()).MagnitudeSqr() < sq(20.0f))
               CWorld::Players[CWorld::PlayerInFocus].m_pPed->SetWantedLevelNoDrop(1);
   ```
   New (`Automobile.cpp:5479-5490`):
   ```cpp
   // REVC-62: any party member's car alarm counts, not only player 1's.
   for (int slot = 0; slot < NUMPLAYERS; slot++) {
       CPlayerPed *player = CWorld::Players[slot].m_pPed;
       if (player == nil || !player->bInVehicle || player->m_pMyVehicle == nil)
           continue;
       CVehicle *veh = player->m_pMyVehicle;
       const float distanceSq = (veh->GetPosition() - GetPosition()).MagnitudeSqr();
       if (PartyVehicleAlarmNear(slot, veh->IsCar(), veh->IsAlarmOn(),
                                  distanceSq, 20.0f)) {
           CWorld::Players[CWorld::PlayerInFocus].m_pPed->SetWantedLevelNoDrop(1);
           break;
       }
   }
   ```
   Old (`CopPed.cpp`, old 288-295):
   ```cpp
   CVehicle *playerVeh = FindPlayerVehicle();

   // Look for car alarms
   if (playerVeh && playerVeh->IsCar()) {
       if (playerVeh->IsAlarmOn()) {
           if ((playerVeh->GetPosition() - GetPosition()).MagnitudeSqr() < sq(20.0f))
               FindPlayerPed()->SetWantedLevelNoDrop(1);
       }
   }
   ```
   New (`CopPed.cpp:289-301`):
   ```cpp
   // Look for car alarms -- any party member's car, not only player 1's (REVC-62).
   for (int slot = 0; slot < NUMPLAYERS; slot++) {
       CPlayerPed *ped = CWorld::Players[slot].m_pPed;
       if (ped == nil || !ped->bInVehicle || ped->m_pMyVehicle == nil)
           continue;
       CVehicle *veh = ped->m_pMyVehicle;
       const float distanceSq = (veh->GetPosition() - GetPosition()).MagnitudeSqr();
       if (PartyVehicleAlarmNear(slot, veh->IsCar(), veh->IsAlarmOn(),
                                  distanceSq, 20.0f)) {
           FindPlayerPed()->SetWantedLevelNoDrop(1);
           break;
       }
   }
   ```

9. **Replay recreated a recorded partner as a `CCivilianPed` (Part B).**
   `CReplay::PlayBackThisFrameInterpolation` (`src/control/Replay.cpp`, old
   1053-1056) created a `CPlayerPed` only for `PEDTYPE_PLAYER1`.  A partner is
   recorded with `PEDTYPE_PLAYER2..4`, so playback created a `CCivilianPed`
   without `m_pWanted`, `m_bCanBeDamaged`, etc., while
   `CPed::IsPlayer()` still answered true for its pedtype.  The move-anim
   refresh (old 587) and look-around visibility (old 591) also named only
   `FindPlayerPed()` / `PEDTYPE_PLAYER1`.  Old:
   ```cpp
   if (ped == FindPlayerPed())
       ((CPlayerPed*)ped)->ReApplyMoveAnims();
   ...
   if (FramesActiveLookAroundCam && ped->m_nPedType == PEDTYPE_PLAYER1)
       ped->bIsVisible = true;
   ...
   if (ph->pedtype != PEDTYPE_PLAYER1)
       new_p = new(ph->index << 8) CCivilianPed((ePedType)ph->pedtype, ph->mi);
   else
       new_p = new(ph->index << 8) CPlayerPed();
   ```
   New (`Replay.cpp:589-595`, `1056-1065`):
   ```cpp
   // REVC-62: every recorded player ped is a CPlayerPed, not only player 1.
   if (PartyReplayPedTypeIsPlayer(ped->m_nPedType))
       ((CPlayerPed*)ped)->ReApplyMoveAnims();
   ...
   if (FramesActiveLookAroundCam && PartyReplayPedTypeIsPlayer(ped->m_nPedType))
       ped->bIsVisible = true;
   ...
   if (!PartyReplayPedTypeIsPlayer(ph->pedtype))
       new_p = new(ph->index << 8) CCivilianPed((ePedType)ph->pedtype, ph->mi);
   else {
       // REVC-62: a recorded partner is a CPlayerPed of its own pedtype too,
       // not a CCivilianPed (which lacks CPlayerPed's m_pWanted and the rest).
       CPlayerPed *new_player = new(ph->index << 8) CPlayerPed();
       new_player->m_nPedType = (ePedType)ph->pedtype;
       new_player->m_fearFlags = CPedType::GetThreats(new_player->m_nPedType);
       new_p = new_player;
   }
   ```
   Replay remains player 1's camera/wanted/profile (slots 1..3 are suspended
   by `CCoop::Suspend("replay")` at `TriggerPlayback`, `Replay.cpp:1278`, and
   `CCoop::SessionBlocker` returns "replay" at `Coop.cpp:1601`); a recorded
   partner is now a valid `CPlayerPed` during playback and rejoins as a live
   player after it.

### All host tests (19: the 16 existing plus 3 new)

Exact command (MSYS bash, from the worktree):

```
bash -lc 'cd /c/Users/sherv/AppData/Local/Temp/opencode/reVC-coop; T=/c/Users/sherv/AppData/Local/Temp/opencode/revc62-tests/bash; mkdir -p "$T"; fail=0; count=0; for f in tests/wii_*_test.cpp; do count=$((count+1)); n=$(basename "$f" .cpp); extra=""; [ "$n" = "wii_memguard_test" ] && extra="-I src/wii-port"; [ "$n" = "wii_speaker_test" ] && extra="-I tests/speaker_stub -I src/wii-port -g"; if ! g++ -std=c++17 -Wall -Wextra -I src/core $extra "$f" -o "$T/$n"; then echo "$n : BUILD FAILED"; fail=$((fail+1)); continue; fi; out=$("$T/$n" 2>&1); rc=$?; flat=$(printf "%s" "$out" | tr "\n" "|" | sed "s/|$//; s/||*/ | /g"); echo "$n : exit=$rc : $flat"; [ $rc -eq 0 ] || fail=$((fail+1)); done; echo "count $count failed $fail"; exit $fail'
```

Output (exit 0):

```
wii_arena_clear_test : exit=0 : arena clear tests: all passed
wii_arm_gesture_test : exit=0 : arm gesture tests: all passed
wii_dance_prompt_test : exit=0 : dance prompt tests: all passed
wii_death_arrest_test : exit=0 : death/arrest tests: all passed
wii_garage_party_test : exit=0 : garage party tests: all passed
wii_memguard_test : exit=0 :
wii_party_fight_test : exit=0 : party fight tests: all passed
wii_party_pad_test : exit=0 : party pad tests: all passed
wii_party_ped_test : exit=0 : party ped tests: all passed
wii_party_replay_test : exit=0 : party replay tests: all passed
wii_party_source_test : exit=0 : party source tests: all passed
wii_party_vehicle_test : exit=0 : party vehicle tests: all passed
wii_pedtype_test : exit=0 : pedtype tests: all passed
wii_pitch_spot_test : exit=0 :
wii_rc_result_test : exit=0 :
wii_run_target_test : exit=0 :
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_speaker_test : exit=0 : scenario clip_lifecycle         checks=18 failures=0 | scenario warmup_pending_plays   checks=5 failures=0 | scenario priority               checks=5 failures=0 | scenario warmup_timeout         checks=4 failures=0 | scenario call_basic             checks=17 failures=0 | scenario call_resampling        checks=12 failures=0 | scenario call_waits_for_ring    checks=7 failures=0 | scenario call_consecutive       checks=7 failures=0 | scenario ownership              checks=11 failures=0 | scenario channel_switch         checks=6 failures=0 | scenario state_loss_recovery    checks=7 failures=0 | scenario pending_age            checks=5 failures=0 | scenario protocol_constants     checks=20 failures=0 | scenario warmup_deadline        checks=5 failures=0 | scenario powerdown_and_abort    checks=14 failures=0 | scenario call_guards            checks=28 failures=0 | scenario call_encoding          checks=9 failures=0 | scenario call_buffers           checks=13 failures=0 | scenario wake_and_modes         checks=6 failures=0 | scenario partner_handoff        checks=3 failures=0 | scenario priority_refresh       checks=4 failures=0 | scenario pending_age_bounds     checks=6 failures=0 | scenario state_loss_pending     checks=6 failures=0 | scenario linger_after_stream    checks=9 failures=0 | wii_speaker: 227 checks, 0 failures - all tests passed
wii_venue_search_test : exit=0 :
count 19 failed 0
```

### Release identity at REVC-62

Built from code commit `2287aad6e3233fa35243919524a743edcfc27eae` with
`cmake --build build-wii-release --target reVC -j4` (configured
`REVC_WII_MEMSET_GUARD=OFF`), run from the MSYS shell.  Exact
`revc44-release-gate.py` output:

```
file C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop\build-wii-release\src\reVC.elf bytes 37476608
raw sha256 788a5e7a521132800395d08d7cd20f40bb304ca04c1b4d4df8d1a3a916cc17a7
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4681500 memsz=4681500 flags=5
PT_LOAD[2] off=4697632 vaddr=0x8047ae20 filesz=762064 memsz=762064 flags=6
PT_LOAD[3] off=20208 vaddr=0x80534ef0 filesz=0 memsz=3949248 flags=6
loadable bytes 5443564
raw loadable sha256 a691ae73f8aeebf95f40f6045c4ba9953710037a36fd92c7de3c071c55147639
stamp 'Dec 25 2026 03:22:18 UTC' git sha '2287aad6e3233fa35243919524a743edcfc27eae'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 03:22:18 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '2287aad6e3233fa35243919524a743edcfc27eae' -> NUL bytes
normalized loadable sha256 27b48ca233ffa5f8ec0404832947a3d45e5b65077e14e12575076783b67c4f49
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

ELF: **37,476,608 bytes**, MD5 `305E56174D5AB5767A66034EE4875F23`,
SHA256 `788a5e7a521132800395d08d7cd20f40bb304ca04c1b4d4df8d1a3a916cc17a7`.
Converted DOL `build-wii-release/src/reVC.dol`: **5,443,856 bytes**, MD5
`531201D71257530D4DB78AB8EC0572B6`, SHA256
`ade9f8816989e3cc5014c78c3b94dd2525dd7b56375b9ddae80acf000a4d11d6`.
Against the REVC-61 baseline: ELF 37,469,284 -> 37,476,608 (**+7,324 bytes**),
DOL 5,443,664 -> 5,443,856 (**+192 bytes**); baseline ELF MD5
`AFC44B1E7077D892BE5A3A2CD629DA38`, baseline DOL MD5
`F7DF3455B065938B3904F256D2F92666`.

### Hidden muted Dolphin evidence (REVC-62)

Runner:

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\sherv\AppData\Local\Temp\opencode\revc56-run.ps1 -Name 'revc62-audit-smoke' -MaxSeconds 420 -Elf 'C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf'
```

Runner result:

```
name=revc62-audit-smoke killed=False exitCode=0 elapsed=161.9s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc62-audit-smoke.log bytes=2535336
```

Log: `C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc62-audit-smoke.log`
(log SHA256 `219ee14446fce5cb8708a5a0a9815750f5f47a867754c0f1646a844eb8b0aca1`).
Key lines:

```
446:26:10:302 Core\Boot\Boot.cpp:546 N[BOOT]: Booting from executable: C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
742:26:10:611 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: build wii libogc gcc 15.2.0
1276:26:11:138 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 4 player(s), 400 s of free roam, then quit
6695:26:14:384 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: base set
6699:26:14:402 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: session on
7771:26:16:573 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
7773:26:16:574 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 3 in
7775:26:16:575 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 4 in
13626:26:30:372 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in (riding along)
27453:28:40:823 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 400 s played, quitting
27644:28:40:844 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
27665:28:41:292 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

Fault marker counts: `Invalid read` **0**, `Invalid write` **0**,
`VK_ERROR_DEVICE_LOST` **0**, `HLE_OS.cpp.*PANIC` **0**,
`CoreTiming.*assert` **0**.

After the run the SD image was restored with `revc45-sd.py put` and verified
with `python C:\Users\sherv\AppData\Local\Temp\opencode\revc58-check-sd.py`:

```
patched input-script.txt (INPUT-SC.TXT) size 1088
patched autotest.txt (AUTOTEST.TXT) size 5
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

### Not covered by REVC-62

- **Runtime replay playback was not exercised in Dolphin.**  `CReplay::Update`
  starts playback only on `CPad::GetPad(0)->GetFJustDown(0..2)` (F1/F2/F3), and
  the Wii pad and the input-script steps do not produce those keys; co-op is
  also suspended during replay by `CCoop::SessionBlocker`/`CCoop::Suspend`.
  The replay fix is covered by the pure rule host test and compiled into the
  release ELF.
- **Hardware validation remains blocked**: Wii frame cost, Wiimote speaker
  behaviour, VRes/remote reconnection, and a real four-controller session.
- Law/police, traffic, streaming, HUD, camera and audio anchors remain on
  player 1 by the documented design; mission/script content and player 1's
  save/profile remain on slot 0.

## REVC-63: runtime replay validation, PEDTYPE_PLAYER1 audit and co-op save/profile audit

**Result:** the REVC-62 replay fix was exercised at runtime: a new debug-only
input-script step injects the F1 edge, a 4-player Dolphin run recorded, triggered
replay, let it play for 359 frames and exited it; the replay recreated all three
recorded partners as `CPlayerPed` (pedtypes 1, 2, 3) with no crash or fault.
The `PEDTYPE_PLAYER1` audit covered **34 matches in 9 files**: **22 are correct
by design (a)** and **12 are already party-safe (b)**; **0 are real partner
defects (c)**.  The co-op save/profile path is intentionally player-1-only and
the audit found no way for a partner to corrupt a save.  No production behaviour
changed; the only code change is the debug replay step and replay trace in
commit `0a6911fd`.  All **19** host tests pass, the release was rebuilt, and a
hidden muted Dolphin run exited 0 with 0 fault markers.

### Part A: runtime replay validation

**How replay works on this build.**  `CReplay::Init` (`src/control/Replay.cpp:220`)
starts in `MODE_RECORD` and `CReplay::Update` records every frame into the
eight in-memory `REPLAYBUFFERSIZE` (100000 byte) ring buffers; `GoToNextBlock`
(`Replay.cpp:409`) rotates them.  A replay file is not needed for the in-memory
replay: the F1 path (`CPad::GetPad(0)->GetFJustDown(0)` at `Replay.cpp:290-295`)
calls `TriggerPlayback`, and F1 during playback calls `FinishPlayback`.  F2/F3
(`SaveReplayToHD` / `PlayReplayFromHD`, `Replay.cpp:1720-1781`, file
`replay.rep`) are separate and were not used.  The blocker was that
`CPad::GetFJustDown` reads `NewKeyState.F[n]` (`src/core/Pad.h:362`), which on
Wii is copied from `CPad::TempKeyState` in `CPad::UpdatePads`
(`src/core/Pad.cpp:1880-1883`), and no Wii pad or script step ever set
`TempKeyState.F`.

**Debug step added (REVC-60 pattern, `src/wii-port/WiiPad.cpp`).**
`SCRIPT_REPLAY` is parsed by `loadInputScript` and run by `WiiPadScriptedInput`:

- `replay <start_ms> <seconds>` - at `start_ms` set
  `CPad::TempKeyState.F[0] = 255` (F1) for one frame, clear it on the next frame
  (a clean just-down edge), then press F1 again at
  `start_ms + seconds*1000` to leave playback.
- `replay <start_ms> stop` - press F1 once at `start_ms`.
- Logs `WII input: step %d replay key F1 down at t=%u duration=%u` and
  `WII input: step %d replay key F1 down (second) at t=%u`.

**Replay trace added (`src/control/Replay.cpp`, `WiiTraceReport` on Wii).**

- `GoToNextBlock`: `WII replay: record slot %d full frame=%u`
- `TriggerPlayback`: `WII replay: started mode=%d party_peds=%d partner_peds=%d from_slot=%d record_slot=%d record_offset=%u`
- `PlayBackThisFrameInterpolation` ped header: for player ped types
  `WII replay: partner peds=%d player peds=%d index=%d pedtype=%d class=CPlayerPed isplayer=%d`;
  for other ped types `WII replay: ped index=%d pedtype=%d class=CCivilianPed isplayer=%d`
- `FinishPlayback`: `WII replay: ended frames=%u player_peds=%d partner_peds=%d`
- `TriggerPlayback` when not recording: `WII replay: trigger ignored mode=%d`

**Input script (`input-script-coop-replay.txt`, 1088 bytes, SHA256
`fa8e0e995c6143240b3cd67ec2bc8c52212a2c2cc20116708293e4789727060a`).**  The
non-comment steps (the rest of the file is `# pad N` comments to the SD slot's
1088-byte size):

```
3000 4000 1 a 0 -100
4000 4000 2 a 0 -100
5000 4000 3 a 0 -100
6000 4000 4 a 0 -100
12000 4000 1 a 60 60
13000 4000 2 a -60 60
14000 4000 3 a 60 -60
15000 4000 4 a -60 -60
22000 4000 1 a 0 100
23000 4000 2 a 0 100
30000 5000 1 0 0 -100
31000 5000 2 0 0 -100
38000 5000 3 0 0 -100
39000 5000 4 0 0 -100
50000 5000 1 a 0 -100
52000 5000 2 a 0 -100
replay 70000 6
80000 6000 1 a 0 -100
82000 6000 2 a 0 -100
```

`autotest.txt` was set to `4 120` (5 bytes, SHA256
`e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac`) so the
run is 4-player co-op for 120 s.  The private copy was patched into the SD image
with `python C:\Users\sherv\AppData\Local\Temp\opencode\revc45-sd.py put`:

```
patched input-script.txt (INPUT-SC.TXT) size 1088
patched autotest.txt (AUTOTEST.TXT) size 5
autotest.txt 5 e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac
input-script.txt 1088 fa8e0e995c6143240b3cd67ec2bc8c52212a2c2cc20116708293e4789727060a
```

**Dolphin command** (release ELF rebuilt from commit `0a6911fd`):

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\sherv\AppData\Local\Temp\opencode\revc56-run.ps1 -Name 'revc63-replay-final' -MaxSeconds 240 -Elf 'C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf'
```

Runner result (exit code **0**):

```
name=revc63-replay-final killed=False exitCode=0 elapsed=50.2s 
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc63-replay-final.log bytes=1194049
```

Log: `C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc63-replay-final.log`,
SHA256 `d1e1a33a07ce1cda6bd36a299ff13d37467aa2ae43c91a7c12fd61786617c351`.
Fault marker counts: `Invalid read` **0**, `Invalid write` **0**,
`VK_ERROR_DEVICE_LOST` **0**, `HLE_OS.cpp.*PANIC` **0**,
`CoreTiming.*assert` **0** (also `PANIC` **0**, `assert` **0**).

Key lines (line numbers in that log):

```
447:04:17:980 Core\Boot\Boot.cpp:546 N[BOOT]: Booting from executable: C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
1266:04:18:523 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 4 player(s), 120 s of free roam, then quit
6579:04:19:549 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: base set
6583:04:19:566 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: session on
7609:04:20:420 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
7611:04:20:421 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 3 in
7613:04:20:422 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 4 in
10780:04:44:823 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII replay: record slot 0 full frame=4150
10800:04:45:044 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 16 replay key F1 down at t=70001 duration=6000
10802:04:45:044 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 out (replay)
10804:04:45:044 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 3 out (replay)
10806:04:45:044 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 4 out (replay)
10808:04:45:045 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII replay: started mode=1 party_peds=4 partner_peds=3 from_slot=2 record_slot=1 record_offset=45092
10894:04:45:057 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: session off: no player
10896:04:45:063 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII replay: partner peds=0 player peds=1 index=0 pedtype=0 class=CPlayerPed isplayer=1
10898:04:45:065 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII replay: partner peds=1 player peds=2 index=3 pedtype=1 class=CPlayerPed isplayer=1
10900:04:45:065 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII replay: partner peds=2 player peds=3 index=4 pedtype=2 class=CPlayerPed isplayer=1
10902:04:45:065 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII replay: ped index=8 pedtype=5 class=CCivilianPed isplayer=0
10906:04:45:065 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII replay: partner peds=3 player peds=4 index=14 pedtype=3 class=CPlayerPed isplayer=1
11130:04:46:575 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII input: step 16 replay key F1 down (second) at t=76007
11132:04:46:576 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII replay: ended frames=359 player_peds=4 partner_peds=3
11251:04:46:589 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: session on
11253:04:46:589 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 2 in
11255:04:46:589 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 3 in
11257:04:46:589 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII coop: player 4 in
11406:04:46:908 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII replay: record slot 1 full frame=4244
12742:05:00:256 Core\HW\EXI\EXI_DeviceIPL.cpp:306 N[OSREPORT]: WII autotest: 120 s played, quitting
12933:05:00:269 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
12954:05:00:708 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

**Conclusion for Part A:** the replay really ran.  `WII replay: started`
reported the trigger at t=70001 with the party present (`party_peds=4
partner_peds=3`), playback ran 359 frames, and the three recorded partner
ped headers (`index=3 pedtype=1`, `index=4 pedtype=2`, `index=14 pedtype=3`)
were each built as `class=CPlayerPed isplayer=1` through
`PartyReplayPedTypeIsPlayer`; non-player peds in the same replay were still
`CCivilianPed`.  The second F1 edge at t=76007 ended playback, the party
rejoined, recording continued from slot 1, and the run exited cleanly with
zero faults.

After the run the original SD inputs were restored with `revc45-sd.py put` and
verified with `python C:\Users\sherv\AppData\Local\Temp\opencode\revc58-check-sd.py`:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

### Part B: every `PEDTYPE_PLAYER1` match in `src/`

Enumerated at `0a6911fd` with `PEDTYPE_PLAYER1` across `src/`: **34 matches in
9 files**.  **22 (a) correct by design, 12 (b) already party-safe, 0 (c) real
partner defects.**

| File | Line | Site | Class | Decision / action |
|---|---|---:|---|---|
| `src/peds/Population.cpp` | 224 | `case PEDTYPE_PLAYER1:` in `UpdatePedCount` decrease | (b) | Already party-safe: the case list includes PLAYER2..4 (225-227) and all return without changing NPC counts. No change. |
| `src/peds/Population.cpp` | 286 | `case PEDTYPE_PLAYER1:` in `UpdatePedCount` increase | (b) | Already party-safe: same case list includes PLAYER2..4 (287-289) for increases. No change. |
| `src/peds/Population.cpp` | 612 | `if (!addCop && m_AllRandomPedsThisType > PEDTYPE_PLAYER1)` | (a) | Sentinel check for the script ped-type override: default `-1` (`Population.cpp:40`) means off, and a script-set type (`Script4.cpp:2154`) must be above PLAYER1 to spawn. It is not a player-ped predicate and does not touch existing partners. No change. |
| `src/peds/PedType.h` | 7 | `PEDTYPE_PLAYER1,` | (a) | Enum declaration: PLAYER1..PLAYER4 are 0..3. No change. |
| `src/peds/Ped.cpp` | 7821 | `return m_nPedType == PEDTYPE_PLAYER1; // Original` | (a) | Inside `#if 0`, dead original code. No change. |
| `src/peds/Ped.cpp` | 7824 | `CPed::IsPlayer` returns true for PLAYER1..4 | (b) | Already party-safe: every player ped type answers true. No change. |
| `src/peds/PlayerPed.cpp` | 94 | `CPlayerPed::CPlayerPed(void) : CPed(PEDTYPE_PLAYER1)` | (a) | Constructor default only. `CCoop::AddPartner` sets each partner's own type (`Coop.cpp:1459`) and refreshes `m_fearFlags` (`1464`, REVC-55). No change. |
| `src/peds/PlayerPed.cpp` | 154 | `if (m_nPedType == PEDTYPE_PLAYER1)` clears weapon camera mode/crosshair | (a) | Shared camera/crosshair belong to player 1; `IsPlayer()` at line 152 still clears every player's own lock-on target. No change. |
| `src/peds/PedType.cpp` | 53 | `playerFlags[i] = ms_apPedType[PEDTYPE_PLAYER1 + i]->m_flag;` | (b) | Already party-safe (REVC-55): collects flags for all four player types for the missing-player repair. No change. |
| `src/peds/PedType.cpp` | 59 | `CPedType *missingType = ms_apPedType[PEDTYPE_PLAYER1 + i];` | (b) | Already party-safe: repair targets the missing PLAYER2..4 entry. No change. |
| `src/peds/PedType.cpp` | 61 | `missingType->unknown1 = ms_apPedType[PEDTYPE_PLAYER1]->unknown1;` | (b) | Already party-safe: copies PLAYER1 speeds/values to a missing partner type (only when shipped PED.DAT lacks that line). No change. |
| `src/peds/PedType.cpp` | 62 | `missingType->unknown2 = ms_apPedType[PEDTYPE_PLAYER1]->unknown2;` | (b) | Already party-safe: same repair. No change. |
| `src/peds/PedType.cpp` | 63 | `missingType->unknown3 = ms_apPedType[PEDTYPE_PLAYER1]->unknown3;` | (b) | Already party-safe: same repair. No change. |
| `src/peds/PedType.cpp` | 64 | `missingType->unknown4 = ms_apPedType[PEDTYPE_PLAYER1]->unknown4;` | (b) | Already party-safe: same repair. No change. |
| `src/peds/PedType.cpp` | 65 | `missingType->unknown5 = ms_apPedType[PEDTYPE_PLAYER1]->unknown5;` | (b) | Already party-safe: same repair. No change. |
| `src/peds/PedType.cpp` | 79 | `for(int i = PEDTYPE_PLAYER1; i <= PEDTYPE_PLAYER4; i++)` | (b) | Already party-safe: logs the relationships of all four player types (`LogPlayerRelationships`). No change. |
| `src/peds/PedType.cpp` | 102 | `playerFlags[i] = ms_apPedType[PEDTYPE_PLAYER1 + i]->m_flag;` | (b) | Already party-safe: same four-player flag collection for the log line. No change. |
| `src/peds/PedType.cpp` | 203 | `if(strcmp(type, "PLAYER1") == 0) return PEDTYPE_PLAYER1;` | (a) | PED.DAT parser; PLAYER2..4 are parsed on 204-206. No change. |
| `src/core/Pools.cpp` | 517 | `... pPed->m_nPedType == PEDTYPE_PLAYER1` (SavePedPool count, `MISSION_REPLAY`) | (a) | Save is player 1 only; partners (PLAYER2..4) are never counted. Quick save still only allows player 1's own ped while in a vehicle. No change. See save/profile below. |
| `src/core/Pools.cpp` | 519 | `!pPed->bInVehicle && pPed->m_nPedType == PEDTYPE_PLAYER1` (SavePedPool count, non-`MISSION_REPLAY`) | (a) | Same player-1-only save filter. No change. |
| `src/core/Pools.cpp` | 531 | `... pPed->m_nPedType == PEDTYPE_PLAYER1` (SavePedPool write, `MISSION_REPLAY`) | (a) | Same filter in the write loop; partner peds are not serialised. No change. |
| `src/core/Pools.cpp` | 533 | `!pPed->bInVehicle && pPed->m_nPedType == PEDTYPE_PLAYER1` (SavePedPool write, non-`MISSION_REPLAY`) | (a) | Same filter in the write loop. No change. |
| `src/core/Pools.cpp` | 578 | `if (pedtype == PEDTYPE_PLAYER1) pPed = new(ref) CPlayerPed(); else assert(0);` (`COMPATIBLE_SAVES`) | (a) | Load format contains exactly one PLAYER1 ped; a partner type can never be loaded as another player. No change. |
| `src/core/Pools.cpp` | 584 | `if (pedtype == PEDTYPE_PLAYER1) { ... MaximumWantedLevel ... }` | (a) | Wanted block is read only for the PLAYER1 ped. No change. |
| `src/core/Pools.cpp` | 590 | `if (pedtype == PEDTYPE_PLAYER1) { pPed->m_wepAccuracy = 100; CWorld::Players[0].m_pPed = (CPlayerPed*)pPed; }` | (a) | Only slot 0 is assigned from the save. No change. |
| `src/core/Pools.cpp` | 601 | `if (pedtype == PEDTYPE_PLAYER1) { // always true` (non-`COMPATIBLE_SAVES`) | (a) | Same PLAYER1-only load in the non-compatible path. No change. |
| `src/core/Pools.cpp` | 610 | `if (pedtype == PEDTYPE_PLAYER1) { CPlayerPed* pPlayerPed = new(ref) CPlayerPed(); ... }` | (a) | Same PLAYER1-only reconstruction. No change. |
| `src/core/Pools.cpp` | 638 | `if (pedtype == PEDTYPE_PLAYER1) { pPed->m_wepAccuracy = 100; CWorld::Players[0].m_pPed = (CPlayerPed*)pPed; }` | (a) | Only slot 0 is assigned from the save. No change. |
| `src/core/Coop.cpp` | 1455 | `// Not PEDTYPE_PLAYER1, and that is what keeps this ped out of the save:` | (a) | Documentation of the save boundary. No change. |
| `src/core/Coop.cpp` | 1460 | `// REVC-55: CPlayerPed's constructor ran as PEDTYPE_PLAYER1 ...` | (a) | Documentation of the fear-mask refresh (actual assignment `Coop.cpp:1459`, refresh `1464`). No change. |
| `src/core/PartyReplay.h` | 7 | `// built a CPlayerPed for PEDTYPE_PLAYER1 (value 0).  A recorded partner` | (a) | Comment describing the REVC-62 replay rule. No change. |
| `src/core/PartyReplay.h` | 11 | `// the look-around visibility check also named only PEDTYPE_PLAYER1.` | (a) | Comment only. No change. |
| `src/core/PartyReplay.h` | 13 | `// The values repeat PEDTYPE_PLAYER1..PLAYER4 from src/peds/PedType.h so this` | (a) | Comment only. No change. |
| `src/core/config.h` | 29 | `//   Nothing is saved from them.  SavePedPool picks peds by PEDTYPE_PLAYER1,` | (a) | Comment documenting the save boundary. No change. |

**Co-op save/profile path (save with partner present, quick save, load).**
This is intentionally player-1-only, and no path was found by which a partner
can corrupt saved state or a load:

- `CPools::SavePedPool` (`Pools.cpp:507-553`) writes only peds whose
  `m_nPedType == PEDTYPE_PLAYER1`.  Every partner is made with
  `partner->m_nPedType = PEDTYPE_PLAYER2 + (player - 1)` in
  `CCoop::AddPartner` (`Coop.cpp:1459`), so slots 1..3 are excluded from both
  the size calculation and the write loop; the save always contains exactly
  player 1's single ped.  A caveat by design: the only place that can put a
  second player ped in the save would be another `PEDTYPE_PLAYER1`, and the
  only `m_nPedType =` writes for partner/playback peds are `Coop.cpp:1459`
  and `Replay.cpp:1078` (both assign the recorded/partner type immediately).
- Quick save uses the same `PEDTYPE_PLAYER1` filter.  `MISSION_REPLAY` is
  defined for this build (`config.h:447-451` via `PC_MENU`), so the
  `IsQuickSave` arms at `Pools.cpp:517,531` only widen the condition to allow
  player 1's own ped while in a vehicle (`pPed == CWorld::Players[PlayerInFocus].m_pPed && IsQuickSave`);
  they never include a partner's ped.
- `LoadPedPool` (`Pools.cpp:555-647`) accepts only a `PEDTYPE_PLAYER1` record
  and assigns only `CWorld::Players[0].m_pPed` (592, 640).  Its `else assert(0)`
  in the `COMPATIBLE_SAVES` path means a corrupted save carrying PLAYER2..4
  cannot silently become a second slot-0 ped.
- `CPools::SaveVehiclePool` (`Pools.cpp:246-360`) skips any vehicle with a
  driver or passenger (`!pVehicle->pDriver && !bHasPassenger`), so a vehicle a
  partner is driving or riding in is not saved; minigame vehicles are skipped
  by `CCoopModes::IsModeVehicle`.  Only driverless `MISSION_VEHICLE`s (or
  player 1's quick-save vehicle through `bForceSaving`) are written.
- `CPlayerInfo::SavePlayerInfo` / `LoadPlayerInfo` (`PlayerInfo.cpp:553-605`)
  read and write `CWorld::Players[CWorld::PlayerInFocus]` (slot 0) only; the
  profile values partners display are copied from slot 0 by
  `SharePlayerProfile` (REVC-56), and stats are shared.
- On the in-game load path, `CGame::ShutDownForRestart` (`Game.cpp:887-915`)
  clears all four `CWorld::Players` entries and calls `CCoop::Init()`, then
  `CWorld::ClearForRestart` (`World.cpp:1752-1780`) deletes every ped in the
  sectors (including partners) and asserts the pools are empty before
  `GenericLoad`.  The loaded game therefore starts with no partners, and
  `CCoop::Update` rejoins them afterwards.

No save/profile defect was found, so no save code was changed and no new
save host test was added.

### Part C: host tests, release identity and Dolphin regression

All host tests (19) run with the MSYS bash loop:

```
bash -lc 'cd /c/Users/sherv/AppData/Local/Temp/opencode/reVC-coop; T=/c/Users/sherv/AppData/Local/Temp/opencode/revc63-tests/bash; mkdir -p "$T"; fail=0; count=0; for f in tests/wii_*_test.cpp; do count=$((count+1)); n=$(basename "$f" .cpp); extra=""; [ "$n" = "wii_memguard_test" ] && extra="-I src/wii-port"; [ "$n" = "wii_speaker_test" ] && extra="-I tests/speaker_stub -I src/wii-port -g"; if ! g++ -std=c++17 -Wall -Wextra -I src/core $extra "$f" -o "$T/$n"; then echo "$n : BUILD FAILED"; fail=$((fail+1)); continue; fi; out=$("$T/$n" 2>&1); rc=$?; flat=$(printf "%s" "$out" | tr "\n" "|" | sed "s/|$//; s/||*/ | /g"); echo "$n : exit=$rc : $flat"; [ $rc -eq 0 ] || fail=$((fail+1)); done; echo "count $count failed $fail"; exit $fail'
```

Output (exit 0):

```
wii_arena_clear_test : exit=0 : arena clear tests: all passed
wii_arm_gesture_test : exit=0 : arm gesture tests: all passed
wii_dance_prompt_test : exit=0 : dance prompt tests: all passed
wii_death_arrest_test : exit=0 : death/arrest tests: all passed
wii_garage_party_test : exit=0 : garage party tests: all passed
wii_memguard_test : exit=0 : 
wii_party_fight_test : exit=0 : party fight tests: all passed
wii_party_pad_test : exit=0 : party pad tests: all passed
wii_party_ped_test : exit=0 : party ped tests: all passed
wii_party_replay_test : exit=0 : party replay tests: all passed
wii_party_source_test : exit=0 : party source tests: all passed
wii_party_vehicle_test : exit=0 : party vehicle tests: all passed
wii_pedtype_test : exit=0 : pedtype tests: all passed
wii_pitch_spot_test : exit=0 : 
wii_rc_result_test : exit=0 : 
wii_run_target_test : exit=0 : 
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_speaker_test : exit=0 : scenario clip_lifecycle         checks=18 failures=0 | scenario warmup_pending_plays   checks=5 failures=0 | scenario priority               checks=5 failures=0 | scenario warmup_timeout         checks=4 failures=0 | scenario call_basic             checks=17 failures=0 | scenario call_resampling        checks=12 failures=0 | scenario call_waits_for_ring    checks=7 failures=0 | scenario call_consecutive       checks=7 failures=0 | scenario ownership              checks=11 failures=0 | scenario channel_switch         checks=6 failures=0 | scenario state_loss_recovery    checks=7 failures=0 | scenario pending_age            checks=5 failures=0 | scenario protocol_constants     checks=20 failures=0 | scenario warmup_deadline        checks=5 failures=0 | scenario powerdown_and_abort    checks=14 failures=0 | scenario call_guards            checks=28 failures=0 | scenario call_encoding          checks=9 failures=0 | scenario call_buffers           checks=13 failures=0 | scenario wake_and_modes         checks=6 failures=0 | scenario partner_handoff        checks=3 failures=0 | scenario priority_refresh       checks=4 failures=0 | scenario pending_age_bounds     checks=6 failures=0 | scenario state_loss_pending     checks=6 failures=0 | scenario linger_after_stream    checks=9 failures=0 | wii_speaker: 227 checks, 0 failures - all tests passed
wii_venue_search_test : exit=0 : 
count 19 failed 0
```

**Release identity.**  Built from code commit
`0a6911fdb5936ba03b767f6141cb501252f8a8fc` with
`cmake --build build-wii-release --target reVC -j4` (MSYS bash, configured
`REVC_WII_MEMSET_GUARD=OFF`).  Exact `revc44-release-gate.py` output:

```
file C:\Users\sherv\AppData\Local\Temp\opencode\reVC-coop\build-wii-release\src\reVC.elf bytes 37481784
raw sha256 9106d4377108aef1c1b31bb998fb11592150d16b22d9e141e0a45fef6bb04522
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4682552 memsz=4682552 flags=5
PT_LOAD[2] off=4698688 vaddr=0x8047b240 filesz=762608 memsz=762608 flags=6
PT_LOAD[3] off=21808 vaddr=0x80535530 filesz=0 memsz=3949248 flags=6
loadable bytes 5445160
raw loadable sha256 a24337560113f61f54ac167e06146cea67bf01a92f08bb1a10229d12ddd6abed
stamp 'Dec 25 2026 04:03:18 UTC' git sha '0a6911fdb5936ba03b767f6141cb501252f8a8fc'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 04:03:18 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '0a6911fdb5936ba03b767f6141cb501252f8a8fc' -> NUL bytes
normalized loadable sha256 d782c34cd8a9732e56b8bc99225dbe12513dc6d0fd8fb28b88ea8dee7bc1b11a
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

- ELF `build-wii-release/src/reVC.elf`: **37,481,784 bytes**, MD5
  `E2FEC91A26D6315B4D7B99CBCE5AF765`, SHA256
  `9106d4377108aef1c1b31bb998fb11592150d16b22d9e141e0a45fef6bb04522`.
- DOL `build-wii-release/src/reVC.dol`: **5,445,424 bytes**, MD5
  `0963D1DB00DC025D4AA23478A7E18869`, SHA256
  `02191f2e6a0a242996c46b0d3d9c145e6f8b4a4cd03449b45021b45568c061cd`.
- Delta vs the REVC-62 baseline (ELF 37,476,608 B MD5
  `305E56174D5AB5767A66034EE4875F23`, DOL 5,443,856 B MD5
  `531201D71257530D4DB78AB8EC0572B6`): ELF **+5,176 bytes**, DOL **+1,568
  bytes**; both MD5 and SHA256 changed because of the new debug step, replay
  trace strings and embedded build stamp/SHA.

The hidden muted Dolphin regression is the Part A run above (release ELF from
`0a6911fd`): exit code 0, 0 fault markers, 120 s of 4-player play with
replay start/end/restart, SD inputs restored to the expected hashes.

### Not covered by REVC-63

- **Hardware validation remains blocked**: frame cost on a real Wii, the
  Wiimote speaker, VRes/remote reconnection and a real four-controller session.
- **Replay from file (`replay.rep`, F2/F3) was not exercised**: Part A tested
  the in-memory ring replay (the REVC-62 partner path); `SaveReplayToHD` /
  `PlayReplayFromHD` were not run.
- **Save/load and quick save with a partner present were audited statically,
  not run in Dolphin**: no save/profile defect was found in the code audit, so
  no runtime save test was added.  Partner-driven vehicles and
  minigame vehicles are excluded by `SaveVehiclePool`; only player 1's ped is
  serialised by `SavePedPool`.

## REVC-64: mutation audit of the pure party rules, runtime HD replay and co-op save/load

REVC-64 closes the two REVC-63 gaps.  Part A stress-tests every condition of
the six pure rule headers REVC-61/62/63 extracted from `src/` and fixes the
correctness defects that the audit exposed.  Part B exercises the HD replay
file (`replay.rep`, F2/F3) and a quicksave/load with the whole party present
in a real 4-player hidden muted Dolphin run.

### Part A: mutation audit and correctness fixes

The six pure headers `PartyPed.h`, `GarageParty.h`, `PartyFight.h`,
`PartyWorld.h`, `PartyVehicle.h` and `PartyReplay.h` were copied to
`C:\Users\sherv\AppData\Local\Temp\opencode\revc64-mut\headers`, one
condition changed per mutant, and the matching host tests compiled with
`-I <mutants>` ahead of `-I src/core`.  No mutant ever touched the repo.
`docs/REVC-64-MUTATION-AUDIT.md` holds the full 92-row table, and
`revc64_mutate.py` / `revc64-mut/results.json` hold the driver and raw output.

**Totals: 92 single-condition mutants, 87 KILLED, 5 EQUIVALENT, 0 unexplained
survivors.**  The 5 survivors were proven genuinely equivalent, not test gaps,
by exhaustive differential checking (`revc64-equivalence.py`, 0 differences
over the full float/int/flag grids):

| Mutant | Header | Redundant guard | Why it is equivalent |
|---|---|---|---|
| `G29_within_drop_radius_ge` | `GarageParty.h` | `radiusSq >= 0.0f &&` in `GaragePartyWithin` | `!(distanceSq >= 0.0f)` already rejects negative/NaN `distanceSq`, so `distanceSq <= radiusSq` can never pass for a negative/NaN radius |
| `G30_within_neg_not_nan` | `GarageParty.h` | `!(distanceSq >= 0.0f)` -> `distanceSq < 0.0f` | with `radiusSq >= 0.0f` kept, NaN `distanceSq` still fails `NaN <= radiusSq`; the G29+G30 double mutant also has 0 differences |
| `W08_surface_drop_count_guard` | `PartyWorld.h` | `count <= 0` in `PartySurfaceProtected` | the loop `for(int i = 0; i < count; i++)` runs zero times and returns false; null guard retained |
| `V15_alarm_radius_ge` | `PartyVehicle.h` | `radius > 0.0f` -> `>=` | at `radius == 0`, `distanceSq < 0.0f` is always false under `distanceSq >= 0.0f`; NaN radius also compares false |
| `V21_alarm_nan_passes` | `PartyVehicle.h` | `!(distanceSq >= 0.0f)` -> `< 0.0f` | NaN `distanceSq` still fails `NaN < radius*radius`, and negatives are still rejected |

Four real defects plus one defensive guard tightening were found by reading
the headers against their call sites and fixed before the mutation run:

1. `GaragePartyOutside` / `GaragePartyInside` (`src/core/GarageParty.h`):
   dereferenced `places` with `count > 4` and did not guard `places == 0`;
   now return the vacuous answer for null/non-positive count and clamp `count`
   to the four player slots.  Before: `wii_garage_party_test` exit **139**
   (segfault); after: all pass.
2. `GarageNearestVehicleSlot` (`src/core/GarageParty.h`): a NaN `distanceSq`
   won via `best < 0` (NaN `< bestDist` is false) and blocked every later valid
   car; now requires `!(distanceSq >= 0.0f)` to skip negative/NaN.  Before:
   `FAIL: garage nearest vehicle: NaN distance is ignored rather than winning`;
   after: pass.
3. `PartyUpsideDownCounterStep` (`src/core/PartyVehicle.h`): `previous + step`
   could overflow signed `int` (undefined behaviour); now saturates at
   `INT_MAX`.  Before: 2 FAILs (`INT_MAX previous saturates instead of
   overflowing`, `... saturates by one instead of overflowing`); after: pass.
4. `PartyVehicleAlarmNear` (`src/core/PartyVehicle.h`): a negative
   `distanceSq` counted as "near" (`-1 < 400`); now rejects negative/NaN.
   Before: `FAIL: vehicle alarm near cop: a negative squared distance does not
   count`; after: pass.
5. Defensive hardening (no retail behaviour change):
   `GaragePartyWithin` states its existing non-negative distance requirement
   as `!(distanceSq >= 0.0f)` so NaN is explicitly excluded even if the radius
   guard is relaxed later.

Before/after evidence used HEAD copies of the six headers in
`revc64-old-headers` with the current test files: old `wii_garage_party_test`
exit 139, old `wii_party_ped_test` 1 FAIL, old `wii_party_vehicle_test`
3 FAILs; after the fixes all 5 party tests pass.  The host test suite was
also extended with named `Check` messages in `wii_garage_party_test.cpp`,
and edge-case assertions for `CCoop::GetPlayerIndex` (`-1`, `4`,
`INT_MIN`, `INT_MAX`, NaN) and the fixed rules in `wii_party_ped_test.cpp`,
`wii_party_fight_test.cpp`, `wii_party_vehicle_test.cpp` and
`wii_party_replay_test.cpp`.

### Part B: runtime HD replay save/load and co-op quicksave/load

**Debug-only steps added (`src/wii-port/WiiPad.cpp`, every addition marked
`(REVC-64)`).**  `loadInputScript` and `WiiPadScriptedInput` gain:

- `replaykey <start_ms> f1|f2|f3` - one-frame edge on
  `CPad::TempKeyState.F[0..2]` (F1 exits playback, F2 calls
  `CReplay::SaveReplayToHD`, F3 calls `CReplay::PlayReplayFromHD`), released
  on the next frame so each press is a fresh just-down edge.
- `save <start_ms>` - `SaveGameForPause(SAVE_TYPE_QUICKSAVE_FOR_SCRIPT)`
  while the whole party is present.
- `load <start_ms>` - `CheckSlotDataValid(SLOT_COUNT)` then the pause-menu
  Load Game flags (`m_nCurrSaveSlot = SLOT_COUNT`, `m_bWantToLoad = true`,
  `DoSettingsBeforeStartingAGame()`).

**HD replay trace added (`src/control/Replay.cpp`, `WiiTraceReport` on Wii,
marked `(REVC-64)`):** `WII replay: save-to-HD attempt path=...`,
`WII replay: save-to-HD result ok=1 bytes=... path=...`,
`WII replay: load-from-HD attempt path=...`, and
`WII replay: load-from-HD result ok=1 bytes=... slots=... final=... path=...`
plus `FAILED` lines for open/bad-magic errors.  `CFileMgr::Write`/`Read`
return values are counted for the log only; file handling is unchanged.

**Input script** (`revc64-input-script.txt`, 1,088 bytes, SHA256
`b23831e37e938ae81e3a7d60dca84efac94d4b9988b40a58f250187d88c4664d`).
Non-comment steps (the rest is `# pad N` to fill the SD slot's 1,088 bytes):

```
3000 4000 1 a 0 -100
4000 4000 2 a 0 -100
5000 4000 3 a 0 -100
6000 4000 4 a 0 -100
12000 4000 1 a 60 60
13000 4000 2 a -60 60
14000 4000 3 a 60 -60
15000 4000 4 a -60 -60
22000 4000 1 a 0 100
23000 4000 2 a 0 100
30000 5000 1 0 0 -100
31000 5000 2 0 0 -100
38000 5000 3 0 0 -100
39000 5000 4 0 0 -100
50000 5000 1 a 0 -100
52000 5000 2 a 0 -100
replaykey 60000 f2
replaykey 65000 f3
replaykey 73000 f1
save 85000
load 95000
105000 6000 1 a 0 -100
107000 6000 2 a 0 -100
```

`autotest.txt` was set to `4 150` (5 bytes, SHA256
`d140d842edafdcdbede1dd463944311f88fc6f5eee8cd4e987f4af9ce8df414c`); both
were patched into the SD image with
`python C:\Users\sherv\AppData\Local\Temp\opencode\revc64-make-script.py`.

**Dolphin command** (release ELF rebuilt with all REVC-64 code changes):

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\sherv\AppData\Local\Temp\opencode\revc56-run.ps1 -Name 'revc64-runtime' -MaxSeconds 300 -Elf 'C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf'
```

Runner result (exit code **0**):

```
name=revc64-runtime killed=False exitCode=0 elapsed=161.3s
log=C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc64-runtime.log bytes=1533383
```

Log: `C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc64-runtime.log`,
15,749 lines, SHA256
`1f5ac2a12632a9e1eebd4430db7a3ca6c79c0f9b990c5404ae4aa86909345262`.
Fault marker counts: `Invalid read` **0**, `Invalid write` **0**,
`VK_ERROR_DEVICE_LOST` **0**, `HLE_OS.cpp.*PANIC` **0**,
`CoreTiming.*assert` **0** (also `PANIC` **0**, `assert` **0**).  The two
`ISI exception at 0x00000000` lines at shutdown are the same benign Dolphin
teardown artefact already present in the REVC-63 log.

Key lines (line numbers in that log):

```
447:12:30:517 Core\Boot\Boot.cpp:546 N[BOOT]: Booting from executable: C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf
800:[SAVEDEBUG] SetSaveDirectory path=sd:/apps/reVC
1281:WII autotest: 4 player(s), 150 s of free roam, then quit
6715:WII coop: session on
7781:WII coop: player 2 in
7783:WII coop: player 3 in
7785:WII coop: player 4 in
10694:WII input: step 16 replay key F2 down at t=60008
10699:WII replay: save-to-HD attempt path=sd:/apps/reVC/replay.rep
10911:WII replay: save-to-HD result ok=1 bytes=800008 path=sd:/apps/reVC/replay.rep
11127:WII input: step 17 replay key F3 down at t=65013
11132:WII replay: load-from-HD attempt path=sd:/apps/reVC/replay.rep
11233:WII replay: load-from-HD result ok=1 bytes=800008 slots=8 final=0 path=sd:/apps/reVC/replay.rep
11241:WII replay: started mode=1 party_peds=4 partner_peds=3 from_slot=0 record_slot=7 record_offset=54208
11792:WII replay: ended frames=473 player_peds=4 partner_peds=3
12722:[SAVEDEBUG] SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0
12781:[SAVEDEBUG] GenericSave OK totalSize=201728
12864:WII input: step 19 save quicksave ok=1 at t=85000
13231:WII input: step 20 load quicksave valid=1 at t=95010
13334:WII game: loading saved game
13338:WII load: shutdown (live world)
14332:WII load: done
14350:WII coop: session on
14352:WII coop: partner 2 joined
14354:WII coop: partner 3 joined
14356:WII coop: partner 4 joined
14358:WII coop: player 2 in
14360:WII coop: player 3 in
14362:WII coop: player 4 in
15071:WII input: step 21 (player 1) at t=105003
15211:WII input: step 22 (player 2) at t=107005
16324:WII autotest: 150 s played, quitting
16541:14:32:973 Core\IOS\ES\ES.cpp:571 I[IOS_ES]: ES: Close
16564:14:52:166 Core\Core.cpp:521 I[CONSOLE]: Stop		---- Shutdown complete ----
```

**Conclusion for Part B.**  F2 really wrote `sd:/apps/reVC/replay.rep`
(800,008 bytes = 8-byte `gta3_7f` header + 8 x 100,000-byte replay buffers,
SHA256 `1443a5a725b753dfa3ba052f2b14a1d7ca1dd48c526a80fdfd1e060f102d0c5f`,
magic verified on the SD image).  F3 read back exactly the same 800,008 bytes
across 8 slots, triggered playback with the 4-ped party from the file
(`party_peds=4 partner_peds=3`), ran 473 frames and exited on the F1 edge,
then co-op rejoined.  `save 85000` wrote the quicksave slot with all four
players present (`GTAVCsf9.b`, 201,832 bytes on SD, SHA256
`0a818defaa551ce7767a51174f25f7ac36a2a5a475b85bf122d7906686a1f984`,
`GenericSave OK totalSize=201728`), and `load 95010` loaded it through the
pause-menu route (`WII game: loading saved game`, `WII load: shutdown (live
world)`, `WII load: done`), with all three partners rejoining and scripted
input continuing afterwards.  The run exited cleanly with 0 fault markers.

After the run the original SD inputs were restored with `revc45-sd.py put` and
verified with `python C:\Users\sherv\AppData\Local\Temp\opencode\revc58-check-sd.py`:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

### Part C: host tests and release identity

All host tests (19) run with the MSYS bash loop (`revc64-tests/bash`):

```
bash -lc 'cd /c/Users/sherv/AppData/Local/Temp/opencode/reVC-coop; T=/c/Users/sherv/AppData/Local/Temp/opencode/revc64-tests/bash; mkdir -p "$T"; fail=0; count=0; for f in tests/wii_*_test.cpp; do count=$((count+1)); n=$(basename "$f" .cpp); extra=""; [ "$n" = "wii_memguard_test" ] && extra="-I src/wii-port"; [ "$n" = "wii_speaker_test" ] && extra="-I tests/speaker_stub -I src/wii-port -g"; if ! g++ -std=c++17 -Wall -Wextra -I src/core $extra "$f" -o "$T/$n"; then echo "$n : BUILD FAILED"; fail=$((fail+1)); continue; fi; out=$("$T/$n" 2>&1); rc=$?; flat=$(printf "%s" "$out" | tr "\n" "|" | sed "s/|$//; s/||*/ | /g"); echo "$n : exit=$rc : $flat"; [ $rc -eq 0 ] || fail=$((fail+1)); done; echo "count $count failed $fail"; exit $fail'
```

Result: every test exit 0, `wii_speaker_test` 227 checks / 0 failures,
`count 19 failed 0`.

**Release identity.**  Built with
`cmake --build build-wii-release --target reVC -j4` (MSYS bash, configured
`REVC_WII_MEMSET_GUARD=OFF`).  Exact `revc44-release-gate.py` output:

```
file build-wii-release/src/reVC.elf bytes 37485240
raw sha256 acfd2cc8db9f629271c5695e8d1e9e841470ffa8bfecdf5a48010823b011176d
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4683624 memsz=4683624 flags=5
PT_LOAD[2] off=4699776 vaddr=0x8047b680 filesz=763280 memsz=763280 flags=6
PT_LOAD[3] off=23568 vaddr=0x80535c10 filesz=0 memsz=3949760 flags=6
loadable bytes 5446904
raw loadable sha256 805a589c2fc2459796659aa353d3259ce59098338d6de3c5aac989d232848702
stamp 'Dec 25 2026 05:09:58 UTC' git sha 'be5fc1c7b5d3345fdc7ea9c952eb704079f8b919-dirty'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 05:09:58 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of 'be5fc1c7b5d3345fdc7ea9c952eb704079f8b919-dirty' -> NUL bytes
normalized loadable sha256 1b3c481a268f698e06a020d81b08e0a8f038e18c36ad3b8e90459db828af4368
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

- ELF `build-wii-release/src/reVC.elf`: **37,485,240 bytes**, MD5
  `8B2BE99ADE547C22BDD47C385320C87D`, SHA256
  `ACFD2CC8DB9F629271C5695E8D1E9E841470FFA8BFECDF5A48010823B011176D`.
- DOL `build-wii-release/src/reVC.dol`: **5,447,184 bytes**, MD5
  `576DBD3A74D27BAEAEE50E096EBC4A56`, SHA256
  `B3FE1FD544D4479A22EF690B2A9D0C4FF1CD24AE9872C80B933CFA99A2FEB33D`.
- Delta vs the REVC-63 baseline (ELF 37,481,784 B MD5
  `E2FEC91A26D6315B4D7B99CBCE5AF765`, DOL 5,445,424 B MD5
  `0963D1DB00DC025D4AA23478A7E18869`): ELF **+3,456 bytes**, DOL **+1,760
  bytes**; both MD5 and SHA256 changed because of the debug steps, HD replay
  trace, rule fixes and embedded build stamp/SHA.

The Part B hidden muted Dolphin run above is also the final smoke of this
rebuilt ELF: exit 0, 0 fault markers, 150 s of 4-player play with HD replay
save/load and quicksave/load, SD inputs restored to the expected hashes.

### Not covered by REVC-64

- **Hardware validation remains blocked**: frame cost on a real Wii, the
  Wiimote speaker, VRes/remote reconnection and a real four-controller session.
- The exceptions in `src/` that call the six pure headers were not changed;
  this pass audited the rules themselves and their boundary values, plus the
  runtime inputs and storage paths.
- The 5 EQUIVALENT mutants are redundant guards by proof, so relaxing or
  removing them is intentionally not done (they document the domain).

## REVC-65: call-site audit of the pure party headers

**Result:** every call site in `src/` of `PartyPed.h`, `GarageParty.h`,
`PartyFight.h`, `PartyWorld.h`, `PartyVehicle.h` and `PartyReplay.h` was
audited: **9 files, 38 engine call sites** (plus the party helpers beside
them).  **Two real call-site defects were found and fixed, both in
`src/control/Garages.cpp`**, and one missing pure rule
(`GaragePartyStrictlyWithin`) was extracted into `src/core/GarageParty.h`
with a new host test `tests/wii_garage_hideout_test.cpp` (commit
`f772c771`).  All **20** host tests pass, the release was rebuilt from
`f772c771`, and a hidden muted Dolphin garage rehearsal exited 0 with 0 fault
markers; the SD inputs were restored and verified.  The full per-site table is
in `docs/REVC-65-CALLSITE-AUDIT.md`.

### The two defects fixed in `Garages.cpp`

1. **Hideout `GS_FULLYCLOSED` used door distance for the party vehicle while
   the outer radius test used rectangle distance.**  `PartyGarageMembers(...,
   false)` gives `CalcDistToGarageRectangleSquared` for the 2.8 m / 10 m open
   test, but `PartyGarageVehicles(this, hideoutVehicles, true)` gave
   `CalcSmallestDistToGarageDoorSquared` and then rejected the nearest vehicle
   when its door distance exceeded 10 m.  A party car inside/next to the
   garage rectangle could pass the outer test but make the inner `partyVeh`
   nil, so with a full garage the "no room" message branch was skipped and
   `RestoreCarsForThisHideout` opened the garage instead.  Single-player could
   hit this too (stock only tested `FindPlayerVehicle()` after the outer test).
   Fixed by making `PartyGarageVehicles` always use the rectangle metric
   (removed the unused `toDoor` flag); `CarAtTheDoor` still uses the door
   distance where it actually needs the collector's door.
2. **Hideout `GS_FULLYCLOSED` opening boundary was inclusive; stock was
   strict.**  The stock open test is `distance < SQR(radius)`, while the stock
   close tests are `distance > SQR(radius)` and map to the inclusive
   `GaragePartyWithin`.  REVC-61 used the inclusive rule for both, opening the
   hideout garage at exactly 2.8 m (on foot) or 10 m (in car) where stock did
   not.  Added `GaragePartyStrictlyWithin` (same per-seat radii, null/count
   clamps and negative/NaN guards, strict `<` match; zero radius matches
   nobody) and used it for the outer open test and `onFootAtDoor`.  All close
   checks keep the inclusive rule.

Before/after boundary check in the new `tests/wii_garage_hideout_test.cpp`:
at distanceSq 100 / radiusSq 100 and 225 / 225 the inclusive rule matches and
the strict rule does not; a mutation back to the inclusive caller would fail
the strict boundary assertions (the test output is `garage hideout tests: all
passed`, and the pre-fix call site had no strict rule at all).

### Call sites audited (line numbers at `f772c771`)

| File | Sites | Finding |
|---|---|---|
| `src/control/Garages.cpp` | driver slot 50-62; places 86-109; members 114-138; vehicles 143-157; door 161-175; collector 969-976; hideout `GS_OPENED` 1225-1252; hideout `GS_FULLYCLOSED` 1266-1298; `IsPlayerOutsideGarage` 1563-1568; `CarAtTheDoor` 1624-1640; `IsPlayerEntirelyInsideGarage` 2868-2872; pad/centre 482-587/656-776/2495-2500 | **2 fixed** (strict open boundary; rectangle vehicle metric).  Everything else correct: present-only arrays, slot loops `NUMPLAYERS`, on-foot/in-car radius selection, collector Chebyshev `toCentre` matching stock `Abs(x)+Abs(y)`, close checks inclusive matching stock `>`, driver-first `GarageWorkingPlayerSlot`, pad map 0/2/3/4 and centre exception fallback. |
| `src/control/Replay.cpp` | 606, 610, 1073, 1085-1096 | Correct: `PartyReplayPedTypeIsPlayer` covers PLAYER1..4 (0..3); partner headers build `CPlayerPed` with own pedtype/fear flags, move-anim and visibility checks cover all four; non-player pedtypes stay `CCivilianPed`.  Single-player unchanged. |
| `src/core/PlayerInfo.cpp` | 441-465 | Correct: `Process` is called only for slot 0 (`World.cpp:2102`), loop updates counters for slots 0..3 once per 32 frames; vehicle/upside-down conditions, reset and `>6` ignition match stock; each slot reads its own ped/vehicle; no double update. |
| `src/core/Streaming.cpp` | 3350-3362 | Correct: per-entity `onSurface[4]`, nil peds false, all four `m_pCurSurface` checked against `e`; rule count clamps. |
| `src/core/World.cpp` | 1545-1558 | Correct: `CCoop::GetPlayerIndex(ent)` maps any present player ped to 0..3 and keeps it (`Remove`) instead of deleting; non-player peds still `CPopulation::RemovePed`. |
| `src/peds/CopPed.cpp` | 286-301 | Correct: all four slots, nil/not-in-vehicle/nil-vehicle skipped, slot valid, `IsCar()`/`IsAlarmOn()`/20 m strict `<` rule match stock; wanted goes to player 1 and loop breaks. |
| `src/peds/PedAI.cpp` | `PartyAttackPlayerSlot` 68-84; `ReactToPointGun` 2219-2226; `ReactToAttack` 2321-2322; `RegisterThreatWithGangPeds` 5492-5501 | Correct: leader checks equivalent to stock for one player and cover partner leaders; attack slot picks player ped, else player driver, else first player passenger (`m_nNumMaxPassengers <= 8` array bound), matching stock single-player; `PartyThreatIgnored` arguments in order, `attackerIsPlayerPed` only for player peds, leader first. |
| `src/peds/PedFight.cpp` | 2137-2150, 3517-3521, 3555-3559 | Correct: player objective matches only that player, NPC/nil objective accepts any candidate as stock; melee-list cleanup now compares the collider's objective against the same player objective. |
| `src/vehicles/Automobile.cpp` | 4482-4498, 5477-5492 | Correct: law-ram attacker slot is player 1's vehicle (any seat) or player driver, matching `IsPartyVehicle`; flags map exactly to stock (law, not abandoned, `>=` speed and `> 0.1f`); alarm loop matches `CopPed.cpp` and stock 20 m strict test.  Single-player unchanged. |

### Host tests at REVC-65 (20: the 19 existing plus the new one)

Run with the same MSYS bash loop (output stored in
`revc65-tests-output.txt`): all 20 exit 0, `wii_garage_hideout_test : exit=0 :
garage hideout tests: all passed`, `wii_speaker_test` 227 checks / 0
failures, **`count 20 failed 0`**.

### Release identity at REVC-65

Built from code commit `f772c771e01968f99f45fe400149d08d57f3415d` with
`/usr/bin/cmake --build build-wii-release --target reVC -j4` in MSYS bash
(`REVC_WII_MEMSET_GUARD=OFF`).  Exact `revc44-release-gate.py` output:

```
file build-wii-release/src/reVC.elf bytes 37484864
raw sha256 c087fc216aea847b4ff33a08193fc0e9d84740737f8bf3db1f2399ee0701f7f9
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4683468 memsz=4683468 flags=5
PT_LOAD[2] off=4699616 vaddr=0x8047b5e0 filesz=763280 memsz=763280 flags=6
PT_LOAD[3] off=23408 vaddr=0x80535b70 filesz=0 memsz=3949760 flags=6
loadable bytes 5446748
raw loadable sha256 d731aec4fc2b474f0e0b9d0b974278b546c542fdcd084a670ed77d5b3a9a0393
stamp 'Dec 25 2026 05:43:45 UTC' git sha 'f772c771e01968f99f45fe400149d08d57f3415d'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 05:43:45 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of 'f772c771e01968f99f45fe400149d08d57f3415d' -> NUL bytes
normalized loadable sha256 ef9fee54530c40dbdec11b3bf0bb3d197c1a8a2582ac14c238b3e642816c3dc3
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

- ELF `build-wii-release/src/reVC.elf`: **37,484,864 bytes**, MD5
  `30BD97EFFE40BA232D1B05590835614E`, SHA256
  `c087fc216aea847b4ff33a08193fc0e9d84740737f8bf3db1f2399ee0701f7f9`.
- DOL `build-wii-release/src/reVC.dol`: **5,447,056 bytes**, MD5
  `FCE6F9B25DE6ABEF604749410CDEB95E`, SHA256
  `259396893465bcfaa6df2bcb0c40ae708ffed7c25e34f68cb65691af8f4cc1ef`.
- Delta vs REVC-64 baseline (ELF 37,485,240 B MD5
  `8B2BE99ADE547C22BDD47C385320C87D`, DOL 5,447,184 B MD5
  `576DBD3A74D27BAEAEE50E096EBC4A56`): ELF **-376 bytes**, DOL **-128 bytes**.

### Hidden muted Dolphin evidence (REVC-65)

Ran the garage-driver rehearsal (`revc61-garage-passenger.txt`, 1,088 B
SHA256 `b8c2ac164eb4b053ab299be24ae406646d366f5b3d17bb2c21bdcdf48752e1c6`;
`autotest.txt` `4 120`, SHA256
`e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac`) with:

```
powershell -NoProfile -ExecutionPolicy Bypass -File C:\Users\sherv\AppData\Local\Temp\opencode\revc56-run.ps1 -Name 'revc65-callsite-garage' -MaxSeconds 240 -Elf 'C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf'
```

Runner: `name=revc65-callsite-garage killed=False exitCode=0 elapsed=81.8s`.
Log:
`C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/dolphin-revc56-revc65-callsite-garage.log`,
1,401,221 bytes, 13,850 lines, SHA256
`67C18E21F26C60CF4A145F5676C68B3260D400281BC3426264B285EC5D616195`.
Key lines: respray on player 2's car (line 9055), froze player 2's controls
(9057), garage released controls (10464), autotest 120 s quitting (14720),
Shutdown complete (14955).  Fault markers all 0 (`Invalid read`, `Invalid
write`, `VK_ERROR_DEVICE_LOST`, `HLE_OS.cpp.*PANIC`, `CoreTiming.*assert`).
No Dolphin process on the `dolphin-profile-revc27` profile was left running.

The SD image was restored and verified with `revc58-check-sd.py`:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

### Not covered by REVC-65

- The Dolphin rehearsal drove the Pay'n'Spray garage path, not the hideout
  `GS_FULLYCLOSED` opening/full-garage path specifically; those two fixes are
  compiled into the release and the strict rule is covered by the new host
  test, while the call sites were audited statically.
- Hardware-only checks remain blocked: real Wii frame cost, Wiimote speaker,
  VRes/remote reconnection and four physical controllers.
- Non-call-site player-1-only reads in these files remain as classified by
  design in REVC-61/62/63 (shared camera/HUD/wallet/wanted/save, missions,
  replay).

## REVC-66: post-unit sweep of REVC-65

**Result: no source defect found.**  The sweep mutated `GaragePartyStrictlyWithin`
(22 single-condition mutants: 16 killed, 6 equivalent proved exhaustively, 0
unexplained survivors) and the two changed `Garages.cpp` invariants (4 call-site
mutants: 4 killed).  One host-test gap was closed: clamping the count to 3 instead of
4 survived because the new hideout test did not include a present player in slot 4;
two slot-4 clamp assertions were added to `tests/wii_garage_hideout_test.cpp`.
Because the engine translation unit is not linked into the host tests, a new
`tests/wii_garage_metric_test.cpp` pins the `Garages.cpp` invariants (rectangle
metric in `PartyGarageVehicles`, no `toDoor` switch, strict opening tests in
`GS_FULLYCLOSED`, door metric still in `CarAtTheDoor`); reverting either REVC-65 fix
now fails it.  **All 21 host tests pass** (`count 21 failed 0`, `wii_speaker_test`
227 checks / 0 failures).  Full record: `docs/REVC-66-POST-UNIT.md`.

No `src/` file changed, so the release was not rebuilt and remains the REVC-65 build
from `f772c771`: ELF 37,484,864 B MD5 `30BD97EFFE40BA232D1B05590835614E`, SHA256
`c087fc216aea847b4ff33a08193fc0e9d84740737f8bf3db1f2399ee0701f7f9`; DOL 5,447,056 B
MD5 `FCE6F9B25DE6ABEF604749410CDEB95E`, SHA256
`259396893465bcfaa6df2bcb0c40ae708ffed7c25e34f68cb65691af8f4cc1ef` (re-read on
disk and matching REVC-65).

Hidden muted Dolphin rehearsal on that release ELF with the garage-driver script and
`autotest.txt` `4 120`: `name=revc66-post-sweep-garage2 killed=False exitCode=0
elapsed=66.6s`; log
`dolphin-profile-revc27/Logs/dolphin-revc56-revc66-post-sweep-garage2.log`
(1,364,646 B, 13,546 lines, SHA256
`f10a8fafe1572fb697b82d08027cd3846c2d878c520313b8bfa604c9d42988df`); 0 fault
markers (`Invalid read`, `Invalid write`, `VK_ERROR_DEVICE_LOST`,
`HLE_OS.cpp.*PANIC`, `CoreTiming.*assert`), autotest 120 s quitting and shutdown
complete; no Dolphin process left on the profile.  SD inputs restored and verified:
`autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`,
`input-script.txt` 1,088 B
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`.

The hideout `GS_FULLYCLOSED` branch itself remains unreachable in autotest: the
autotest loads `data/freeroam_miami.scm`, whose 21 `SET_GARAGE` instructions use only
types 5 (5), 1 (13), 23 (1), 19 (1) and 4 (1) and contain zero `CHANGE_GARAGE_TYPE`
instructions, so no `GARAGE_HIDEOUT_*` garage is ever created; the input-script
directives have no garage-type/stored-car/vehicle-spawn step and the existing
quicksave was made from the same script.  Unblock: a directive/test script or save
that creates a hideout garage (with 4 stored cars for the full-message branch) plus a
log line on the open/message branches.  The same gaps remain not covered by REVC-66;
hardware-only checks remain blocked as before.

## REVC-67: hideout `GS_FULLYCLOSED` runtime validation

**Result: no source defect found.** The REVC-66 blocker is unblocked with
debug-only input-script hooks in `src/wii-port/WiiPad.cpp`:
`gset <ms> <garage> <type> [max_stored] [stored_cars]` converts an existing
free-roam garage to a hideout type in `GS_FULLYCLOSED` and seeds its stored-car
slots (via the new `CStoredCar::SetModelForDebug`), `glog <ms> <garage>` logs a
garage/party distance snapshot using the same strict rule, and
`hcar <ms> <player> <x> <y>` spawns a static test car and seats a player as its
driver. `src/control/Garages.cpp` now logs the hideout open branch
(`WII hideout: garage type=... open foot=... car=...`), the full-garage branch
(`... full branch ...`) and the actual GA_21 message
(`... full message GA_21 ...`); the hooks are inert without the script steps.
Code commit `5f3e60c9`; full record and log lines in
`docs/REVC-67-HIDEOUT-RUNTIME.md`.

Host tests: **22** (21 existing plus `tests/wii_garage_hook_test.cpp`; the
REVC-66 metric test also pins the new branch logs), all exit 0, `count 22 failed 0`,
`wii_speaker_test` 227 checks / 0 failures. Release rebuilt from the committed
tree `5f3e60c9` with `REVC_WII_MEMSET_GUARD=OFF`: ELF 37,512,932 B MD5
`BA7F1BD8596580D17BE697A965CE626A` SHA256
`1bfe1f3183b275eb8cbdb533a0bfa6fb244c54f141994822df7d2fc749f68b9c`;
DOL 5,452,432 B MD5 `3A91A0F5704262B76F9CBFFA6770DCBD` SHA256
`8f9f35fd15c056e44b2d0f96bd2dbe3ba59113b73dd4017c41a803d426d189b0`
(+28,068 B ELF / +5,376 B DOL vs REVC-66). Gate loadable bytes 5,452,148,
normalized loadable SHA256
`7ef16798348d7e954f2e8074b3ca290d6c05e4cc1a28f87e7b6e29febb4f6afe`.

Hidden muted Dolphin final run on that ELF with
`revc67-input-script.txt` (1,088 B, SHA256
`aac6d169982ed8e95b7d3570eb263e4bc337759cd4c3f150f15eb2b877fb67fd`) and
`autotest.txt` `4 120` (5 B, SHA256
`e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac`):
`pid=40484`, `name=revc67-hideout-final-pid killed=False exitCode=0
elapsed=113.7s`; log
`dolphin-profile-revc27/Logs/dolphin-revc56-revc67-hideout-final-pid.log`
(1,206,240 B, 13,101 lines, SHA256
`4ab145d9677618b9d996bfabaef37ba90425ea56a99d587b4914e3b3eb6b43c5`);
0 fault markers (`Invalid read`, `Invalid write`, `VK_ERROR_DEVICE_LOST`,
`HLE_OS.cpp.*PANIC`, `CoreTiming.*assert`); no Dolphin process left on the
profile. The log shows garage index 4 (`gset` type 16) with partner 2 on foot
at exact 2.8 m (`distSq=7.83999968 == footRadiusSq`, `strict=0`, state stays 0)
not opening, at 2.79 m opening (`open foot=1 ... state=3`), on foot at 9.9 m
not opening (`distSq=98.0099945`, state stays 0), in-car at exact 10.0 m
(`distSq=100 == carRadiusSq`, `strict=0`, state stays 0) not opening, in-car
at 9.9 m opening (`open foot=0 car=1 ... state=3`), and with 4 stored cars
near the door taking `full branch ... nearDoor=1` and `full message GA_21 ...
nearDoor=1` while staying `GS_FULLYCLOSED` (repeat message ~18 s later).
Exploratory runs: `revc67-explore1` stopped early (exitCode=1, t=113614, 0
fault markers, no shutdown line), `revc67-explore2` passed (exitCode=0, 0
fault markers); final committed-tree run is `revc67-hideout-final-pid`.

SD inputs restored and verified with `revc58-check-sd.py`:
`autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`,
`input-script.txt` 1,088 B
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`.
Not covered: hardware-only checks remain blocked (real Wii frame cost, Wiimote
speaker, VRes/remote reconnection, four physical controllers); only garage
index 4 was converted in this run (same hideout switch/strict rule as the
other hideouts).

## REVC-68: regression and wider-garage validation of the REVC-67 release

**Result: no defect found.** The REVC-67 release ELF/DOL are unchanged
(identity re-read on disk and release gate re-run: ELF 37,512,932 B MD5
`BA7F1BD8596580D17BE697A965CE626A` SHA256
`1bfe1f3183b275eb8cbdb533a0bfa6fb244c54f141994822df7d2fc749f68b9c`; DOL
5,452,432 B MD5 `3A91A0F5704262B76F9CBFFA6770DCBD` SHA256
`8f9f35fd15c056e44b2d0f96bd2dbe3ba59113b73dd4017c41a803d426d189b0`; gate
loadable 5,452,148 B, normalized loadable SHA256
`7ef16798348d7e954f2e8074b3ca290d6c05e4cc1a28f87e7b6e29febb4f6afe`,
stamp/git sha `5f3e60c9`, `__wrap_` 0, no `WII memguard`). All 22 host tests
pass (`count 22 failed 0`, `wii_speaker_test` 227 checks / 0 failures;
`revc68-tests-output.txt`). Full record and key log lines:
`docs/REVC-68-REGRESSION.md`.

Six cited hidden muted Dolphin rehearsals were run on that ELF in profile
`dolphin-profile-revc27` (SD `F:/opencode_tmp/reVC-sd-39.img`, runner
`revc67-run.ps1`); each ended `killed=False exitCode=0` with 0 fault markers
(`Invalid read`, `Invalid write`, `VK_ERROR_DEVICE_LOST`,
`HLE_OS.cpp.*PANIC`, `CoreTiming.*assert` all 0) and no Dolphin process was left
on the profile:

| Rehearsal | PID / result | Log (under `dolphin-profile-revc27/Logs/`) | Bytes / lines / SHA256 |
|---|---|---|---|
| REVC-64 HD replay + co-op quicksave/load (`revc64-input-script.txt`, autotest `4 150`) | `pid=49016`; `name=revc68-revc64-hd-quicksave killed=False exitCode=0 elapsed=129.9s` | `dolphin-revc56-revc68-revc64-hd-quicksave.log` | 1,495,474 / 15,438 / `b3962fd3c0a23c5e7b4ca9acecee42ae7bfd3b56301320b18c287e0739621542` |
| REVC-65 garage respray with partner driver (`revc61-garage-passenger.txt`, autotest `4 120`) | `pid=27276`; `name=revc68-revc65-garage-passenger killed=False exitCode=0 elapsed=100.1s` | `dolphin-revc56-revc68-revc65-garage-passenger.log` | 1,365,991 / 13,557 / `4c1a94f5d3922cd6ed7323a48b1c1a112e3cc344a17e7c3d0cd769dacf34fc1f` |
| REVC-67 index-4 hideout boundary/full (`revc67-input-script.txt`, autotest `4 120`) | `pid=51860`; `name=revc68-revc67-hideout-index4 killed=False exitCode=0 elapsed=117.2s` | `dolphin-revc56-revc68-revc67-hideout-index4.log` | 1,200,828 / 12,325 / `4a7044568a41119350f537d6b92c34d0229a911cd885cd023db747d1e2e58c57` |
| Wider index 0, type 5 -> hideout 17 (`revc68-wider-idx0.txt`, autotest `4 060`) | `pid=51748`; `name=revc68-wider-idx0 killed=False exitCode=0 elapsed=33.5s` | `dolphin-revc56-revc68-wider-idx0.log` | 1,106,520 / 11,390 / `2e3927d3356166d88f7118b188efeb2bfa51ee6b20f8c8a6a6cb40f4ef04f97f` |
| Wider index 3, type 5 -> hideout 18 (`revc68-wider-idx3.txt`, autotest `4 060`) | `pid=41964`; `name=revc68-wider-idx3 killed=False exitCode=0 elapsed=37.2s` | `dolphin-revc56-revc68-wider-idx3.log` | 1,045,146 / 10,743 / `157b8a1a88d0e8f08aeef5a7b3b34f9466a5f0f0a562feb27ababefa0fe7f3a0` |
| Wider index 6, type 23 -> hideout 25 (`revc68-wider-idx6.txt`, autotest `4 060`) | `pid=43280`; `name=revc68-wider-idx6 killed=False exitCode=0 elapsed=38.9s` | `dolphin-revc56-revc68-wider-idx6.log` | 1,099,458 / 11,267 / `8257bfc042c40d5ebe585d00869dbd16e01cb14db740107e72fb0cf16c27e6d2` |

**Regression evidence.** Rehearsal 1: `WII replay: save-to-HD result ok=1
bytes=800008`, `load-from-HD result ok=1 bytes=800008 slots=8 final=0`,
`started mode=1 party_peds=4 partner_peds=3`, `ended frames=474
player_peds=4 partner_peds=3`; `[SAVEDEBUG] GenericSave OK totalSize=201728`,
`save quicksave ok=1 at t=85016`, `load quicksave valid=1 at t=95009`,
`WII game: loading saved game`, `WII load: shutdown (live world)`, `WII load:
done`, all partners rejoined (`partner 2/3/4 joined`, `player 2/3/4 in`) and
steps 21/22 ran after the load. Rehearsal 2: `WII coop: respray on player 2's
car`, `respray froze player 2's controls`, `garage released controls`. Rehearsal
3 reproduced the index-4 boundary/full evidence exactly: foot exact 2.8 m
`distSq=7.83999968` equal to `footRadiusSq` with `strict=0` and state 0 (2.79 m
opens `distSq=7.78409863`, `open foot=1 ... state=3`); in-car exact 10.0 m
`distSq=100` equal to `carRadiusSq` with `strict=0` and state 0 (9.9 m opens
`distSq=98.0099945`, `open foot=0 car=1 ... state=3`); 4 stored cars gave
`full branch ... stored=4 max=4 nearDoor=1` and `full message GA_21 ...
nearDoor=1` while state stayed 0, with GA_21 repeat cadence 18,001 ms.

**Wider evidence.** Free-roam `freeroam_miami.scm` has 21 `SET_GARAGE`
instructions (types 5×5, 1×13, 23×1, 19×1, 4×1); bounds and door positions were
read with `gset`/`glog` in `revc68-wider-explore` (PID 9088, exit 0, 0 faults).
Each of indices 0, 3, 6 was rehearsed in a fresh session: outside foot boundary
stayed closed and 2.79 m opened; index 3's corner point `(329.099976,
434.508270)` has `distSq=7.83999968` **exactly** equal to `footRadiusSq` with
`strict=0` and state 0 across two glogs (no open line until the inside warp),
while indices 0/6 used the nearest representable outside foot point 2.800048 m
(`distSq=7.84027338 > 7.83999968`, `strict=0`, state 0; 2.79 m `distSq=7.78431797`
opened). All three had exact in-car equality `distSq=100 == carRadiusSq` with
`strict=0` and state 0 (9.9 m `distSq=98.00988/98.01048` opened via
`open foot=0 car=1 ... state=3`). With 4 stored cars all three logged `full
branch ... nearDoor=1` and `full message GA_21 ... nearDoor=1` while staying
state 0 stored 4 (glog `distSq=1`, `1`, `0.345471859` from the door) and a
repeat GA_21 18,001 ms later. An earlier combined wider run
(`revc68-wider-garages3`, PID 8952, exit 0, 0 faults, log SHA256
`7ede722e186c8a59f808e9b3a5e8b864acc9baddefe599941fc8edebd5218577`) was
discarded as evidence for test-script reasons only (it reset to 4 stored cars
while the car was still inside the open radius so the one-shot full-branch log
fired at `nearDoor=0`, and later full checks fell inside the shared 18 s GA_21
timer; co-op lead-teleport also moved the test car when player 1 was warped).
Per-index fresh sessions with the car moved away before seeding 4 cars cleared
it; no game source changed.

**SD restore proof.** After the runs the originals were restored with
`revc45-sd.py put` from `revc67-sd-orig-input-script.bin` and
`revc67-sd-orig-autotest.bin`; `revc58-check-sd.py` verified:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

Not covered: hardware-only checks remain blocked (real Wii frame cost, Wiimote
speaker, VRes/remote reconnection, four physical controllers); only free-roam
indices 0, 3, 6 (plus 4 in REVC-67) were exercised, not the other free-roam
garages or the `main.scm` property-purchase `CHANGE_GARAGE_TYPE` path.

## REVC-69: Cop Shift menu-seat launch fixed, release rebuilt and re-rehearsed

**One real defect found and fixed; not docs-only.** On the REVC-68 release the
Cop Shift menu start launched the cruiser into the sky and left player 1 down
(`session off: player 1 down`) in both pre-fix runs (`revc69-copshift.log`,
`revc69-copshift2.log`, 0 fault markers). The first drive frame carried
corrupted contact data (`WII drive
geo ... colz=-15.45,-15.45,-15.45,-nan nz=0.00,0.00,0.00,-nan` at z=15.448),
then z rose to 38.122/38.129, 83.473/103.803 and 106.749/139.998, all three
partners logged `out (player 1 was moved)` and the mode ended `cop shift off
(no crew)`. Temporary instrumentation (since reverted) showed menu seating left
partners at their old positions, so `CVehicle::SetDriver`/`AddPassenger` fed an
unbounded lever arm into `ApplyTurnForce` and produced a turn speed of
`-2.998, 18.013, 0` rad/frame; first wheel contact ratios `1.00/0.07/1.00/0.06`
plus suspension dampening injected 9.4758 speed on the next frame.

**Fix `adf6544d`** (5 files, +238/-15): `src/core/SeatTorque.h` adds pure
`SeatTorqueOffset` (reject ped offsets beyond 4 m or NaN); `Vehicle.cpp` skips
the seat weight torque from all three seating entry points when rejected;
`CoopModes.cpp` clears residual move/turn speed after menu seating;
`Automobile.cpp` initializes `m_aWheelColPoints` in the constructor; new
`tests/wii_seat_torque_test.cpp` pins the rule and call sites.

**Fixed release**, rebuilt from committed tree
`adf6544db583f76f266a212a250bb6b4f05d0be4` with `revc65-build.sh`
(`REVC_WII_MEMSET_GUARD=OFF`): ELF `build-wii-release/src/reVC.elf`
**37,515,832 B**, MD5 `4C00CA78C7BE343183C1F78AAFE465AA`, SHA256
`aaf3da4f65158abc15ca118fc77dcfcd13b38e1877ce62bfa1d820ae38eec422`; DOL
`build-wii-release/src/reVC.dol` **5,452,816 B**, MD5
`12F6C4C37C35FFA2A88E67CE16C5A82C`, SHA256
`7b6dd8fa206ebb8dc7482b3d54c2ab4633a4c0e865413eafea06b930cb3052a5`.
Gate output `revc69-release-gate-fixed.txt`: loadable bytes 5,452,524, raw
loadable SHA256 `c326fcc151dd0297c98e2d12ad83d1be60a37c554f214efc8add612c73be85a8`,
stamp `'Dec 25 2026 08:13:38 UTC'`, git SHA
`adf6544db583f76f266a212a250bb6b4f05d0be4`, normalized loadable SHA256
`c509fe3da1fa4c59679c151d7b358ef97a52e20b67c56b9ada942abf66dc8124`,
`__wrap_` symbols 0, memguard false. (Initial REVC-68 release: ELF 37,512,932 B
MD5 `BA7F1BD8596580D17BE697A965CE626A`, DOL 5,452,432 B MD5
`3A91A0F5704262B76F9CBFFA6770DCBD`, 0 fault markers in its KOTH/toy-race runs.)

**Fix verified on the final release.** Every final Cop Shift run logs clean
first-frame contacts and an on-ground settle: `WII drive geo ... z=15.448
colz=-15.45,... nz=1.00,...` then `z=14.671` and `z=14.642`; no final log has
`-nan` in drive geo or `out (player 1 was moved)`. Runs log `cop shift on`,
`AIRPORT APRON venue at -1524 -1135`, `lobby armed for mode 0`, `case open`,
`case lost (timeout/leash)` cycles, `cop shift off (siren off)`, 200 s autotest
quit, shutdown. The `revc69-copshift-fixcheck` pre-commit build (PID 37600,
75.4 s) had already shown the same on-ground settle.

**Final-release rehearsals** (hidden muted Dolphin, profile
`dolphin-profile-revc27`, fixed release ELF, `revc67-run.ps1`; every run
`killed=False exitCode=0`, 0 fault markers; logs under
`.../dolphin-profile-revc27/Logs/`):

| Mode | Inputs (script / autotest SHA256) | PID, elapsed | Log bytes, lines, SHA256 |
|---|---|---|---|
| King of the Hill (7) | `input-script-koth.txt` `7ea6ace63465b778995cf13e304c1b0e7fb421bbe8b03d4275d911abb05d59a5` / `4 140` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 31904, 45.9 s | `...fixed-koth.log` 1,719,615, 18,564, `e1019a80dfe2cbe97071e60eb1c213412ad9051509ce8b3f055e1c2ce797249f` |
| Toy race (3) | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `4 200` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 46344, 66.9 s | `...fixed-toyrace.log` 1,926,806, 20,903, `806c3e223e591fb80c72a30812fa7b24a611d2028769c3f23f14394767f0c5ea` |
| Dance Off hits (4) | `input-script-dance-off-hits.txt` `b1cc33d024ac99a74e3f1faf22e75bdfe54e03ee62bd95a376e58fd2202fe829` / `4 140` `20ad30b48bef5e8db16bb4de1d8a2d1e9dec869a5caa7d1c4a7fc56cc906b9f2` | 26388, 50.9 s | `...fixed-danceoff.log` 1,183,902, 12,899, `2dbdbba01bbf46e4e1d9a0515e5785e70d13987790dd7837e7ae40c572cc8f35` |
| Smuggling Run (1) 360 s | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `4 360` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 38832, 149 s | `...fixed-smuggling.log` 2,775,381, 30,448, `6780788057d675056a1c4006091074b1db2dcddc6e69a5f565906896bff566df` |
| Smuggling Run (1) 480 s | same / `4 480` `5dd0a20002d860dee42b50948597329450e53474e72efc224a40fe978310e04a` | 49176, 177.6 s | `...fixed-smuggling-480.log` 3,143,264, 34,801, `958eeba308825bbd56ad1f5e0210c261216937dfb7329cbf27b5d29da3c87272` |
| Cops & Robbers (5) | `input-script-cnr-play.txt` `febf15caf1a0676d90144a2db0650a3bd671adda0086678ead97aaaf9be883a1` / `4 100` `6610fac60a45216f0d8c007058cd777458c2e76973888974ba56ff6bb37661f7` | 43080, 40.6 s | `...fixed-cnr-play.log` 1,100,980, 11,892, `2f341e08770cdda733263e0a1e1cf61d6298a7822999b1c117c82f5eb13ffac4` |
| Cop Shift (0), 3 repeats | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `4 200` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 17716 74.7 s; 45956 71.2 s; 48880 67.6 s | `...fixed-copshift1/2/3.log` 2,289,105/2,289,023/2,289,541 B, 24,583/24,583/24,585 lines, `9ae06698211e54e999ebe73cb685e8c454f8c417a3793614e0f443fe81694a77` / `aee868058996a45c6f8c1284c34812a911b542fbb46646548cac1632bc523310` / `e7918f739f2703088f64a8fc8bdf0bdcf71fee7dd658378135e7ef48ac179253` |
| Cop Shift (0), v1-v4 timing variants | `revc69-copshift-takedown-v1..v4.txt` `640a8fb8ba2cdaf2f971c1ffb80621d7b727e8d659d284494fe8d3bfe1fb0713`, `11f875195a4c99bb16c8f923fa570d830d34e552206ff19de38ad001150846b4`, `88987aeda1a6c25845e833f24ca6a36f458a29d34cda07819c6d5186af9cf8c5`, `32d4d2ea7bba823d32a5c6f86ac820087c6de0ba1d26a4091a7de39af7a02e8f` / `4 200` same | 42196 84.8 s; 21044 68.3 s; 50720 69.3 s; 51400 62.9 s | `...fixed-copshift-v1..v4.log` 2,607,926/2,305,129/2,199,849/2,096,225 B, 27,964/24,763/23,647/22,555 lines, `1c3c7a2cd902b80fb2f2e31d212357ede26ffcf408dd78e38573af554f79a12f`, `d455a54675ca718853aece1be86d4ff25344253a133ef804ea165520c2568fa3`, `05ea9f211243dfae3fa1bf686ea26729d9dd5a96cfb6949367c9c9fea2aafe44`, `dfe69915b5ca9ee610b87c28f72484b5cfc6b71965c6021ea87a927ea316f8f1` |

Key outcome
lines: KOTH `king of the hill to player 1, +$1000 (89990 ms held)` and
`the party wall is back`; toy race all four `seated in rc car`, `rc race on`,
`rc race over on time, nobody raced`, all four `left rc car`, `rc race off
(over)`, `the party wall is back` (same `nobody raced` outcome as the pre-fix
`revc69-toyrace.log` baseline); Dance Off `dance-off, 65 hits`, `dance-off to
player 1, +$1130`, `dance-off off (over)`; Smuggling Run `drop 1` and `drop 2`
paid (9 crate pays, money $1200), two police boats sunk, `drop 3` spawned but
neither 360 s nor 480 s reached `drop 3 of 3` or the cache; Cops & Robbers
`case to player 1`, `case delivered by player 1`; Cop Shift on-ground launch
fix as above.

**Cop Shift takedown note.** No final-release chase logged a catch: cases were
lost on timeout/leash (closest `d=2.9` at t=74055 with `suspect=0.28`; at
t=75056 `d=8.6`, `suspect=0.16` while the player was stopped, then the suspect
pulled away to 86.7 m). The catch rule (`kStopRange` 12 m, `kStopSpeed`
5 m/s = 0.10 game speed, `kStopHoldMs` 1200) needs the suspect actually
cornered; older exploratory debug/guard builds caught it only sporadically
(`revc69-copshift-guard3.log`: `case closed (cornered), streak 1, pay +$100,
money $100`, `case p1 caught 1 at t=92320`; `revc69-copshift-dbg.log` at
t=63176). The law/streets slot is covered end to end on the final release by
Cops & Robbers and Smuggling Run; the Cop Shift launch defect itself is fixed.

**Host tests.** Final run (`revc69-tests-output.txt`, command
`C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`)
all 23 exit 0, exact tail `wii_seat_torque_test : exit=0 : seat torque tests:
all passed` ... `count 23 failed 0` (pre-commit run also 23/0 in
`revc69-tests-precommit.txt`).

**SD restore proof.** Originals restored with `revc45-sd.py put` from
`revc67-sd-orig-input-script.bin` / `revc67-sd-orig-autotest.bin`;
`revc58-check-sd.py` verified:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

A final `Get-Process Dolphin` check found no process. Not covered:
hardware-only checks (real Wii frame cost, Wiimote speaker, VRes/remote
reconnection, four physical controllers), a scripted Cop Shift takedown on the
final release, real driving in the toy race (`nobody raced` before and after),
the third Smuggling Run drop/cache payout, and Bloodring derby (toy race was
the derby-or-toy-race rehearsal).

## REVC-70: post-unit sweep of REVC-69 seat-torque fix, Bloodring derby, Smuggling drop 3 and Cop Shift takedown

**Two real defects fixed; all remaining documented gaps covered on the rebuilt
release.** Source fix commit `78418affea10203d5cb9c67054882c4b559ce931` (3 files,
+216/-21): (1) `SeatRcRacer` in `CoopModes.cpp` now clears the toy's move/turn
speed after `WarpPedIntoCar`; the RC toy spawns 2.5 m ahead (inside the 4 m guard),
so `SetDriver` still applied a small seat torque and the REVC-69 toy-race first
frame turned at `turn=0.1311`; the new release's first frame reads `turn=0.0000`.
(2) `CBike::CBike` now initialises its own separate `m_aWheelColPoints[4]` like
`CAutomobile`; it derives from `CVehicle`, not `CAutomobile`, and left the array
uninitialised for the first pre-collision frame. Test gaps fixed: the
`SeatMenuDriver` slice matched the forward declaration (line 925) and pinned the
whole 925-3200 region so a clear-before-warp mutant survived; it is now anchored
on the definition. Added source pins for `Automobile.cpp`/`Bike.cpp` wheel-point
init (REVC-69's doc claimed this pin but the test never opened those files),
`SeatRcRacer` clearing, exact gated call-site blocks, negative-axis boundaries,
diagonal circle-vs-square witnesses, car-NaN and infinities.

**Mutation audit** (`revc70_mutate.py`, `revc70-mut\results.json`,
`revc70-mut.log` 10,540 B SHA256
`d5a4a65d7c14bed283096b45eba433588055f984f7e672a3ba60a27463b76a31`): 74
single-condition mutants - **69 KILLED, 5 EQUIVALENT (proved), 0 survivors**.
Header `SeatTorqueOffset`: 29 mutants, 24 killed, 5 equivalent (all NaN-guard
rewrites; any NaN operand already makes `dx*dx+dy*dy <= limit` false, so the
early-false guard is unobservable in IEEE arithmetic). Call sites: 45 mutants,
45 killed. Call-site review: all three `CVehicle::SetDriver`/`AddPassenger`
lever-arm call sites remain guarded with bounded offsets; bikes use lever-free
`GetUp()/GetForward()`; `CTrain::AddPassenger` applies no torque; no clone path
for either wheel array; `SeatMenuDriver`/`MenuSeatPassenger` clear after seating.

**Rebuilt release** from clean committed tree `78418aff` (`revc70-build-final.log`,
`REVC_WII_MEMSET_GUARD=OFF`, `WII_GAME_BOOT=ON`): ELF 37,516,480 B, MD5
`BEE9B044FFE311C4765163331398829D`, SHA256
`a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e`; DOL
5,452,880 B, MD5 `30FEA44335B64D1960B8C84B5C9267F9`, SHA256
`dc2861188bfbbc8979ccac0796229f5ff9b16525165172d0cb5465bf129aaa6b`. Gate
(`revc70-release-gate-final.txt`): loadable bytes 5,452,608, raw loadable SHA256
`f2c0debc3d71a3c5882364afaefbe0b1009594cda6c149b09838c9f22ff2a299`, stamp
`'Dec 25 2026 08:51:32 UTC'`, git SHA `78418affea10203d5cb9c67054882c4b559ce931`,
normalized loadable SHA256
`1d0465722cd99cac81e5fa70b7e3b0c6cd22226d99587b017de4b4d5b250f50a`, `__wrap_`
symbols 0, memguard false. Host tests: 23 exit 0, `count 23 failed 0`
(`revc70-tests-output.txt`).

**Dolphin rehearsals on the new final release** (hidden muted, profile
`dolphin-profile-revc27`, 0 fault markers each, every run `killed=False
exitCode=0`, logs under `.../dolphin-profile-revc27/Logs/`):

| Mode | Inputs (SHA256) | PID, elapsed | Log bytes, lines, SHA256 |
|---|---|---|---|
| Toy race (3) | `input-script-rc-race.txt` `82dc9ac1...548e27` / `4 200` `3659e0a6...069918e` | 34148, 73.4 s | `...revc70-fixed-toyrace.log` 1,933,631, 20,973, `e84e5999b21aa3c8baaef17132488d4eebceb25a55c1c86bcbd90d781ae5b70f` |
| Cop Shift (0) | `input-script-cop-shift-takedown.txt` `ac8e559b...533d52f` / `4 200` same | 21908, 84.8 s | `...revc70-fixed-copshift.log` 2,620,864, 28,132, `1f2e0fe023ac78e3f0879c3a5bdef7881e916d50c126fcfad351a4f4ea05fff8` |
| Bloodring derby (2) | `revc70-derby-menu.txt` `d98464cc...b715439` (1088 B) / `4 360` `2d3bd875...212d4f1` | 25136, 118.2 s | `...revc70-derby-menu-360.log` 2,528,927, 27,688, `0fc8db1d525c12daab885a4eac0b9e6bc34cb7dccea4395ac04c68527d60edda` |
| Smuggling Run (1), 900 s | `input-script-smuggling-run-sail.txt` `c5c92572...0c2fdb` / `4 900` `9b7fdb88...8e17e1` | 31944, 295.6 s | `...revc70-smuggling-900.log` 4,708,478, 53,171, `e97670b90b7943ad39fba367766df54a26d56e42dadf1cac26d7cd01c869cd21` |

A 120 s derby probe (PID 11684, 44.6 s, `...revc70-derby-menu.log` 1,636,578 B,
17,547 lines, SHA256 `1c350cd056906517571795a1616874e200f0ac5a84e70214bc1ddc90da75c391`,
reached `derby round 1`, 0 faults) preceded the full 360 s run.

**Key outcomes.** Toy race: first frame
`WII drive geo: base=0.175 z=7.872 colz=-7.87,-7.87,-7.87,-7.87 nz=1.00,...`,
`WII drive after: speed=0.0068 ... turn=0.0000` (REVC-69 was `turn=0.1311`), four
seated, `rc race on`, `rc race over on time, nobody raced`, four left, `rc race
off (over)`, party wall back. Cop Shift: clean on-ground spawn (`base=0.870
z=15.448 ... z=14.675`, no `-nan`, no `player 1 was moved`) and **a scripted
takedown was reached**: `WII seek: case p1 d=8.9 ahead=-7.8 suspect=0.01 ...
at t=95660` (0.5 m/s under the 5 m/s cut, 8.9 m inside 12 m),
`WII seek: case p1 caught 1 at t=96478`, `WII coop: case closed (cornered),
streak 1, pay +$100, money $100`, later `cop shift off (siren off)`, party wall
back. Bloodring derby: `menu minigame 2 armed`, `AIRPORT APRON venue at -1524
-1135`, `lobby armed for mode 2`, `derby on`, arena before clear cars=14 peds=18
with `arena cleared cars=0 peds=0`, rounds 1/2/3, `derby, nobody won a round`,
`derby off (over)`, `arena at mode end cars=8 peds=4`, `arena refilled cars=8
peds=4` (no driving input, all four parked, match ran to its 300 s cap).
Smuggling Run 900 s: drops 1 and 2 paid 4 crates each, two police boats sunk
(+$100 each), drop 3 four crates paid, **`smuggling cache +$300, money $1700`**,
**`smuggling run off (delivered)`** - this covers the REVC-69 third drop/cache
gap.

**SD restored/verified:** `revc45-sd.py put` from `revc67-sd-orig-*`; check output
`autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`,
`input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`.
No Dolphin process left running. Full mutation table and evidence in
`docs/REVC-70-SWEEP.md`. Not covered: hardware-only checks; `CBike` wheel-point
init is host-pinned but no scripted bike route exists to rehearse it in Dolphin;
toy race/derby had no driving input (lifecycle only); Cop Shift takedown timing
remains traffic-dependent.

## REVC-71: revalidation of REVC-68/69 rehearsals on the REVC-70 release ELF

**No defect found; docs-only; release identity unchanged.** Re-verified
`build-wii-release/src/reVC.elf` **37,516,480 B** MD5
`BEE9B044FFE311C4765163331398829D` SHA256
`a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e`; DOL
**5,452,880 B** MD5 `30FEA44335B64D1960B8C84B5C9267F9` SHA256
`dc2861188bfbbc8979ccac0796229f5ff9b16525165172d0cb5465bf129aaa6b`; gate
`revc71-release-gate.txt` identical to REVC-70 (stamp
`'Dec 25 2026 08:51:32 UTC'`, git SHA
`78418affea10203d5cb9c67054882c4b559ce931`, normalized loadable SHA256
`1d0465722cd99cac81e5fa70b7e3b0c6cd22226d99587b017de4b4d5b250f50a`). Host tests:
23 exit 0, `count 23 failed 0` (`revc71-tests-output.txt`, 2,650 B SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`). Every cited
hidden-muted Dolphin run on profile `dolphin-profile-revc27`, SD
`F:/opencode_tmp/reVC-sd-39.img`: `killed=False exitCode=0`, 0 fault markers.

| Rehearsal | Inputs (SHA256) | PID / elapsed | Log bytes, lines, SHA256 |
|---|---|---|---|
| HD replay + co-op quicksave/load | `revc64-input-script.txt` `b23831e3...8c4664d` / `4 150` `d140d842...e8df414c` | 26504, 76.4 s | `...revc71-revc64-hd-quicksave.log` 1,480,123, 16,112, `0f980d83...32f912` |
| Pay'n'Spray partner respray | `revc61-garage-passenger.txt` `b8c2ac16...8752e1c6` / `4 120` `e1535c1a...9d81992ac` | 50752, 55.1 s | `...revc71-revc65-garage-passenger.log` 1,366,456, 14,673, `15ea30b0...44f28b0d` |
| Hideout index 4 boundary/full | `revc67-input-script.txt` `aac6d169...77fb67fd` / `4 120` same | 5400, 59.6 s | `...revc71-revc67-hideout-index4.log` 1,201,455, 13,046, `0cce6613...01373fd` |
| Wider garage 0 (type 17) | `revc68-wider-idx0.txt` `629495cd...2c8948f8` / `4 060` `e2111cc5...062e64e8` | 22840, 34.7 s | `...revc71-wider-idx0.log` 1,119,094, 11,915, `42d73253...8f71c9b0` |
| Wider garage 3 (type 18) | `revc68-wider-idx3.txt` `a3a1ab50...942587a3cb` / same | 29536, 39.4 s | `...revc71-wider-idx3.log` 1,030,511, 10,986, `16e6c90b...180b872` |
| Wider garage 6 (type 25) | `revc68-wider-idx6.txt` `afe61475...b47719ac` / same | 43276, 36.9 s | `...revc71-wider-idx6.log` 1,102,017, 11,741, `dfd60a18...45eccab15` |
| Driven Toy Race (mode 3) | reconstructed `revc71-rc-drive.txt` `f0926101...d1a0fb3c` / `4 200` `3659e0a6...069918e` | 34164, 66.3 s | `...revc71-toyrace-driven.log` 1,884,042, 20,461, `31c3c8fe...685234a3` |
| Cop Shift run 1 | `input-script-cop-shift-takedown.txt` `ac8e559b...533d52f` / `4 200` same | 43308, 71.9 s | `...revc71-copshift.log` 2,220,152, 23,949, `1c139100...0e15077fe` |
| Cop Shift run 2 | same | 46292, 58.4 s | `...revc71-copshift2.log` 2,134,066, 22,976, `cfb70e2d...5b3a779a16b` |

The existing rehearsal scripts/autotests were reused unchanged from
Temp/opencode (hashes match REVC-68); only the driven toy race was
reconstructed: the committed `input-script-rc-race.txt` menu route plus 23
`seek` steps for player 3 targeting the STADIUM CAR PARK gates (radius 16 m:
(-1120,1246), (-1104,1230), (-1120,1214), (-1136,1230)) and integer midpoints
for three laps.

**Outcomes.** HD/quicksave repeats REVC-64/68: replay save 800,008 B, load all
8 slots, `started mode=1 party_peds=4 partner_peds=3`, `ended frames=474`;
quicksave `GenericSave OK totalSize=201728`, load valid, partners rejoin.
Garage repeats REVC-65/68: `respray on player 2's car`, `respray froze player
2's controls`, `garage released controls`. Hideout index 4 and wider garages
0/3/6 repeat exact boundary/full semantics: exact 2.8 m foot (`strict=0`) and
exact 10.0 m car (`distSq=100`, `strict=0`) stay closed; 2.79 m and 9.9 m open
(`state=3`); index 3 foot corner is exact equality
`distSq=7.83999968 == footRadiusSq`; 4 stored cars give `full branch/message
GA_21 ... nearDoor=1` and repeat every ~18 s. Driven Toy Race: **23/23 seek
arrivals**, `rc race on`, **`rc race to player 3, +$1000`**, four left, `rc
race off (over)`, `the party wall is back`; no `nobody raced`, no `rc race over
on time`, 0 faults. Cop Shift run 1 had clean spawn (`z=15.448` -> `14.671`, no
`-nan`, no `player 1 was moved`), `case open`/`lost (timeout)`/`open`, then
`session off: player 1 down`/`cop shift off (session)` and wall back, no
takedown. Cop Shift run 2 had the same clean spawn and **reproduced the
takedown**: `WII seek: case p1 ... suspect=0.07 speed=0.01 at t=89704`,
`WII coop: case closed (cornered), streak 1, pay +$100, money $100`,
`WII seek: case p1 caught 1 at t=90472`, then `case open`/`lost (leash)`/
`open`, `cop shift off (siren off)`, wall back.

**`CBike` remains blocked.** No Wii debug/cheat/script path spawns or seats a
bike: `DEBUGMENU` is undefined under `NINTENDO_WII` (`src/core/config.h:302-307`)
so the `Spawn PCJ 600/Faggio/Freeway` debug commands in `re3.cpp:1071-1073` are
compiled out; `hcar` hardcodes `MI_CHEETAH`/`new CAutomobile` (`WiiPad.cpp:3456`);
the Wii cheat vehicle rows (`MenuScreensCustom.cpp:560-569`) expose only
Rhino/Bloodra/Romero/Lovefist/Trash/Bloodrb/Sabretur/Caddy/Hotrina/Hotrinb; no
script step creates a `CBike`. `CBike::CBike` wheel-point init is fixed and
host-pinned (`wii_seat_torque_test`) but not rehearsed in Dolphin.

**SD restored/verified:** `revc45-sd.py put` from `revc67-sd-orig-*`; check
output `autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`,
`input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`.
No Dolphin process remained after the runs. Full logs, line numbers and
outcome lines in `docs/REVC-71-REVALIDATION.md`.

## REVC-72: `CBike` wheel-contact diagnostic and wider free-roam garages

**No game defect found; release unchanged; docs/evidence only.** The release
ELF/DOL still match REVC-70/71 (`build-wii-release/src/reVC.elf` **37,516,480 B**
MD5 `BEE9B044FFE311C4765163331398829D` SHA256
`a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e`; DOL
**5,452,880 B** MD5 `30FEA44335B64D1960B8C84B5C9267F9` SHA256
`dc2861188bfbbc8979ccac0796229f5ff9b16525165172d0cb5465bf129aaa6b`;
`revc72-release-gate.txt` byte-identical to REVC-71, stamp
`'Dec 25 2026 08:51:32 UTC'`, git SHA
`78418affea10203d5cb9c67054882c4b559ce931`, normalized loadable SHA256
`1d0465722cd99cac81e5fa70b7e3b0c6cd22226d99587b017de4b4d5b250f50a`).
Host tests: 23 exit 0, `count 23 failed 0` (`revc72-tests-output.txt`, 2,650 B
SHA256 `2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`).

**`CBike` diagnostic (temp-only, not committed).** A local-only diagnostic ELF
was built out-of-tree from `git archive HEAD` (`aa5c402f`) in
`C:/Users/sherv/AppData/Local/Temp/opencode/revc72-diag-src/` /
`revc72-diag-build/` (ELF 37,545,860 B SHA256
`81c0ddf21efbebd2191bc7488ede7b6454d04601f540117d40c52ccad9653bc2`). Two local
edits only: `WiiPad.cpp` adds `SCRIPT_BIKE` / `bike <ms> <player> <x> <y>`
spawning `new CBike(MI_PCJ600, MISSION_VEHICLE)` and seating via
`WarpPedIntoCar`; `Bike.cpp` logs once per second in `CBike::ProcessControl`
while ridden (`WII drive geo: bike=1 ...` and `WII drive after: bike=1 ...`:
model/base/z, four wheel collision-point z offsets `colz`, normals `nz`,
suspension ratios, spring/line length and body `up`; then speed, forward/
friction/turn, status, `wheels`, wheel contact timers, gas/brake/steer/lean).
Final run `revc72-cbike-diag7`: script `revc72-cbike-diag.txt` 1,088 B SHA256
`caf203ba4fc3802307fa2bb7da51e715339f6caf6d93c5e9f19a7ec496d7b783`, autotest
`revc68-autotest60.txt` `4 060` SHA256
`e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8`; runner
`pid=26356`, `killed=False exitCode=0 elapsed=152.5s`; log
`dolphin-revc56-revc72-cbike-diag7.log` 1,303,232 B, 13,076 lines, SHA256
`eb9ebed2fa6d04e947b33c096dd8dd71567a054ca2ffdff92c280e5a5a819e23`; 0 fault
markers, 0 `-nan`.

Evidence: spawn `bike model=191 pos=-1524.000000,-1135.000000,14.683401
seated=1 inVeh=1`; next sampled frame settled `z=14.338 colz=-0.51,... nz=1.00
ratio=0.45,0.48,0.60,0.63 up=-0.00,-0.03,1.00` with `wheels=4 timers=4.0,...`;
under gas/turn `up=0.03,0.02,1.00`, `speed=0.6033`, `steer=-0.61`, `wheels=4`;
peak `speed=0.8648`, `up=0.01,0.03,1.00`; braking
`up=-0.04,-0.15,0.99`, one wheel timer lifted (`wheels=3 timers=4.0,4.0,3.2,0.0`)
then returned to `wheels=4` at rest; body z stayed 14.37-14.40 with all finite
values. Player 2 rejoined as a passenger (`riding along`) normally. No wheel
contact/suspension defect was exposed.

**Four more free-roam garage indices on the release ELF.** Using `gset`/`glog`/
`hcar` and the REVC-68 boundary/full flow, indices 1 (original type 5 ->
hideout 24/slot 3), 5 (type 1 -> 26/slot 5), 8 (type 19 -> 27/slot 6) and 9
(type 4 -> 28/slot 7) were exercised in fresh 60 s autotest sessions. All four:
`killed=False exitCode=0`, 0 fault markers, `Shutdown complete`.

| Run | Script SHA256 (1,088 B) | PID / elapsed | Log bytes, lines, SHA256 |
|---|---|---|---|
| `revc72-wider-idx1` | `5ebb87b7e2ef7eda23373358afa69a48e4b53c432f8e9903ed88046b1c132062` | 24608, 104 s | `dolphin-revc56-revc72-wider-idx1.log` 1,167,397, 11,996, `02e9f35cf1c26151d7824185dca78cbbe3ee0205bc5a56f0766c8dfd252d4887` |
| `revc72-wider-idx5` | `178d269619385c1b403a7970a0550a800ce82dcea9b36fccb61891ed87e6ed41` | 34892, 131.3 s | `dolphin-revc56-revc72-wider-idx5.log` 1,192,647, 12,263, `327f2934d8466c18e1c65ce12471b21cb0fbbbc821fa0f5b6755d0a9da0b9294` |
| `revc72-wider-idx8` | `2f5e1b499381feeaf03c9cd61171d4b2b4274327759035ef8653920d10d53fd5` | 30996, 104.7 s | `dolphin-revc56-revc72-wider-idx8.log` 1,053,564, 10,736, `b472854c4e1a068f17417f4e614e7d100479ce45298f7b558313eab3b77f828b` |
| `revc72-wider-idx9` | `51acc1e2240c3163d7002f96d15e444875d2154f5f248812e698b5fc24d14981` | 14504, 80.7 s | `dolphin-revc56-revc72-wider-idx9.log` 1,049,510, 10,711, `d47cdc0f2db2bd24f5168df852904f213216f847adeceb192c7694a6794c4488` |

Each: outside foot `distSq=7.84027/7.84044 > 7.83999968` (`strict=0`) at two
samples; inside foot `distSq=7.78398/7.78432/7.78415` (`strict=1 onFootDoor=1`)
opened `state=3`; car exact `distSq=100` (`strict=0`) stayed shut; car at
`distSq~98.01` (`strict=1`) opened `open foot=0 car=1`; 4 stored cars produced
`full branch stored=4 max=4 door=1 nearDoor=1` and `full message GA_21 ...`,
with stored car at `distSq=1` near the door and message repeat ~18 s later
(t=39440 / 39523 / 40019 / 40005). Covered indices are now 0, 1, 3, 4, 5, 6, 8,
9 and hideout types 16, 17, 18, 24, 25, 26, 27, 28.

**`CHANGE_GARAGE_TYPE` blocker.** Property-purchase conversion remains
untested. Autotest forces `ScriptToLoad=1` (`wii_game.cpp:1280`), loading
`data/freeroam_miami.scm` rather than `data/main.scm` (`Script.cpp:737-739`).
The worktree/release `gamefiles/data/` has only compiled `freeroam_miami.scm`
(38,197 B SHA256
`3bf53e996439584372d5c3d455466865bf146366349d63d0ea3f8dcb496f2e58`), whose
REVC-66 decode has 21 `SET_GARAGE` and zero `CHANGE_GARAGE_TYPE` instructions;
no `main.scm` exists in the worktree/SD app folder. `CGarages::ChangeGarageType`
is called only by `COMMAND_CHANGE_GARAGE_TYPE` (`Script3.cpp:2136-2139`; the
with-car-model case is commented out in `Script4.cpp:1550-1556`), and no
input-script step invokes script opcodes or loads `main.scm`. `gset`
(`ApplyGarageSet`, `WiiPad.cpp:3354`) writes garage fields/stored cars
directly, not through `ChangeGarageType`. An offline REVC-66 analysis copy
`revc66-main.scm` lives only under Temp/opencode, not in release data or the
SD stage, and the property-purchase story flow is not reachable in autotest.

**SD restored/verified:** `revc45-sd.py put` from `revc67-sd-orig-*`; check
output `autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`,
`input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`.
No Dolphin process remained. Not covered: hardware-only checks; property
purchase/`CHANGE_GARAGE_TYPE`; free-roam indices 2, 7, 10-20; `CBike` only via
the temp diagnostic harness on PCJ600 at the airport apron (other bike models,
ramps/stairs/off-road, and the release's unreachable normal bike spawn remain
untested). Full details in `docs/REVC-72-CBIKE-GARAGES.md`.

## REVC-73: remaining free-roam garages and broader `CBike` model/terrain diagnostics

**No game defect found; release unchanged; docs/evidence only.** HEAD before
this docs commit is `0f3a8945eb587008e7dae59bc6a1447276660170`. The release
ELF/DOL still match REVC-70/71/72: `build-wii-release/src/reVC.elf`
**37,516,480 B** MD5 `BEE9B044FFE311C4765163331398829D` SHA256
`a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e`; DOL
**5,452,880 B** MD5 `30FEA44335B64D1960B8C84B5C9267F9` SHA256
`dc2861188bfbbc8979ccac0796229f5ff9b16525165172d0cb5465bf129aaa6b`;
`revc73-release-gate.txt` SHA256
`97ab46c11a8f2900fdda64023de811c22581529f79c891190737acc051a5cb19`,
byte-identical to `revc72-release-gate.txt` (stamp
`'Dec 25 2026 08:51:32 UTC'`, git SHA
`78418affea10203d5cb9c67054882c4b559ce931`, normalized loadable SHA256
`1d0465722cd99cac81e5fa70b7e3b0c6cd22226d99587b017de4b4d5b250f50a`).
Host tests re-run: `revc73-tests-output.txt` 2,650 B SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f` (identical
to REVC-72), 23 tests exit 0, `count 23 failed 0`.

**`CBike` diagnostic (temp-only, not committed).** The out-of-tree diagnostic
source `revc72-diag-src/` / build `revc72-diag-build/` was extended from HEAD
`0f3a8945`; diagnostic ELF **37,546,856 B** SHA256
`247e7223a642968095d296ac1c2e8ca09b237396b8bb23de19b4b4f4771039ec`.
Local edits only: 2 files, 143 insertions, 2 deletions (`WiiPad.cpp` +95/-2
adds optional `[model] [yaw]` to `bike` and supports `MI_PCJ600`/`MI_FAGGIO`/
`MI_FREEWAY`/`MI_SANCHEZ`/`MI_PIZZABOY`; `Bike.cpp` +48/-0 extends the
once-per-second trace to all four wheel collision points `colx/coly/colz`,
normals `nx/ny/nz`, `prev`, spring/line lengths, `up` and surface IDs).
`prev` is the computed per-frame suspension ratio (`ratio` is reset to 1.000
by `Bike.cpp:1203-1204` before the trace); when a wheel timer is 0 its
collision point keeps the last contact world point, so relative offsets grow
during the brief lift and re-track on contact. Each run used the 60 s autotest
(`4 060`, SHA256
`e2111cc5e754f1ccd2097804310d8e7196dedbbc9733692e26fbcf9c062e64e8`), hidden
muted profile `dolphin-profile-revc27`, SD `F:/opencode_tmp/reVC-sd-39.img`.

| Run | Model (ID) | Script SHA256 (1,088 B) | PID / elapsed | Log bytes / lines / SHA256 | Samples; peak speed |
|---|---|---|---|---|---:|---:|
| `revc73-cbike-pcj600-apron` | PCJ600 (191) | `c397a48202e0844353921a7929f9cf327db7fbe26effc6894484931161682b1a` | 31876 / 64.6 s | 1,228,108 / 12,915 / `11643a906e9cce065e456eb505196e4e358c0e98fc94ae9e34f72683e2437d07` | 44; 0.7573 |
| `revc73-cbike-faggio-apron` | Faggio (192) | `38ddec288cacc13caa5045130680c2169e3a586713fa643c3a73061779b39ff1` | 16208 / 76 s | 1,220,220 / 12,828 / `92e387e9fa319d0cf40fd51686dd9edce63c456fa26ad53b9fa067b7e522989f` | 44; 0.5207 |
| `revc73-cbike-freeway-apron` | Freeway (193) | `183e76897b86d93a0328c137a6824bd665e139addc34344da99cbdd2a26bf868` | 42420 / 74.1 s | 1,227,419 / 12,901 / `5be02191ac490a7eab2d1e45cd3b1cce89241da43f4a2cb211303c2f62fe9bd7` | 44; 0.6605 |
| `revc73-cbike-sanchez-apron` | Sanchez (198) | `838f982ee4138a87a7494e9e909f9ca439b351d2d883c56c6403dc1c94c0ebdf` | 8596 / 75.5 s | 1,233,720 / 12,972 / `9c872940325edf3e6a498d902c0d76e52495643d18b5b2cfad48679c9dc852f4` | 44; 0.7327 |
| `revc73-cbike-pizzaboy-apron` | Pizzaboy (178) | `4cb4f889117911f8d1abb93fa0c61d4ea70cf5cef396e9c4764f9d2cec8ddab3` | 39000 / 72.6 s | 1,218,587 / 12,808 / `0d5bc88617a7f2b39f06b63a74bcd823b2d09c640d311d1d7c82a0bba768fe95` | 44; 0.5207 |
| `revc73-cbike-sanchez-sand` | Sanchez (198) | `6a343936e830cba63ae24a7411277b98c5fb8c78275df81c0d68de102dcc0861` | 39920 / 41.6 s | 1,044,702 / 10,974 / `ef75fde163f0ee13335ecd073fd55811d75163860ed41a075a4a7740ff8b17f8` | 44; 0.4048 |

All six runner outputs `killed=False exitCode=0`; all logs 0 fault markers
(`Invalid read/write`, `VK_ERROR_DEVICE_LOST`, `PANIC`, `CoreTiming.*assert`,
`-nan`), 0 bad drive lines, 0 zero normals, `Shutdown complete`. Apron runs
start at `-1524,-1135` yaw `PI`, gas 4.5 s then brake 4 s, and each produced
44 one-second samples spanning 43.0 s: after the initial pre-settle sample
(`wheels=0`), normals stayed `nz=1.000`, body `z` stayed within 14.336-14.791
with `up.z` 0.989-1.000, surfaces were 0/1/2, and the `prev` spring ratio
ranged 0.114-1.000 (PCJ600 0.246-1.000; Faggio 0.417-1.000; Freeway
0.114-1.000; Sanchez 0.278-1.000; Pizzaboy 0.416-1.000). PCJ600/Faggio/
Sanchez/Pizzaboy showed a transient 3-wheel sample while braking (wheel timer
0) and returned to `wheels=4 timers=4.0,...`; Freeway kept four wheels (min
timer 3.2). Faggio and Pizzaboy produced identical observed geometry/speed
(base 0.670, spring 0.310, line 0.640, speed 0.5207), consistent with their
shared scooter size/handling. Sanchez on beach sand (`480,-1560` yaw 0, gas
3.5 s then brake 4 s) stayed on `surf=18` (SAND), body `z` 8.863-12.215,
`prev` 0.351-1.000, `up.z` down to 0.975, normals `0.985-1.000`, `wheels=4
timers=4.0` throughout after settle, final rest at t=54075. No wheel-contact,
suspension or normals defect was exposed. Exploratory runs that drove off the
apron edge or into the sea/void were placement issues and were discarded.

**Remaining 13 free-roam garage indices on the release ELF.** Indices 2, 7
and 10-20 (13 of 21) were exercised in fresh 60 s autotest sessions with the
debug `gset`/`glog`/`hcar` flow; all 13 passed and all 21 indices 0-20 / all
12 hideout types 16-18, 24-32 are now covered. Scripts are 1,088 B; every
runner output `killed=False exitCode=0`; every log has 0 fault markers,
`WII autotest: 60 s played, quitting` and `Shutdown complete`.

| Run | Orig -> tested hideout (slot) | Script SHA256 | PID / elapsed | Log bytes / lines / SHA256 |
|---|---|---|---|---:|---|
| `revc73-wider-idx2` | 5 -> 29 NINE (slot 8) | `1a9af91d30dabe4dea32c107d44ae513a864613017932d19b7c0b0fdfc01c5dd` | 35580 / 79.7 s | 1,146,237 / 12,189 / `d8ed575b5147eed0aff5a81ed704111664e3092390d4d1aab9036a9ba1067817` |
| `revc73-wider-idx7` | 1 -> 30 TEN (slot 9) | `e65c25e4b364d58d6c79645fd5f1abb9950865f279e88a988d16d0d7c848a939` | 40936 / 136.6 s | 1,177,778 / 12,451 / `841eeb8680fd5b95347a3d1ab23faf23f5571d46b542454186414b5648f07510` |
| `revc73-wider-idx10` | 1 -> 31 ELEVEN (slot 10) | `8666f8e682aded056a69f659ea3648fb7d09a9cf47d03e6bbbb0c04d03525457` | 23444 / 59.6 s | 1,068,245 / 11,380 / `2a49c66877a2df366d468d4e988aa0cf15118286688887b2e813631dc0ecde72` |
| `revc73-wider-idx11` | 1 -> 32 TWELVE (slot 11) | `550747f91e31487dac7866cdb6e07c1f8c37747013ef125940bd7371d23aaf45` | 29200 / 39.1 s | 1,038,956 / 11,078 / `492939137d226911563a915903e31bcfb730f1e33b3ed970ff56f2d057b9aca9` |
| `revc73-wider-idx12` | 1 -> 16 ONE (slot 0) | `74990706ed047ac2a91740844ab3cda824dc83518babc0f61adfa5dc2e04a193` | 34444 / 43.8 s | 1,052,417 / 11,207 / `af6399d8e2da2d530ca059a3ce03d9c3501e4b910aba03325cadad71b509695e` |
| `revc73-wider-idx13` | 1 -> 17 TWO (slot 1) | `fde8671bc5ac924ad7ac8b428ad4e9ee5c9856c4948ad17aa73a2dadcaf01764` | 8536 / 30.2 s | 1,060,567 / 11,301 / `369f2f8ffd86a2e9871a5695b4d8bcd87efedff3a843cbdb985122f2a9bbda4d` |
| `revc73-wider-idx14` | 1 -> 18 THREE (slot 2) | `6908e9f05aa8ae086ccf2e4f21bbf72f203ea0c2f9c8b0ec64fef092f23d4ef7` | 41636 / 86 s | 1,075,402 / 11,448 / `9c253be72696baba5114726a252f4fd88aff4f3cffbb816cf6a64c6094cd8b28` |
| `revc73-wider-idx15` | 1 -> 24 FOUR (slot 3) | `d2ea5a857863bf475c605dc2aebd1be5279376ee0a536542ad9446a7024edcce` | 26908 / 47.2 s | 1,050,961 / 11,202 / `d71a139a701574637a34d9830028729108c043c30001d3495e56c8940a6cc5f2` |
| `revc73-wider-idx16` | 1 -> 25 FIVE (slot 4) | `c37b4c7c0fedf268fd7d98b53b6f2cc2341b974e6a29f7c54430005547d645cf` | 26860 / 41.6 s | 1,172,768 / 12,421 / `f0cb5ced1273f8079f45ca30fa47743eb721d33eff15c1ee0f68bd4861c8bc44` |
| `revc73-wider-idx17` | 1 -> 26 SIX (slot 5) | `12bdc5f06173bc091483c02971fbe41c39a7bc5f841317283e12be1fbd349bbd` | 34568 / 60.4 s | 1,172,063 / 12,477 / `3f0b6a588dd3468c5999b70c51a830cfc8c4f94f5544ec8f50e0a8040b87a29d` |
| `revc73-wider-idx18` | 1 -> 27 SEVEN (slot 6) | `961c20ec3cd4d7e0cfd7da5f3b38e3b3295d30de86bdc9927c0e63fac718bf01` | 31256 / 38.7 s | 1,141,197 / 12,148 / `8cd5a5abef955512cc0bba64089c3f67809b63b07c1edbc5f273898fae4ce7de` |
| `revc73-wider-idx19` | 1 -> 28 EIGHT (slot 7) | `a152c1fc3a27ee5db7f7e5f3b225e5e4768848b756ef596fe068b74aa8cfc1e0` | 4616 / 38.1 s | 1,173,520 / 12,498 / `bb25e300d8c926dccc4ce254544a7732fbea3466840a342e737deb940c759088` |
| `revc73-wider-idx20` | 1 -> 29 NINE (slot 8) | `f07b2f5494585cbc488ec8c1224ee86f602cd7368442b32415c97920381f7036` | 28788 / 68.5 s | 1,046,410 / 11,120 / `0d8664e30351d1adb3cf74c00b739b64503a4a90f8707c7921ee1404554c2ad0` |

All 13 follow the same observed pattern: two foot-outside samples
`distSq=7.84027/7.84010 strict=0 onFootDoor=0`; foot-inside
`distSq=7.78398/7.78415/7.78432 strict=1 onFootDoor=1` and
`WII hideout: garage type=<type> open foot=1 car=0 stored=0 max=4 state=3`;
car exact `distSq=100 strict=0` twice; car-inside
`distSq=98.0104828/98.0098801 strict=1` and `open foot=0 car=1 stored=0
max=4 state=3`; 4 stored cars produce `full branch stored=4 max=4 door=1
nearDoor=1` and `full message GA_21 ...`; the spawned `MI_CHEETAH` sits at
`distSq=1` near the door and `GA_21` repeats 17.9-18.0 s later. Index 14's
second stored-car sample settled to `pos=24.809467,-1482.388184
distSq=0.991716444` (ordinary 2.3 cm car settling, still `nearDoor=1`;
repeat `GA_21` at t=39513). Indices 10-13 and 18 used probe-chosen grounded
park points (10 east, 11 south, 12 east, 13 east, 18 south) after the
original 20 m park points let player 1 be moved/co-op rejoin fail; the final
runs all show player 2 at the expected points and player 1/others parked.
Exact bounds, doors and per-index timings are tabulated in
`docs/REVC-73-GARAGES-TERRAIN.md`.

**SD restored/verified:** PyFatFS `writebytes` to uppercase
`/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` from
`revc67-sd-orig-*`; read-only check output `input-script.txt 1088
37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
`autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
No Dolphin process remained on `dolphin-profile-revc27`. Not covered:
hardware-only checks; property purchase/`CHANGE_GARAGE_TYPE`/`main.scm`
(unchanged from REVC-72); natural story ownership of the 21 garage indices;
and `CBike` outside the temp diagnostic harness under the 60 s autotest
(stairs, stunt ramps/jump landings, curb/water entry, longer soaks and the
release's unreachable normal bike spawn remain untested). Full details in
`docs/REVC-73-GARAGES-TERRAIN.md`.

## REVC-74: `CBike` curb, stairs and stunt-ramp terrain diagnostics, plus 150 s apron soak

**No game defect found; release unchanged; docs/evidence only.** HEAD before
this docs commit is `2776eccc8e443c1c9accbb39b42018fa46fb7c8e`. The release
ELF/DOL still match REVC-70/71/72/73: `build-wii-release/src/reVC.elf`
**37,516,480 B** MD5 `BEE9B044FFE311C4765163331398829D` SHA256
`a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e`; DOL
**5,452,880 B** MD5 `30FEA44335B64D1960B8C84B5C9267F9` SHA256
`dc2861188bfbbc8979ccac0796229f5ff9b16525165172d0cb5465bf129aaa6b`;
`revc74-release-gate.txt` (1,021 B) SHA256
`97ab46c11a8f2900fdda64023de811c22581529f79c891190737acc051a5cb19`,
byte-identical to `revc73-release-gate.txt`/`revc72-release-gate.txt` (stamp
`'Dec 25 2026 08:51:32 UTC'`, git SHA
`78418affea10203d5cb9c67054882c4b559ce931`, normalized loadable SHA256
`1d0465722cd99cac81e5fa70b7e3b0c6cd22226d99587b017de4b4d5b250f50a`).
Host tests re-run: `revc74-tests-output.txt` 2,650 B SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f` (identical
to REVC-72/73), 23 tests exit 0, `count 23 failed 0`.

**`CBike` diagnostic (temp-only, not committed).** The out-of-tree diagnostic
harness was reused unchanged from REVC-73: source `revc72-diag-src/`, build
`revc72-diag-build/`, diagnostic ELF **37,546,856 B** SHA256
`247e7223a642968095d296ac1c2e8ca09b237396b8bb23de19b4b4f4771039ec`; it is
not the release ELF and was never copied into the worktree or SD. Three new
terrain runs (all `PCJ600` model 191) and a 150 s soak used the hidden/muted
profile `dolphin-profile-revc27`, SD `F:/opencode_tmp/reVC-sd-39.img`, fresh
hidden PIDs and a 60 s / 150 s autotest. All four runner outputs are
`killed=False exitCode=0`; every log has 0 `Invalid read/write`,
`VK_ERROR_DEVICE_LOST`, `PANIC`, `CoreTiming.*assert`, `-nan`, 0 bad drive
lines, 0 zero-length normals, and `Shutdown complete`.

| Run | Scenario | Script SHA256 (1,088 B) | PID / elapsed | Runner output | Log bytes / lines / SHA256 | Samples; peak speed |
|---|---|---|---|---:|---|---:|---:|
| `revc74-cbike-kerb5` | city curb drop | `3eec1cdd7425a7785f1b853765b76f893e0110e4d1045d03793ececa700b2bc3` | 3380 / 43.9 s | `revc74-run-cbike-kerb5.txt` | 1,112,251 / 11,701 / `de8dbcebefc3c614f4fd36ab88b8701df26739a4b0ca76a40028c5ede57553c2` | 44; 0.2713 |
| `revc74-cbike-stairs3` | airport stairs/steep ramp | `1b889f3946055f3548814bd89de8b34521c5338eafadcce34499e2b6b1a72b83` | 27312 / 42 s | `revc74-run-cbike-stairs3.txt` | 1,146,327 / 12,044 / `974ebc3c369e6b0471016703335db60da6d8882cb67af6cfb22fda8a6d84a479` | 44; 0.2795 |
| `revc74-cbike-jump4` | airport stunt-ramp jump | `7bceea72617ab7543df163737879ccdb19901091e5edd7f5f09ed7e8fece8fd7` | 5932 / 31.7 s | `revc74-run-cbike-jump4.txt` | 1,242,243 / 13,068 / `69048f3f8a2ce37fbf7de142882323f4beb8bd1b56ff3ed3ee4d6b69ec65bba6` | 44; 0.3765 |
| `revc74-cbike-soak2` | 150 s apron soak | `e621ab789030559879ccf378c305ad81774c0c38134375fec59995cb6e0f3da5` | 5296 / 120.6 s | `revc74-run-cbike-soak2.txt` | 1,670,517 / 17,599 / `50421b8f36790622b6905677e3aa15dd442812f84e5fa7d1cb720e4b2c045528` | 134; 0.4530 |

**Terrain scenarios.** `nb_road07` at `(359.30,1269.50)` yaw 0 (gas 1.6 s,
brake 4.5 s): settled on the south sidewalk (`colz=-0.522`, contact 16.360,
`surf=5`, wheels 4 timers 4.0), crossed the 0.17 m curb onto the road
(`pos=359.300,1276.778,16.754`, `colz=-0.564`, contact 16.190, `up.z=0.997`,
`prev=0.931,0.847,0.527,0.443`, wheels 4), touched the north curb edge under
braking (`pos=359.434,1292.364,16.758`, `wheels=3 timers=4.0,4.0,4.0,0.0`,
`up=0.029,0.088,0.996`), reversed from brake-at-rest (`gas=-1`) and rested on
the road (`t=54044`, `pos=359.371,1282.503,16.754`, wheels 4 timers 4.0,
speed 0). `ap_stairsout02` at `(-1606,-124.35434)` yaw `-pi/2` (gas 3.5 s,
brake 4.5 s): approach/settle at contact `13.829` (`surf=1`), airborne samples
`pos=-1589.456,-124.341,20.232` and `pos=-1582.527,-124.339,16.863` with
`wheels=0 timers=0.0` and last-contact ramp normals
(`nx=0,0,-0.588,-0.588`, `nz=1,1,0.809,0.809`; then rear `nx=1,nz=0`),
landing at `pos=-1574.666,-124.324,14.373` (`wheels=3 timers=4,4,4,0`,
`prev=0.356,0.470,0.901,1.000`, `up=0.095,-0.045,0.994`, `surf=2`), reverse
and rest at `-1584.463,-119.029,14.392`, wheels 4 timers 4.0. `jump_box112`
at `(-1165,-923.21)` yaw `+pi/2` (gas 3 s, brake 5 s): airborne at
`pos=-1187.493,-923.324,18.670`, `wheels=0 timers=0.0`, ramp normal
`nx=0.376, nz=0.925`, `up=0.518,-0.028,0.855`; landing at
`pos=-1204.654,-923.469,14.105`, `prev=0.765,0.605,-0.004,-0.165`,
`up=0.147,0.004,0.989`, wheels 4 timers 4.0 `surf=1`; slid to the
`ap_wallfence2` edge, reversed and rested across the `13.658/13.828` step at
`pos=-1197.605,-924.682,14.295` (`up.z=0.991`, wheels 4 timers 4.0, speed
0, `surf=1,1,5,5`). No NaN/Inf, bad normal or unrecovered lift appeared.

**150 s soak.** 16 `seek` waypoint legs (4 laps of the apron rectangle
`(-1505,-1170)/(-1480,-1170)/(-1480,-1265)/(-1505,-1265)`, 10 s each) with
`taps 13000 160000 1 700 400 l` brake pulses kept the rider on the bike: all
124 `WII seek` lines had `pedstate=50` (DRIVING), 13 arrivals, 134 samples
over `t=10467..143600`, ~777.5 m sampled travel, bounding box
`x=-1506.231..-1478.804, y=-1265.269..-1168.261, z=14.338..14.681` inside the
obstacle-free apron rectangle; `up.z` 0.989-1.000, `prev` 0.263-1.000,
normals `nz=1.000`, peak speed 0.4530 at t=98555, 6 brief `wheels=3` and one
`wheels=2` braking/corner samples all returning to wheels 4/timers 4.0;
`WII autotest: 150 s played, quitting` and `Shutdown complete`. Exploratory
placement runs (jump_box114 prop pillar, ap_stairsout04 dock wall, ap_kerb1
0.55 m drop, city loop overshoot where the rider fell after `seek` arrival
braking did not use the Wii brake) were discarded as route/harness issues.
`revc74-cbike-jump3/3b` (`Invalid read 0xfffffffc` in libogc
`__lwp_heap_free`) and `revc74-cbike-shuttleprobe` (`Invalid write 0x10` in
`memset`) logged only after `ES: Close`/teardown, with fault-free gameplay
traces before quit; classified as post-exit emulator teardown artifacts, not
gameplay CBike defects. All pass evidence uses runs with clean
`Shutdown complete`. Exact coordinates, lines and collision basis are in
`docs/REVC-74-CBIKE-TERRAIN2.md`.

**SD restored/verified:** PyFatFS `writebytes` to uppercase
`/APPS/REVC/input-script.txt` and `/APPS/REVC/autotest.txt` from
`revc67-sd-orig-*`; read-only check output `input-script.txt 1088
37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`,
`autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
No Dolphin process remained on `dolphin-profile-revc27`. Not covered:
hardware-only checks; property purchase/`CHANGE_GARAGE_TYPE`/`main.scm`
(unchanged from REVC-72); `CBike` outside the temp diagnostic harness (normal
release spawn/cheat surface, water entry, multiplayer/damage states, longer
soaks and arbitrary terrain remain untested). Full details in
`docs/REVC-74-CBIKE-TERRAIN2.md`.

## REVC-75: `CBike` release paths - water, damage/fire/explosion, garage repair, multiplayer pillion and 280 s soak

**One real release-affecting defect found and fixed; release rebuilt.**
A burning `CBike` (health below 250) entering the Ocean Beach Pay'n'Spray
exploded while the door was closing, before `GS_FULLYCLOSED` repaired it:
pre-fix `revc75-cbike-burngarage.log` (1,360,548 B, 14,406 lines, SHA256
`ac8409bcf7b35d7ae04a192400c380bf3972d421c77b2a06a4c6fd3a8cca6f1b`)
showed `ftimer` 2035 -> 3036 -> 4538 during closing, `BlowUpCar enter ...
ftimer=5005` at t=18022, bike `status=5 hp=0`, rider state 55 dead, then
hospital respawn. Root cause: `GARAGE_RESPRAY`/`GS_CLOSING` in
`src/control/Garages.cpp` cleared `m_fFireBlowUpTimer` only for `IsCar()`
under `FIX_BUGS`; the bike's own timer kept running through the ~3 s door
close and 2 s respray wait. Fix commit
`e87124104b159cd8a577e9f48566875ae26099fe` (parent `974dc605`, 4 files, +64/-2:
`src/control/Garages.cpp` +15/-2, `src/core/GarageParty.h` +23,
`tests/wii_garage_metric_test.cpp` +14, `tests/wii_garage_party_test.cpp`
+12) adds pure `GarageFireTimerOwnerFor(isCar,isBike)` and clears the
`CAutomobile` or `CBike` timer explicitly in `GS_CLOSING`, with 4 checks in
`wii_garage_party_test` and 3 source pins in `wii_garage_metric_test`.

Rebuilt from committed tree `e8712410` with `/usr/bin/cmake --build
build-wii-release --target reVC -j4` (build log `revc75-build-final.log`,
1,273 B, SHA256
`099ec2c4681267da7d0f4c7bb9f310bbdd480e7cac944c5ea03df900ce771bb0`):

- ELF `build-wii-release/src/reVC.elf`: **37,516,688 B** MD5
  `33A1D98D1E8F8692C6C42BDED99E8CC2` SHA256
  `07feedd74304627d8e9326b48414ebd4bd6b56033d30809e1fbfc60bd4768ffc`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,816 B** MD5
  `ED073CC0C2D470897BB112AF7FE3721C` SHA256
  `35557471db0d911d625a46de2bb1db74ad6e9cba10ebca83be765b8a0e06428d`.
- `revc75-release-gate.txt` (1,021 B) SHA256
  `ca0ed4c845a07b98ae4ab128f0d83c444e29d722b3901bd5da07751a9096acdc`:
  loadable bytes 5,452,532, raw loadable SHA256
  `5db593e36032851afc65c231f2976184f48e9bd0281a03708632f8429075478a`,
  stamp `'Dec 25 2026 14:40:13 UTC'`, git SHA
  `e87124104b159cd8a577e9f48566875ae26099fe`, normalized loadable SHA256
  `a3bbe30169afc032c408815ecd2d6c8690422670e258765b6609ccf131fcb631`,
  `__wrap_ symbols: 0`, `contains "WII memguard": False`. Delta vs the
  pre-fix REVC-70/74 release (ELF 37,516,480 B MD5
  `BEE9B044FFE311C4765163331398829D`; DOL 5,452,880 B MD5
  `30FEA44335B64D1960B8C84B5C9267F9`): ELF +208 B, DOL -64 B.

Post-fix `revc75-cbike-burngarage-fixed` (PID 22760, 47.4 s; log 1,331,659 B,
14,016 lines, SHA256
`b82cd6f1598c3d01336b289f169eacff61f46879580ff107bda2f296e6e5e5fe`): the
timer stays 0 on every `GS_CLOSING` probe, rises only to 1534 ms in the
`GS_FULLYCLOSED` wait, `Fix enter ... hp=1000 fire=1 ftimer=0 ws=0,0` at
t=19524, and the next probe is `status=0 hp=1000 fire=0 ws=0,0 g4=3/0.06/1`
with the rider `state=50 hp=100`; at `g4=4/4.95/1` and the final probe
(t=54585) the bike is alive (`hp=984 status=0`) and the rider alive. No
`BlowUpCar`.

Host tests: `revc75-tests-output.txt` 2,650 B SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f` (same
bytes/hash as REVC-70..74), 23 tests exit 0, `count 23 failed 0`.

**`CBike` diagnostic (temp-only, not committed).** Harness source
`revc72-diag-src/`, build `revc72-diag-build/`, fixed diagnostic ELF
**37,561,868 B** SHA256
`e7037a74dc3c4c4c43dbaf1bf1020d9b7d3cdc7c8030491af3d0fbd54212d87f` (not the
release ELF; includes the garage fix and temporary `WII bike` op/ped/diag
hooks). All runs hidden/muted on `dolphin-profile-revc27`, SD
`F:/opencode_tmp/reVC-sd-39.img`, fresh PIDs; all
`killed=False exitCode=0`, 0 `Invalid read/write`, `VK_ERROR_DEVICE_LOST`,
`PANIC`, `CoreTiming.*assert`, `-nan`, one `Shutdown complete`.

| Run | Scenario | Script SHA256 (1,088 B) | PID / elapsed | Log bytes / lines / SHA256 |
|---|---|---|---:|---|
| `revc75-cbike-water2` | water entry, 1p 60 s | `f56f74107738da3530aab281eeae6cd0ffe68cd5a57b82088188274d1d111a72` | 25548 / 36.2 s | 1,177,308 / 12,458 / `8eedb8232e104c816cd2958d19eb7831a987fb9bada4fe1cd65955ef8df1fe9e` |
| `revc75-cbike-damage3` | damage/fire/explosion/wreck, 1p 60 s | `a77f0f1c30ed2bd0ca7cb966f7a576a9eb88a38afb2c18014afe6e616f8f8090` | 43644 / 31.3 s | 1,639,386 / 17,312 / `61e9b096e559674f9df2915bcd7214811918ca56aced0e773f567f4506291f10` |
| `revc75-cbike-garage4` | burst tyres + damage -> respray/repair, 1p 60 s | `c97b1de03174adb2a43275fb30d2f4a94bb5f815bb991109635e12f378384d43` | 15564 / 38.6 s | 1,280,913 / 13,487 / `15da673a2252a175990506d68d6a912c933adb9957adc793e8fbd1575d2ec28d` |
| `revc75-cbike-burngarage-fixed` | burning bike -> respray, post-fix, 1p 60 s | `07ce56806323303a0f728d5cd38578bc130ea02ddb20b68e6a10025188414d9e` | 22760 / 47.4 s | 1,331,659 / 14,016 / `b82cd6f1598c3d01336b289f169eacff61f46879580ff107bda2f296e6e5e5fe` |
| `revc75-cbike-mp` | 4p pillion -> fire/explosion, 60 s | `de11e341e3eec8decd59171e87e826be04876a00fd7e69ffdd20b23d15bf5c20` | 3364 / 40.3 s | 1,593,613 / 16,816 / `bdb2c5f56afdfbf619f13b8711c2e64fe7893c0205a3f8f8bdbc3946f8e55625` |
| `revc75-cbike-soak280` | 4p ramp + apron soak, 280 s | `4a6d7e443a22b40a6eb189be939f89276d36d1bb6b9bd5799c22d6f7e1925163` | 35640 / 150.2 s | 2,797,795 / 29,518 / `448e4f43a085e37373230813f9871e092cafa3bb5798aef1b1d614b71c1b94dc` |

**Scenario outcomes.** Water: buoy touch -> inwater/drown (ratio 0.743),
driver hp 100->94->28->19->11->3, `KnockOffRider weapon=43` (drowning) at
t=20725, ped state 54->55 in water, hospital respawn `state=1 hp=100` at
t=26073; bike stays `status=4 hp=1000 water=1 drown=1 touch=1` at
`(519.348,-1552.635,2.937)` through t=54602. Damage: nine `bikedmg` ops
1000->190; fire with `ftimer` 1085..4588; `BlowUpCar ... ftimer=5005` at
t=29639; `status=5 hp=0`, rider state 55, wreck settles speed 0 timers 4.0.
Garage: burst wheels `ws=1,1`, hp=500 -> respray -> `Fix enter hp=1000
ws=1,1` at t=20525 -> next probe `hp=1000 status=0 ws=0,0 g4=3/0.93/1
money=1900`, rider drives, persists to t=54585 (`g4=4/4.95/1`). Multiplayer:
partner 2 pillion `pax=1 seat=2 state=50`; dmg 1000->400->150; `BlowUpCar
... ftimer=5005 pax=1` at t=28638; player 1 state 55, partner 2
`present=0`, session off then respawn and all partners back in. Soak280:
527 alive probes t=11359..274639, all `status=0`, hp 978..1000, `fire=0
ws=0,0 drv=1`, rider `pedstate=50` on all alive probes, 1,768.70 m sampled
travel, bbox `x=-1506.155..-1165.011 y=-1266.053..-922.939 z=14.222..18.359`,
ramp peak 18.359 with one airborne `wheels=0` sample at t=15363, apron bbox
`x=-1506.155..-1434.332 y=-1266.053..-1168.410`, peak speed 0.4613, 20/20
`seek` legs arrived (174 active seek lines all `pedstate=50` + 20 arrived
lines), 264 geo lines model 191 with `up.z=0.855..1.000` and ramp min
`nz=0.925`, no diag events, `WII autotest: 280 s played, quitting`.
Discarded attempts (first damage/garage scripts had timestamp-first op
syntax; garage2 quicksave/warp stale-pointer duplicate-bike artifact;
garage3 drove into the garage wall; soak270 had `22000 warp` token order so
warps never fired; soak270b teleported the occupied bike under the raised
city sidewalk before collision streamed, falling to z=-92) are documented in
`docs/REVC-75-CBIKE-RELEASE-PATHS.md`; none was a release defect.

**Release gates on the rebuilt ELF (all 13).** Every gate run
`killed=False exitCode=0`, 0 fault markers, expected autotest quit and
`Shutdown complete`: `revc75-gate-hd` (PID 44296, 98.6 s, log 1,486,591 B
SHA256 `a514e395...1f95b8`; HD replay 800,008 B/8 slots/474 frames +
quicksave load), `revc75-gate-garage` (27768, 73.1 s, 1,371,404 B
`c052410e...d86705`; respray on player 2, froze player 2, released),
`revc75-gate-hideout4` (4424, 145.1 s, 1,213,444 B `455a85ca...d46f7`;
foot/car open + full branch/message), `revc75-gate-idx0` (39080, 65.6 s,
1,123,336 B `df372614...e3ccbc`), `revc75-gate-idx3` (23168, 60.2 s,
1,032,219 B `b7d6c771...458951`), `revc75-gate-idx6` (33804, 46.7 s,
1,104,243 B `0916ba00...f62ef1`), `revc75-gate-koth` (19520, 78.6 s,
1,726,555 B `46522bc4...7ef414`; player 1 +$1000, off over),
`revc75-gate-toyrace` (24152, 146.9 s, 1,920,246 B `a72482d9...6dced`;
nobody raced as baseline), `revc75-gate-toyrace-driven` (35912, 134.5 s,
1,931,227 B `c3ece06f...c7aa37`; player 3 +$1000), `revc75-gate-danceoff`
(23860, 92.0 s, 1,178,757 B `b7fae7cf...c90c`; 65 hits, player 1 +$1130),
`revc75-gate-smuggling` (29528, 277.9 s, 2,975,380 B `a7d5b05f...ce43e`;
off delivered), `revc75-gate-cnr` (10736, 95.3 s, 1,100,999 B
`d6d9866e...3b0de`; case delivered by player 1), `revc75-gate-copshift`
(16420, 139.2 s, 2,237,451 B `85135ad8...a0816`; clean spawn, case
open/timeout, cop shift off session, wall back, no `-nan` or `player 1 was
moved`).

**SD restored/verified:** `/APPS/REVC/input-script.txt` 1,088 B
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`;
`/APPS/REVC/autotest.txt` 5 B
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
No Dolphin process remained; all 29 `dolphin-revc56-revc75-*.log` files
(46,648,477 B) were removed after extracting `revc75-log-manifest.txt`
(evidence lines in `revc75-evidence.txt`; small runner/gate/build/test files
kept under Temp/opencode). Not covered: real Wii hardware/audio; property
purchase / `CHANGE_GARAGE_TYPE` / `main.scm`; arbitrary off-map terrain;
bike models other than PCJ600 in this unit; normal release `CBike`
spawn/cheat surface (still no documented Wii route, harness-only); other
garage types with a burning bike. Full details and all hashes in
`docs/REVC-75-CBIKE-RELEASE-PATHS.md`.

## REVC-76: sweep of the REVC-75 burning-vehicle fire-timer defect class, remaining `CBike` garage runs and `CBoat` timer fix

**One real analogous release-affecting defect found and fixed; release
rebuilt.** `CBoat` keeps its fire blow-up timer in `m_fDamage`; unlike
`CAutomobile` and `CBike`, whose `ProcessControl` `else` branches zero their
timer, `CBoat::ProcessControl` never reset `m_fDamage` once a boat was
healed, extinguished or wrecked. `CVehicle::ExtinguishCarFire` only handled
`IsCar()`, so it left both a bike's `bIsOnFire`/`m_fFireBlowUpTimer` and a
boat's `m_fDamage` stale. Pre-fix diagnostic run
`revc76-boat-extinguish-prefix4` (log 1,210,419 B, 12,833 lines, SHA256
`b56f1548803572dcf423163644f4b3f5792eb1cb4cbbb661cb5cbdc14f1410fb`) showed
`extinguish hp 185->300 ftimer 3504->3504`; re-damaging the boat to 150 HP
exploded it at `t=18582` (1.57 s later, `ftimer=5006`) instead of after 5 s.
Fix commit `5dc93979f9e789aeeccf44ba9a72cfbef4194ce6` (parent `6ee1224a`,
4 files, +97/-0: `src/vehicles/Boat.cpp` +7, `src/vehicles/Vehicle.cpp`
+10, `tests/wii_garage_metric_test.cpp` +68,
`tests/wii_garage_party_test.cpp` +12) clears the bike flag/timer and boat
`m_fDamage` in `ExtinguishCarFire` and resets `m_fDamage` in
`CBoat::ProcessControl` when `m_fHealth >= 250.0f || GetStatus() ==
STATUS_WRECKED` before the burning block. On the fixed diagnostic ELF
(`4642324E...`) the same script showed `extinguish hp 185->300 ftimer
3504->0`, the timer re-accumulating from 0, and the wreck at `t=22086`
(5.07 s after re-damage). Host checks add an exhaustive 2x2 truth table for
`GarageFireTimerOwnerFor` and source pins for the respray
`GS_CLOSING`/`GS_FULLYCLOSED` car+bike paths, all three `ExtinguishCarFire`
branches and the boat reset; a 27-mutant audit killed 26 (the survivor is
equivalent: `if(isBike && !isCar)` after the car early return).

**Burning `CBike` garage sweep and soak.** Pre-fix (REVC-75 diagnostic ELF
`e7037a74`) and post-fix (final diagnostic ELF `4642324E`) runs covered a
burning Faggio (192) into the Ocean Beach respray (`g4`), a burning Freeway
(193) into respray index 2, and a burning PCJ600 (191) into bomb shop index
9. Both respray garages cleared the fire timer to 0 through `GS_CLOSING`,
ran `Fix()` and repaired the bike to `hp=1000 fire=0 ws=0,0` for $100 with
no `BlowUpCar` (`revc76-diag-burn-g4-faggio` SHA256
`6c431316...94a23b8`, `revc76-diag-burn-idx2-freeway` SHA256
`39a3096c...cab0ae6`). The bomb shop exploded the bike at `t=18002` with
`ftimer=5005` in both builds, expected stock behaviour since the bomb shop
does not repair and clears neither car nor bike timers. A 4-player 280 s
mixed soak on the fixed diagnostic ELF (`revc76-diag-soak280`, log
2,900,873 B, SHA256 `e2ae8ecc...639212`) kept 527/527 alive probes at
`status=0 hp=978..1000 fire=0 ws=0,0`, 20/20 `seek` legs arrived, no diag
events, no fault markers, `WII autotest: 280 s played, quitting`.

**Release rebuilt from the fix commit (`5dc93979`).** Build log
`revc76-build-final.log` 1,272 B SHA256
`c638088b105c2032d798348b30bd98599c03c9cfec42d300880a06a7a3371b41`.
New ELF `build-wii-release/src/reVC.elf`: **37,517,428 B**, MD5
`770AAE2254FF93B21B14BD52368D78B1`, SHA256
`5c78a8b6a0c8a4bc7e7e21c786dc43c3f0602c128e79d94b7925f06da9570897`; DOL
`build-wii-release/src/reVC.dol`: **5,453,008 B**, MD5
`312C73CF28774E79B669FE7C1C5558FC`, SHA256
`1647ed6344203193744bd280d1dfc23760c6e71e21e061c26b2407982c3d7185`.
Gate `revc76-release-gate.txt` 1,021 B, SHA256
`5f72ab98516bbefea3a39c9059e4f188c28b9411e50b6ecc395d231d811647f8`,
stamp `'Dec 25 2026 15:58:59 UTC'`, git SHA
`5dc93979f9e789aeeccf44ba9a72cfbef4194ce6`, normalized loadable SHA256
`cefc9e286895da112fde5040eed79afccd21e50a22b02c85e539cc214e2d51dd`
(ELF +740 B, DOL +192 B, loadable +192 B vs REVC-75). All 13 release gates
pass on the new ELF (`killed=False exitCode=0`, 0 fault markers, expected
autotest quit, `Shutdown complete`): HD replay 800,008 B/8 slots/475 frames
plus quicksave load; garage respray on player 2; hideout types 16/17/18/25
open/full; KOTH, RC race (baseline timing/no racer, and driven player 3
+$1000), dance-off 64 hits/+$1128, smuggling delivered via drops 1/2/3,
cops & robbers case delivered, and Cop Shift on/siren off/wall back. The Cop
Shift run had no takedown catch this time (case open/lost (leash) cycles; the
chase stalled at `d=115.8` until the siren key), the known timing variance
recorded in REVC-49/REVC-71; clean on-ground spawn and no `-nan` or
`player 1 was moved`. Full log hashes and outcome lines are in
`docs/REVC-76-FIRE-TIMER-SWEEP.md`.

**Host tests, SD and cleanup.** All 23 host tests exit 0,
`count 23 failed 0` (`revc76-tests-output.txt` 2,650 B, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`; no 24th
test file). SD restored through `revc73-restore-sd.py` and verified with
`revc58-check-sd.py`: `/APPS/REVC/input-script.txt` 1,088 B
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`;
`/APPS/REVC/autotest.txt` 5 B
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.
No Dolphin process remained on `dolphin-profile-revc27`; all 25
`dolphin-revc56-revc76-*.log` files (37,319,089 B) were removed after
extracting `revc76-log-manifest.txt` (evidence lines in
`revc76-evidence.txt`). Not covered: real Wii hardware/audio; property
purchase / `CHANGE_GARAGE_TYPE` / `main.scm`; arbitrary off-map terrain;
boat models other than harness model 182 or gameplay/cutscene callers of
`ExtinguishCarFire` (boat tested through the diagnostic op calling it
directly); runtime `ExtinguishCarFire` on a bike (source-pinned only);
normal release `CBike` spawn/cheat surface (harness-only); other garage
types with a burning bike. Full details and all hashes in
`docs/REVC-76-FIRE-TIMER-SWEEP.md`.

## REVC-77: vehicle state-transition sweep, natural `ExtinguishCarFire` routes and stored-bike bomb restore fix

**One real release-affecting defect found and fixed; natural
`ExtinguishCarFire` runtime route reached for a bike and four boats; release
rebuilt.** `CStoredCar::StoreCar` saves `m_bombType` for cars and bikes, but
`CStoredCar::RestoreCar` restored it only for `IsCar()`. The bomb shop fits
both classes, so a rigged bike stored in a hideout garage came back unrigged.
Pre-fix diagnostic run `revc77-diag-bike-bomb-store` (script
`revc77-bike-bomb-store.txt` 1,088 B SHA256
`2f8f651f...b5d3d8`; elapsed 66.3 s, log 1,181,080 B, 12,490 lines, SHA256
`7e54bde0...dc816f`, 0 faults, `Shutdown complete`) logged `step 5 store
model=191 bomb=1` then `step 6 restore model=191 isbike=1 bomb=0 rigger=0`
and probes `alive=1 hp=1000 bomb=0`; the log was later overwritten by the
post-fix run of the same name (`revc77-prefix3-diag-summary.txt` keeps the
run summary). Fix commit `663ea38c3d78bc99f7d2782e5d537b39669068a9` (parent
`1a0768fb`, 4 files, +62/-2: `src/control/Garages.cpp` +3/-2,
`src/core/GarageParty.h` +10, `tests/wii_garage_metric_test.cpp` +25,
`tests/wii_garage_party_test.cpp` +24) adds the shared rule
`GarageStoredCarKeepsBomb(isCar, isBike)` and uses it in both `StoreCar` and
`RestoreCar`, restoring `m_bombType` and (under `FIX_BUGS` when non-zero) the
rigger for cars and bikes. On the fixed diagnostic ELF (`17A13264...`, SHA256
`0e0e5761...`) the same script logged `restore model=191 isbike=1 bomb=1
rigger=1` and probes `alive=1 hp=1000 bomb=1` through the final probe
(`revc77-diag-bike-bomb-store`: elapsed 90.3 s, log 1,215,117 B, 12,763
lines, SHA256 `d4d48dc9...b63d69`, 0 faults, `Shutdown complete`).

**Natural `ExtinguishCarFire` route.** Instead of calling
`ExtinguishCarFire` directly, the scripts warp player 1 to the airport spot,
spawn a `MISSION_VEHICLE` bike/boat at `(-1500,-1135)`, kill player 1 with
`down 11000 1`, damage the vehicle to burning at t=14.5 s, and let the
normal WBSTATE_WASTED respawn path (`CGameLogic::Update` -> at 0x1000 ms
`CWorld::ClearExcitingStuffFromArea` -> `ExtinguishAllCarFiresInArea` ->
`ExtinguishCarFire`) clear it. Burning PCJ600 (`status=0 hp=200 fire=1
ftimer=2569` at t=17081) became `status=4 hp=300 fire=0 ftimer=0` at t=17789;
burning Speeder (182, hp 185), Reefer (183, hp 194), Tropic (184, hp 200) and
Predator (163, hp 200), all at `ftimer=2569` at t=17081, became `hp=300
ftimer=0` at t=17800/17800/17810/17801; every run had 0 `BlowUpCar` events,
0 faults, one `Shutdown complete`, `WII autotest: 60 s played, quitting`.
Reefer/Tropic/Predator ran on the pre-bomb-fix diagnostic source (same
`ExtinguishCarFire` code); bike/Speeder were repeated after the bomb-restore
fix on the fixed diagnostic ELF. The sweep table and retained divergences
(`CBike::ProcessControl` stale `bIsOnFire` after script health raise without
`Fix`/`ExtinguishCarFire`, car-only timed-bomb tick sound, car-only
`HealthCheat` wheel/engine reset, `CBike`/`CBoat::BlowUpCar` not clearing
`m_bombType`) are in `docs/REVC-77-STATE-TRANSITION-SWEEP.md`.

**Release rebuilt from the fix commit (`663ea38c`).** Build log
`revc77-build-final.log` 1,273 B SHA256
`c9b53b8792e38051fecd9f098dc487fc9f7aa6e6e2409fa2873b5b9d7c5e26f5`; the
build directory emits no `*.map`. New ELF `build-wii-release/src/reVC.elf`:
**37,517,772 B**, MD5 `E9643F48F1E54788F539C404BB7AD434`, SHA256
`fdcbaf2592d9a73f0049898885e96a9e150edf3353dd5ccd4ac2e9a26da4a1f2`; DOL
`build-wii-release/src/reVC.dol`: **5,453,008 B**, MD5
`BB721AAFB6C11A19CEBD6675F6DDFB2B`, SHA256
`650648890f58ddc0d8515ea65e9c7805d9255b76bae35814ad1b276f5e96be8c`. Gate
`revc77-release-gate.txt` 1,021 B, SHA256
`5d3f0cdd587eeaa9713a3e0b1fd84c8248f0ed9c50f72d39251dab770e28ddbc`, stamp
'Dec 25 2026 17:23:57 UTC'`, git SHA
`663ea38c3d78bc99f7d2782e5d537b39669068a9`, normalized loadable SHA256
`05917027bd0340cc3b6e1127f07d17490096dd7c26be8caf0c8ccf3c7067b124` (ELF +344 B,
DOL +0 B, loadable +8 B vs REVC-76). All 13 release gates pass on the new
ELF (`killed=False exitCode=0`, 0 fault markers, expected autotest quit,
`Shutdown complete`): HD replay save/load ok (800,008 B, 8 slots, 474
frames) + quicksave load; garage respray on player 2; hideout types
16/17/18/25 open/full; KOTH player 1 +$1000; RC race baseline and driven
player 3 +$1000; dance-off 65 hits/+$1130; smuggling off (delivered) after drops 1/2/3
(4 crates each); cops & robbers case delivered; Cop Shift on/clean spawn
(`z=15.448 t=10591`)/case open then case lost (leash)/siren off/wall back
(takedown catch not asserted by this gate; timing variance noted in
REVC-49/71/76). Full gate
inputs, elapsed times, log hashes and outcome lines are in
`docs/REVC-77-STATE-TRANSITION-SWEEP.md`.

**Host tests, mutation audit, SD and cleanup.** All 23 host tests exit 0,
`count 23 failed 0` (`revc77-tests-output.txt` 2,650 B, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`; baseline
and post-fix runs byte-identical; no 24th test file). Mutation audit 26
mutants, **26 killed, 0 survived** (`revc77-mut.log` 4,408 B SHA256
`ee0b4f73c9d9521ee63201c9b975442fa12fe713ce02445ba1434ebc1774daf9`; an
initial survivor `G13_restore_rigger_always_skip` was closed by pinning the
`m_nCarBombType != CARBOMB_NONE` condition). SD restored through
`revc73-restore-sd.py` and verified with `revc58-check-sd.py`:
`/APPS/REVC/input-script.txt` 1,088 B
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`;
`/APPS/REVC/autotest.txt` 5 B
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`. No
Dolphin process remained from this unit; all 19
`dolphin-revc56-revc77-*.log` files (29,210,453 B) were removed after
extracting `revc77-log-manifest.txt` (SHA256 `519dbbc2...3d30f51`) and
`revc77-evidence.txt` (SHA256 `3021c296...b1c47cb`); `revc77-mut-results.json`
and the compact runner/gate/build/test logs remain under Temp/opencode. Not
covered: real Wii hardware/audio; property purchase / `CHANGE_GARAGE_TYPE` /
`main.scm`; `MakePlayerSafe(true)` and script `SET_CAR_CAN_BE_DAMAGED`
callers; the full natural hideout door close/open (the diagnostic ops call
the same `StoreCar`/`RestoreCar` functions directly); heli/plane, crane,
crusher, impound and chop-shop transitions; Skimmer and boats other than
163/182/183/184; 2-4 player natural death/respawn runs. Full details and all
hashes in `docs/REVC-77-STATE-TRANSITION-SWEEP.md`.

## REVC-78: RC, boat, heli/plane and hideout state-transition sweep, rigged-wreck/rigger-store/RC-remote fixes, natural hideout and 2-player death routes

**Three real release-affecting defects found and fixed; natural hideout
door store/restore, 2-player death/respawn and Skimmer/Dinghy natural death
routes runtime-verified; release rebuilt.** (1) `CAutomobile::BlowUpCar`
cleared `m_bombType` but not `m_pBombRigger`; `CBike::BlowUpCar` and
`CBoat::BlowUpCar` cleared neither, so a wrecked rigged PCJ600 stored in a
hideout came back as a live rigged bomb. (2) `CStoredCar::StoreCar` /
`RestoreCar` did not preserve the bomb rigger's player slot, so a partner's
bomb reverted to player 1 on restore. (3) Generic damage to a
remote-controlled RC Bandit (`CVehicle::InflictDamage` -> `BlowUpCar`) never
called `CRemote::TakeRemoteControlledCarFromPlayer()`, so `m_pRemoteVehicle`
stayed on the wreck and `CPlayerInfo`'s remote-loss fade/removal/camera
restore never started. Fix commit
`1d4722ede063cb5e822641c6eb596b28d73bf6af` (parent
`9b1f79455f8663bc826cf50b7531f4c928ed52e1`, 9 files, +198/-5: Garages +21/-3,
GarageParty.h +29, PartySource.h +11, Automobile +12, Bike +4, Boat +4, tests
+64/-2/+43/+10) adds pure helpers `GarageStoredCarRiggerCode` /
`GarageStoredCarRiggerSlot` (slot+1 in free bits 8..10 of existing 32-bit
`CStoredCar::m_nFlags`; layout 0x28 B and save size unchanged; 0/invalid
falls back to `FindPlayerPed()`), clears `m_bombType`/`m_pBombRigger` in all
three `BlowUpCar`s, and releases the focused remote vehicle at the top of
`CAutomobile::BlowUpCar` when
`PartyRemoteVehicleDropsOnBlowUp(m_pRemoteVehicle == this, GetStatus() == STATUS_WRECKED)`
is true.

**Runtime routes.** Natural hideout route `revc78-hideout-rigged-bike.txt`
(1,088 B SHA256 `492f6937...59416`) open/stored-2/restored two PCJ600s via
player warps at the hideout door (not direct store/restore ops): pre-fix
`revc78-diag-hideout-pre` restored the timed bike as `bomb=2 riggerp=1` and
the blown bike as `bomb=4 riggerp=1` (`chosen=1 bomb=4`); post-fix
`revc78-diag-hideout-post` restored `bomb=2 riggerp=2` and `bomb=0
riggerp=0`. RC route `revc78-rc-destroy.txt` (1,088 B SHA256
`f1707a3f...17d4c73`) gives MI_RCBANDIT 171 then `InflictDamage(..., 5000)`:
pre-fix `revc78-diag-rc-pre` logged `status=5 remote=1 mode=0 timeLost=0`
through its last probe t=43058 and exited -1 with no shutdown (log 1,062,730
B SHA256 `2932b3cb...4c2bdecb4`); post-fix `revc78-diag-rc-post` logged
`rcdmg ... remote=1 mode=1 timeLost=16037` at t=16013, `remote=0 mode=0` at
t=18032, `alive=0` at t=18532, clean exit (1,200,994 B SHA256
`6d57e2ec...5c1a8fe9c2`, 0 faults, shutdown 1). 2-player route
`revc78-bike-death-2p.txt` (1,088 B SHA256 `ccb34267...c24a2a68`) +
`revc78-autotest2p60.txt` (5 B SHA256 `b1fcd069...bb0bad599`): partner 2
rode pillion (`WII coop: player 2 in (riding along)`, `pax=1`, p2 seat=2),
session off at `down 11000`; burning PCJ600 `status=0 hp=200 fire=1
ftimer=2569` at t=17081 became `status=4 hp=300 fire=0 ftimer=0` at t=17788,
session on/player 2 back at the hospital, clean exit (log 1,624,137 B SHA256
`1e594de5...ae8bc17`). `revc78-boat-death-skimmer.txt` (190) and
`revc78-boat-death-dinghy.txt` (203) both reached natural
`ExtinguishCarFire`: burning probes `hp=200 ftimer=2569` at t=17081/17082
became `hp=300 ftimer=0` (Skimmer pre t=17780, post t=17788; Dinghy t=17799)
and stayed alive to t=54501/54503; all clean exit 0, 0 faults, shutdown 1
(1,638,138 B SHA256 `d1875624...c56a3014`, 1,598,740 B SHA256 `e400d5b8...bd160d20`,
1,587,977 B SHA256 `fd9fcad9...b7396f7b67`). Model IDs corrected from
`ModelIndices.h`: Predator is `MI_PREDATOR=160` (REVC-77's "163" label was
not a boat); Skimmer=190, Dinghy=203, PCJ600=191, RCBandit=171.

**Sweep.** Audited `CHeli`/`CPlane` scripted mission classes (own status /
frame-explosion timers, no bomb/`BlowUpCar` fields), drivable
heli/plane models (CAutomobile appearance paths), `CRemote`/`PlayerInfo`,
respray/bomb-shop/collect-car/tidy/crane/crusher paths and the absence of a
separate impound/chop-shop garage type in this tree; no further release
defects. Retained stock divergence: `StoreCar`/`RestoreCar` saves bomb type
and rigger slot but not `m_nBombTimer`, so a timed-active bomb restores with
timer 0. Details in `docs/REVC-78-RC-BOAT-BIKE-STATE-SWEEP.md`.

**Release rebuilt from `1d4722ed`.** Build log `revc78-build-final.log`
1,134 B SHA256 `0b5a4e1e...8df3ee7169`; new ELF
`build-wii-release/src/reVC.elf`: **37,520,468 B**, MD5
`241E7A849EF8DA561460782EBCF7FBF1`, SHA256
`b4292475b0a840bc48495bf2bd0d3915f1787346dd2f8a8b9f36d34e2c2c431e`; DOL
**5,453,328 B**, MD5 `DDED5458C7F6E6C000F005D3B739CFA1`, SHA256
`862402c380fd260a814d946c786dee56466c7cc8974dfafb13ef1e8ad6feb995`;
gate `revc78-release-gate.txt` 1,021 B SHA256
`20652366f7725a02548ede3ab885ba5acb87950e0db2870660e9e417486ce383`,
stamp `'Dec 25 2026 18:48:23 UTC'`, git SHA
`1d4722ede063cb5e822641c6eb596b28d73bf6af`, normalized loadable SHA256
`7c7310dd...b203f57fdb`, loadable 5,453,044 B (+312 B; ELF +2,696 B, DOL +320
B). All 13 gates reached expected autotest quit and gameplay outcomes on the
new ELF. 11 shut down cleanly first pass; first-pass garage (120 s) hit
`Invalid write 0x10 PC=0x8045ee74` (`memset+0xbc`) and toyrace (200 s) hit
`Invalid read 0x2e0 PC=0x803ba8f8` (`KThrQueueBlock`) in teardown after the
autotest had finished (attempt-1 logs kept in manifest: garage 1,375,475 B
SHA256 `3f800b0f...7caf85a302`, toyrace 1,948,138 B SHA256
`b855d72a...f7c84ec154`, each faults 1/shutdown 0). Immediate reruns on the
same ELF both passed cleanly (`killed=False exitCode=0`, 0 faults, shutdown
1): garage 1,375,693 B 14,745 lines SHA256 `205ce926...3b07db14`; toyrace
1,944,725 B 21,029 lines SHA256 `5c7a6969...9c7ca931a`. Clean gate outcomes:
HD replay save/load ok (800,008 B, 8 slots, 474 frames) + GenericSave OK +
quicksave; garage respray on player 2/released; hideout 16/17/18/25
open/full; KOTH player 1 +$1000; toyrace baseline and driven player 3
+$1000; dance-off 66 hits/+$1132; smuggling delivered after 4+4+4 crates and
wall back; cops & robbers delivered; Cop Shift on/clean spawn
(`base=0.870 z=14.642 t=176763`)/case open/lost leash/siren off/wall back.
All gate inputs, elapsed times, log hashes and evidence are in
`revc78-log-manifest.txt` (3,381 B SHA256
`2c8a96c8...f774b9b4c91`) and `revc78-evidence.txt` (33,474 B SHA256
`cd9a65b7...ba72f80c9`); retry consoles `revc78-gates-retry-console.log`
and `revc78-gates-retry2-console.log`.

**Host tests, mutation audit, SD and cleanup.** All 23 host tests exit 0,
`count 23 failed 0` (`revc78-tests-fix.txt` 2,650 B SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`;
byte-identical to REVC-77 output; no 24th file). Mutation audit
`revc78-mutate.py`: **43 mutants, 42 killed, 1 proven-equivalent survivor**
(`H08_slot_drop_lower`: `code` from 3-bit mask is 0..7; code 0 returns -1
both before and after the guard, so no reachable input differs);
`revc78-mut-results.json` 13,651 B SHA256
`e348b668fbe79e72bca829023c0dc9191e28f82e735347adf6975001b4f5d6ef`,
`revc78-mut.log` 7,102 B SHA256
`08fa2b9aa23c02f1b0d2ada4c6b34e3343b20a3228e9ebbaff676878f9fd56b2`. SD
restored through `revc73-restore-sd.py` and verified with
`revc58-check-sd.py`: `/APPS/REVC/input-script.txt` 1,088 B
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`;
`/APPS/REVC/autotest.txt` 5 B
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`. No
Dolphin process remained for this unit on `dolphin-profile-revc27` (the
other lane's `sorr_n362` emulator left untouched); all 23
`dolphin-revc56-revc78-*.log` files (35,242,073 B) were removed after
extracting manifest/evidence. Not covered: real Wii hardware/audio;
property purchase / `CHANGE_GARAGE_TYPE` / `main.scm`; script/cheat and
`MakePlayerSafe(true)` callers; runtime heli/plane, crane, crusher, impound
and chop-shop (no separate impound/chop-shop garage type in tree); RC models
other than Bandit 171; boats other than Skimmer 190/Dinghy 203 (REVC-77
covered 160/182/183/184); 3-4 player natural death/respawn; timed-active
bomb fuse preservation (stock divergence); the two transient shutdown-only
teardown faults on first-pass garage/toyrace (clean on immediate same-ELF
rerun, no source change). Full details and hashes in
`docs/REVC-78-RC-BOAT-BIKE-STATE-SWEEP.md`.

## REVC-79: timed-active bomb fuse preservation, remaining RC/heli/3-4P/crane sweep and transient teardown characterization

**One real release-affecting defect found and fixed; remaining sweep
runtime-verified; no speculative change for transient shutdown faults.**
(1) `CStoredCar::StoreCar`/`RestoreCar` saved bomb type and rigger slot but
not `m_nBombTimer`, so an armed `CARBOMB_TIMEDACTIVE` vehicle stored in a
hideout came back with `timer=0`, and `CVehicle::ProcessDelayedExplosion`
returned immediately forever: a permanent dud. Fix commit
`f5440b4e257b0cf2e78ebef6aca5cd43c164de57` (parent
`79d3d242ed07dbe64c7d7c3cce67603ba2825bdb`, 4 files, +173: `Garages.cpp` +21,
`GarageParty.h` +33, `wii_garage_metric_test.cpp` +42,
`wii_garage_party_test.cpp` +77) adds pure helpers
`GarageStoredCarBombTimerCode` / `GarageStoredCarBombTimer` using free
`CStoredCar::m_nFlags` bits 11..23 (13-bit ms countdown, max `0x1FFF`, 0 =
none/not timed-active; old saves decode 0; `VALIDATE_SIZE(CStoredCar, 0x28)`
and save size 7876 unchanged). `StoreCar` ORs the code beside the REVC-78
rigger bits; `RestoreCar` writes `m_nBombTimer`, and for a positive timer
sets/registers `m_pBlowUpEntity` from the restored rigger (fallback
`FindPlayerPed()`).

**Runtime routes.** `revc79-hideout-timed-bike.txt` (1,088 B SHA256
`f6672ab5...a77c711e498`) with `revc78-autotest2p60.txt`: natural hideout
close stored one armed PCJ600 191 (`bomb=4`, rigger player 2, `timer=6000`).
Pre-fix `revc79-diag-hideout-timed-pre` restored it at t=24505 as
`status=4 hp=1000 bomb=4 rigger=1 riggerp=2 timer=0` and it stayed alive
through t=42006 (dud); post-fix `revc79-diag-hideout-timed-post` restored
`timer=3961`, counted `2731 -> 1499 -> 268` and by t=31012 was
`status=5 hp=0 bomb=0 rigger=0 timer=0`, staying wrecked through t=42006.
Remaining RC models `revc79-rc-models.txt` (`rcgive`/`rcdmg 5000` for
RCBARON 194, RCRAIDER 195, RCGOBLIN 231) all reached `status=5 hp=0`,
`remote=1 mode=1 timeLost` set, then `alive=0` removal; together with RC
Bandit 171 in REVC-78 all four RC vehicles are covered. 3-player
(`revc79-autotest3p60.txt`) and 4-player (`revc75-autotest4p60.txt`)
`revc78-bike-death-2p.txt` runs showed session on/partners joined, player 2
riding along, session off/partners out on `down 11000`, burning/wrecked bike
and session on/partners rejoined after respawn. `revc79-heli-blow.txt`
spawned/damaged Sparrow 199, Hunter 155 (`bomb=4 timer=6000`) and Sea Sparrow
177 (`app=3`): each cleared to `status=5 hp=0 bomb=0 riggerp=0 timer=0`;
`revc79-heli-drive.txt` seated player 1 in Sparrow 199 (`status=0 seated=1`)
for 30 s. `revc79-crane.txt` (`cranetest 5000 145`, crane idx 0 model 674)
ran state `0 -> 1 -> 3 -> 2 -> 4 -> 5 -> 0`, `picked=1` then
`picked=0 collected=1`, with the Cheetah following the hook
(`car_pos=...-0.606`) and alive `hp=1000`; garage `GARAGE_CRUSHER` is an
empty `break;` and `CrushedCarId` is never assigned (audited only). Plane
attempts are not coverage: Skimmer 190 is a boat model and forcing it as
`CAutomobile` caused `Invalid read 0x48 PC=0x801a7cc0`; DeadDodo 181 reports
`plane=1` but forced `CAutomobile` hit `Invalid read 0x48 PC=0x801a7d30` on
its first update, both in `CVehicleModelInfo::GetWheelPosn`
(`VehicleModelInfo.cpp:745`) due to missing wheel nodes; `MI_DODO=-2` is the
legacy sentinel; no source change. Remaining stored bomb/timer states
(`CARBOMB_TIMED`, `ONIGNITION*`, detonated remote `CARBOMB_NONE` 500 ms) and
`BlowUpCarsCheat`/`StopCarFromBlowingUp`/`BlowUpRCBuggy` were source-audited;
`ExtinguishCarFire` was reached in the 3P/4P bike route (`fire=1 hp=200` ->
`status=4 hp=300 fire=0`).

**Release rebuilt from `f5440b4e`.** ELF
`build-wii-release/src/reVC.elf`: **37,521,904 B**, MD5
`1EF3171A5DE530B72CF94DFE68B8821E`, SHA256
`881fc4be395f8b3428a390e63b5b1f566a1c7e9b291a770b3a10a067300eea54`; DOL
**5,453,520 B**, MD5 `3D4B6847BC9CD536FF340A726768BC9C`, SHA256
`b2fff354b7944edd776969237fb20adca151c1e69daaa55aed205894abba32c1`
(ELF +1,436 B, DOL +192 B vs REVC-78; loadable 5,453,252 B +208 B); release
gate `revc79-release-gate.txt` 1,021 B SHA256
`33ca7d1358b0ab7a05fae1e12e34d7f8591dd237f75b4401bbc1c19eddc84595`, stamp
`'Dec 25 2026 20:16:16 UTC'`, git SHA `f5440b4e...`, normalized loadable
SHA256 `048ec5eb5e931f8d67c52a0a9d5cd5907fb4df9ff4393c4eba00d335eb4c01c6`.
All **13 first-pass gates passed cleanly** on this ELF and **6 extra
garage/toyrace repeats (3 each) were also clean** (`exitCode=0`, 0 fault
markers, `Shutdown complete` 1, expected autotest quit/gameplay outcome):
HD replay frames=477/4 player_peds/3 partner_peds/GenericSave OK/quicksave;
garage respray on player 2/released; hideout 16/17/18/25 open/full; KOTH
player 1 +$1000; toyrace baseline and driven player 3 +$1000; dance-off 65
hits/+$1130; smuggling delivered 4+4+4 crates/wall back; cops & robbers
delivered; Cop Shift clean spawn `base=0.870 z=14.642 t=176762`/case
open/lost leash/siren off/wall back. The REVC-78 transient shutdown-only
teardown faults (`memset+0xbc PC 0x8045ee74` garage, `KThrQueueBlock
thread.c:250 PC 0x803ba8f8` toyrace) did not recur on N79; historical
other-lane logs had no matching PC patterns, so no source change was made.
`revc79-log-manifest.txt` 5,469 B SHA256
`af35bae514ecc5cab8fe9a1ef09ca349b3529fb88f4dcbb355edcd6373944d90` (30 logs,
43,868,162 B); `revc79-evidence.txt` 19,195 B SHA256
`1dbd890312d985202044735a51c178f04fd6f880ef54c67f92b3fd0944eae34a`;
`revc79-gates-evidence.txt` 9,361 B SHA256
`3981b5ea2a4e1e03b07a085d9c44bc73aa4c1470af725c5060f94caffeaf6c5f`.

**Host tests, mutation audit, SD and cleanup.** All 23 host tests exit 0,
`count 23 failed 0` (`revc79-tests-fix3.txt` 2,650 B SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`).
Mutation audit `revc79-mutate.py`: **34 mutants - 33 killed, 1
proven-equivalent survivor, 0 unproven** (`N13_decode_signed_shift`: signed
right shift only sign-extends bits discarded by the `0x1FFF` mask; every
32-bit input decodes identically). Three weak source pins found on the first
audit run (dropped `|=`, culprit initializer, missing player fallback) were
strengthened, after which all 19 `Garages.cpp` mutants are killed; results
`revc79-mut-results.json` 12,385 B SHA256
`c74e7c3d385cba1ca8fa0a3691bd969fd30df853214e10690438f9d45ca4532e`, log
`revc79-mut.log` 6,440 B SHA256
`1c12647b35840012f09398b0822e41d9d9030be86b895d873e0d9e752b3952df`. SD
restored through `revc73-restore-sd.py` and verified with
`revc58-check-sd.py`: `/APPS/REVC/input-script.txt` 1,088 B
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`;
`/APPS/REVC/autotest.txt` 5 B
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`. No
Dolphin process used this profile (only other lanes' Ballanced/Tekken
`tkdr-check-a.dol` and `n871_dolphin`/`tstacer` processes were present); all
30 `dolphin-revc56-revc79-*.log` files, four `revc79-diag-*.elf` copies
(150,419,272 B) and `revc79-mut/` were removed after manifest/evidence
extraction (`revc79-cleanup.txt` 805 B SHA256
`7d9031ce4481c029d06b030719344d01475dbd5a8108629404e2afca4717d3ae`). Not
covered: real Wii hardware/audio; property purchase/`CHANGE_GARAGE_TYPE`/
`main.scm`; script/cheat and `MakePlayerSafe(true)` callers; valid runtime
plane models (none reachable: Skimmer 190 is boat, DeadDodo 181 fails in
`GetWheelPosn`, `MI_DODO=-2` sentinel; RC Baron 194 covered); garage
`GARAGE_CRUSHER` (dead branch, crane collection run directly); stored timers
for `CARBOMB_TIMED`/`CARBOMB_ONIGNITION*`/detonated remote
`CARBOMB_NONE`; non-player rigger identity (player slots 0..3 only); old-save
file round-trip beyond bit-layout/unit tests; real-hardware transient
teardown faults. Full details and hashes in
`docs/REVC-79-STATE-FUSE-SWEEP.md`.

## REVC-80: Wii audio-stack audit, stream loop/pause/routing fixes and release gates

**Four real release-affecting defects found and fixed in `WiiAudioStream`;
decoder/streaming/cache/SFX paths audited clean; release rebuilt and 13 gates
passed.** (1) `SetLoop(true)` on a finished stream did not resume it
(`restart` required `m_playing`, which `Service` clears at EOF), and on a live
tail called `BeginVoice()` mid-tail; `SetLoop` now clears the EOF/finish flags
and only resumes a finished, started stream with timer/start position reset,
letting `Service`/`FillBuffer` seek and append behind a live tail. (2)
`Pause(true)` before `StartPrepared` was dropped (early return on
`!m_playing`), so the mission-audio path `PauseStream(TRUE, slot+1)` before
`StartPreloadedStreamedFile(slot+1)` started speech audibly and armed the
Wiimote speaker; `Pause` now records `m_paused` and `StartPrepared` starts the
voice paused (`ASND_PauseVoice(...,1)`) without remote routing. (3) A failed
`ASND_SetVoice` in `StartPrepared` left `m_routed` and the `WiiSpeaker` call
active; it now calls `WiiSpeakerEndCall()` and clears `m_routed`. (4)
`FillBuffer` trimmed a 1..3-byte tail to zero without a loop `Seek(0)` retry,
so a looping stream stopped permanently; both decode passes now trim to whole
frames before the zero/retry test. Fix commit
`58416a58a635208a64702ccc72a303dfb2215b48` (parent
`e990f8c16415c5dd3433de837fc71faaee4cd15f`, 7 files, +1,229/-20:
`WiiAudioStream.cpp` +42/-20, `tests/wii_audio_test.cpp` +1,092, five
`tests/audio_stub/` headers +95). Audited clean (table in docs): MPEG/WAV
decoder (close ordering, header/rate/channel checks, RIFF/chunk/WAV block
checks, IMA ADPCM step/sample clamps, whole-block rounding, truncated/
zero-length rejection), stream ring buffers/underrun restart/position
clamp/cleanup, `WiiAudioStreaming` length cache and volume/pan math,
`WiiSfxCache` budget/LRU/pin/evict/shutdown, `sampman_wii` bank/ped/mission
bounds, voice steal/free, loop callback, cache acquire/release ordering and
`Terminate` order, and `AudioManager`/`MusicManager`/`AudioLogic` callers.
Four low-risk observations (duplicate-`fmt ` ADPCM scratch leak on malformed
WAV, cutscene preload inheriting a previous stream-0 loop flag, >32 KB IMA
block returns 0, cache no checksum) are recorded without shipped-path fixes.

**Host tests and mutation audit.** New `tests/wii_audio_test.cpp` includes
`WiiAudioStream.cpp` with mocked ASND/decoder/speaker (`tests/audio_stub/`):
**203 checks, 0 failures** on the fix (`revc80-tests-final.txt` 2,730 B SHA256
`7becbbd4445595ff9bebc616b545971d4a63a6e58135ec9723db5f0d46cbb79e`; all 24
test files exit 0, `count 24 failed 0`); the same test against pre-fix
`WiiAudioStream.cpp` fails **31** checks (`revc80-tests-old-baseline.txt`
2,198 B SHA256
`35212f3412e9cb7c0dbcaf7d9f87e943131a3bcf359a7c9e94d7d459c3c6f58e`).
Mutation audit `revc80-mutate.py`: **31 mutants - 31 killed, 0 survivors, 0
equivalents** (9 `StartPrepared` pause/route, 4 `Pause`, 12 `SetLoop`, 6
`FillBuffer`; results `revc80-mut-results.json` 17,938 B SHA256
`b6bb92a7efdebc300f1289c097ac98f6537a9ce6360d79f97c819f55d28c9d47`, log
`revc80-mut.log` 6,432 B SHA256
`86ac52de310b70d4457e232016313585214fe17c4a3e674f9321ee292fb70636`).

**Release rebuilt from `58416a58`.** ELF `build-wii-release/src/reVC.elf`:
**37,522,132 B**, MD5 `637EE8C961D94C035E21FC7F66C61FAA`, SHA256
`35c6e75b34dbb143c93b3381d44df69eeb54f02f8cc48edb277c421d22cec2bf`; DOL
**5,453,648 B**, MD5 `187566E8BFDEF92DE405C06A43631DAC`, SHA256
`9c99e2de1973f77b328f66ea9d316ebf7a724bfdb633a31c0341db5c583566bb` (ELF
+228 B, DOL +128 B, loadable 5,453,348 B +96 B vs REVC-79); release gate
`revc80-release-gate.txt` 968 B SHA256
`ae0d171a8fc10f155bb8a5306725726c96229a94677a6aa0d02a4fef134d1e12`, stamp
`'Dec 25 2026 22:15:15 UTC'`, git SHA `58416a58a635208a64702ccc72a303dfb2215b48`,
normalized loadable SHA256
`f27920424ce96beef799e0d3d57e6a8a272fe32cfbf7d46036b3692f009d68bd`, `__wrap_
symbols: 0`, no `WII memguard`; build log `revc80-build-release-final.log`
1,209 B SHA256
`5dacde41943e5e500381e800229c3be44d98c3aa8a4f748f0c3b93a35943b78a`.

**Release gates, audio evidence, SD and cleanup.** All **13 gates passed** on
the clean `58416a58` ELF (same 13 input pairs; 0 fault markers, `Shutdown
complete` 1, expected autotest quit and gameplay outcomes): 11 passed on the
first pass (`hd`, `garage`, `hideout4`, `idx0`, `idx3`, `idx6`, `koth`,
`toyrace`, `toyrace-driven`, `danceoff`, `smuggling`; console
`revc80-gates-console.log` 9,478 B SHA256
`12da141df73a396a373cc539cee2ebd3041311caa8b7db4056720e623c69a884`). At
22:53:23 an external cleanup reset profile `dolphin-profile-revc27`
(Config/Wii and the ten earlier gate logs); cnr/copshift launches sat hidden
with empty logs until the profile config was rebuilt (SD path
`F:/opencode_tmp/reVC-sd-39.img`, logging, `SIDevice1..3=6`, Wiimote1
Source=1/Extension=Nunchuk). `cnr` (137.7 s, 1,071,921 B SHA256
`b0a931db97b56519c4653934d5660792972395c21d75d0ef7ca68e2eefbcafec`) and
`copshift` (265.2 s, 2,301,276 B SHA256
`bbcee8cb0afba15997fadfcd6be881a9cdfc7a3883bc7d93cce10787b0b7ad69`) then
passed, and the ten lost-log gates were rerun on the same ELF (retained logs
for all 13; one second-pass `idx6` attempt hung in Dolphin `Core::Stop` after
a clean game exit/0 faults and was repeated cleanly at 100.6 s). Bounded
release audio fixture `revc80-audio-fixture.txt` (1,088 B SHA256
`b078c1a4084282e9be1225d467425ccb65b8bceaa121c2a5a068fdf8e9fad285`,
`1 030` autotest SHA256
`994b1655e9b3bf3384e05250276a0a967d8ed879cbee31db58da5995cb4b05b6`): exit
0, 53.8 s, 1,004,575 B log SHA256
`34ec42a950b5af86fb66641d77c2df31d16eb184a7a8ebb9288771cbce1d3435`, 0
faults, clean shutdown; `chan=0 probe=0` speaker shot/static/ring/wake/call,
`WII speaker: ready`, `first clip streaming bytes=300`, call begin 32000
Hz/1500 ms/4900 B, `first call streaming`, 22050 Hz/900 ms/3100 B, `hcar
model=145 seated=1 inVeh=1`, 59.9 fps (`revc80-audio-evidence.txt` 3,907 B
SHA256 `e8677d80bb92b19a7c00858120268ec6334f03c34624c5210cbf8e852a646414`).
The four fixed transitions are covered by the host test/mutation audit because
release `CREATE_LOG=1` compiles out `WII_AUDIO_TRACE_LOG`. SD restored
(`revc73-restore-sd.py`) and verified (`revc58-check-sd.py`):
`input-script.txt` 1,088 B
`37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`;
`autotest.txt` 5 B
`ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`
(`revc80-sd-verify.txt` 577 B SHA256
`a3aaf1af84c5e1a3db25fd328f1e545d424438b8234384059b2791124be7d482`). No own
Dolphin remained; 14 gate logs (21,238,300 B) plus `dolphin.log` (1,850,538
B), `D:\PortalData\temp` revc80 scratch (108 files, 11,053,132 B) and temp
`revc80-mut/`/`revc80-tests/` scratch were removed (`revc80-cleanup.txt`
3,002 B SHA256
`98eef76a1d2335d5f73fcc3b1cfce621496953604b079bb3304f4a3dd7936f7a`;
`revc80-log-manifest.txt` 2,532 B SHA256
`72d2eb022b0646ca0a21bef05a120b9a44b8255e918135842a68bb697336cc74`;
`revc80-gates-evidence.txt` 18,083 B SHA256
`301d81882d1f138e9ab3bfc404d88d882166e80a726dbb9cb1e3a25048246611`;
evidence manifest `revc80-evidence-manifest.txt` 39 files, 3,798 B SHA256
`adbf0215c5c35c077daabf7f0d431ee221d5f8e1f8a21ad81d07592f9b059c14`). Not
covered: real Wii hardware/audible audio/real Wiimote speaker; malformed
duplicate-`fmt ` WAV; IRQ timing vs `StopVoice`; property
purchase/`CHANGE_GARAGE_TYPE`/`main.scm`; save/replay content validation
beyond the gates; non-Wii audio backends. Full details and hashes in
`docs/REVC-80-WII-AUDIO-STACK-AUDIT.md`.

## REVC-81: Wii preload loop-flag fix, streaming host test and release gates

**One real release-affecting defect found and fixed in `WiiAudioStreaming::Preload`; adjacent streaming/caller paths audited clean; release rebuilt and 13 gates passed.**  The Wii streaming backend kept a per-stream loop flag in `m_loops[]`.  Radio/ambient music sets it true via `SetStreamedFileLoopFlag(TRUE)` in `MusicManager::ServiceTrack`; `ChangeMusicMode(MUSICMODE_CUTSCENE)` stops the previous stream without clearing the backend flag, and `PreloadCutSceneMusic` preloads the cutscene track on stream 0 without calling `SetStreamedFileLoopFlag(FALSE)`.  Pre-fix `WiiAudioStreaming::Preload` called `Open`, which applied `m_streams[stream].SetLoop(m_loops[stream])`, and `StartPreloaded` re-applied it, so a cutscene preload after a looping radio/ambient track was prepared and started looping instead of playing once.  OAL (`CStream::Open` sets `m_nLoopCount = 1`) and Miles (`AIL_set_stream_loop_count(..., 1)`) preload one-shot streams, and no caller of `PreloadStreamedFile` (cutscene music, mission/police speech on streams 0/1) wants a looping preload.  Fix commit `2535d31ccd77554e2e664305a49bd7ad9aa8799b` (parent `47b603edf24463d4eae8f6602d69798bf5cc9f64`, 3 files, +674: `WiiAudioStreaming.cpp` +6, `tests/audio_stub/crossplatform.h` +8, `tests/wii_audio_streaming_test.cpp` +660) clears `m_loops[target stream]` at the top of `Preload` before `Open`/`Prepare`; a later explicit `SetLoop(true)` before `StartPreloaded` still loops.  Audited clean: normal `Start`/`Open` loop application, stream/track bounds and MP3-player rejection, `Stop`/`Pause`/`SetLoop`/volume/pan/remote-call routing, decoder init/shutdown ordering and cache read/write validation, `sampman_wii` stream wrappers and all preload/start callers, and the REVC-80 `WiiAudioStream`/decoder/SFX-cache code (unchanged).  Remaining low-risk observations are still not changed: duplicate-`fmt ` ADPCM scratch leak on malformed WAV, >32 KB IMA block treated as end-of-stream, length-cache checksum absence, and ASND IRQ timing versus `StopVoice` on hardware.

**Host tests and mutation audit.**  New `tests/wii_audio_streaming_test.cpp` includes `WiiAudioStreaming.cpp` whole against a recording `WiiAudioStream` fake and stubbed decoder/cache hooks (plus a minimal `tests/audio_stub/crossplatform.h` `fcaseopen` mapping and a local minimal `common.h` typedef block): **73 checks, 0 failures** on the fix (`revc81-newtest-fixed.txt` 63 B SHA256 `b37b975d5fc6e84887f5f1752466b549fce8d482383a44ffb9ecab37561f239e`; all 25 test files exit 0, `count 25 failed 0`, `revc81-tests-final.txt` 2,829 B SHA256 `59379c29abb2a015a811c36380b33095f9cbc865ccb4b7d3edd5bd6ff94b970f`).  The same 73-check test against pre-fix `WiiAudioStreaming.cpp` fails **14** checks (`revc81-newtest-baseline.txt` 1,246 B SHA256 `0be23a1a28da7ffaddf95015ba2ab75cae4bbadd285109749a4ba6ccb4e6ef2a`); the pre-change 24-file host baseline is `revc81-tests-before.txt` 2,730 B SHA256 `7becbbd4445595ff9bebc616b545971d4a63a6e58135ec9723db5f0d46cbb79e`.  Mutation audit `revc81-mutate.py`: **11 mutants - 11 killed, 0 survivors, 0 proven equivalents** (drop reset, set true, wrong/next/all-stream reset, stream-0-only/nonzero-only reset, reset after open/prepare, cutscene-only/non-cutscene-only reset; fresh baseline for every mutant; results `revc81-mut-results.json` 9,563 B SHA256 `01608b8c0cec63c856947d7ca77f03389aac63b5758390c7bba85f16f8895e53`, log `revc81-mut.log` 3,788 B SHA256 `34219159eca6c7bece98346938eba1bc2087b54783ee1c9c31f4b9b198f9f186`).

**Release rebuilt from `2535d31c`.**  ELF `build-wii-release/src/reVC.elf`: **37,522,172 B**, MD5 `3D2F2F4C7B754FF1996488A20605C42C`, SHA256 `29c193bb13ac8f686c8a722d292934ce12ab192957045ed3ec830021df9c9899`; DOL **5,453,648 B**, MD5 `31C140063A9E3983CA109EFAFBF4CFC0`, SHA256 `01b3c4ab187fd34326096cf996782f6d4acbcafe87e64ee315745cebf9fe8b18` (ELF +40 B, DOL size unchanged, loadable 5,453,360 B +12 B vs REVC-80).  Release gate `revc81-release-gate.txt` 968 B SHA256 `25cc68a814e83f75a1edb5020b7598b7b810a73c93fda18e08f7ef20f114e375`, stamp `'Dec 26 2026 01:47:38 UTC'`, git SHA `2535d31ccd77554e2e664305a49bd7ad9aa8799b`, raw loadable SHA256 `52c90f2c3243ca47923cdfccb53b29985e72dfa4df3a10915421a71d03c025d4`, normalized loadable SHA256 `399af5411542ae0253a304b70794dcff3f589486156af08ce6f463d909176160`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc81-build-release-final.log` 1,212 B SHA256 `2396c12778e0401b773ddbeaf56046581808d427efe3f7dd9062640040c6a529`.

**Release gates, SD and cleanup.**  All **13 gates passed** on the clean `2535d31c` ELF (same 13 input pairs; every final run `exitCode=0`, 0 fault markers, `Shutdown complete` 1, expected autotest quit/gameplay outcome, `WII init: DMAudio done` present): `hd` 193.3 s, `garage` 168.9 s, `hideout4` 206.4 s, `idx0` 112.7 s, `idx3` 79.9 s, `idx6` 77.1 s, `koth` 189 s, `toyrace` 282.5 s, `toyrace-driven` 232.3 s, `danceoff` 234.9 s, `smuggling` 425.9 s, `cnr` 115.7 s, `copshift` 220.7 s (`revc81-gates-console.log` 1,092 B SHA256 `083b00dc749e916db6aced3ecb0d89b35d63c5e28a961bd1db56ca685e31126d` for hd; `revc81-gates-console-rest.log` 12,918 B SHA256 `ce92eb4ebe25937219ac9fcaa006b1388ab29601472b6b60baa9bc54eb90ad27` for the rest; evidence `revc81-gates-evidence.txt` 17,338 B SHA256 `244c217122221ab5e1183ae1199d49d7db3868fb2160f0ee104f51e9e887b2cc`).  Twelve passed on their first completed attempt.  `toyrace-driven` hit host Dolphin teardown stalls on two attempts after reaching the expected rc-race outcome with 0 game faults: first `Shutdown complete` logged but process lingered (`killed=True`, 1,860,249 B log SHA256 `5dcee045...`), second stopped in `Core::Stop` without `Shutdown complete` (`killed=True`, 1,877,874 B log SHA256 `37acf00e...`; the immediate SD restore raced the terminating Dolphin handle and was redone manually after confirming no own process).  A retry with the same hidden muted harness and `PostCloseSeconds=120` passed cleanly (`exitCode=0`, 232.3 s, 1,836,422 B log SHA256 `78446b1e377018b2932d04eb14684df8ac756ddbd4942c72e5e28c146163733e`).  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` after every run (including the failed teardown attempts and passing retry); final `revc81-sd-verify.txt` 577 B SHA256 `a3aaf1af84c5e1a3db25fd328f1e545d424438b8234384059b2791124be7d482`: `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No own Dolphin remained; profile `Logs` was removed after `revc81-log-manifest.txt` (14 logs, 22,038,705 B, SHA256 `8d2cabb3a6f5bf24c9d11382bbc74b6427e59c34b7c7a4d14a6e4c2cd1b6ffc5`); temp/opencode scratch removed (53 files, 8,094,707 B) and `D:/PortalData/temp` had no `revc81*` entries; `revc81-cleanup.txt` 2,966 B SHA256 `0ec67f4f4cf2ef9a1d2163e6d9b0b30d742ac7584ebda1212f171ec45f942201`; compact evidence manifest `revc81-evidence-manifest.txt` 39 files, 3,810 B SHA256 `58a1f87809bb6407a08d6ca0909722b7d9a9b957489ca8a2f62bdbc89c29603a`; profile config/Wii backup retained (`revc81-profile-config-backup.zip` 11,180 B SHA256 `406c4a1eb7e45a5c23fe6fb52e70bf37770eb9a08a3ad35ffe06b9711da66a23`).  Not covered: real Wii hardware/audible audio/real Wiimote speaker; none of the 13 gameplay gates enters a radio-loop-then-cutscene preload, so the fixed transition rests on the host test/baseline/mutation audit; malformed duplicate-`fmt ` WAV; >32 KB IMA block; length-cache checksum; ASND IRQ timing vs `StopVoice`; non-Wii audio backends; save/replay content validation beyond the gates.  Full details and hashes in `docs/REVC-81-WII-PRELOAD-LOOP-FIX.md`.

## REVC-82: Wii length-cache checksum/transactional load, host test and release gates

**One real audio-cache integrity defect found and fixed in `WiiAudioStreaming::LoadLengthCache`/`WriteLengthCache`; release rebuilt and all 13 gates passed on their first completed attempt.**  The Wii audio length cache `audio/wii_sound.cache` had only an 8-byte magic, version and count header; the 1,224 cached track durations had no checksum, and `LoadLengthCache` read directly into `m_lengths` before validation finished.  A corrupt or torn cache could therefore supply arbitrary track lengths (e.g. one flipped byte changed a cached 2000 ms track to 2001; a flipped trailing byte gave 16781439), and a cache that was *rejected* as truncated still left its already-read prefix in `m_lengths`, so `GetLength` returned partial cached values (`4000`) without opening a decoder.  `MusicManager::SetStartingTrackPositions`/`GetTrackStartPos` take `% m_nLength` for radio/ambient tracks, so a corrupt zero length can also reach a modulo-by-zero crash path.  Fix commit `8f8a0613ffb9013c64f8f03e27ca7164cf83919f` (parent `baee6ae36102fdea408030d0e181748d2031893c`, 2 files, +344/-6: `src/audio/WiiAudioStreaming.cpp` +23/-3, `tests/wii_audio_streaming_test.cpp` +321/-3) bumps `LengthCacheVersion` to 2 and writes an FNV-1a 32-bit checksum over all `count * sizeof(uint32)` length bytes; `LoadLengthCache` reads lengths into a local array, requires magic/version/count/all lengths/trailing checksum, and only then copies into `m_lengths` and marks the cache loaded.  Any rejected/truncated/legacy-v1/torn cache returns false with every entry left `InvalidLength`, so the normal `GetLength` decoder rescan runs and rewrites a valid cache.  Audited clean: writer one-shot/length-complete gating, `Initialise` reset/fallback ordering, cache path, REVC-81 preload loop fix and prior streaming/SFX/decoder code (unchanged).  Remaining low-risk observations are still not changed: duplicate-`fmt ` ADPCM scratch leak on malformed WAV, >32 KB IMA block treated as end-of-stream, ASND IRQ timing versus `StopVoice` on hardware, and no fsync/atomic-rename on cache write (a torn write is detected on next boot and repaired by rescanning).

**Host tests and mutation audit.**  `tests/wii_audio_streaming_test.cpp` was extended with a per-track `FakeLengthDecoder`, configurable cache path and temporary `revc82-test.wii_sound.cache` helpers (valid round-trip with 0 decoder creates; corrupted first length, trailing checksum byte, last length; truncated cache; legacy v1 cache): **114 checks, 0 failures** on the fix (`revc82-newtest-fixed.txt` 64 B SHA256 `bf4b429f307d8a8162d8007b4000df131fd3a0e6e225ebec2dfe85f2ee94a5e5`; all 25 host test files exit 0, `count 25 failed 0`, `revc82-tests-final.txt` 2,830 B SHA256 `0c21b8e6140acddaea3ea242d4d7e1247c3146efbf85c5aaa280505fb9a98403`).  The same 114-check test against pre-fix source fails **10** checks (`revc82-newtest-baseline.txt` 975 B SHA256 `6590d8ac310f7c08eb49ff1462d5eca405352fbf3fcedb9eeb7f77f9fe4644f5`); the 25-file pre-change host baseline at `baee6ae3` is `revc82-tests-before.txt` 2,829 B SHA256 `59379c29abb2a015a811c36380b33095f9cbc865ccb4b7d3edd5bd6ff94b970f` (identical to REVC-81 final).  Mutation audit `revc82-mutate.py`: **14 mutants - 14 killed, 0 survivors, 0 proven equivalents** (drop/invert/zero checksum validation, read into `m_lengths`, checksum `m_lengths` vs read buffer, drop/partial `memcpy`, drop checksum `fread`, wrong count, prefix-only hash, skip last word, write drop/zero/wrong-count checksum; fresh baseline for every mutant; results `revc82-mut-results.json` 7,428 B SHA256 `41cf0434600788024444103b68afe01f3ddd603be10893e4acd74fb5f780ddde`, log `revc82-mut.log` 4,901 B SHA256 `bc0983c240a0628275a75b998e424c67f7c067eda8c4b06ed8eb6ef47da99c83`).

**Release rebuilt from `8f8a0613`.**  ELF `build-wii-release/src/reVC.elf`: **37,523,736 B**, MD5 `E5578C01FC38F3A3C17641C8554FAA19`, SHA256 `7558ba4ddf70338640d282568342dd2a3d28f72e239c2a084fe12ea888c53056`; DOL **5,453,840 B**, MD5 `ADBE08F6F0C8BADD73E28AD1C637822D`, SHA256 `6b2ffb741e0c075c5ea54ed88c8f1f4f5e9dda55bfe6dd54177f9ac4e0b95847` (ELF +1,564 B, DOL +192 B, loadable 5,453,548 B +188 B vs REVC-81).  Release gate `revc82-release-gate.txt` 968 B SHA256 `b12f6d0344689c121c41b98795cb5fe4264b341b6abdbae308d89748a14ffa4a`, stamp `'Dec 26 2026 02:53:45 UTC'`, git SHA `8f8a0613ffb9013c64f8f03e27ca7164cf83919f`, raw loadable SHA256 `da25f52700381abecf53c3e49b0a71cf4276f51b3530267dd2c263aeca048659`, normalized loadable SHA256 `00d2d3d704841d164693d11b12e3a74183d9db2d836a8da96468dde94672b512`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc82-build-release-final.log` 1,212 B SHA256 `fa90debc8b670375fc40b65c878316fd68ca9992d51ee70665e84a6d006e311a`.

**Release gates, SD and cleanup.**  All **13 gates passed on the clean `8f8a0613` ELF, each on its first completed attempt** (same 13 input pairs as REVC-77..81; every run `killed=False exitCode=0`, 0 fault markers, `Shutdown complete` 1, expected autotest quit/gameplay outcome, `WII init: DMAudio done` present): `hd` 207.8 s, `garage` 155.3 s, `hideout4` 170.4 s, `idx0` 123.5 s, `idx3` 82.8 s, `idx6` 90.6 s, `koth` 171.7 s, `toyrace` 250.8 s, `toyrace-driven` 254.2 s, `danceoff` 175.6 s, `smuggling` 445.2 s, `cnr` 134.4 s, `copshift` 338.3 s (2,600.6 s total; no teardown stalls, hangs or retries).  Records: `revc82-gates-console.log` 13,772 B SHA256 `05336c3cbf66d342de511251ae675969fc51503f40bf08240e9b44c7e12b0006`, `revc82-gates-summary.txt` 6,032 B SHA256 `53cfaf970655e968f7d70c7d213f313f71a365c474d3cfd3a660e229f4f82153`, `revc82-gates-evidence.txt` 16,000 B SHA256 `e4ceb74dd08c318520c40ef300ef9f458abefd66f34b997fa20cab3c20bcde75`.  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` after every run and finally (`revc82-sd-verify.txt` 1,052 B SHA256 `547a98c29cd8332ad3150370a8c79a6fe12ddac65f8d83095c01f57e250c1d7e`): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No own Dolphin remained; profile `Logs` removed after `revc82-log-manifest.txt` (14 logs, 24,956,080 B, SHA256 `7b3a9fd20e3f93e6f2d39d0ba5bb3efa83ff0d807320fd8690c1d6fc6bc21c7c`); temp/opencode scratch removed (60 files, 10,366,311 B: `revc82-mut/` 59 files and `revc82-probe.exe`) and `D:/PortalData/temp` had no `revc82*` entries; `revc82-cleanup.txt` 2,819 B SHA256 `4ea8d2365af9c17ac0e9db41736c13f5660ddc51aa133c88f3ce9519b7c114d2`; compact evidence manifest `revc82-evidence-manifest.txt` 34 files, 3,175 B SHA256 `5b7b63bf164fd695aad03f6e279b4f513d338be720d5dcd44e635c1f2b2c0f6b`; profile config/Wii backup retained (`revc82-profile-config-backup.zip` 11,180 B SHA256 `32d670b01ca282ebd57820d81586b37ae50e83547e6298a2168a909ab090419a`).  Not covered: real Wii hardware/audible audio/real Wiimote speaker; none of the 13 gameplay gates installs a corrupt/torn `audio/wii_sound.cache` on the emulated SD card, so cache rejection/rescan and the version-2 checksum rest on the host test, pre-fix baseline and 14 mutants; no fsync/atomic-rename on cache write (torn writes are detected next boot and repaired by rescan); malformed duplicate-`fmt ` WAV; >32 KB IMA block; ASND IRQ timing vs `StopVoice`; non-Wii audio backends; save/replay content validation beyond the gates.  Full details and hashes in `docs/REVC-82-WII-AUDIO-CACHE-VALIDATION.md`.

## REVC-83: Wii IMA ADPCM large-block streaming, duplicate `fmt ` scratch cleanup and release gates

**Two real decoder defects found and fixed in `WiiWavDecoder`; release rebuilt and all 13 gates passed on their first completed run.**  Scope was the two decoder observations left open by the REVC-80 audit and carried in the REVC-81/82 limits.  (1) `WiiWavDecoder::Decode` sized IMA ADPCM output in whole blocks (`capacity / (m_samplesPerBlock * frameSize)`); for a valid mono block with `blockAlign >= 8196` (or stereo `blockAlign >= 8200`) one block decodes to more than the 32,768-byte stream buffer, so `blocks` was zero on every call, `Decode` returned 0, and `WiiAudioStream::FillBuffer` treated that as end of stream (silent stream, instant finish, loop retry).  (2) `WiiWavDecoder::Open` overwrote `m_adpcmBuffer` with `malloc(m_blockSize)` for each ADPCM `fmt ` chunk without freeing the previous scratch, so a WAV with two ADPCM `fmt ` chunks leaked the first buffer (and ADPCM-then-PCM kept it alive).  Fix commit `4bcf136e85871c779c892aa5e2a52400eaf20984` (parent `5bce8fc60037ecc010753c3b08b7b27aaab25e9b`, 3 files, +808/-36: `src/audio/WiiAudioDecoder.cpp` +86/-36, `tests/audio_stub/mpg123.h` +58, `tests/wii_audio_test.cpp` +664) makes IMA decoding incremental across `Decode` calls: per-channel IMA state, block frame cursor `m_imaFrame` (0 = no active block) and group/nibble cursors `m_imaGroup`/`m_imaGroupSample` survive calls, a block larger than capacity is emitted over as many calls as needed (including the 2-byte mono / 4-byte stereo tail), capacity remains able to continue into the next block, `consumed` advances per block read and stops at `m_dataSize` so trailing chunks are ignored, `maxFrames == 0` leaves state untouched, `Tell` reports the partially emitted block position, and `Seek`/`Close` reset the partial-block state.  `Open` now frees and nulls `m_adpcmBuffer` at the start of every `fmt ` chunk before parsing the replacement.  Audited clean: standard 1024-byte stereo blocks, PCM and ADPCM-then-PCM decode, trailing-chunk boundary, capacity clamping, existing RIFF/format/seek/cleanup checks, and the unchanged REVC-80/81/82 stream/streaming/speaker/`sampman_wii` code (the stream now receives data where it previously got a spurious EOS); MPEG code was not changed.  Remaining low-risk observations not changed: ASND callback/thread IRQ timing versus `StopVoice` on hardware, REVC-82 cache-write fsync/atomic-rename, malformed WAV with an invalid format after a valid ADPCM `fmt ` still rejected (now without leaking scratch), and MPEG decode/seek/close not newly exercised.

**Host tests and mutation audit.**  `tests/wii_audio_test.cpp` now includes `src/audio/WiiAudioDecoder.cpp` whole with the new minimal `tests/audio_stub/mpg123.h` stub, renamed decoder exported hooks, tracked `malloc`/`free`/`memalign` wrappers with double-free detection, padded output buffers, an independent IMA reference decoder, and temporary `revc83-wav-*.wav` files: **286 checks, 0 failures** on the fix (`revc83-newtest-fixed.txt` 54 B SHA256 `faa0133a8f9068ca18e562ea20332cb34a14086b6ee8469c30aa301a4c89db9a`); the same test against pre-fix source fails **27** checks (`revc83-newtest-baseline.txt` 1,838 B SHA256 `1133bdcb95e105d31eec6883ba632afb3f06950a0e8603b42f8af2e8bf96c003`): large mono/stereo first decode=0, partial `Tell=0`, zero/mismatched content, plus duplicate-ADPCM live allocs=3 (expected 2), leaked=1 after `Close`, and ADPCM-to-PCM live allocs=2 (expected 1).  All 25 host test files pass, `count 25 failed 0` (`revc83-tests-final.txt` 2,830 B SHA256 `5187abcc7ac9337430ab163e30179bd363f3e44a6cbe9b4ebfbb135a40eb39a3`; `wii_audio_streaming_test` still 114/0; pre-change baseline `revc83-tests-before.txt` 2,830 B SHA256 `0c21b8e6140acddaea3ea242d4d7e1247c3146efbf85c5aaa280505fb9a98403`).  Mutation audit `revc83-mutate.py`: **23 mutants - 23 killed, 0 survivors, 0 proven equivalents** (fresh baseline compile/run per mutant; drop fmt free/null/free, old whole-block sizing, tiny-capacity guard, consumed increment, data-end guard, header frame count/marker, group start/pointer/strides/nibble/sign/clamps/advance, seek/close frame reset, Tell partial/block-index/frame; results `revc83-mut-results.json` 17,954 B SHA256 `2b113dd8b9d972c48325bdea20e31cbbb515334bc05d9fbd478926c450843685`, log `revc83-mut.log` 5,853 B SHA256 `1b25f0a94c5d52604d1a39ffe8766775981c593682891dc118f214ba2cf37db9`).  One candidate mutant (`packed` without `& 0x0F` for the even nibble) passed and was removed from the curated set as a proven semantic no-op because `decodeImaSample` reads only bits 0-3; it is not counted as a survivor or equivalent.

**Release rebuilt from `4bcf136e`.**  ELF `build-wii-release/src/reVC.elf`: **37,524,376 B**, MD5 `C46D679534724FC2B0DD691837B1ECE8`, SHA256 `9ddf1b0c5a5d4044b4c995f4278dddfc2a2aff4b5699438bd2e155193555e710`; DOL **5,454,032 B**, MD5 `C5B6D4898B1514A73FA48880C5AB30F8`, SHA256 `e5e681eb86be0775e6477ccae24b84065586f9897bcc95393062b47d82a05af3` (ELF +640 B, DOL +192 B, loadable 5,453,764 B +216 B vs REVC-82).  Release gate `revc83-release-gate.txt` 968 B SHA256 `0c56ac52003735a8b82526960fa17cb65ea4ed26eb1222989d229b95f2770c98`, stamp `'Dec 26 2026 03:58:41 UTC'`, git SHA `4bcf136e85871c779c892aa5e2a52400eaf20984`, raw loadable SHA256 `a50431345f60d38689975239a714d8c839012e15248f4d211892c40162c76349`, normalized loadable SHA256 `2ac591cf64c969080334a922aa95ce8055664f813bc4c5a06bad983b6723f1c8`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc83-build-release-final.log` 1,210 B SHA256 `ebe1bbb3990685149f4acb825755630c1b7de44ff5c86da420b54187aef0ee7d`.

**Release gates, SD and cleanup.**  All **13 gates passed on the clean `4bcf136e` ELF, each on its only completed run** (same 13 input pairs as REVC-77..82; every run `killed=False exitCode=0`, 0 fault markers, `Shutdown complete` 1, expected autotest quit/gameplay outcome, `WII init: DMAudio done` present): `hd` 240.3 s, `garage` 167.0 s, `hideout4` 176.2 s, `idx0` 113.3 s, `idx3` 109.7 s, `idx6` 110.0 s, `koth` 164.5 s, `toyrace` 243.9 s, `toyrace-driven` 227.4 s, `danceoff` 221.3 s, `smuggling` 378.2 s, `cnr` 114.0 s, `copshift` 214.5 s (2,480.3 s total, no gate retry, no teardown stall).  The first runner batch was cancelled by a session rate limit after nine gates (`hd`..`toyrace-driven`) had completed, immediately after `revc83-run-toyrace-driven.txt` was written and before its final console record and post-run SD step; `toyrace-driven` itself exited cleanly with the complete 1,841,474-byte log.  On resume the shared SD baseline was restored and verified first (`revc83-sd-resume-check.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, exit 0) before the remaining four gates (`danceoff`, `smuggling`, `cnr`, `copshift`) ran.  Records: `revc83-gates-console.log` 8,513 B SHA256 `2948b6022158a2b2129911f30e13445968d62209b49accec82e900f83690fc1b`, `revc83-gates-console-rest.log` 4,402 B SHA256 `81916b6774c9e2f0529a4096186f32bc997a535ec84d028b2931a2bd2f099c45`, resumed-gates summary `revc83-gates-summary-danceoff-smuggling-cnr-copshift.txt` 1,896 B SHA256 `0c6cc3d42c06a896e173676e6f94380aaa23dfe484f21be84dad1e188aed8f28`, evidence `revc83-gates-evidence.txt` 16,474 B SHA256 `d15c521d75142c49b8dd3c21516e7a59d24797bf1331a53aa1a5ee8fb297873b`.  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` after every normal run, on resume and finally (`revc83-sd-verify.txt` 1,052 B SHA256 `547a98c29cd8332ad3150370a8c79a6fe12ddac65f8d83095c01f57e250c1d7e`): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No own Dolphin remained; profile `Logs` removed after `revc83-log-manifest.txt` (14 files, 22,320,537 B, SHA256 `19e5bf2120c7b8543d9485f0e83acbf00bc11a3d6d986849b34f2d97f7ef8092`; 13 gate logs 20,085,826 B plus `dolphin.log` 2,234,711 B copy of `copshift`); temp/opencode scratch removed (124 files, 17,933,745 B: `revc83-mut/` 119 files 17,204,657 B, `revc83-baseline/` 4 files 409,747 B, `revc83-probe.exe` 319,341 B) and `D:/PortalData/temp` had no `revc83*` entries; `revc83-cleanup.txt` 3,876 B SHA256 `1d25e9715ee8574c1aee66562d10df7d7cf1c25936e61314545b229b6b9c1f7f`; compact evidence manifest `revc83-evidence-manifest.txt` 37 files, 3,506 B SHA256 `fea95ea390bb1fc6d714e7dba03aeff6655376ede5fe5d03cead6de152bae68c`; profile config/Wii backup retained (`revc83-profile-config-backup.zip` 11,176 B SHA256 `89876b5a3c9baae113a31672dbf4e8084d3ad03a78dfbafe49dddf39d756e9a3`, no restore needed).  Not covered: real Wii hardware/audible audio/real Wiimote speaker; none of the 13 gameplay gates loads a >32 KB IMA block or duplicate-`fmt ` WAV, so the two fixes rest on the 286-check host test, pre-fix baseline and 23 mutants rather than a gameplay gate; malformed WAV/ADPCM input acceptance/trailing-chunk handling and standard-block regression are host-test only; MPEG code unchanged; ASND IRQ timing vs `StopVoice`; REVC-82 cache fsync/atomic-rename; non-Wii audio backends; save/replay content validation beyond the gates.  Full details and hashes in `docs/REVC-83-WII-IMA-DECODER-BLOCKS.md`.

## REVC-84: Wii audio length-cache atomic write, validation and release gates

**One real cache-write defect found and fixed in `WiiAudioStreaming::WriteLengthCache`; release rebuilt and all 13 gates passed in one uninterrupted first batch.**  Scope was the remaining cache-write observation left open by the REVC-80 audit and carried in the REVC-82/83 limits.  Pre-fix `WriteLengthCache` opened the final `audio/wii_sound.cache` path directly with `fcaseopen(WiiUserCachePath(LengthCacheFilename), "wb")`, truncating any existing valid cache before the new bytes were known to be writable; checked only the five `fwrite` returns, ignored `fclose`, did not `fflush`/`fsync`, published directly with no temp+rename, and set `m_lengthCacheWritten = true` and logged success whenever `fwrite` succeeded even if `fclose` failed.  A short write, flush/close failure or power loss could therefore destroy or leave a torn version of the previously valid cache (REVC-82's checksum only detects/rejects a torn cache on the next boot and rescans; the old valid cache was already lost).  Fix commit `fa03323eff2757defbc44c4f597a473c1020a065` (parent `f97d0c4100b0296ccf9b8fc7d3c7b7b03d8da2c9`, 2 files, +371/-7: `src/audio/WiiAudioStreaming.cpp` +24/-3, `tests/wii_audio_streaming_test.cpp` +347/-4) calls `WiiUserCachePath` once into `finalPath` (the helper returns a static 192-byte buffer), builds `finalPath + ".tmp"` in a local 256-byte buffer with `snprintf` and rejects overlong paths, opens the temp `"wb"`, checks all five writes, then requires `fflush == 0`, `fsync(fileno(file)) == 0`, checked `fclose == 0` and `rename(tempPath, finalPath) == 0` before setting `m_lengthCacheWritten` and logging success; any failure removes the temp, leaves the existing final cache byte-for-byte untouched, logs failure and does not mark the cache written.  Public API unchanged; the source includes `<unistd.h>` and a strict-ANSI `fileno` declaration; host MinGW `rename` replaces an existing target and the Wii release link resolves `fsync`/`rename` through libfat `f_rename`/`f_sync`.  Audited clean: REVC-82 cache format/checksum/transactional load, `Initialise`/`GetLength` one-shot write callers, `WiiUserCachePath` static buffer, and the unchanged REVC-80/81/82/83 decoder/stream/SFX/speaker/`sampman_wii`/preload code.  Remaining low-risk observations not changed: real Wii hardware/audible audio/Wiimote speaker; ASND IRQ timing vs `StopVoice`; malformed WAV invalid format after valid ADPCM (now without scratch leak); MPEG decode/seek/close; a failed cache publication is not retried in the same session (one-shot behavior unchanged; next boot reloads a preserved valid cache or rescans/rewrites); FAT directory durability across power loss after rename is not hardware-tested.

**Host tests and mutation audit.**  `tests/wii_audio_streaming_test.cpp` was extended with fault-injection wrappers mapped to the production source's `fopen`/`fwrite`/`fflush`/`fsync`/`fclose`/`rename`/`remove` calls only for the include block (undefined immediately afterward; test helpers use real stdio) and temporary `revc84-test.wii_sound.cache`/`.tmp` files: **188 checks, 0 failures** on the fix (`revc84-newtest-fixed.txt` 64 B SHA256 `80fcf46333508ce8a498738f2a001e80597cc99e432297fb3cd63c8cc214c478`).  The same final test against pre-fix source reports **186 checks, 22 failures** (`revc84-newtest-baseline.txt` 2,480 B SHA256 `982ad3977a5bf4f80d19e1794e8925093a549cbb50accadd83bb0cd420dd25fa`; two fixed-path checks are conditional on an observed rename, so only 186 execute on pre-fix): missing `fflush`/`fsync`/`rename` calls, writes/direct targeting of final path instead of temp, temp remaining after rename, and for each of partial 5th `fwrite`, `fflush`, `fsync`, `fclose` and `rename` failure the existing 27-byte sentinel cache was changed (4912/4916 B) instead of preserved.  All 25 host test files pass, `count 25 failed 0` (`revc84-tests-final.txt` 2,830 B SHA256 `bb1d38cb64057631d6d3453bb4b71a689450de906da894c657d5f1e195639284`; pre-change `revc84-tests-before.txt` 2,830 B SHA256 `5187abcc7ac9337430ab163e30179bd363f3e44a6cbe9b4ebfbb135a40eb39a3`).  Mutation audit `revc84-mutate.py`: **16 mutants - 16 killed, 0 survivors, 0 proven equivalents** (fresh baseline compile/run per mutant; open final path, empty suffix, skip/ignore `fflush`, skip/ignore `fsync`, ignore `fclose`, drop/ignore/drop-to-self `rename`, drop temp cleanup, remove final on failure, publish before sync, drop checksum write, temp append, drop `fclose`; restored source SHA256 `e9a16329cf81a03166d35a6642bbeab0cfd3b5acd4d472d2552bd73b5bc46ab8`, test SHA256 `4e50ae39f697ce8bb7bbc4ac735bd023bb4bb367b4041f9f11ccde18976d7e97`; results `revc84-mut-results.json` 11,573 B SHA256 `96bc139fdb5026ea5a42753c40e9f4b477764e398358644490ddc2828b960fdc`, log `revc84-mut.log` 4,511 B SHA256 `e1f61baaba45a2a22d29b7628eac60a1b2e6b1d0000190d7ac96c64e0e94ac74`).

**Release rebuilt from `fa03323e`.**  ELF `build-wii-release/src/reVC.elf`: **37,525,080 B**, MD5 `57F8A78B974466ED23BA79766E4AE4F8`, SHA256 `f977718f597d35f2154ce21e16475b2d002cdd75b93f99506dfa8968c129fc93`; DOL **5,454,288 B**, MD5 `3E47994257EE16AE27358907FBD3E309`, SHA256 `7e9c663bf8c1dd98612a833c9d5b1266c5b2afc76e4f2ef2d1a83f6e2611f281` (ELF +704 B, DOL +256 B, loadable 5,454,000 B +236 B vs REVC-83).  Release gate `revc84-release-gate.txt` 968 B SHA256 `a1b8e2a95ad8d37955fe41b756263dff8abf05a803973e60d74c195de51dead1`, stamp `'Dec 26 2026 13:14:41 UTC'`, git SHA `fa03323eff2757defbc44c4f597a473c1020a065`, raw loadable SHA256 `d3a2b26dcce53cb3ada9da9fee83eb31a5905d5bf32ebb10d0f310cde3ff3f0c`, normalized loadable SHA256 `4c10eb4f7fafeb5b9b18d2c77fe8676892a49bc2c723aa9370defa6c995c0d8b`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc84-build-release-final.log` 1,212 B SHA256 `f14af8d4f3cf34ddbb5765ee5f55feec41e87d45ceedf9db15e34318b91cf30b`.  `RELEASE-IDENTITY.md` and `CHANGELOG.md` were absent from the repo/history before this unit; this unit adds both for REVC-84 and points to `docs/REVC-*.md`/`COOP-REVIEW.md` for prior history.

**Release gates, SD and cleanup.**  All **13 gates passed on the clean `fa03323e` ELF in one uninterrupted runner invocation, each on its only run** (same 13 input pairs as REVC-77..83; every run `killed=False exitCode=0`, 0 fault markers, `Shutdown complete` 1, expected autotest quit/gameplay outcome, `WII init: DMAudio done` present): `hd` 166.2 s, `garage` 148.0 s, `hideout4` 149.0 s, `idx0` 85.5 s, `idx3` 79.5 s, `idx6` 76.8 s, `koth` 153.4 s, `toyrace` 215.3 s, `toyrace-driven` 227.4 s, `danceoff` 153.9 s, `smuggling` 406.7 s, `cnr` 119.2 s, `copshift` 224.5 s (2,205.4 s total; no retry, timeout, hang or teardown stall).  Records: `revc84-gates-console.log` 13,776 B SHA256 `72ca3927e1413b95558aae192f0eaf39fcf6e3fe5c06768bac47ad7dad3d11ea`, `revc84-gates-summary.txt` 6,027 B SHA256 `a495f101489dac1bb084ef207c5b6d4ba33345970d4117b56b14b51f3350a02c`, `revc84-gates-evidence.txt` 15,995 B SHA256 `5b5be86c9f537f86fd102d03a820e26f5337ba4caae98c8dd63cf2d18e1fea0b`.  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` before the runs (`revc84-sd-before.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`), after every run (each console record has `SD_RESTORED_VERIFIED`) and finally (`revc84-sd-verify.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, exit 0): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No own Dolphin remained; profile `Logs` removed after `revc84-log-manifest.txt` (14 files, 22,224,194 B, SHA256 `4ebe48b50e92a1df1155f4efa61a93d2b6611c76ce813536ed47e78cf1e1341d`; 13 gate logs 19,924,406 B plus `dolphin.log` 2,299,788 B copy of `copshift`); temp/opencode scratch removed (75 files, 13,047,444 B: `revc84-mut/` 67 files 12,234,347 B, two local test builds 685,693 B, probe/rename sources+exes 125,855 B, two local build logs 1,549 B) plus 2 `__pycache__` bytecode files and 3 transient evidence-recovery scripts, and `D:/PortalData/temp` had no `revc84*` entries; `revc84-cleanup.txt` 2,891 B SHA256 `3e32af9c966d55264c40261b02b77687da269c061056dc6de1b31c8f88511012`; compact evidence manifest `revc84-evidence-manifest.txt` 35 files, 3,240 B SHA256 `e23d6c1a72f426e7ec14a8eba385fa0259263b9173845b904c4d2bf6ff8446ea`; fresh profile config/Wii backup retained (`revc84-profile-config-backup.zip` 12,560 B SHA256 `307fb2b58a62432a1e148df25e253807f7ce5e27326dcc4468f6481a1c9a35ad`, no restore needed).  Not covered: real Wii hardware/audible audio/real Wiimote speaker; none of the 13 gameplay gates injects a failed/full SD write, flush/fsync/close failure or power loss during the cache write, and none installs a corrupt/torn `audio/wii_sound.cache` on the emulated SD, so the atomic-write/cleanup/reload behavior rests on the 188-check host test, 22-failure pre-fix baseline and 16 mutants rather than a gameplay gate; FAT directory durability across power loss after rename is not hardware-tested; a failed publication is not retried in the same session; malformed WAV/ADPCM acceptance, >32 KB IMA blocks (fixed REVC-83) and MPEG code are not newly exercised; ASND IRQ timing vs `StopVoice`; non-Wii audio backends; save/replay content validation beyond the gates.  Full details and hashes in `docs/REVC-84-WII-AUDIO-CACHE-ATOMIC-WRITE.md`.

## REVC-85: Wii user-track music boost volume, host test and release gates

**One real audio-parity defect found and fixed in `WiiAudioStreaming::ApplyVolume`; release rebuilt and all 13 gates passed (first invocation interrupted during `idx0` recording; resumed cleanly with no gate rerun).**  Scope was the Wii stream-volume parity gap left open after REVC-80..84: `cSampleManager::SetMP3BoostVolume` already stored the in-game user-track "MP3 Boost" setting (0..65) in `m_nMP3BoostVolume`, and the OAL/Miles backends apply it to non-effect music streams as `music = (uint32)(m_nMusicVolume * boostMult + m_nMusicVolume)` with `boostMult = m_nMP3BoostVolume / 64.f` while `MusicManager.GetRadioInCar() == USERTRACK && !MusicManager.CheckForMusicInterruptions()`.  The Wii backend ignored the setting: `ApplyVolume` always used `musicFadeVolume * volume * musicVolume >> 14` for non-effect streams and nothing in `sampman_wii.cpp`/`WiiAudioStreaming.cpp` read `m_nMP3BoostVolume`.  Fix commit `004a57153564e76651eeba3d66440c79ae647c05` (parent `1b0fd58ebf5e408a3e966aadb47bb6b28cba6438`, 4 files, +153/-3: `src/audio/WiiAudioStreaming.cpp` +9/-2, `src/audio/WiiAudioStreaming.h` +5, `src/audio/sampman_wii.cpp` +18/-1, `tests/wii_audio_streaming_test.cpp` +121) adds `uint32_t WiiAudioMusicBoostVolume();`, a file-local `wiiAudioMP3BoostVolume` mirror in `sampman_wii.cpp` (included `MusicManager.h`, reset 0 in the constructor, updated in `SetMP3BoostVolume`) returned only when `GetRadioInCar() == USERTRACK` and there is no music interruption, and applies the same boost scaling in the non-effect branch before the existing `>> 14` fade/master formula and `MAX_VOLUME` clamp.  Effects stream formulas, pan math and `left*2/right*2` mapping are unchanged.  Audited clean: REVC-80..84 decoder/stream/cache/SFX/speaker code, `SampleManager`/`MusicManager` callers of `SetMP3BoostVolume`, and `ApplyVolume` clamp behavior; the `MAX_VOLUME`/ASND ceiling still limits boost at full-scale volume.  Remaining low-risk limits not changed: real Wii hardware/audible audio/Wiimote speaker, ASND IRQ timing vs `StopVoice`, malformed WAV/ADPCM edge cases, >32 KB IMA blocks (fixed REVC-83), MPEG decode/seek/close, cache FAT durability, non-Wii backends, save/replay content validation beyond the gates.

**Host tests and mutation audit.**  `tests/wii_audio_streaming_test.cpp` adds an external `WiiAudioMusicBoostVolume()` test stub (`g_musicBoostVolume`), `scenario_music_boost_wiring` source-text checks of `sampman_wii.cpp` (MusicManager include, stored-volume update, `USERTRACK` condition, interruption guard, active-volume return) and `scenario_music_boost_volume`: **228 checks, 0 failures** on the fix (`revc85-newtest-fixed.txt` 64 B SHA256 `092cd717e65578d8a19199f608100ecb0c656c8ca61f77aafdd35f5b77f990b7`).  The same final test against pre-fix source fails **11** checks (`revc85-newtest-baseline.txt` 1,450 B SHA256 `8ce08bd3432dd15e24a29cc337774c6518a64eb90c8ec9c9a1fbb130f7d02f43`; 228 checks, 11 failures): boost-active all 3 streams `98/98` vs `198/198`, boost-half all 3 `98/98` vs `148/148`, boost-scaled all 3 `48/48` vs `74/74`, boost-pan-left `98/0` vs `198/0`, boost-pan-right `0/98` vs `0/198`; inactive, effects-isolation and wiring checks pass on both.  All 25 host test files pass, `count 25 failed 0` (`revc85-tests-final.txt` 2,830 B SHA256 `56b1142ea40a4b2e1c8c2a61efce6b6957eec50676667f3a88ace212a5675fca`; pre-change `revc85-tests-before.txt` 2,830 B SHA256 `bb1d38cb64057631d6d3453bb4b71a689450de906da894c657d5f1e195639284`).  Mutation audit `revc85-mutate.py`: **18 mutants - 18 killed, 0 survivors, 0 proven equivalents** (fresh baseline compile/run per mutant; old-source baseline reproduced 228 checks 11 failures; drop boost hook, ignore boost, wrong divisor, replace music, always double, off-by-one, inverted/nonzero condition, replace with boost value, linear add, shift 15, fixed boost 64, boost applied to effects, drop MusicManager include, boost state not stored, wrong/inverted/dropped music conditions, return zero; restored source/test hashes `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` `WiiAudioStreaming.cpp`, `2beb3b1876d8dca8171b0e0d151db184b87e4a3cf3bc5411054c40c8612f69db` `WiiAudioStreaming.h`, `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae` `sampman_wii.cpp`, `0ff23cfc6a06bde85872faf367b83b8c075bbc819dab37404aa5dd06b45adb04` test; results `revc85-mut-results.json` 14,251 B SHA256 `cec481f8befd729192b8708e43b35eff5ccd608bdfa9731d316ef5325cb5f811`, log `revc85-mut.log` 4,854 B SHA256 `1fe7e5df64a8cbf254234ecf8b63bf87538f2bdcd4300bc912b5284e464328ad`).

**Release rebuilt from `004a5715`.**  ELF `build-wii-release/src/reVC.elf`: **37,529,212 B**, MD5 `C4E9DF93FD39BD108C6182D878856148`, SHA256 `9ceb3217ca0b7a0318796f905425699ca63cb12be1c7b6fa8ac736de3d540d6f`; DOL **5,454,800 B**, MD5 `408E7FB3BC27DA6AEBE9849D38D5DA47`, SHA256 `5c4acb3e9ed48ec5321d3bc27a12871cc9cf918cbc50c0e0f4d901bf4ad63091` (ELF +4,132 B, DOL +512 B, loadable 5,454,524 B +524 B vs REVC-84).  Release gate `revc85-release-gate.txt` 968 B SHA256 `6f668c2b1b504400c09196fed26cb2eff789e9453c5214bbf8e0df034eddc46f`, stamp `'Dec 26 2026 14:11:39 UTC'`, git SHA `004a57153564e76651eeba3d66440c79ae647c05`, raw loadable SHA256 `f14eed2fe5c6cabd3a40e2177a857cf8e55a7aab6f193d7a9fe556833abb0092`, normalized loadable SHA256 `52f41ca19f86cc3ba0560e7d93bb08f574b07db0c50cb0cf8039fc294cf64712`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc85-build-release-final.log` 1,283 B SHA256 `73eecba070529f5cb51063c079a5b8df8d1e6e36c5c3bd957f5705142bd7be32`.  `RELEASE-IDENTITY.md` and `CHANGELOG.md` (created in REVC-84) are updated for REVC-85.

**Release gates, SD and cleanup.**  All **13 gates passed on the clean `004a5715` ELF, each on its only clean run** (same 13 input pairs as REVC-77..84; every run `killed=False exitCode=0`, 0 fault markers, `Shutdown complete` 1, expected autotest quit/gameplay outcome, `WII init: DMAudio done` present): `hd` 191.9 s, `garage` 140.8 s, `hideout4` 136.7 s, `idx0` 76 s, `idx3` 76.6 s, `idx6` 83.4 s, `koth` 176.7 s, `toyrace` 221.4 s, `toyrace-driven` 218.5 s, `danceoff` 170.6 s, `smuggling` 381.9 s, `cnr` 113.1 s, `copshift` 221.3 s (2,208.9 s total).  The first runner invocation completed `hd`, `garage`, `hideout4` and `idx0`; the host cancelled the background wrapper during `idx0`, and the detached child finished the complete clean `idx0` log and wrote `revc85-run-idx0.txt` but exited before the final `idx0` console record and post-run SD step.  Before resuming, SD was restored via `revc73-restore-sd.py` and verified (`revc85-sd-resume-restore.txt` 883 B SHA256 `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`; `revc85-sd-resume-check.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`), then the remaining nine gates ran cleanly in one batch; `idx0` was not rerun.  Records: `revc85-gates-console.log` 3,333 B SHA256 `ff2dcab0eb44954c5cec611d66267de7066a257200485d23b9dc777e8367510d`, `revc85-gates-console-rest.log` 9,707 B SHA256 `4bebe1cc444ea42584fc996ca33304a9b362347cfd40d17d56054e241871e59b`, resume note 1,735 B SHA256 `dad9964cc55aef88e28c0bcd1e02d09f2ae495aa80a5bd9084ffc4f682f1d29c`, rest summary 4,203 B SHA256 `01536a5bbe57453063d78dc5f98344608620aaa5252256127655048b579959bd`, evidence `revc85-gates-evidence.txt` 17,291 B SHA256 `fc9291275052039fb5ca469f13a5feb55f6c380217b016678cda1e0b0cac18e7`, log manifest `revc85-log-manifest.txt` 1,628 B SHA256 `3861a197d4021adf47732bae57c1045d86300cd8dc6d368f3c276af806b17a9e` (14 files, 21,750,857 B; 13 gate logs 19,678,937 B plus 2,071,920 B `dolphin.log` copy of `copshift`).  SD was restored and verified before the runs (`revc85-sd-before-restore.txt` 883 B SHA256 `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`; `revc85-sd-before.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`), after every recorded run and finally (`revc85-sd-verify.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, exit 0): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No own Dolphin remained; profile `Logs` removed (14 files, 21,750,857 B) after manifest/evidence; temp/opencode scratch removed (recorded 15,460,915 B: `revc85-baseline/` 3 files 408,366 B, `revc85-fixed-test/` 351,098 B, `revc85-mut/` 94 files 14,694,553 B, 3 empty build logs, 1 bytecode file 6,898 B plus one earlier unrecorded bytecode file); `D:/PortalData/temp` had no `revc85*` entries; `revc85-cleanup.txt` 1,709 B SHA256 `2d295094be2c5666946689000a3193fe4fd3bc40f439dc34c8345f9b2fe45fa3`; compact evidence manifest `revc85-evidence-manifest.txt` 39 files, 3,703 B SHA256 `5308cda39eec4d40214b309ac6c8720a12c391596aa80c8997f0167d26eab608`; fresh profile config/Wii backup retained (`revc85-profile-config-backup.zip` 12,573 B SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`, no restore needed).  Not covered: real Wii hardware/audible audio/real Wiimote speaker; none of the 13 gameplay gates selects a user-track radio station in a vehicle while changing MP3 Boost, so the boost wiring/condition and stream formula rest on the 228-check host test, 11-failure pre-fix baseline, 18 killed mutants and release compile rather than a gameplay gate; `MAX_VOLUME`/ASND ceiling limits boost at full-scale volume; ASND IRQ timing vs `StopVoice`, malformed WAV/ADPCM edge cases, >32 KB IMA blocks, MPEG code, cache FAT durability, non-Wii backends and save/replay content validation beyond the gates.  Full details and hashes in `docs/REVC-85-WII-MUSIC-BOOST-VOLUME.md`.

## REVC-86: Wii save failure reporting and FileMgr write errors, host test and release gates

**Three related save-flow defects found and fixed in `FileMgr.cpp` and `PCSave.cpp`; release rebuilt and all 13 gates passed in one uninterrupted run.**  Scope was the Wii save flow: `Frontend.cpp` treats `PcSaveHelper.SaveSlot(slot)` returning zero as success (`if (SaveSlot) ... SaveFailedText()`), `SaveSlot` opens `ValidSaveName`, calls `GenericSave`, and closes; `GenericSave` writes blocks through `PcClassSaveRoutine` and then writes the checksum through `CFileMgr::Write` followed by `CFileMgr::GetErrorReadWrite`.  Pre-fix, `CFileMgr::GetErrorReadWrite` returned only `myfeof(fd)` (a `ferror` line in `myfeof` was commented out), so write errors were never reported; `SaveSlot` returned `false` (=0) on open failure and `0` on close failure (only setting `SAVESTATUS_ERR_SAVE_CLOSE`), and returned `2` on `GenericSave` failure without closing the handle; `PcClassSaveRoutine` ignored the `CFileMgr::Write` return counts for the size header and padded data block and checked only `GetErrorReadWrite`, so short writes without `ferror` were accepted.  Fix commit `9bf9f9c6f2299836b560c424ad8a555b7e1c6efa` (parent `789915b06d4385b2a769de4ac34938547d95a943`, 6 files, +598/-14: `src/core/FileMgr.cpp` +11/-2, `src/save/PCSave.cpp` +15/-12, `tests/wii_audio_streaming_test.cpp` +538, new `tests/audio_stub/Font.h` +8, `Messages.h` +13, `Text.h` +13) adds `myferror(int fd)` and makes `GetErrorReadWrite` return `myfeof(fd) || myferror(fd)`; makes `SaveSlot` record `saved = GenericSave(file)` and `closeResult = CFileMgr::CloseFile(file)` before branching, return `2` on create failure (with `SAVESTATUS_ERR_SAVE_CREATE`), `GenericSave` failure (preserving its error code, always closing the handle) and close failure (setting `SAVESTATUS_ERR_SAVE_CLOSE`), and return `0` only on success; and makes `PcClassSaveRoutine` compare the header write to `sizeof(size)` and the padded data write to `align4bytes(size)` in addition to `GetErrorReadWrite`, setting `SAVESTATUS_ERR_SAVE_WRITE` and recording `ValidSaveName` on either failure.  Audited unchanged: `DeleteSlot`, `PopulateSlotInfo`, `GenericSave` block/padding writes and checksum error check, load-path EOF/size checks, and the Frontend `if (SaveSlot)`/`SaveFailedText()` mapping.  Remaining low-risk observation: `GenericSave`'s final checksum `CFileMgr::Write` still checks only `GetErrorReadWrite`, not the byte count; `DeleteSlot` does not report `DeleteFile` failure; non-Wii save backends were not changed.  Not covered: real Wii hardware/audible audio/real Wiimote speaker, hardware save-power-loss behavior, and gameplay gates with injected SD open/write/close failures.

**Host tests and mutation audit.**  `tests/wii_audio_streaming_test.cpp` includes `../src/core/FileMgr.cpp` and `../src/save/PCSave.cpp` whole with `fopen`/`fwrite`/`fclose`/`feof`/`ferror` mapped to local fault-injection wrappers only for the include blocks (macros undefined immediately afterward; helpers use real stdio), with minimal PCSave stub headers `tests/audio_stub/Font.h`, `Messages.h`, `Text.h` and local PCSave globals/stubs and `SYSTEMTIME`/`eLevelName`/`DeleteFile`.  New scenarios: `scenario_filemgr_read_write_error_detection` (EOF short read still reported, clean write clean, synthetic `ferror` write reported); `scenario_pcclass_save_routine_write_checks` (successful 3-byte block writes 8 bytes, checksum 173, file size 8; short header/data writes with `ferror` clear rejected with `SAVESTATUS_ERR_SAVE_WRITE`; header failure records the save name and stops before the data write; full-count writes with `ferror` set on header or data rejected); `scenario_save_slot_failure_reporting` (success returns 0 with 1 GenericSave/before-save/close and stub payload; missing-directory create failure returns non-zero with `SAVESTATUS_ERR_SAVE_CREATE` and no GenericSave/close; GenericSave failure returns non-zero, preserves `SAVESTATUS_ERR_SAVE_WRITE` and closes once; close failure returns non-zero with `SAVESTATUS_ERR_SAVE_CLOSE` after one close).  On the fix: **282 checks, 0 failures** (`revc86-newtest-fixed.txt` 138 B SHA256 `1f7366532f349205b03a7f8f1057c7c3314c8c4b48e6e2b52eba83bc4a723b1a`).  Same final test compiled against parent-source copies in a temp dir (`revc86-baseline-build.sh` 607 B SHA256 `43a0c81c4cff8986266f10ac98e06e9fef719a1df3e40b10e5cf4e65f61b2175`): **282 checks, 14 failures** (`revc86-newtest-baseline.txt` 1,467 B SHA256 `efba0965ae1c0ecbca3ea0db8aee1167fe7e7a6f092b3472d3feca32562b6706`): write error indicator not reported (1), short header rejected/code/save-name (3), short data rejected/code (2), error indicator on write 1 accepted/code/stop-writes (3), error indicator on write 2 accepted/code (2), SaveSlot create failure returned success (1), GenericSave failure left file open (1), close failure returned success (1).  All 25 host test files pass, `count 25 failed 0` (`revc86-tests-final.txt` 2,905 B SHA256 `1fa70cc86de47d93b1cd78f7aa7787864d4edc58fc96c8e3ec5919bb04c4dc1f`; pre-change `revc86-tests-before.txt` 2,830 B SHA256 `56b1142ea40a4b2e1c8c2a61efce6b6957eec50676667f3a88ace212a5675fca`).  Mutation audit `revc86-mutate.py`: **21 mutants - 21 killed, 0 survivors, 0 proven equivalents** (fresh baseline compile/run per mutant; F01..F05 GetErrorReadWrite/myferror, P01..P08 SaveSlot failure/close paths, R01..R08 PcClassSaveRoutine header/data count/error/code/save-name/padding; restored hashes `FileMgr.cpp` `d2fdcdb8dd6f05ae07ba01cd28e5dc2da7f4ef8a77672ecf3a4cb83da92692b4`, `PCSave.cpp` `89d4cf85baa86046d22b3d06e20cb35f54a93122d610e7c3819d78f804fcb5d8`, test `04e84a4b479e6e1971405aab44b6de6973cdb5524b68526e7d7743ff6ce22d1c`; results `revc86-mut-results.json` 11,470 B SHA256 `9e59db2c7e44f62dafea5e2b1c56bd00f77c0725630b1881c76ec5e6d4833051`, log `revc86-mut.log` 6,933 B SHA256 `e9d2bcdb17042447a9d6bd83febaff4976b26f9c6126aa0eec4b08bccc5bb6f7`).

**Release rebuilt from `9bf9f9c6`.**  ELF `build-wii-release/src/reVC.elf`: **37,530,052 B**, MD5 `6ED5CEC942F5BFA930B6AA96ABB6DA2D`, SHA256 `ad6ed7764e6bf85dab156265248965e04ac7c5f1704b1603fe10f9138c4ef07f`; DOL **5,455,184 B**, MD5 `73466328C22B000997F832A907C2DAE6`, SHA256 `cc937aa4e47d0201059ea3ff2c0e7bd52539509eec08ec5bc87df2a839084c5a` (ELF +840 B, DOL +384 B, loadable 5,454,920 B +396 B vs REVC-85).  Release gate `revc86-release-gate.txt` 968 B SHA256 `be9fa280fafb6219c2f75c59631d86eaf69583b5a74e75e7153adb037abe3b2a`, stamp `'Dec 26 2026 15:08:46 UTC'`, git SHA `9bf9f9c6f2299836b560c424ad8a555b7e1c6efa`, raw loadable SHA256 `41b41d1ff5b4f774f2b0c969277e7344bcdf939246bd646c26375c1ecc193c37`, normalized loadable SHA256 `f1706dc2423605e293e24c47e7e230f4b9e671a80c475c95decdd90113bae9b4`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc86-build-release-final.log` 1,266 B SHA256 `84f4368e9a30732d171fc5f43341408237a4be231eb35263c904104dbbce03f9`.

**Release gates, SD and cleanup.**  All **13 gates passed on the clean `9bf9f9c6` ELF in one uninterrupted runner invocation, each on its only run** (same 13 input pairs as REVC-77..85; fresh private profile `dolphin-profile-revc86` seeded from the REVC-85 config/Wii backup; every run hidden with own PID, `maxVisibleWindows=0`, `killed=False exitCode=0`, 0 fault markers, `Shutdown complete` 1, expected autotest quit/gameplay outcome, `WII init: DMAudio done` present): `hd` 169.3 s, `garage` 137.3 s, `hideout4` 132.9 s, `idx0` 71.8 s, `idx3` 71.8 s, `idx6` 71.3 s, `koth` 159.9 s, `toyrace` 214.7 s, `toyrace-driven` 208.8 s, `danceoff` 148.5 s, `smuggling` 374.4 s, `cnr` 138.8 s, `copshift` 231 s (2,130.5 s total; no retry, timeout, hang, teardown stall or host interruption).  `hd` logged `GenericSave OK totalSize=201728`, quicksave ok=1, load valid=1, and `SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0`; it exercised the normal save path but no gate injects a failed SD open/write/close.  Records: `revc86-gates-console.log` 14,534 B SHA256 `282b53b97f984dc666bc213adbb443a2246cd5a95247ac0f90db7ffa2d0fd41e`, summary `revc86-gates-summary.txt` 6,412 B SHA256 `238639b3991bcdba6d5d09768599d2fce7185ef4c56f826af15335a35de19c14`, evidence `revc86-gates-evidence.txt` 16,663 B SHA256 `35acc7ce2b2f12c217e628b54306ebfe2dcf5fc2119b94677b20c5b963d6dfee`, log manifest `revc86-log-manifest.txt` 1,628 B SHA256 `51513c4c658a0e66acead683b37866b9bac6d207b9cae37772a801b38bcd7782` (14 files, 22,113,460 B; 13 gate logs 19,879,871 B plus 2,233,589 B `dolphin.log` copy of `copshift`).  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` before the runs (`revc86-sd-pre.txt`/`revc86-sd-before.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`; `revc86-sd-before-restore.txt` 408 B SHA256 `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`), after every run (each console record has `SD_RESTORED_VERIFIED`) and finally (`revc86-sd-final-restore.txt` 883 B SHA256 `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`; `revc86-sd-verify.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, exit 0): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No own Dolphin remained (a separate `Dolphin.exe` under `C:\Users\sherv\Desktop\Projects\Ballanced` was not this unit's and was not touched); profile `Logs` removed (14 files, 22,113,460 B) after manifest/evidence; temp/opencode scratch removed (recorded 19,129,082 B: `revc86-baseline-test/` 1 file 377,353 B, `revc86-baseline-src/` 2 files 12,945 B, `revc86-fixed-test/` 1 file 377,403 B, `revc86-mut/` 147 files 18,338,966 B, one empty build log, 3 `__pycache__` bytecode files 22,415 B); `D:/PortalData/temp` had no `revc86*` entries; `revc86-cleanup.txt` 1,929 B SHA256 `6ad8f1059be92c094e679bb70cb45cadd5c9708bcae4a3fa53ddfb51a20e3448`; compact evidence manifest `revc86-evidence-manifest.txt` 39 files, 3,654 B SHA256 `d2073463d8516e20f270e9eeec1ceee2cc7758b3cb6a147a20a9ff030db0e830`; profile config/Wii backup retained (`revc86-profile-config-backup.zip` 12,573 B SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`).  `RELEASE-IDENTITY.md` and `CHANGELOG.md` are updated for REVC-86.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; none of the 13 gameplay gates injects a failed SD open/short write/write error/close failure, so the fixed failure-reporting paths rest on the 282-check host test, 14-failure pre-fix baseline, 21 killed mutants and release compile rather than a gameplay gate; `GenericSave` checksum write return count is not separately checked and `DeleteSlot` does not report `DeleteFile` failure; non-Wii save backends and save/replay content validation beyond the gates; ASND IRQ timing vs `StopVoice`, WAV/ADPCM edge cases, >32 KB IMA blocks, MPEG code and cache FAT durability remain as recorded in REVC-80..85.  Full details and hashes in `docs/REVC-86-WII-SAVE-FAILURE-REPORTING.md`.

## REVC-87: Wii save deletion failure reporting, host test and release gates

**One real save-flow defect found and fixed in `PCSave.cpp`; release rebuilt and all 13 gates passed on the rebuilt ELF (direct DOL `-e` boot attempt timed out before game start and was not accepted as a gate).**  Scope was the remaining save-flow defect left after REVC-86.  `Frontend.cpp` `MENUPAGE_DELETING_IN_PROGRESS` treats `PcSaveHelper.DeleteSlot(m_nCurrSaveSlot)` true as success (`MENUPAGE_DELETE_SUCCESSFUL`) and false as `MENUPAGE_SAVE_CUSTOM_WARNING` with `FES_DEL`/`FES_DEE`; pre-fix `DeleteSlot` called `DeleteFile(FileName);`, ignored the result, cleared `SlotSaveDate[slot]` and returned `true` unconditionally.  On Wii `DeleteFile` is `unlink` (0 success, -1 failure); on Windows it is WinAPI `DeleteFile` (non-zero success, zero failure).  A failed deletion (e.g. SD/FAT error) was therefore shown as successful while the file remained and the cached date was cleared.  Fix commit `501aee19acfdbe49fd39b040b49cc6bbb31bffdf` (parent `d6f891e044d18478bee4b78d0f5bddb8295673d9`, 2 files, +95/-4: `src/save/PCSave.cpp` +14/-1, `tests/wii_audio_streaming_test.cpp` +81/-3) adds `DeleteSaveFile(const char *name)` normalising the platform conventions (`_WIN32`: `DeleteFile(name) != 0`; POSIX/Wii: `DeleteFile(name) == 0`) and makes `DeleteSlot` set `SAVESTATUS_DELETEFAILED8` (existing unused delete-failure status) and return `false` on failure without clearing `SlotSaveDate`; success clears the date and returns `true` as before.  `PCSave.h` and Frontend are unchanged.  Audited unchanged: `SaveSlot`, `PcClassSaveRoutine`, `GenericSave`, `PopulateSlotInfo`, load-path checks and the Frontend false branch.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; none of the 13 gameplay gates deletes a save or injects a failed deletion, so the deletion failure path rests on the host test/baseline/mutation and release compile; the `_WIN32` `DeleteFile` branch is not runtime-tested by the host test; `GenericSave`'s checksum `Write` return count remains unchecked; non-Wii save backends and save/replay content validation beyond the gates.

**Host tests and mutation audit.**  `tests/wii_audio_streaming_test.cpp` now makes the `DeleteFile` stub return `int` like `unlink`, records call count/path and can simulate failure.  New `scenario_save_slot_deletion_reporting`: success creates `revc87-save-delete-GTAVCsf1.b`, seeds `SlotSaveDate[0]`/non-success `nErrorCode`, calls `DeleteSlot(0)` and checks true, `SAVESTATUS_SUCCESSFUL`, one `DeleteFile` call with exact path, date cleared and file gone; failure recreates the fixture, sets the failure flag and date `L"Y"`, calls `DeleteSlot(0)` and checks false, `SAVESTATUS_DELETEFAILED8`, one call with exact path, date unchanged and file still present.  On the fix: **296 checks, 0 failures** (`revc87-newtest-fixed.txt` 138 B SHA256 `dd6c9dd2b7972cfeb00af9514f0217db302d304a3bc652d0f59c97966f9fb258`).  Same final test compiled against parent-source copies in a temp dir (`revc87-baseline-build.sh` 608 B SHA256 `29579836a766f93205172157c4bf70f358b098ba25d3580027fe7386d8cfc985`): **296 checks, 3 failures** (`revc87-newtest-baseline.txt` 400 B SHA256 `a7b7dd23320c7ebd7fd5af53ace402cccfd14448ce9c24b0ed5203d51b95f918`): failed delete returned success, failure code=0 want delete-failed, failed delete cleared slot date; success-path checks passed on both.  All 25 host test files pass, `count 25 failed 0` (`revc87-tests-final.txt` 2,905 B SHA256 `0a3049405d348ddafd7c9edfa9f8ba10fba93f80feaad55c0b49bbeb3d9b015f`; pre-change `revc87-tests-before.txt` 2,905 B SHA256 `1fa70cc86de47d93b1cd78f7aa7787864d4edc58fc96c8e3ec5919bb04c4dc1f`).  Mutation audit `revc87-mutate.py`: **12 mutants - 12 killed, 0 survivors, 0 proven equivalents** (fresh baseline compile/run per mutant; D01..D12 ignore/invert delete result, failure returns true/wrong or missing error code, clear date before delete, miss success clear, success returns false, helper always true/false/inverted, wrong slot number; restored `PCSave.cpp` `c734db34c59809ec5d20f3e280f4ca953b52185b549995560bbb170adb7ddc67`, test `4ff065bb103dcd60643a9520c4bf8503d54fb12612434a955a4f66792761a710`; results `revc87-mut-results.json` 8,015 B SHA256 `3eb9e8beb13bf1abf49e0fda0f1e49c4a5354918a1f7ccdacde4d5b97669840e`, log `revc87-mut.log` 4,058 B SHA256 `ea60af9458ff91a1bb48017973a47437841c55038421f997aebd378426c6e6d4`).

**Release rebuilt from `501aee19`.**  ELF `build-wii-release/src/reVC.elf`: **37,530,348 B**, MD5 `BB0F303A51C448C9A2A66DF2E289BA39`, SHA256 `724afdc329d6facdc0fa41d92c50279709c628096f3d79b3d3fb3bcf98d59ba5`; DOL **5,455,248 B**, MD5 `B0336401700C5707310000CA4B0B9DDC`, SHA256 `eb9237491877d2dde21886d54437bcd8f46141d23b8e72378c59462edb97d97d` (ELF +296 B, DOL +64 B, loadable 5,454,972 B +52 B vs REVC-86).  Release gate `revc87-release-gate.txt` 968 B SHA256 `973755838baf52574d443b06f7de8165b2fa9b16dfb759beb4f6e6663976db65`, stamp `'Dec 26 2026 15:53:52 UTC'`, git SHA `501aee19acfdbe49fd39b040b49cc6bbb31bffdf`, raw loadable SHA256 `ec9a98a12b26841518036155ee63f7f2980a3bc9b318451f4f126dc13a5154df`, normalized loadable SHA256 `fd67a24e1d8024012a4a72610e3ed805030bed37028e357dfbff6a47ad178d2b`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc87-build-release-final.log` 1,200 B SHA256 `61dc2e00787068dbe4451806a253d6e551b72dfef3f76cbf75da402eaa2d89ea`.

**Release gates, SD and cleanup.**  A fresh private profile `dolphin-profile-revc87` was seeded from the retained REVC-85 config/Wii backup; the runner used hidden `-WindowStyle Hidden`, own PID only, `No Audio Output`, `Muted=True`, `Volume=0`, `ConfirmStop=False`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, 250 ms visible-window watcher (`maxVisibleWindows=0` on every accepted run), fault stop check and 120 s post-close grace.  The first invocation pointed Dolphin `-e` at the rebuilt `reVC.dol`; Dolphin's `DolReader` loaded sections but no game output appeared, `maxVisibleWindows=1`, and the 600 s timeout killed it (`killed=True`, empty exitCode).  That failed pre-run attempt is retained (`revc87-dol-boot-hd.log` 2,560 B SHA256 `6aa15f534998acd39d2f40e7d7d16e6868d7aff9c11f779743d9f09873df97a4`; `revc87-dol-boot-hd.txt` 229 B SHA256 `3a1ddfa463c66b2e59c9fbc2057a2300586137c7c9956c54d760baefc676fe07`; note 876 B SHA256 `3f232f2b3502f7626a3cb0fde9778e818d343a49122d26e18c9e2fb0a9e5225e`); SD was restored/verified (`revc87-sd-resume-restore.txt` 883 B SHA256 `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`; `revc87-sd-resume-check.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`) and the 13 gates ran on `build-wii-release/src/reVC.elf` from the same `501aee19` build, each on its only game run, in one uninterrupted invocation (**2,286.2 s total**: `hd` 165.9 s, `garage` 171.2 s, `hideout4` 179.6 s, `idx0` 74.2 s, `idx3` 88.3 s, `idx6` 122.7 s, `koth` 171.7 s, `toyrace` 221.8 s, `toyrace-driven` 216 s, `danceoff` 155.4 s, `smuggling` 386.6 s, `cnr` 113.3 s, `copshift` 219.5 s); every accepted run `killed=False exitCode=0`, `maxVisibleWindows=0`, 0 fault markers, `Shutdown complete` 1, expected autotest/gameplay outcome, `WII init: DMAudio done` present.  `hd` again logged `GenericSave OK totalSize=201728`, quicksave ok=1, load valid=1 and `SaveSlot slot=8 ... handle=1 errno=0` (normal save path only; no gate deletes a save or injects a deletion failure).  Records: `revc87-gates-console.log` 14,542 B SHA256 `e3687399a856843c85060dcd5ce37b0943551a339e362d62689e5c96c43471bd`, summary `revc87-gates-summary.txt` 6,416 B SHA256 `1f01baa9365f2b50d415de14796da6e19bb738f0ca1f7acb2dcfc7ba167868ed`, evidence `revc87-gates-evidence.txt` 16,838 B SHA256 `cd0d828e0f5325f0b151109bd1e70b4fc1dc96f21df401eeeb051f1a6294f8cb`, log manifest `revc87-log-manifest.txt` 1,628 B SHA256 `10c9c9d578c33e1321dac6a81f0611e2ff58cd411e9403dec674878a0be73103` (14 files, 22,253,942 B; 13 gate logs 20,020,247 B plus 2,207,695 B `dolphin.log` copy of `copshift`).  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` before the runs (`revc87-sd-pre.txt`/`revc87-sd-before.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`; `revc87-sd-before-restore.txt` 408 B SHA256 `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`), after every accepted run (each console record has `SD_RESTORED_VERIFIED`) and finally (`revc87-sd-final-restore.txt` 883 B SHA256 `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`; `revc87-sd-verify.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, exit 0): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No own Dolphin remained (separate Dolphin processes under `D:/PortalData/burnout3-Wii` or `C:/Users/sherv/Desktop/Projects/Ballanced` were not this unit's and were not touched); the private profile directory was deleted (58 files, 162,361,187 B including the 14 logs); temp/opencode scratch removed (recorded 11,365,879 B: baseline-test/1 file 380,168 B, baseline-src/2 files 13,375 B, fixed-test/1 file 380,227 B, mut/84 files 10,569,694 B, 2 empty build logs, 3 `__pycache__` files 22,415 B); `D:/PortalData/temp` had no `revc87*` entries; `revc87-cleanup.txt` 2,708 B SHA256 `afa2148b2b28d5c4e805cf802f61da178ccc54590dffe0e84ff407cafd4c31ef`; compact evidence manifest `revc87-evidence-manifest.txt` 43 files, 4,033 B SHA256 `85a278ba84e947f9005227e9e8590d09b213595ac16dd8dbed0aa3fa3af2c060`; config/Wii backup retained (`revc87-profile-config-backup.zip` 12,573 B SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`).  `RELEASE-IDENTITY.md` and `CHANGELOG.md` are updated for REVC-87.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; gates exercised normal save/load, not a save deletion or injected deletion failure; direct Dolphin DOL boot timed out before game start so gates used the release ELF; `_WIN32` `DeleteFile` branch not runtime-tested; `GenericSave` checksum write return count still unchecked; non-Wii save backends and save/replay content beyond the gates; prior REVC-80..86 audio/cache/save limits remain.  Full details and hashes in `docs/REVC-87-WII-SAVE-DELETE-REPORTING.md`.

## REVC-88: Wii save short-write error reporting in FileMgr, host test and release gates

**One real save failure-reporting defect found and fixed in `FileMgr.cpp`; release rebuilt and all 13 gates passed on the rebuilt ELF.**  Scope was the remaining save failure-reporting gap after REVC-86/87.  `GenericSave` in `src/save/GenericGameStorage.cpp` writes the trailing checksum with `CFileMgr::Write(file, &CheckSum, sizeof(CheckSum));` and ignores the return count, relying only on `CFileMgr::GetErrorReadWrite(file)`.  After REVC-86 that helper returns `myfeof(fd) || myferror(fd)`, while pre-fix `myferror` returned only `ferror(...)` and the binary `myfwrite` path returned the `fwrite` item count directly.  A short binary write whose stdio `ferror` indicator stayed clear (for example a partial FAT/device write reported only through the return count) was therefore invisible to `GetErrorReadWrite`; `GenericSave` could log `GenericSave OK` and return true while the checksum was partly written, leaving a truncated/corrupt save.  Fix commit `37c17acdfbbaa6b349178d6dd060baadd2006935` (parent `79bde7759512fc2f7e1f9c1bed564dfefae56ff2`, 2 files, +43/-2: `src/core/FileMgr.cpp` +7/-2, `tests/wii_audio_streaming_test.cpp` +36) adds a per-slot `writeError` flag to `myFILE`, cleared in `myfopen`, set in binary `myfwrite` whenever `fwrite` returns fewer than `n` items, and ORed into `myferror`.  A short save write now makes `GetErrorReadWrite` true even with stdio `ferror` clear, so `GenericSave` reaches its existing `SAVESTATUS_ERR_SAVE_WRITE`/close/trace/false path.  The text-mode `myfwrite` path is unchanged (saves use the binary path); `PcClassSaveRoutine`, `SaveSlot`, `DeleteSlot` and Frontend are unchanged.  Audited unchanged: `GenericSave`'s checksum call site still does not check the `Write` return count directly (the FileMgr flag covers short binary writes); `PopulateSlotInfo` header read count/error and uninitialised stack header on failed read, `ReadInSizeofSaveFileBuffer` read counts and `MakeValidSaveName` remain earlier low-risk observations.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; none of the 13 gameplay gates injects a short SD write, so the fix rests on the host test/baseline/mutation and release compile; the host test exercises `CFileMgr` directly rather than compiling `GenericSave` whole; text-mode writes and `_WIN32` runtime behavior are not separately tested; no direct DOL boot was attempted in this unit.

**Host tests and mutation audit.**  `tests/wii_audio_streaming_test.cpp` already compiles `FileMgr.cpp` whole with local `fopen`/`fwrite`/`fclose`/`feof`/`ferror` fault-injection wrappers.  The new checks in `scenario_filemgr_read_write_error_detection`: (1) open a fixture, force the first write to return 3 of 4 items with `ferror` clear, verify the returned count is 3, `GetErrorReadWrite` is non-zero and close succeeds; (2) reopen the same path cleanly, verify a 4-item write returns 4, `GetErrorReadWrite` is 0 (the remembered error was cleared on open) and close succeeds.  On the fix: **304 checks, 0 failures** (`revc88-newtest-fixed.txt` 138 B SHA256 `5a905fcf7929065125e03e7532f4c4c21ecb6e5d5f71b7b606e59e0489f0950f`).  Same final test compiled against parent-source copies in a temp dir (`revc88-baseline-build.sh` 608 B SHA256 `fdc72e5a41286dc4fe2d03839b3eb81d4ccd546eb58e38a0eefefe9ac4c8e1a3`): **304 checks, 1 failure** (`revc88-newtest-baseline.txt` 227 B SHA256 `d84c149bbfebcaa894c463f554a0298499b7a86297cee0a9f38fc7448366833f`): `filemgr: short write without ferror was not remembered`; the short-write count/close, clean-write and reopen checks passed on both sources.  All 25 host test files pass, `count 25 failed 0` (`revc88-tests-final.txt` 2,905 B SHA256 `fbad0333106ec2858da0bec082475a2bb2de04159254d540805e841c26206657`; pre-change `revc88-tests-before.txt` 2,905 B SHA256 `0a3049405d348ddafd7c9edfa9f8ba10fba93f80feaad55c0b49bbeb3d9b015f`).  Mutation audit `revc88-mutate.py`: **10 mutants - 10 killed, 0 survivors, 0 proven equivalents** (fresh baseline compile/run per mutant; F01 drop short-write flag, F02 flag only zero write, F03 flag clean writes, F04 ignore flag in myferror, F05 AND instead of OR, F06 no reset on open, F07 reset to true, F08 drop ferror, F09 myferror always zero, F10 myferror always one; restored `FileMgr.cpp` `35e2ae874d32688cb7483bfc39d9a7c0f94dcac24bb2873d5d562f7fa8bd12b2`, `PCSave.cpp` `c734db34c59809ec5d20f3e280f4ca953b52185b549995560bbb170adb7ddc67`, test `28fb081356efebde5b7404f37795c106e63bf744faf5175b0fb7b0f8d18a0f11`, `WiiAudioStreaming.cpp` `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` and `sampman_wii.cpp` `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae` unchanged before/after; results `revc88-mut-results.json` 7,036 B SHA256 `a89d48bb91ed9644f383301b967da6363e56f115f2b414403c58b67bf2b05c70`, log `revc88-mut.log` 3,636 B SHA256 `f9142d6e7357a43df6377e1fa18f52a552c72536970167aa0b0b9fbe3c5e180b`).

**Release rebuilt from `37c17acd`.**  ELF `build-wii-release/src/reVC.elf`: **37,530,396 B**, MD5 `D69D5378512F6221AABDEA511030FCAB`, SHA256 `58b109e3bb7dd4c023cd0736bb8e17ba660fbf905476db90fe773ce1318c185b`; DOL **5,455,312 B**, MD5 `8DBDFB54E37C54E256C0682DE1FCE0F0`, SHA256 `b0023655b64ca50cd0fed2871f73654bdbd501cccb5a0627d6c684b753de7a81` (ELF +48 B, DOL +64 B, loadable 5,455,004 B +32 B vs REVC-87).  Release gate `revc88-release-gate.txt` 968 B SHA256 `b05c42c3f5e487a255abf0fe95f747b1b2dada30d8b8083c18d6200edd306794`, stamp `'Dec 26 2026 16:54:02 UTC'`, git SHA `37c17acdfbbaa6b349178d6dd060baadd2006935`, raw loadable SHA256 `50f66a54783db590667ddebd5fdfec62eb2d08c7ba3e8d773e9dc25ea27c991c`, normalized loadable SHA256 `1af6553508a1dfe498354f68a82b62d11fc07405030b48223390edfc8eab7011`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc88-build-release-final.log` 1,201 B SHA256 `62eb934b337b2c58660aca3358a8d58b3205b98c60c694108dca9a021841bf24`.

**Release gates, SD and cleanup.**  A fresh private profile `dolphin-profile-revc88` was seeded from the retained REVC-85 config/Wii backup; runner `revc88-run.ps1` (3,602 B SHA256 `5d4cc5f6de5655861987e0c89b2ac348718bc95a6ab0c922cbd9ddf986f64d98`) used hidden `-WindowStyle Hidden`, own PID only, `No Audio Output`, `Muted=True`, `Volume=0`, `ConfirmStop=False`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, 250 ms visible-window watcher (`maxVisibleWindows=0` on every accepted run), fault stop check and 120 s post-close grace; runner `revc88-run-gates.py` (7,441 B SHA256 `02ceaaa160baf5a97d889a951cb3e230d0e7c1560049222ba5ce0f627ad0d64b`) asserted `killed=False exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and autotest output.  No direct DOL boot was attempted in this unit; the 13 gates ran on `build-wii-release/src/reVC.elf` from the same `37c17acd` release build, each on its only game run, in one uninterrupted invocation (**2,142.3 s total**: `hd` 169.7 s, `garage` 139.2 s, `hideout4` 140.6 s, `idx0` 71.4 s, `idx3` 72.2 s, `idx6` 82.7 s, `koth` 153.3 s, `toyrace` 213.6 s, `toyrace-driven` 213.4 s, `danceoff` 161.9 s, `smuggling` 394.5 s, `cnr` 116.8 s, `copshift` 213.0 s); every accepted run had 0 fault markers, `Shutdown complete` 1, expected autotest/gameplay outcome and `WII init: DMAudio done` present.  `hd` logged `GenericSave OK totalSize=201728`, replay save/load `path=sd:/apps/reVC/replay.rep` and `ended frames=477 player_peds=4 partner_peds=3`, quicksave ok=1, load valid=1 and `SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0`; it exercised the normal save/load path only (no gate injects a short write).  Records: `revc88-gates-console.log` 14,542 B SHA256 `17dc32cfb67f067f4d1f4dc81f6f3273f69f1eb452f85a3d7d2b86c9f8535fd2`, summary `revc88-gates-summary.txt` 6,416 B SHA256 `f80b0434771fd61770e625c86d0e5110272f93d9af3d900c8ff2b8c654855b46`, evidence `revc88-gates-evidence.txt` 16,822 B SHA256 `726413ef6d13fd446935ee73cfcbdad79e504b246288271481c83148855786a2`, log manifest `revc88-log-manifest.txt` 1,628 B SHA256 `caf005a98e7456f31947ee76d21d5f80ae12ab90f812aaa9215a8f08751ff195` (14 files, 23,310,579 B; 13 gate logs 20,487,790 B plus 2,822,789 B `dolphin.log` copy of `copshift`).  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` before the runs (`revc88-sd-pre.txt`/`revc88-sd-before.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`; `revc88-sd-before-restore.txt` 408 B SHA256 `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`), after every run (each console record has `SD_RESTORED_VERIFIED`) and finally (`revc88-sd-final-restore.txt` 408 B SHA256 `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`; `revc88-sd-verify.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, exit 0): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No own Dolphin remained (a separate `Dolphin.exe` under `C:/Users/sherv/Desktop/Projects/Ballanced` was not this unit's and was not touched); the private profile directory was deleted (58 files, 163,407,644 B including the 14 logs); temp/opencode scratch removed (recorded 9,662,164 B: baseline-test/1 file 381,763 B, baseline-src/2 files 13,611 B, fixed-test/1 file 382,275 B, mut/70 files 8,861,876 B, 2 empty build logs, 3 `__pycache__` files 22,639 B); `D:/PortalData/temp` had no `revc88*` entries; `revc88-cleanup.txt` 2,295 B SHA256 `d241731d35d8958d211f721436faffb71ec6fe682f1b50c040a41e31a49f468c`; compact evidence manifest `revc88-evidence-manifest.txt` 38 files, 3,517 B SHA256 `c55a0c43b9546612d1d06aaa23ca82d0d227f476d84a8b020b905b36e714f477`; config/Wii backup retained (`revc88-profile-config-backup.zip` 12,573 B SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`).  `RELEASE-IDENTITY.md` and `CHANGELOG.md` are updated for REVC-88.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; gates exercised normal save/load, not an injected short write; no direct DOL boot attempt (gates used the release ELF); `GenericSave` checksum `Write` return count still unchecked at the call site although short binary writes now reach its error path; text-mode writes and `_WIN32` behavior; `PopulateSlotInfo`/`ReadInSizeofSaveFileBuffer`/`MakeValidSaveName`; non-Wii save backends and save/replay content beyond the gates; prior REVC-80..87 audio/cache/save limits remain.  Full details and hashes in `docs/REVC-88-WII-SAVE-SHORT-WRITE-REPORTING.md`.

## REVC-89: Wii save slot probe header validation, host test and release gates

**One real save-slot probe defect found and fixed in `PCSave.cpp`; release rebuilt and all 13 gates passed on the rebuilt ELF.**  Scope was `C_PcSave::PopulateSlotInfo` in `src/save/PCSave.cpp`: it read the per-slot header with `CFileMgr::Read(file, (char*)&header, sizeof(header));` into an uninitialized local `struct { int size; wchar FileName[24]; SYSTEMTIME SaveDateTime; } header;`, ignored both the read count and `GetErrorReadWrite`, and marked any file whose prefix differed from `TopLineEmptyFile` as `SLOT_OK`, copying `FileName` and later parsing `SaveDateTime`.  A truncated save file, short read or read error therefore left the header partly/wholly uninitialized while exposing undefined slot name/date data (and a corrupt full header month could hit `assert(0)` or an uninitialized `month` pointer in release).  Fix commit `bfe807f4b3b4afcefc9c23a5899079ccc2385d2d` (parent `53fc8d9f8d0d6d53a6fbd4fe5c9cf2dae3663a24`, 2 files, +212/-4: `src/save/PCSave.cpp` +5/-2, `tests/wii_audio_streaming_test.cpp` +207/-2) zero-initializes `header`, captures `headerRead`, and requires `headerRead == sizeof(header)` and a clean `CFileMgr::GetErrorReadWrite(file)`; otherwise it sets `Slots[i] = SLOT_CORRUPTED` without copying a name or calling `CheckDataNotCorrupt`.  Complete valid headers still become `SLOT_OK` and copy the name; a complete `TopLineEmptyFile` header stays `SLOT_EMPTY`.  `PCSave.h`, `FileMgr.cpp`, `GenericGameStorage.*`, `SaveSlot`, `PcClassSaveRoutine`, `DeleteSlot` and Frontend are unchanged.  Audited unchanged: `PopulateSlotInfo`'s month switch still asserts on a full header with invalid month and leaves `month` unassigned in `NDEBUG` builds; `ReadInSizeofSaveFileBuffer` still ignores its `Read` count and relies on `GetErrorReadWrite`; `MakeValidSaveName`, `CheckDataNotCorrupt` and `GenericSave` checksum call-site count remain as earlier observations.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; none of the 13 gameplay gates injects a corrupt/truncated slot header, so the probe fix rests on the host test/baseline/mutation and release compile; the host test uses the configurable `CheckDataNotCorrupt` stub rather than compiling `GenericGameStorage.cpp` whole; no direct DOL boot was attempted in this unit.

**Host tests and mutation audit.**  `tests/wii_audio_streaming_test.cpp` compiles `PCSave.cpp` whole; the `CheckDataNotCorrupt` stub is now configurable by slot mask and records call count/slot/path, and the FileMgr include's `fread` maps to `testSaveIoFread`, which can return a short count while leaving EOF/error clear.  New `scenario_save_slot_probe_header_validation` (22 checks): valid full header at slot 7 is accepted as `SLOT_OK` with name copied and `CheckDataNotCorrupt` called once with the exact slot/path; truncated header file (`sizeof(header)-1`) at slot 0, injected short read with clear EOF/error at slot 3, and full header with `g_saveIoErrorFlag = true` at slot 1 are all rejected as `SLOT_CORRUPTED`, leave the slot name empty and do not call `CheckDataNotCorrupt`; a complete `TopLineEmptyFile` marker at slot 2 stays `SLOT_EMPTY` with no name or `CheckDataNotCorrupt` call.  On the fix: **326 checks, 0 failures** (`revc89-newtest-fixed.txt` 2,698 B SHA256 `b1c70e6c9ec513bb24bdb752220696538ca3acd193f40be242442d7a5d687fdb`).  Same final test compiled against parent-source copies in a temp dir (`revc89-baseline-build.sh` 608 B SHA256 `e811e3a4005a79de605514e215731b106a83299e9cd152a3897f65e35f260a41`): **326 checks, 9 failures** (`revc89-newtest-baseline.txt` 3,558 B SHA256 `6f3ac95a25ab24e06a7c89b169dba2995b86ecf68d86423cdfdd67d5ee50e4ef`): all three rejection groups failed slot state, slot name and `CheckDataNotCorrupt` call checks (3 x 3); valid, fixture-creation and empty-marker checks passed on both sources.  All 25 host test files pass, `count 25 failed 0` (`revc89-tests-final.txt` 5,505 B SHA256 `a994b74ffcd79852910c603e756622d8b7b4b4f3e6a2df924613467fe9f69d6f`; pre-change `revc89-tests-before.txt` 2,905 B SHA256 `fbad0333106ec2858da0bec082475a2bb2de04159254d540805e841c26206657`).  Mutation audit `revc89-mutate.py`: **12 mutants - 12 killed, 0 survivors, 0 proven equivalents** (fresh baseline compile/run per mutant; P01 drop read count, P02 drop error check, P03 accept short read, P04 AND instead of OR, P05 invalid not marked, P06 invalid marked OK, P07 drop marker check, P08 invert marker check, P09 drop name copy, P10 copy name before validation, P11 wrong read size, P12 valid not marked OK; restored `PCSave.cpp` `285debd2c2fbf3a01b5a78508bdb97e0bf6d9b1245f788af0f27de25c578f3f8`, `FileMgr.cpp` `35e2ae874d32688cb7483bfc39d9a7c0f94dcac24bb2873d5d562f7fa8bd12b2`, test `73880bfe8d63446a083c7ce4845345e3d6662130bf84c5926b150b04472f4bfe`, `WiiAudioStreaming.cpp` `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` and `sampman_wii.cpp` `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae` unchanged before/after; results `revc89-mut-results.json` 7,411 B SHA256 `21e016e88960b36e58fd2f8e0e0f301478e03f2932f44a9c38439d2dbe946a95`, log `revc89-mut.log` 4,302 B SHA256 `f541546ab025cfc3e96fb3fff2ea7702069ddf85f9c12dabefe9c39fc778dd16`).

**Release rebuilt from `bfe807f4`.**  ELF `build-wii-release/src/reVC.elf`: **37,530,676 B**, MD5 `8DF67C25E0FF28431081B13B25177C5D`, SHA256 `c25f198d49acb344370eaae78bee80a6abc193fc4a2b5fe8ac40527fc01faa30`; DOL **5,455,312 B**, MD5 `25FB767241154FE04E60CC16BDB27E4E`, SHA256 `a83817f4ca090d45785b8c12c925a497497bfc815b6cee243eb34b5bf52a4087` (ELF +280 B, DOL size unchanged, loadable 5,455,032 B +28 B vs REVC-88).  Release gate `revc89-release-gate.txt` 968 B SHA256 `7d2d23f530cf64645d8bacc68e21cfc0c2e54cfbe5e0b08849138c912944f10c`, stamp `'Dec 26 2026 17:41:17 UTC'`, git SHA `bfe807f4b3b4afcefc9c23a5899079ccc2385d2d`, raw loadable SHA256 `d62677f97950750798c3160f87ffa200327a6fd24e5c68b49140710935c2dbc3`, normalized loadable SHA256 `9672bbf35ef55256a29a9435f4695cf44368a79fec739a3c48d41bc461841725`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc89-build-release-final.log` 1,200 B SHA256 `e9db578f80889369fac96afe75a815f9a96e7325fe64521e1332cf6a4f5ce9fb`.

**Release gates, SD and cleanup.**  A fresh private profile `dolphin-profile-revc89` was seeded from the retained config/Wii backup (`revc89-profile-config-backup.zip` 12,573 B SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`, byte-identical to REVC-88's); runner `revc89-run.ps1` (3,604 B SHA256 `a7589121850449e42697f5c814c6b4bdcd5864e04933f1a980bfd3989e47dd2f`) used hidden `-WindowStyle Hidden`, own PID only, `No Audio Output`, `Muted=True`, `Volume=0`, `ConfirmStop=False`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, 250 ms visible-window watcher (`maxVisibleWindows=0` on every accepted run), fault stop check and 120 s post-close grace; runner `revc89-run-gates.py` (7,443 B SHA256 `895810412df76b269b33f55d16d558be22b9da3c998fea237c0b471c957516ba`) asserted `killed=False exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and autotest output.  No direct DOL boot was attempted; the 13 gates ran on `build-wii-release/src/reVC.elf` from the same `bfe807f4` release build, each on its only game run, in one uninterrupted invocation (**2,187.6 s total**: `hd` 184.8 s, `garage` 170.8 s, `hideout4` 132.6 s, `idx0` 73.1 s, `idx3` 77.6 s, `idx6` 79.6 s, `koth` 169.4 s, `toyrace` 218.7 s, `toyrace-driven` 230.1 s, `danceoff` 149.4 s, `smuggling` 371 s, `cnr` 116.7 s, `copshift` 213.8 s); every accepted run had 0 fault markers, `Shutdown complete` 1, expected autotest/gameplay outcome and `WII init: DMAudio done` present.  `hd` logged `GenericSave OK totalSize=201728`, replay save/load `path=sd:/apps/reVC/replay.rep` and `ended frames=477 player_peds=4 partner_peds=3`, quicksave ok=1, load valid=1 and `SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0`; it exercised the normal save/load probe path only (no gate injects a corrupt/truncated slot header).  Records: `revc89-gates-console.log` 14,546 B SHA256 `36e3c7ad58e9e7a0a8fea8181a2ec1814ebd138baaa6481b3a33544946a17909`, summary `revc89-gates-summary.txt` 6,419 B SHA256 `ca2e532c0489bf20de6672f6467f8255dbf93061b690507814ce8f3247f20d16`, evidence `revc89-gates-evidence.txt` 16,830 B SHA256 `3071704fd61a2cc91486dc5eb5dd8eaec675a7c512c8120594accd7592bddde8`, log manifest `revc89-log-manifest.txt` 1,629 B SHA256 `30dad159e447e7c20349776a7dbb01b12420917847fa2ef13e5004a2fbbf068f` (14 files, 21,780,045 B; 13 gate logs 19,724,471 B plus 2,055,574 B `dolphin.log` copy of `copshift`).  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` before the runs (`revc89-sd-pre.txt`/`revc89-sd-before.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`; `revc89-sd-before-restore.txt` 408 B SHA256 `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`), after every run (each console record has `SD_RESTORED_VERIFIED`) and finally (`revc89-sd-final-restore.txt` 408 B SHA256 `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`; `revc89-sd-verify.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, exit 0): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No own Dolphin remained (separate `Dolphin.exe` processes under `C:/Users/sherv/Desktop/Projects/Ballanced` were not this unit's and were not touched); the private profile directory was deleted (58 files, 161,876,474 B including the 14 logs); temp/opencode scratch removed (recorded 11,662,432 B: baseline-test/1 file 387,611 B, baseline-src/2 files 13,771 B, fixed-test/1 file 387,611 B, mut/84 files 10,850,819 B, 2 empty build logs, 3 `__pycache__` files 22,620 B); `D:/PortalData/temp` had no `revc89*` entries; `revc89-cleanup.txt` 2,379 B SHA256 `9b21cbb934f4e9807b4fde0b946bb12fa0577195e7a80686afff0b5bc7b8a5b4`; compact evidence manifest `revc89-evidence-manifest.txt` 38 files, 3,519 B SHA256 `a08d42279f1ea0f42f755f60ed17ac025043438ded9f0ffa074c8ffc126585bc`; config/Wii backup retained (`revc89-profile-config-backup.zip` 12,573 B SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`).  `RELEASE-IDENTITY.md` and `CHANGELOG.md` are updated for REVC-89.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; gates exercised normal save/load probing, not a corrupt/truncated slot header; no direct DOL boot attempt (gates used the release ELF); host test uses the `CheckDataNotCorrupt` stub not full `GenericGameStorage.cpp`; `PopulateSlotInfo` month switch still asserts/leaves `month` unassigned for a full header with invalid month; `ReadInSizeofSaveFileBuffer`, `MakeValidSaveName`, `GenericSave` call-site count, text-mode FileMgr writes and `_WIN32` behavior; non-Wii save backends and save/replay content beyond the gates; prior REVC-80..88 audio/cache/save limits remain.  Full details and hashes in `docs/REVC-89-WII-SAVE-SLOT-PROBE-VALIDATION.md`.

## REVC-90: Wii FileMgr text-mode write failure reporting, host test and release gates

**One real FileMgr text-write defect found and fixed in `FileMgr.cpp`; release rebuilt and all 13 gates passed on the rebuilt ELF.**  Scope was the text-mode counterpart of REVC-88.  `myfputc` ignored the CR `fputc` result during LF->CRLF expansion, and the text branch of `myfwrite` ignored `myfputc`'s result, checked read-side `feof` instead of write failure, kept writing after a failure, returned the full element count and never set the REVC-88 `writeError` flag.  A failed text write (settings `gta_vc.set`, heap log, etc.) was therefore reported as full success and, if stdio's error indicator stayed clear, `GetErrorReadWrite` also stayed clean.  Fix commit `d4b5be51836af1868aeda751fc8a9174563471de` (parent `902ccaa50eee676b847599620918c8f57b1b50f7`, 2 files, +120/-4: `src/core/FileMgr.cpp` +7/-4, `tests/wii_audio_streaming_test.cpp` +113) makes `myfputc` return `EOF` when the CR `fputc` fails, makes text `myfwrite` break on `myfputc(...) == EOF`, set `writeError` when `i != n`, and return the completed element count `i / elt`.  `myferror` already ORs `writeError` and `myfopen` already clears it; clean text writes still expand LF to CRLF and binary writes are unchanged.  Audited unchanged: `PCSave` REVC-89 probe fix, earlier save observations (`PopulateSlotInfo` invalid-month switch, `ReadInSizeofSaveFileBuffer`, `MakeValidSaveName`, `GenericSave` checksum call-site count), and all streaming/SFX/decoder code.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; none of the 13 gameplay gates injects a text-write failure, so the fix rests on the host test/baseline/mutation and release compile; the host test injects `fputc` returning `EOF` with stdio error flag clear (real libc usually also sets ferror, though the old code still returned full count and continued writing); host test compiles `FileMgr.cpp` directly; no direct DOL boot was attempted in this unit.

**Host tests and mutation audit.**  `tests/wii_audio_streaming_test.cpp` now maps FileMgr's `fputc` to `testSaveIoFputc`, which can fail a configured call by returning `EOF` with or without setting the test error flag.  New `scenario_filemgr_text_write_error_detection` (23 checks): clean `"A\nB"` text write returns 3, reports no error, makes 4 fputc calls (A, CR, LF, B) and writes 4 bytes `"A\r\nB"`; CR-byte failure on call 2 with error flag clear returns 1, sets `GetErrorReadWrite`, stops after 2 fputc calls and writes 1 byte; LF-byte failure on call 3 with error flag clear returns 1, sets `GetErrorReadWrite`, stops after 3 fputc calls and writes 2 bytes `"A\r"`; reopening cleanly clears the remembered error and writes 1 byte.  On the fix: **349 checks, 0 failures** (`revc90-newtest-fixed.txt` 2,698 B SHA256 `7a281e3b1903703de6fafcf20e09ca1d8dda668a0a57b62b1b27946d57fb3933`).  Same final test compiled against parent-source copies in a temp dir (`revc90-baseline-build.sh` 608 B SHA256 `59aafc82967def5fd96f0dd903cb5720aff59bfe6559e3b65e5cf67267e5e4d6`): **349 checks, 8 failures** (`revc90-newtest-baseline.txt` 3,430 B SHA256 `e7eab69952af6a021e6a1ec7dd8a6e4861cc81132fba534667d5a5c3a8f49302`): CR-failure count/error/fputc-calls/file-bytes (4) and LF-failure count/error/fputc-calls/file-bytes (4); clean and reopen checks passed on both.  All 25 host test files pass, `count 25 failed 0` (`revc90-tests-final.txt` 5,505 B SHA256 `32afc878a25eabe755f8e38ace2da165e7b396dc7e836e718ed9feeafe04f7fd`; pre-change `revc90-tests-before.txt` 5,505 B SHA256 `a994b74ffcd79852910c603e756622d8b7b4b4f3e6a2df924613467fe9f69d6f`).  Mutation audit `revc90-mutate.py`: **11 mutants - 11 killed, 0 survivors, 0 proven equivalents** (fresh baseline compile/run per mutant; T01 drop CR failure check, T02 ignore fputc failure, T03 no break on failure, T04 drop short-write flag, T05 flag clean writes, T06 flag always true, T07 return full count, T08 keep feof break, T09 CR failure returns zero, T10 final fputc result ignored, T11 no reset on open; restored `FileMgr.cpp` `e2f56c35cf6634b5f959ebd42efc7dfb97eded5ebc3993525f1a0a83b8506026`, `PCSave.cpp` `285debd2c2fbf3a01b5a78508bdb97e0bf6d9b1245f788af0f27de25c578f3f8`, test `3b7eb82885d7bd7ba26c0cf02fa0f08e0ea370ed968980003e84b50e20e2e975`, `WiiAudioStreaming.cpp` `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6` and `sampman_wii.cpp` `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae` unchanged before/after; results `revc90-mut-results.json` 8,073 B SHA256 `7dbaac499e16cf0145e2185b43e25c3aafa3a7d0c2a3624780342a1911f4c540`, log `revc90-mut.log` 4,030 B SHA256 `65059d73c68fb3b3f6e53120b00346e75f7030ec2f6286c1a1ed2c1a6554047e`).

**Release rebuilt from `d4b5be51`.**  ELF `build-wii-release/src/reVC.elf`: **37,530,636 B**, MD5 `E536EB4894EC645563DEFB16B00B6F1C`, SHA256 `8698e2d6fe24676e7fa5248fa1d7f0b6f423fe3a2bd0efbdbbd4cefcec796766`; DOL **5,455,312 B**, MD5 `C145DBC32A78923E4219F765686D0CD2`, SHA256 `65dcdfef7f2169c3405095fc3f7107d7f0ba496d840615d45927b36ad8ac3f78` (ELF -40 B, DOL size unchanged, loadable 5,455,040 B +8 B vs REVC-89).  Release gate `revc90-release-gate.txt` 968 B SHA256 `826f08a2f10e178ee3f389180a3594692cffc29046db6bb60c27d6b82914497f`, stamp `'Dec 26 2026 18:24:35 UTC'`, git SHA `d4b5be51836af1868aeda751fc8a9174563471de`, raw loadable SHA256 `dfc7643013e1e1ce867b2c09de30551e6e2c666b6a2253bf9f79486352cab4be`, normalized loadable SHA256 `2523226b0412d57e3c5c5547af2c648f6b5d954276d9a90bdd5d21fe51eed344`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc90-build-release-final.log` 1,201 B SHA256 `c42394bc1a65384ecedeb9dc973cbf77177062fa0d2f98762f1b7b0b50e1fb15`.

**Release gates, SD and cleanup.**  A fresh private profile `dolphin-profile-revc90` was seeded from the retained config/Wii backup (`revc90-profile-config-backup.zip` 12,573 B SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`, byte-identical to REVC-89's); runner `revc90-run.ps1` (3,606 B SHA256 `cc68731a98e1b7a9e950d62528d2515f62ce03602cc988ee2946cb649b2cf301`) used hidden `-WindowStyle Hidden`, own PID only, `No Audio Output`, `Muted=True`, `Volume=0`, `ConfirmStop=False`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, 250 ms visible-window watcher (`maxVisibleWindows=0` on every accepted run), fault stop check and 120 s post-close grace; runner `revc90-run-gates.py` (7,445 B SHA256 `f93fcbafdd69b36fa80f4514fb9979ddfa1318a8b780f0a60e721469aa6ab48e`) asserted `killed=False exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and autotest output.  No direct DOL boot was attempted; the 13 gates ran on `build-wii-release/src/reVC.elf` from the same `d4b5be51` release build, each on its only game run, in one uninterrupted invocation (**2,181.9 s total**: `hd` 190.3 s, `garage` 133.6 s, `hideout4` 138.9 s, `idx0` 74.6 s, `idx3` 73.9 s, `idx6` 77.1 s, `koth` 155.9 s, `toyrace` 217 s, `toyrace-driven` 231 s, `danceoff` 168.7 s, `smuggling` 387 s, `cnr` 117.2 s, `copshift` 216.7 s); every accepted run had 0 fault markers, `Shutdown complete` 1, expected autotest/gameplay outcome and `WII init: DMAudio done` present.  `hd` logged `GenericSave OK totalSize=201728`, replay save/load `path=sd:/apps/reVC/replay.rep` and `ended frames=474 player_peds=4 partner_peds=3`, quicksave ok=1, load valid=1 and `SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0`; it exercised the normal settings/save/load path only (no gate injects a text-write failure).  Records: `revc90-gates-console.log` 14,536 B SHA256 `105491aec04baa63ac6461d05fe96ad9e1c283f3ba646dd8d48d4939572c0e51`, summary `revc90-gates-summary.txt` 6,413 B SHA256 `5feee6dcf0c73d3225bae45bf3ada48f85a9f129ef3b641087c2a4b2ded53b35`, evidence `revc90-gates-evidence.txt` 16,830 B SHA256 `a5f488910727c8f2ad5085dba65eb4616d249ed52b6c13635b7a3e045f973c98`, log manifest `revc90-log-manifest.txt` 1,628 B SHA256 `d8514ff77677fccb2b4ce7d347b4aeab18dfdfecbd4b16889a177f42d474e99a` (14 files, 23,230,803 B; 13 gate logs 20,532,694 B plus 2,698,109 B `dolphin.log` copy of `copshift`).  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` before the runs (`revc90-sd-pre.txt`/`revc90-sd-before.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`; `revc90-sd-before-restore.txt` 408 B SHA256 `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`), after every run (each console record has `SD_RESTORED_VERIFIED`) and finally (`revc90-sd-final-restore.txt` 408 B SHA256 `a111ba0d186fde2aef6af2390627166343f46cf769d3690b242634eb7df70992`; `revc90-sd-verify.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, exit 0): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No own Dolphin remained (no process matched the REVC-90 profile/ELF command line; other lanes' Dolphin processes were not touched); the private profile directory was deleted (58 files, 163,338,048 B including the 14 logs); temp/opencode scratch removed (recorded 10,919,252 B: baseline-test/1 file 392,513 B, baseline-src/2 files 13,947 B, fixed-test/1 file 392,513 B, mut/77 files 10,097,650 B, 2 empty build logs, 3 `__pycache__` files 22,629 B); `D:/PortalData/temp` had no `revc90*` entries; `revc90-cleanup.txt` 2,371 B SHA256 `fecc11aa3746967c4b97f8b566a928799b3f355273c8dc3381f1e46029a91a89`; compact evidence manifest `revc90-evidence-manifest.txt` 38 files, 3,519 B SHA256 `c24cd6248d72349fa3808d2dc6c66e85d8cdf95873c4417ac77a10c7f71931f3`; config/Wii backup retained (`revc90-profile-config-backup.zip` 12,573 B SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`).  `RELEASE-IDENTITY.md` and `CHANGELOG.md` are updated for REVC-90.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; gates exercised normal settings/save/load writes, not an injected text-write failure; no direct DOL boot attempt (gates used the release ELF); host test injects `fputc` EOF with clear stdio error flag and compiles `FileMgr.cpp` directly; `PCSave` invalid-month switch, `ReadInSizeofSaveFileBuffer`, `MakeValidSaveName`, `GenericSave` call-site count, `_WIN32` behavior; non-Wii save backends and save/replay content beyond the gates; prior REVC-80..89 audio/cache/save limits remain.  Full details and hashes in `docs/REVC-90-WII-FILEMGR-TEXT-WRITE-REPORTING.md`.

## REVC-91: Wii save-slot probe month validation, host test and release gates

**One real save-slot probe month-handling defect found and fixed in `PCSave.cpp`; release rebuilt and all 13 gates passed on the rebuilt ELF.**  Scope was `C_PcSave::PopulateSlotInfo`, the exact header-read probe hardened in REVC-89.  After the header read and empty-marker check, a non-empty save header was marked `SLOT_OK`, its name copied and `CheckDataNotCorrupt` called without validating `SaveDateTime.wMonth`; the date switch then hit `default: assert(0)` (aborting debug builds, or in the Wii `NDEBUG` release falling through with an uninitialized `month` pointer).  Fix commit `63b1f5734f4b921e9d099073345c2aacfacb07ac` (parent `0d22e66e0b54b34c05482f88abde038df5315945`, 2 files, +88/-5: `src/save/PCSave.cpp` +11/-5, `tests/wii_audio_streaming_test.cpp` +77) rejects `header.SaveDateTime.wMonth < 1 || > 12` as `SLOT_CORRUPTED` before name copy/corruption checking, keeps the empty-marker path unchanged, and makes the switch default defensively mark `SLOT_CORRUPTED` and `continue`.  Valid months 1..12 follow the existing probe/date path; FileMgr text/binary write fixes, deletion behavior and audio/storage code are unchanged.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; no gameplay gate injects an invalid save-header month, so the fix rests on the host test/baseline/mutation and release compile; only the month range is validated (not day/year/time/header tail/save contents); host test compiles `PCSave.cpp`/`FileMgr.cpp` directly with stubs; no direct DOL boot was attempted in this unit.

**Host tests and mutation audit.**  `tests/wii_audio_streaming_test.cpp` adds `scenario_save_slot_probe_month_validation` (13 checks): month 0 fixture -> slot corrupted, name empty, `CheckDataNotCorrupt` 0 calls; month 13 -> same; January (month 1) -> `SLOT_OK`, name copied, `CheckDataNotCorrupt` exactly once on that slot (existing valid-header scenario covers December, month 12).  On the fix: **362 checks, 0 failures** (`revc91-newtest-fixed.txt` 4,258 B SHA256 `6261033e0250d235b4f474e78b5ed9608e5c0ad19acd3decc3893448d6d60040`).  Exact parent-source copies from `git show HEAD~1:src/core/FileMgr.cpp` (`e2f56c35cf6634b5f959ebd42efc7dfb97eded5ebc3993525f1a0a83b8506026`) and `PCSave.cpp` (`285debd2c2fbf3a01b5a78508bdb97e0bf6d9b1245f788af0f27de25c578f3f8`) compiled in a temp tree through `WII_FILEMGR_SOURCE`/`WII_PCSAVE_SOURCE` (`revc91-baseline-build.sh` 617 B SHA256 `77b511df2deae9b527635f906cbe05b3da61bf07e80c2a0c389d1bcef9e32b8d`; build log `revc91-baseline-build.txt` 540 B SHA256 `56327ea94243b1d01fe6d5d2e5e8c9bf5c7c05b5f8e1981632ef62ac5d7a28ba`) give **362 checks, 6 failures** (`revc91-newtest-baseline.txt` 4,739 B SHA256 `890d1a5093b0c8c5897f435d9625339078ecd9fb304c884931fbe772dbf70536`): month 0 slot/name/call-count (3) and month 13 slot/name/call-count (3); fixture-write and January checks passed on both.  All 25 host test files pass, `count 25 failed 0` (`revc91-tests-final.txt` 7,089 B SHA256 `8d3d55bd0d4c7052d142074fc54e49960d29b935c35c83e5db5c75c927b5d724`; pre-change `revc91-tests-before.txt` 5,505 B SHA256 `32afc878a25eabe755f8e38ace2da165e7b396dc7e836e718ed9feeafe04f7fd`).  Mutation audit `revc91-mutate.py` (9,434 B SHA256 `29b4f46d4ab10200e79169ec8306360d33d83e084853ea1aaf61d5af421ea34b`): **10 mutants - 10 killed, 0 survivors, 0 proven equivalents** (`M01_drop_lower_bound`, `M02_drop_upper_bound`, `M03_reject_january`, `M04_reject_december`, `M05_invalid_marked_empty`, `M06_invalid_marked_ok`, `M07_skip_month_validation`, `M08_valid_marked_corrupted`, `M09_validate_month_before_marker`, `M10_accept_month_13`; fresh baseline compile/run per mutant; restored hashes `PCSave.cpp` `8972715d6389cf81b37ddb24c2e0e0c51c36f32036d9027d221a41cdd970e960`, `FileMgr.cpp` `e2f56c35cf6634b5f959ebd42efc7dfb97eded5ebc3993525f1a0a83b8506026`, test `df71a08771b28705cd1a295a5c2ba2a9ebe77fa3aeaa012f689b327a0415ee88`, `WiiAudioStreaming.cpp` `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6`, `sampman_wii.cpp` `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae` unchanged before/after; results `revc91-mut-results.json` 5,149 B SHA256 `fc46f9119f6dc066000ec7fed686ac2b4f6898deabe0da95cbdf8b432c2beb51`, log `revc91-mut.log` 3,421 B SHA256 `21f0aa852e836b5add8c78e9b01a9dbe4fdf6c360f47645d4d5a5c90a49d163b`).

**Release rebuilt from `63b1f573`.**  ELF `build-wii-release/src/reVC.elf`: **37,530,284 B**, MD5 `A507F88083D914F7FCFC0C2F095F2334`, SHA256 `70df714490c1e3c8f603e5c114968f526cca8ace216ab79f7f5c271211871392`; DOL **5,455,152 B**, MD5 `732E087882257051A56010694017FC0E`, SHA256 `e974a799dd67b932ee4c7d979f44b3ef8dfac9d5c667eca778c7965a8a0d6f43` (vs REVC-90: ELF -352 B, DOL -160 B, loadable 5,454,884 B -156 B).  Release gate `revc91-release-gate.txt` 978 B SHA256 `cf94b7cf84b63590552f7e5a51e4e5ef877975397fabccc28a3d8227a23bbd79`, stamp `'Dec 26 2026 19:11:58 UTC'`, git SHA `63b1f5734f4b921e9d099073345c2aacfacb07ac`, raw loadable SHA256 `59d36fdf529ce66a0c8a74ade6bc52cf51687902d3524e8d16ceb3cbc1da95df`, normalized loadable SHA256 `b1c31fea42c5a83f4a03c81b8891d479448dfbc5af5ad53b6570fa152404c029`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc91-build-release-final.log` 1,200 B SHA256 `ba6191d0ddb7529525d4dde6b18a5b94e72fa16acf509a8a5a81fdd91b82ba20`.

**Release gates, SD and cleanup.**  Fresh private profile `dolphin-profile-revc91` was seeded by extracting `revc91-profile-config-backup.zip` (12,573 B SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`, byte-identical copy of the retained REVC-90 backup); runner `revc91-run.ps1` (3,601 B SHA256 `50c8d16382d4112ef7615d68681752ec9b7839d0da1cdb1b24081dce5e9bbf85`) used hidden `-WindowStyle Hidden`, own PID only, `No Audio Output`, `Muted=True`, `Volume=0`, `ConfirmStop=False`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, 250 ms visible-window watcher (`maxVisibleWindows=0` on every accepted run), fault stop check and 120 s post-close grace; runner `revc91-run-gates.py` (7,439 B SHA256 `9f6cc66c0107ffe5a3ef8aee106b7e24c3ba71b0649cf7bb9f995017bcf73f85`) asserted `killed=False exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and autotest output.  No direct DOL boot was attempted; all 13 gates ran on `build-wii-release/src/reVC.elf` from the same `63b1f573` release build, each on its only game run, in one uninterrupted invocation (**2,587.3 s total**: `hd` 382.3 s, `garage` 151.7 s, `hideout4` 151.2 s, `idx0` 188.1 s, `idx3` 110.2 s, `idx6` 95.5 s, `koth` 192.6 s, `toyrace` 222.2 s, `toyrace-driven` 217.7 s, `danceoff` 157.5 s, `smuggling` 376.5 s, `cnr` 123.6 s, `copshift` 218.2 s); every accepted run had 0 fault markers, `Shutdown complete` 1, expected autotest/gameplay outcome and `WII init: DMAudio done` present.  `hd` logged `GenericSave OK totalSize=201728`, replay save/load `path=sd:/apps/reVC/replay.rep` and `ended frames=474 player_peds=4 partner_peds=3`, quicksave ok=1, load valid=1 and `SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0`; this exercised normal save probing/quicksave/load only (no gate injects an invalid month).  Records: `revc91-gates-console.log` 14,552 B SHA256 `834b6f824174e6b855d2e5d3a21619bd0e367058812cc4e86f2fb8de973fd5a1`, summary `revc91-gates-summary.txt` 6,422 B SHA256 `f0af163b6b692dc1e896a66f3b10b0e7079c4e2e0392d838b6a04d99a2143966`, evidence `revc91-gates-evidence.txt` 16,896 B SHA256 `82721736e63ef55c5220d74a2509ee5fc58f81c7074b2ee507575dbd19c3a9d7` (`revc91-gates-evidence.py` 4,802 B SHA256 `8eb71629d8dc09e5534c90c34ccb6b86f40d30667deaa298a5ed6221b51c4823`), log manifest `revc91-log-manifest.txt` 1,629 B SHA256 `d6d1e04835f9a1b356795cda4cd7c7282eb37318174cad7d6ad473dc3669da4d` (14 files 22,164,722 B; 13 gate logs 19,961,900 B plus 2,202,822 B `dolphin.log` copy of `copshift`).  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` before the runs (`revc91-sd-before-restore.txt` 883 B SHA256 `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`; `revc91-sd-before.txt`/`revc91-sd-pre.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`), after every run (each console record has `SD_RESTORED_VERIFIED`) and finally (`revc91-sd-final-restore.txt` 883 B SHA256 `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`, exit 0; `revc91-sd-verify.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, exit 0): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No REVC-91 Dolphin remained (no Dolphin.exe command line matched the REVC-91 profile/ELF; one unrelated Dolphin.exe from another lane was not touched); private profile deleted (51 files, 22,692,751 B including 14 logs); scratch removed (recorded 10,056,913 B: baseline-test 1 file 394,509 B, baseline-src 2 files 13,393 B, fixed-test 1 file 394,723 B, mut 70 files 9,254,288 B, empty fixed-build log); `revc91-baseline-build.txt` 540 B retained; `D:/PortalData/temp` had no `revc91*` entries; `revc91-cleanup.txt` 2,551 B SHA256 `89b9a45d47548ae0eb40c77724c469eb4a5249c35da33361533b4446f6f1d5cd`; compact evidence manifest `revc91-evidence-manifest.txt` 39 files, 3,614 B SHA256 `197e8c006ebf643e993fbe09ff428aaef26ccee17f4d909ffdc610611d348bab`; config/Wii backup retained.  `RELEASE-IDENTITY.md` and `CHANGELOG.md` are updated for REVC-91.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; gates exercised normal save paths but not an injected invalid month; only month range validated, not other `SYSTEMTIME` fields/header tail/save contents; no direct DOL boot attempt (gates used the release ELF); host test compiles `PCSave.cpp`/`FileMgr.cpp` directly with stubs; `ReadInSizeofSaveFileBuffer`, `MakeValidSaveName`, `GenericSave` call-site count, `_WIN32` behavior; non-Wii save backends and save/replay content beyond the gates; prior REVC-80..90 audio/cache/save limits remain.  Full details and hashes in `docs/REVC-91-WII-SAVE-SLOT-MONTH-VALIDATION.md`.

## REVC-92: Wii SFX cache intrusive-LRU native optimization, equivalence/mutation audit and release gates

**Priority shift:** starting with REVC-92, lane work prioritizes deeper decompilation coverage/naming/documentation and performant native reimplementations/optimizations (audio streaming/cache, FileMgr/save, renderer/model/skinning hot paths, data structures/fast paths) over additional defensive validation checks; exactness gates, baseline/mutation evidence and honest limits remain required.  This unit optimizes the Wii SFX sample cache (`src/audio/WiiSfxCache.cpp/.h`, 6 MB budget, `SAMPLEBANK_MAX = 524` entries).  Pre-change `EvictLeastRecentlyUsed` scanned the entire `m_entries` table (all 524 entries, including empty/pinned) on every eviction, comparing serial ages; `Acquire` hit/miss only updated `lastUse` without maintaining eviction order.  Commit `5da08aa08e8d28d0d4b6765c144306615230c6a8` (parent `a65d44ecd0613924c4d52460a5c695c880b2b151`, 3 files, +447/-21: `src/audio/WiiSfxCache.cpp` +57/-18, `src/audio/WiiSfxCache.h` +10/-3, `tests/wii_audio_streaming_test.cpp` +380) replaces the serial scan with an intrusive doubly-linked LRU list embedded in `Entry` (`prev`/`next`, `m_lruHead` oldest, `m_lruTail` newest).  Hit/mismatched-size touch, insert link and eviction unlink are O(1); eviction starts at the oldest resident entry and only walks past pinned entries until the first unpinned one, so the common unpinned eviction no longer scans the whole table.  Public API, entry array allocation, budget accounting, pins, hit/miss/eviction counters, data bytes, `Acquire` failure/mismatch semantics and `Shutdown` cleanup are preserved; mismatched-size resident Acquire still touches recency before returning `NULL`, matching the old `lastUse` update.  No wall-clock or frame-rate claim is made; improvement is structural and pinned by equivalence/mutation audits.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; no controlled wall-clock/frame-time benchmark; eviction still walks pinned resident entries (worst case resident list if all pinned); host test compiles `WiiSfxCache.cpp` directly with a no-op `DCFlushRange` stub/file fixture, not full ASND/sampman; gates do not instrument cache counts/CPU time; no direct DOL boot was attempted in this unit.

**Host equivalence and mutation audit.**  `tests/wii_audio_streaming_test.cpp` includes `WiiSfxCache.cpp` via `WII_SFXCACHE_SOURCE` and adds 42 checks (404 total): `scenario_sfx_cache_lru_order` covers invalid init/budget alignment, hit recency ordering, pin/non-eviction, all-pinned miss failure, pinned-head skip, multiple unlinks/reloads, stats/resident bytes, `Shutdown` reset/reinit and mismatched-size touch; `scenario_sfx_cache_lru_differential` runs 600 deterministic pseudo-random Acquire/Release operations over 12 samples/budget 192 against an independent reference model of the old serial full-scan algorithm, checking success/NULL, data bytes, hits, misses, evictions and resident bytes after every operation.  Exact parent `src/audio/WiiSfxCache.cpp` (`5c009a3f0eab96ea493fe6517aad6a69fd56b8422fa519e94c93a0cd6092223e`, 3,004 B) and `WiiSfxCache.h` (`c1cc6bccf8d9d3af66aff7cd0eb81e08d52cb98a87713e29bb8ca4b9854d4f6e`, 1,020 B) from `git show HEAD:...` were compiled in an isolated temp tree through `WII_SFXCACHE_SOURCE` (`revc92-baseline-build.sh` 499 B SHA256 `1ec0b7f7c9e8597a143d2f655f86b775af0d8edbb5581b024360349b298ffb7f`): parent **404 checks, 0 failures** (`revc92-newtest-baseline.txt` 4,192 B SHA256 `3f966177008f3acdf5f58ff137fab5da5a19443f0331960a08722032df617182`); fixed **404 checks, 0 failures** (`revc92-newtest-fixed.txt` 4,258 B SHA256 `04d6c25f0a31c31a3449ed6e74d9b3c8ea7bc10f615b4afc525ab99918a08384`).  Parent passing is expected for a semantics-preserving optimization; the equivalence differential fails only under broken LRU/list behavior.  All 25 host test files pass, `count 25 failed 0` (`revc92-tests-final.txt` 7,089 B SHA256 `28274189e1573da4dcfe577e6276f2e3c64cce0902d984d622503d0d12947bc3`; pre-change `revc92-tests-before.txt` 7,089 B SHA256 `8d3d55bd0d4c7052d142074fc54e49960d29b935c35c83e5db5c75c927b5d724`).  Mutation audit `revc92-mutate.py` (9,246 B SHA256 `b4e5ecec2d9d535e49019628fddf1e0c8e27bd18b4d0e00dda74c1755afed4ab`): **12 mutants - 12 killed, 0 survivors, 0 proven equivalents** (`M01_evict_from_tail`, `M02_ignore_pins`, `M03_no_touch_on_hit`, `M04_skip_mismatch_touch`, `M05_no_link_on_insert`, `M06_no_unlink_on_evict`, `M07_unlink_head_not_updated`, `M08_unlink_next_prev_not_updated`, `M09_tail_not_updated_on_link`, `M10_no_prev_link_on_insert`, `M11_touch_noop`, `M12_link_prev_wrong`; fresh baseline compile/run per mutant; restored hashes `WiiSfxCache.cpp` `f725a6a3914f8d9a9e3e0af84a383bf92d9d4326a824244279b706ac19bb2ef2`, `WiiSfxCache.h` `d1a4601d374f6bdaf8f86cc5ec8a886702b656b988476cba65a5c2a59a12790f`, test `675eb4cc9315b26ef9be53cfbf476ad5e5b417974c06d009bbb7f3e54e141685`, `FileMgr.cpp` `e2f56c35cf6634b5f959ebd42efc7dfb97eded5ebc3993525f1a0a83b8506026`, `PCSave.cpp` `8972715d6389cf81b37ddb24c2e0e0c51c36f32036d9027d221a41cdd970e960`, `WiiAudioStreaming.cpp` `399fa0a3715d3cebcf67a6907b39386baa367dac07303bae6b8e9994fb563fe6`, `sampman_wii.cpp` `b4c7719893e4b4754fc2ea6a4b41ee7bd88ea715d1a5ea57dd8dacf6e6ed02ae` unchanged before/after; results `revc92-mut-results.json` 13,572 B SHA256 `e597b3a743f13f28273c61e27dc8b9696d035a6578deae50bd2478d81562a350`, log `revc92-mut.log` 4,703 B SHA256 `c398e2c4de4464483b4beab4fc3f6d70d94f4a1b3cf92181b5e1c4a6c89ea7bc`).

**Release rebuilt from `5da08aa0`.**  ELF `build-wii-release/src/reVC.elf`: **37,532,908 B**, MD5 `15B1FF73DD4385E748A95BA5049378D4`, SHA256 `ff7fa6754ceeb643a0bbb0e25fddb7779a265ee13e8c051d6ac77a992e50a294`; DOL **5,455,408 B**, MD5 `9F70D8F41DDC662CB8D69A84D96D1EBB`, SHA256 `15702f76c054ef4e562a82ae4d4b145e9cf03ee39a632edb902a1a66643dd4a1` (vs REVC-91: ELF +2,624 B, DOL +256 B, loadable 5,455,144 B +260 B).  Release gate `revc92-release-gate.txt` 978 B SHA256 `f654e391b0374b544c4abc43bedd91aec7d18ab81e41acfa0652067f6ce67121`, stamp `'Dec 26 2026 20:41:54 UTC'`, git SHA `5da08aa08e8d28d0d4b6765c144306615230c6a8`, raw loadable SHA256 `68dd4bff8fb73aa1030d2df424f2604f2d3e76a002342fbdb7abacf008c07d66`, normalized loadable SHA256 `bd154b829650bfdb7ad3e76f3f616161431f64a4692683a8d1a93ce70de20178`, `__wrap_ symbols: 0`, no `WII memguard`; build log `revc92-build-release-final.log` 1,277 B SHA256 `0e4ffecc6608b50ee990dc9f2ee2ae006e56a3209261fda02413304e985e5e7b`.

**Release gates, SD and cleanup.**  Fresh private profile `dolphin-profile-revc92` was seeded by extracting `revc92-profile-config-backup.zip` (12,573 B SHA256 `3df8030b8c143f1f66c3c5c972b6a89a45960361e62049c793bd05428835549f`, byte-identical copy of the retained REVC-91 backup); runner `revc92-run.ps1` (3,601 B SHA256 `40effb6227cc42e31be99dd2bc6d6fdd903b5adac5df7151224cfb8fe02e86e6`) used hidden `-WindowStyle Hidden`, own PID only, `No Audio Output`, `Muted=True`, `Volume=0`, `ConfirmStop=False`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, 250 ms visible-window watcher (`maxVisibleWindows=0` on every accepted run), fault stop check and 120 s post-close grace; runner `revc92-run-gates.py` (7,439 B SHA256 `6a5c97cfabb3d54c1aa573cf05aff9e7edee5ea93bd5dd0a954bcb37c6295e58`) asserted `killed=False exitCode=0`, `maxVisibleWindows=0`, `faults=0`, `shutdown=1` and autotest output.  No direct DOL boot was attempted; all 13 gates ran on `build-wii-release/src/reVC.elf` from the same `5da08aa0` release build, each on its only game run, in one uninterrupted invocation (**2,855.4 s total**: `hd` 299.1 s, `garage` 223.0 s, `hideout4` 220.2 s, `idx0` 101.8 s, `idx3` 90.5 s, `idx6` 79.6 s, `koth` 217.7 s, `toyrace` 348.4 s, `toyrace-driven` 263.5 s, `danceoff` 195.5 s, `smuggling` 432.1 s, `cnr` 129.6 s, `copshift` 254.4 s); every accepted run had 0 fault markers, `Shutdown complete` 1, expected autotest/gameplay outcome and `WII init: DMAudio done` present.  `hd` logged `GenericSave OK totalSize=201728`, replay save/load `path=sd:/apps/reVC/replay.rep` and `ended frames=477 player_peds=4 partner_peds=3`, quicksave ok=1, load valid=1 and `SaveSlot slot=8 name=sd:/apps/reVC/GTAVCsf9.b handle=1 errno=0`; normal SFX/cache use was exercised in the gameplay gates but cache counters/CPU time were not instrumented.  Records: `revc92-gates-console.log` 14,546 B SHA256 `5fe7174e9ad7e3515a8c03ab26a38f1dcdfcd7d4c79b049162bfbcb90d889332`, summary `revc92-gates-summary.txt` 6,418 B SHA256 `27184058b4594e39a25cdbfd45963aff0b627e31cd17e804a7dc230ead0ada8e`, evidence `revc92-gates-evidence.txt` 16,894 B SHA256 `60e10b5e8aea5de98a9a68f6a40cdb34d56298fbb9b6bf05754a3f87d659960f` (`revc92-gates-evidence.py` 4,807 B SHA256 `4e1528b04f4bf3fb509033afc1e498bbd1590a963c240b00fa4b7db14133a704`), log manifest `revc92-log-manifest.txt` 1,628 B SHA256 `5a27f591c04df1db8eb63ca42a26df4268a475ece84fb4c7785e16eb6124ef60` (14 files 22,001,821 B; 13 gate logs 19,926,587 B plus 2,075,234 B `dolphin.log` copy of `copshift`).  SD was restored via `revc73-restore-sd.py` and verified via `revc58-check-sd.py` before the runs (`revc92-sd-before-restore.txt` 883 B SHA256 `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`; `revc92-sd-before.txt`/`revc92-sd-pre.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`), after every run (each console record has `SD_RESTORED_VERIFIED`) and finally (`revc92-sd-final-restore.txt` 883 B SHA256 `1bcf69d9673f477d78ec1861aedd44da10f44f8e23f7292a0a498c86a8fc7d57`, exit 0; `revc92-sd-verify.txt` 169 B SHA256 `c7276587e7550d683fa16af165deb66484102b3983c924f52cecbfce59e17eb7`, exit 0): `input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`.  No REVC-92 Dolphin remained (no Dolphin.exe command line matched the REVC-92 profile/ELF; two unrelated Dolphin.exe processes from other lanes were not touched); private profile deleted (51 files, 22,534,938 B including 14 logs); scratch removed (recorded 12,615,819 B: baseline-test 1 file 413,326 B, baseline-src 2 files 4,024 B, fixed-test 1 file 414,022 B, mut 108 files 11,784,447 B, two empty build logs, 0 pycache); `D:/PortalData/temp` had no `revc92*` entries; `revc92-cleanup.txt` 2,473 B SHA256 `2a16da277b72ef74b974963244f5fb46d292c27a75ae7ec137919fbb3be84434`; compact evidence manifest `revc92-evidence-manifest.txt` 38 files, 3,520 B SHA256 `149ebc8f6490e6b5330c99ec8f286c4651ba444e240bf0c293d26240d995d935`; config/Wii backup retained.  `RELEASE-IDENTITY.md` and `CHANGELOG.md` are updated for REVC-92 including the optimization priority shift.  Not covered: real Wii hardware/audible audio/real Wiimote speaker; no controlled wall-clock/frame-time benchmark (structural O(1) common eviction path + exact equivalence only); eviction still walks pinned resident entries and can scan resident list if all pinned; host test compiles `WiiSfxCache.cpp` directly with no-op `DCFlushRange` and file fixture; gates don't instrument cache counters/CPU time; no direct DOL boot (gates used release ELF); prior REVC-80..91 limits remain.  Full details and hashes in `docs/REVC-92-WII-SFX-CACHE-LRU-OPTIMIZATION.md`.

## REVC-93: Wii IMA ADPCM full-group decoder fast path, host equivalence/mutation audit and partial release gate coverage

**Scope and stop point.**  This unit continues the REVC-92 native optimization direction in the audio decoder (`src/audio/WiiAudioDecoder.cpp`, `tests/wii_audio_test.cpp`).  It is not multiplayer polish.  Commit `d664f123acfed3cdd0a282e8b46c22b934643bda` (parent `e7c9029aa4fdd3d2337406fc9720511946c3fa68`, 2 files, +101: decoder +28, test +73) adds a direct fast path for complete 8-sample IMA groups: when `m_imaGroupSample == 0 && groupFrames == 8`, each channel loads its `ImaState` into a local, walks the four packed bytes (low nibble then high nibble via `decodeImaSample`), writes with `m_channels` frame stride, stores state back and advances `framesDecoded`/`m_imaFrame`/`m_imaGroup` with block wrap.  Partial groups and other paths keep the original loop.  Fixed source hashes: `WiiAudioDecoder.cpp` 18,382 B SHA256 `8a5125c96689fa5f3dec276036c5a7be923ea30ff213411d4f3e5125ea72cc56` (parent blob 18,076 B `fb6b780ce3363b6b9449e48633460bc9a237f64d6128192f88cdd56b89ded724`); `wii_audio_test.cpp` 61,886 B `2c2338728a8ae331a6917507eebe59a8fb2831b8b39f73c170df789f53ec53bb`; `WiiAudioStream.cpp` unchanged `de19fae35bc9425cb241e5204204523e0b642055ede342bb93312745338ecaf5`.  No wall-clock/frame-time/audible claim is made.

**Host equivalence and mutation audit.**  `tests/wii_audio_test.cpp` adds `scenario_decoder_wav_ima_partial_group_resume`: 520-byte-block stereo IMA WAV fixture (`makeImaBlock(2, 520, 0x93AB)`), reference decode, then `WiiWavDecoder` decode with varied small capacities (4..62 frames) across 512 calls exercising full groups through the fast path and the final partial group through fallback; checks PCM/frame counts/`Tell`/end/`Seek(0)`/single-call equality and zero live allocations/double frees.  `wii_audio` 286 -> 298 checks (+12); exact parent and fixed source both pass **298 checks, 0 failures** (`revc93-newtest-baseline.txt` 53 B SHA256 `68c1ae2c22f378dde8f3962914b3230225c634f309ee0c29cce81a1583165ce2`; fixed `revc93-newtest-fixed.txt` 54 B `30495818eee61ecbd45d16764504f308866a4a1603d799c26b303f6abf7fb4f8`), expected equivalence baseline.  All **25/25 host test files pass** (`revc93-tests-final.txt` 7,089 B `c029473231c3c2cf2fd52dc2d8f09ae2bf2e00298597aab654d2c82696f71e40`; pre-change `revc93-tests-before.txt` 7,089 B `28274189e1573da4dcfe577e6276f2e3c64cce0902d984d622503d0d12947bc3`).  Mutation audit `revc93-mutate.py` 8,701 B `6746b6d5...`: **15 mutants, 14 killed, 1 equivalent (`K15_disable_fast_path`), 0 survived/compile-fail/timeout** (`revc93-mut-results.json` 17,226 B `384953c1...`; log `revc93-mut.log` 5,147 B `5980fa25...`).

**Release build.**  ELF `build-wii-release/src/reVC.elf` **37,533,544 B**, MD5 `F02B1872F5005ED13271908341391273`, SHA256 `283fd628d002dd566dcb17dc568d2f205f0f9e7240646808b6f31cb449b88142`; DOL **5,455,664 B**, MD5 `720F6708317D5004A019F9ADD1A32867`, SHA256 `0b2d7cbee6445078b5c29cf62fce98706993f1aef00ef5325278a543388d345c`; stamp `'Dec 26 2026 21:58:35 UTC'`, git SHA `d664f123...`; release gate record 978 B SHA256 `17d7ba827b4c43f5d3ec3b84872d33d45e325ae2dacae73c46a84bc6d40aa99c` (loadable 5,455,384 B raw SHA256 `45365934...`, normalized `52d6f759...`, 0 `__wrap_`, no memguard).  Build log `revc93-build-release-final.log` 1,210 B SHA256 `fdbf7eb5...`.

**Partial Dolphin gates, SD and cleanup.**  Hidden muted runner `revc93-run.ps1` (3,601 B SHA256 `10a7a009...`) and gate driver `revc93-run-gates.py` (7,439 B `d1f63eed...`) use own PID only, `No Audio Output`, `Muted=True`, `Volume=0`, `ConfirmStop=False`, `WiiSDCardPath=F:/opencode_tmp/reVC-sd-39.img`, 250 ms visibility watcher, fault stop and 120 s post-close grace.  Attempt 1 `hd` (pid 34664) was killed at the 600.5 s limit under host load (`maxVisibleWindows=0`; log 1,061,221 B SHA256 `49c73667...`; `WII autotest: 1`, `WII replay: ended 1`, `Shutdown complete 0`, 0 faults/PANIC).  Attempt 2 `hd` (pid 18176, fresh profile) reached autotest 2/replay end/`ES: Close` then Dolphin stalled at `Stop CPU` and was killed 120 s after close at 330.2 s (`maxVisibleWindows=0`; log 1,426,802 B SHA256 `8b540113...`; `Shutdown complete 0`, 0 faults/PANIC).  Attempt 3 `hd` (pid 14376, fresh profile) was **accepted: `killed=False exitCode=0`, 194.8 s, `maxVisibleWindows=0`**, log 1,466,045 B SHA256 `93601b748b4b24ae9af9771659a9f52f4f31187be93424b0ccf43e165ddb15d1`, 15,124 lines, `WII autotest: 2`, `WII replay: ended 1` (`frames=473 player_peds=4 partner_peds=3`), `ES: Close 1`, `Stop CPU 1`, `Shutdown complete 1`, 0 `Invalid read`/`Invalid write`/`PANIC` (`revc93-run-hd.txt` 215 B SHA256 `5aa74e8b...`; notes attempt1/2/3 hashes `a57bc3bc...`/`45466103...`/`cf2f46cc...`).  After the accepted `hd` gate, the driver was interrupted by the 2026-12-26 user directive to stop non-multiplayer REVC work, so **remaining 12/13 gates were not run**; this partial coverage is a recorded limit and not substituted by REVC-92 gates.  Shared SD baseline was restored (`revc73-restore-sd.py`) and checked (`revc58-check-sd.py`, exit 0) after the interruption and at final cleanup (`input-script.txt` 1,088 B `37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49`, `autotest.txt` 5 B `ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1`; final records SHA256 `1bcf69d9...`/`c7276587...`).  Cleanup record `revc93-cleanup.txt` 635 B SHA256 `6721b51cafee2204cc7a0014a216735ab610327e737f50766b01cdecae8a2771` removed 4,010,107 B (private profile 39 files 3,347,163 B, baseline/fixed test exes, baseline source copy, empty mutation dir and build logs); no own REVC Dolphin/Python process remained; pre-existing untracked `build-log.txt` and `build-wii-release/` were not staged/reverted/deleted.  **Lane status:** REVC lane is paused after REVC-93 per user directive (base game accepted; resume only for multiplayer polish scope).  Not covered: real Wii hardware/audible audio/real controllers; no wall-clock benchmark; only 1/13 gates completed on the REVC-93 release ELF (host tests/mutation/release build complete; remaining 12 gates unrun); no direct DOL boot; host test compiles decoder directly with stubs; fast path limited to full 8-sample IMA groups.  Full details and hashes in `docs/REVC-93-WII-IMA-ADPCM-FULL-GROUP-FAST-PATH.md`.

## Not covered

The death/arrest flow was audited in REVC-54 (table above), the ped type
relationships for PLAYER2-4 in REVC-55 (table above: the shipped PED.DAT
already names all four players).  The 159 `IsPlayer()` occurrences in `Ped.cpp`
/ `PedAI.cpp`, the garage checks and the car-entry callbacks/seat entry were
audited in REVC-52 and REVC-53 (tables above).  REVC-56 audited the remaining
implicit player-1 reads (`FindPlayerPed`, `FindPlayerVehicle`, `FindPlayerCoors`,
`FindPlayerHeading`, `Players[CWorld::PlayerInFocus]`, `Players[0]`, `GetPad(0)`,
`Pads[0]`) across `src/` (104 files, 1,687 raw matches, full table above).  Still
not covered: replay playback of a recorded partner, and anything that needs
hardware: Wii frame cost, the librw async-present and skin-ring changes, whether
VRes survives a remote reconnecting.

### The Dolphin route, and what it needs

The card is the route that works, and the port was written for it. Two things
in the boot path are worth knowing, because they are what makes an emulator
a different problem from a card.

**The boot needs somewhere writable.** The log goes beside the DOL, and the
SD card's app folder is the fallback when the DOL came from a read-only
stick. On a card both are writable. On an emulator, where the game may be
launched from a host path, the host filesystem is read-only: there is no log
and nowhere for the saves, and the port's own banner -- the thing that
would say "data found at ..." or "DATA/GTA_VC.DAT not found" -- is drawn
after the console exists, so a failure before that leaves a black screen and
nothing else. The app folder has to exist on the card even when the data
itself stays on the host.

**The case of the data files is the console's filesystem, not the game's.**
The game walks `DATA/GTA_VC.DAT`; Windows stored the files as
`data/gta_vc.dat`; the Wii's libntfs mounts FAT with IGNORE_CASE, which is
what makes the two the same file. A case-sensitive host would break the
game in a way that has nothing to do with the port, and the port's own boot
probe is uppercase for the same reason the game's paths are.

Dolphin 2609a is on this machine, its SD card is a raw FAT32 image with a
host mirror, the GameCube discs are on F:, and the mirror now has the reVC
app folder in it.

The emulator's Wii core works -- a Wii game off F:\Roms\Wii boots in it, and
the title bar reads JIT64 SC, Direct3D 11, HLE -- so the emulator, the
renderer and the CPU are all fine. What is missing is one file: the Wii's
boot2. Given the reVC DOL, Dolphin says "Failed to init core", which is its
own message, before the port has drawn a line. This build of Dolphin ships
no system files, the network here is proxy-blocked, and there is no boot2 on
the machine. Drop one at `%APPDATA%\Dolphin Emulator\Wii\boot2.elf` and the
homebrew should start; that is the whole of what stands between the
emulator and a session.

