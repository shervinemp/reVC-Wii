#include "common.h"

#include "CoopModes.h"

#include "ArenaClear.h"
#include "ArmGesture.h"
#include "Automobile.h"
#include "AutoPilot.h"
#include "Boat.h"
#include "Camera.h"
#include "CarCtrl.h"
#include "CivilianPed.h"
#include "Coop.h"
#include "CopPed.h"
#include "Coronas.h"
#include "DMAudio.h"
#include "DancePrompt.h"
#include "DeathFlow.h"
#include "Font.h"
#include "Frontend.h"
#include "GameLogic.h"
#include "General.h"
#include "Hud.h"
#include "Sprite.h"
#include "maths.h"
#include "ModelIndices.h"
#include "ModelInfo.h"
#include "Pad.h"
#include "PathFind.h"
#include "Ped.h"
#include "PitchSpot.h"
#include "RcResult.h"
#include "RunFormation.h"
#include "VenueSearch.h"
#include "PedPlacement.h"
#include "PlayerInfo.h"
#include "PlayerPed.h"
#include "Pools.h"
#include "Population.h"
#include "Radar.h"
#include "Script.h"
#include "Streaming.h"
#include "Text.h"
#include "Timer.h"
#include "Vehicle.h"
#include "VehicleModelInfo.h"
#include "Wanted.h"
#include "WaterLevel.h"
#include "WeaponInfo.h"
#include "World.h"
#include "Zones.h"
#include "config.h"
#ifdef NINTENDO_WII
#include "WiiPad.h"
#include "WiiTrace.h"
#endif

// Transitions only, the same budget Coop.cpp holds to: a session that is
// working writes a handful of these lines and no more.
#ifdef NINTENDO_WII
#define COOP_LOG(...) WiiTraceReport(__VA_ARGS__)
#else
#define COOP_LOG(...) debug(__VA_ARGS__)
#endif

namespace
{

enum
{
	MENU_SHIFT = CCoopModes::MENU_SHIFT,
	MENU_RUN = CCoopModes::MENU_RUN,
	MENU_DERBY = CCoopModes::MENU_DERBY,
	MENU_RC = CCoopModes::MENU_RC,
	MENU_DANCE = CCoopModes::MENU_DANCE,
	MENU_CNR = CCoopModes::MENU_CNR,
	MENU_PITCH = CCoopModes::MENU_PITCH,
	MENU_KOTH = CCoopModes::MENU_KOTH
};

// REVC-51: the arena clearing table in ArenaClear.h numbers the modes the same
// way as eMenuMode.  If one is ever reordered, this fails at compile time
// rather than clearing the wrong ring.
static_assert(ARENA_MODE_SHIFT == MENU_SHIFT, "arena clear mode table out of date");
static_assert(ARENA_MODE_RUN == MENU_RUN, "arena clear mode table out of date");
static_assert(ARENA_MODE_DERBY == MENU_DERBY, "arena clear mode table out of date");
static_assert(ARENA_MODE_RC == MENU_RC, "arena clear mode table out of date");
static_assert(ARENA_MODE_DANCE == MENU_DANCE, "arena clear mode table out of date");
static_assert(ARENA_MODE_CNR == MENU_CNR, "arena clear mode table out of date");
static_assert(ARENA_MODE_PITCH == MENU_PITCH, "arena clear mode table out of date");
static_assert(ARENA_MODE_KOTH == MENU_KOTH, "arena clear mode table out of date");

// --- the modes' sounds --------------------------------------------------------

// The game's own race countdown: three, two, one, go.  A mode that counts
// down counts down out loud -- the digits are on the screen and the voice is
// in the room, and the engine already has the sounds for it.  It is played
// through the front-end entity, so it comes from the screen and not from
// anybody's feet.
int s_countdownStep = -1;
uint32 s_countdownBell = 0;

void
CountdownBeep(uint32 bellAt, uint32 lengthMs, uint32 now)
{
	// A countdown walked away from part-way leaves its last step behind, and
	// the next countdown's first step is that same step: heard as silence.
	// Each one is told apart by its bell.
	if(bellAt != s_countdownBell){
		s_countdownBell = bellAt;
		s_countdownStep = -1;
	}
	if(now + lengthMs < bellAt)
		return;
	const uint32 remaining = bellAt > now ? bellAt - now : 0;
	int step;
	if(now >= bellAt){
		if(now - bellAt >= 1000)
			return;			// the go has been and gone
		step = 0;			// go
	}else if(remaining > 2000)
		step = 3;
	else if(remaining > 1000)
		step = 2;
	else
		step = 1;
	if(step == s_countdownStep)
		return;
	s_countdownStep = step;
	switch(step){
	case 3: DMAudio.PlayFrontEndSound(SOUND_RACE_START_3, 1); break;
	case 2: DMAudio.PlayFrontEndSound(SOUND_RACE_START_2, 1); break;
	case 1: DMAudio.PlayFrontEndSound(SOUND_RACE_START_1, 1); break;
	default: DMAudio.PlayFrontEndSound(SOUND_RACE_START_GO, 1); break;
	}
}

// A sound from the screen, for a moment that matters.  The game's own
// sounds, played through the front-end entity so they belong to the room
// and not to a car.  The front end ignores the volume it is given -- it
// queues the sample in the centre at the front end's own level -- so the
// loudness of a sound here is the loudness the game gives it, and there is
// no dial to turn.
void
ModeSound(uint16 sound)
{
	DMAudio.PlayFrontEndSound(sound, 1);
}

// How long before the bell the countdown starts talking.  A mode that waits
// ten seconds between rounds only says three, two and one over the last
// three of them: the rest of the wait is not a countdown.
const uint32 kCountdownBeepMs = 3000;

// --- the cop shift's numbers -------------------------------------------------

const uint32 kShiftStartDelayMs = 2000;	// beat after the siren goes on
const uint32 kCaseCooldownMs = 1000;	// between cases
const uint32 kShiftRearmMs = 10000;	// after a shift, before the siren arms again
const uint32 kCaseTimeoutMs = 45000;	// a case older than this got away
const float kCaseLeash = 250.0f;	// ...as did one further than this
const float kSpawnDistance = 90.0f;	// how far out a case starts
const uint32 kRetargetMs = 5000;	// routine re-flee interval
const float kCloseRange = 70.0f;	// crew this close re-routes the suspect
const uint32 kCloseRetargetMs = 2500;
const float kStopRange = 12.0f;		// "cornered" needs a player this close
// The speeds in this file are game speeds, not metres per second:
// GetMoveSpeed() is in world units per game step and 1.0 is 50 m/s (see
// CarCtrl.h), so they are written as a number of metres per second times
// METERS_PER_SECOND_TO_GAME_SPEED.  A suspect at cruise is about 0.42; "held
// still" is a few metres per second at the most.
const float kStopSpeed = 5.0f * METERS_PER_SECOND_TO_GAME_SPEED;
const uint32 kStopHoldMs = 1200;
const uint32 kCleanupDelayMs = 1500;	// how long a resolved case lingers
const float kGunfireRange = 60.0f;	// on duty: gunfire this near the case
const uint32 kShiftResultMs = 2000;	// how long what a case came to stays on screen
const int kShiftStreakBonusCap = 8;	// catches in a row that raise the pay; after this it stays put
const int kCaseCars[] = { MI_SENTINEL, MI_STALLION, MI_VOODOO, MI_SABRE };

// What the screen says about the shift's last turn, for kShiftResultMs.
enum eShiftResult
{
	SHIFT_RESULT_NONE,
	SHIFT_RESULT_CAUGHT,	// a case closed, with the pay
	SHIFT_RESULT_AWAY,	// a case lost
	SHIFT_RESULT_SIREN,	// the siren went off
	SHIFT_RESULT_STOOD_DOWN	// the crew left the cruiser, or the switch went off
};

// --- the smuggling run's numbers ---------------------------------------------

const uint32 kRearmMs = 8000;		// after a run, before the horn arms again
const int kDrops = 3;
const float kLegDistance = 320.0f;	// water between drops
const float kDropSearch = 300.0f;	// how far a leg may look for water
const float kDropRadius = 35.0f;	// in the ring...
const float kDropSpeed = 3.0f * METERS_PER_SECOND_TO_GAME_SPEED;	// ...and this slow (3 m/s) to unload
const float kCargoDistance = 90.0f;	// the crates wait this far before the drop...
const float kCargoSpacing = 14.0f;	// ...in a line across the route, one a boat, this far apart...
const float kCargoSearch = 120.0f;	// ...on water near there
const float kCargoMinFromDrop = 40.0f;	// not on top of the ring if the side is land
const float kCargoRadius = 10.0f;	// a boat this close to its own crate picks it up
// Three drops that planned out within this much of the boat, or of each other,
// would pay out where the boat already is: a drop that near is not a drop.
const float kMinDropSeparation = 150.0f;
const uint32 kUnloadMs = 2000;
const float kPursuerDistance = 130.0f;	// heat spawns this far out
const float kPursuerMinDistance = 80.0f;	// ...and never this close to a crew boat
const uint32 kPursuerRetargetMs = 3000;
const float kPursuerFireRange = 70.0f;	// the Predator's guns reach this far
const float kPursuerFireCone = 0.5f;		// ...and fire within about sixty degrees of the nose
const uint32 kPursuerFireMs = 600;		// a burst every this often while lined up
const int kPursuerFireDamage = 7;		// per round; two rounds per burst
const float kPursuerWarnRange = 120.0f;	// the HUD names a police boat this near
const uint32 kCrewGraceMs = 5000;	// the whole crew may be without a boat this long
const uint32 kRunResultMs = 4000;
const float kEscortRange = 80.0f;	// a spare boat this near the one a new boat is made beside is reused
const float kEscortGap = 14.0f;		// a new boat appears this far to the side of the one it is made beside...
const float kEscortBack = 8.0f;		// ...and this far astern, a boat length more for each player
const int kPursuerPay = 100;		// for a police boat sunk
const int kDropPay = 100;		// for each boat that unloads at a drop

// The shift, and the case it may have open.  The suspect is held as
// registered references, so the engine nils them if anything ever deletes
// either half; everything below treats nil as "gone".
struct ShiftState
{
	bool active;
	bool gunGiven[NUMPLAYERS];
	uint32 streak;
	uint32 nextCaseAt;
	uint32 crewLostAt;
	// After the shift ends, before the siren can open another one.  Without it
	// a shift that was forfeited re-armed itself in the same frame, because
	// the party was still sitting in the cruiser with the siren on.
	uint32 rearmAt;
	// an open case
	bool caseActive;
	bool spawnPending;
	uint32 spawnRequestAt;
	int spawnCarModel;
	int spawnPedModel;
	uint32 caseStartAt;
	uint32 stoppedSince;
	uint32 nextRetargetAt;
	uint32 closeRetargetAt;
	// a resolved case, still on the stage for a moment
	bool cleanupPending;
	bool escaped;
	uint32 cleanupAt;
	// what the last case or the end of the shift came to, for the screen
	uint32 resultAt;
	int resultKind;
	uint32 resultPay;
	CVehicle *suspectCar;
	CPed *suspectPed;
};
ShiftState s_shift;

// The run: the three drops planned from where it armed, a boat for every player
// -- each with a crate of its own to take to the one ring -- and the two police
// boats the heat brings.  The boats are the players' own, or the ones the run
// made for them.  Same rule as the shift: every entity is a registered
// reference, and nil means gone.
struct RunState
{
	bool active;
	uint32 rearmAt;
	int leg;
	CVector dropPos[kDrops];
	CVector drop;
	int32 blip;
	bool cargoPlanned;		// this leg's crates have been laid out
	bool firstHeat;			// the first Predator has been sent out
	bool pursuerSent[2];		// this slot has had its one Predator
	bool pursuerPaid[2];		// this slot's Predator has been paid for
	CVector pursuerPos[2];		// where it was last seen
	bool gunGiven[NUMPLAYERS];	// the cover kit has been handed out this run
	// This leg's crates, one a player.  A player with none -- who came into the
	// world after the crates were laid out, or whose boat was lost during the leg
	// -- is not owed a delivery, and has a boat and a crate again on the next leg.
	bool hasCrate[NUMPLAYERS];
	bool loaded[NUMPLAYERS];	// the crate is aboard the player's boat
	bool delivered[NUMPLAYERS];	// ...and has been unloaded in the ring
	CVector cargoPos[NUMPLAYERS];	// where the crate is waiting, until it is aboard
	CVector unloadPos[NUMPLAYERS];	// this player's point inside the drop ring
	int32 cargoBlip[NUMPLAYERS];	// waiting: the yellow coordinate blip
	int32 objectiveBlip[NUMPLAYERS];	// aboard: the boat that has it, in green
	int32 objectiveHandle[NUMPLAYERS];
	int32 unloadBoat[NUMPLAYERS];	// pool index of the boat the timer belongs to
	uint32 unloadSince[NUMPLAYERS];
	uint32 crewLostAt;
	uint32 policeDownAt;	// a police boat went down: say so for a moment
	uint32 resultAt;
	int resultKind;		// 0 none, 1 delivered, 2 lost
	uint32 nextRetargetAt;
	uint32 nextFireAt[2];
	uint32 nextFireLogAt;
	int32 pursuerBlip[2];
	CVehicle *boat;		// a boat of the crew to measure from; see CrewReferenceBoat
	CVehicle *escort[NUMPLAYERS];
	CVehicle *pursuer[2];
	CPed *pursuerDriver[2];
};
RunState s_run;

// --- the Bloodring derby's numbers -------------------------------------------

const float kDerbyGatherRange = 12.0f;	// parked this close to arm it
const float kDerbyParkedSpeed = 1.5f * METERS_PER_SECOND_TO_GAME_SPEED;	// "parked": 1.5 m/s or less
const float kDerbyRadius = 14.0f;	// the ring itself
const int kDerbyRingMarks = 10;		// coronas round it
const float kDerbyJoinRange = 24.0f;	// a parked partner this close gets a loaner Banger
const uint32 kDerbyCountdownMs = 3000;
const uint32 kDerbyOutGraceMs = 3000;	// outside the ring this long = out
const uint32 kDerbyFootGraceMs = 5000;	// out of the car this long = out
const uint32 kDerbyIntermissionMs = 10000;
const uint32 kDerbyRoundCapMs = 90000;	// a round that will not end
const uint32 kDerbyMatchCapMs = 300000;	// a match that will not end either
// A round that is decided sooner than this never had a race in it: the bell
// can go with two cars in, one of them wrecked or flipped on the first frame,
// and the survivor was then handed the round 1.3 s later.  A real round -- the
// partners driving out, a car wrecked in the ring -- takes seconds to settle,
// so this only catches the ones that were over before they started.
const uint32 kDerbyMinAwardMs = 5000;
const uint32 kDerbyRearmMs = 10000;
const uint32 kDerbyHornHoldMs = 600;	// the horn is held, not tapped
const int kDerbyWinsNeeded = 2;
// A bell refused this many times (a minute) brings the parked stragglers back
// into the ring.  The co-op design already brings an idle partner back in free
// roam -- "nobody can be pinned for good" -- and the alternative here is the
// match cap ending a match nobody was racing.
const unsigned int kDerbyBringBackBells = 6;

// The derby: a ring drawn wherever the party parked, the running order, and
// the cars the mod provided for anyone who needed one.
struct DerbyState
{
	bool active;
	bool counting;
	bool finished;
	uint32 countdownAt;
	uint32 finishAt;
	uint32 rearmAt;
	uint32 startAt;
	CVector centre;
	CVector ring[kDerbyRingMarks];
	int round;
	uint32 roundStartAt;
	int roundWins[NUMPLAYERS];
	bool running[NUMPLAYERS];
	uint32 outSince[NUMPLAYERS];
	uint32 footSince[NUMPLAYERS];
	int matchWinner;
	uint32 hornSince[NUMPLAYERS];	// the horn has been held this long
	bool hornSpent[NUMPLAYERS];	// this press cannot arm; release first
	CVehicle *loaner[NUMPLAYERS];
	unsigned int bells;	// bells refused since the last round started
	uint32 waitStart;	// when the current run of refused bells began
	uint32 lastInput[NUMPLAYERS];	// last frame each player touched their pad
};
DerbyState s_derby;

// --- Caddy football's numbers ------------------------------------------------

const float kPitchGatherRange = 19.5f;	// all cars this close to the middle: on the pitch
const float kPitchParkedSpeed = 1.5f * METERS_PER_SECOND_TO_GAME_SPEED;
const float kGestureRestSpeed = 1.5f * METERS_PER_SECOND_TO_GAME_SPEED;	// on foot, not running
const float kPitchRadius = 14.0f;	// two-goal pitch: each goal this far out
const float kPitchTriangleRadius = 13.0f;	// three-goal pitch: vertex radius
const float kPitchGoalRadius = 4.5f;
const int kPitchRingMarks = 16;		// the mission ring round the pitch
const float kPitchRingRadius = 19.5f;	// outside both goal layouts
// Last touch is the nearest car this close.  Measured contact (both cars'
// collision records name each other) sits at 4.67 m between origins, so 4.0
// could never credit a real touch; 5.0 is the measured distance with margin.
const float kPitchTouchRange = 5.0f;
const float kPitchClearance = 4.0f;	// ball spot clear of the cars
// The ring is not decoration: a ball whose centre crosses it is out, and is
// put back at the middle.  It is the line the players can see.
const float kPitchLeash = kPitchRingRadius;
const uint32 kPitchHoldMs = 1000;	// the brake is held this long to start
const uint32 kPitchCountdownMs = 3000;
const uint32 kPitchResetMs = 2000;	// after a goal, before the next one counts
const uint32 kPitchStuckMs = 6000;	// a ball that has not moved this long is stuck
// A ball with no car this close is parked, not wedged: the stuck reset waits
// for a pusher instead of cycling the ball around the pitch.
const float kPitchStuckRange = 12.0f;
const uint32 kPitchGoalNoteMs = 1500;
const uint32 kPitchFinishMs = 5000;
const uint32 kPitchRearmMs = 10000;
const uint32 kPitchMatchCapMs = 300000;	// a broken pitch cannot run forever
const int kPitchGoalsToWin = 3;

// Caddy football: two goals and 1v1 or 2v2, or three goals in a triangle and
// every player for themselves.  The ball is a Caddy with nobody in it; the
// players' own cars push it.  The pitch is built wherever the party stops, so
// there is no venue to find and no asset to add.
struct PitchState
{
	bool active;
	bool counting;
	bool finished;
	uint32 startAt;
	uint32 countdownAt;
	uint32 resetAt;
	uint32 finishAt;
	uint32 rearmAt;
	uint32 brakeSince[NUMPLAYERS];
	bool brakeSpent[NUMPLAYERS];
	CVector centre;
	CVector forward;
	CVector goal[3];
	CVector ring[kPitchRingMarks];
	int goalOwner[3];	// three-goal pitch: which player defends it
	int goalTeam[3];	// two-goal pitch: which team defends it
	int players;		// 2, 3 or 4
	bool inMatch[NUMPLAYERS];	// late joiners are spectators
	int team[NUMPLAYERS];	// two-goal pitch only
	int score[NUMPLAYERS];	// three-goal pitch only
	int teamScore[2];	// two-goal pitch only
	int lastTouch;
	int lastGoalBy;
	bool lastGoalOwn;
	// Couch co-op: when the ball last moved, and where it was.  A ball that
	// has not moved for kPitchStuckMs is wedged -- under a car, pinned in a
	// corner -- and a football match with no way to restart it is a match
	// that ends in nobody scoring.
	uint32 ballStillSince;
	CVector ballStillPos;
	uint32 lastGoalAt;
	int winner;
	int winnerTeam;
	CVehicle *ball;
};
PitchState s_pitch;
// Which candidate ball spot to try first; a ball that keeps being reset as
// stuck moves to the next one instead of back into the same geometry.
int s_pitchBallShift;

// --- King of the Hill's numbers ----------------------------------------------

const float kKothRadius = 12.0f;
const int kKothRingMarks = 12;
const float kKothGatherRange = 14.0f;	// the ring, plus a couple of metres
const float kKothOpenRoad = 8.0f;	// centre at least this far off a car path
const float kKothShiftLimit = 18.0f;	// how far off their feet the ring may move
const uint32 kKothHoldMs = 600;		// every present player holds aim
const uint32 kKothCountdownMs = 3000;
const uint32 kKothRoundMs = 90000;
const uint32 kKothReviveMs = 4000;	// a downed partner is brought back this soon
const uint32 kKothAloneGraceMs = 6000;	// a revive's gap is not the round ending
const uint32 kKothFinishMs = 5000;
const uint32 kKothRearmMs = 10000;
const int kKothBarCells = 6;		// a cell every 15 seconds
const int kKothPay = 500;

// King of the Hill: a ring at the party's feet.  Exactly one player inside
// scores while they are the only one; two or more contest it and nobody
// scores.  The player inside can be on foot, in a car or in a Rhino; damage
// is forced on for the round, whatever the friendly-fire toggle says.
struct KothState
{
	bool active;
	bool counting;
	bool finished;
	uint32 countdownAt;
	uint32 endAt;
	uint32 finishAt;
	uint32 rearmAt;
	uint32 groupSince;	// when every present player began holding aim
	bool groupSpent;	// that hold already started a round; release to ask again
	bool groupAll;		// every present player is holding it now
	int groupHold;		// how many are holding it now, for the other modes
	CVector centre;
	CVector ring[kKothRingMarks];
	uint32 scoreMs[NUMPLAYERS];
	uint32 lastScoreAt;
	uint32 downSince[NUMPLAYERS];
	uint32 aloneSince;
	int holder;

	// Couch co-op: two players within reach of the point, not merely
	// two in the ring.  That is what a contest looks like.
	bool contested;
	int winner;
};
KothState s_koth;

// --- the RC race's numbers ---------------------------------------------------

const int kRcGates = 4;
const int kRcLaps = 3;
const float kRcRadius = 16.0f;		// the gate ring
const float kRcGateRange = 7.0f;
const float kRcGatherRange = 12.0f;	// the knot that arms it
const float kRcSeatedSpeed = 1.5f * METERS_PER_SECOND_TO_GAME_SPEED;	// "still": 1.5 m/s or less
const uint32 kRcFootGraceMs = 5000;	// a racer on foot waits this long for a toy before it is brought
const uint32 kRcGridHoldMs = 2000;	// seated and still this long...
const uint32 kRcCountdownMs = 3000;	// ...then the lights
const uint32 kRcJumpWindowMs = 1500;	// two or more jump together to arm it
const uint32 kRcGridTimeoutMs = 30000;
const uint32 kRcMatchCapMs = 150000;	// a race that will not end
const uint32 kRcLingerMs = 4000;
const uint32 kRcRearmMs = 10000;
const int kRcPot = 500;

// The toy race: RC Bandits placed in a grid wherever the party jumped, a ring
// of four gates, three laps.
struct RcState
{
	bool active;
	bool grid;
	bool counting;
	bool finished;
	uint32 gridAt;
	uint32 gridReadyAt;
	uint32 countdownAt;
	uint32 finishAt;
	uint32 rearmAt;
	uint32 startAt;
	CVector centre;
	CVector forward;
	CVector gate[kRcGates];
	int nextGate[NUMPLAYERS];
	int lap[NUMPLAYERS];
	uint32 lastJump[NUMPLAYERS];
	uint32 footSince[NUMPLAYERS];
	int winner;
	CVehicle *car[NUMPLAYERS];
};
RcState s_rc;

// --- the dance-off's numbers -------------------------------------------------

const float kDanceGatherRange = 12.0f;	// the knot that arms it
const float kDanceFloor = 8.0f;		// the stage ring, on the leave line
const int kDanceRingMarks = 12;		// three marks to each player's colour
const float kDanceLeaveRange = 8.0f;	// further out than this and you are out of it
const uint32 kDanceRoundMs = 60000;
const uint32 kDanceGestureWindowMs = 1500;	// everyone ducks together
const uint32 kDanceRearmMs = 10000;
const uint32 kDanceLingerMs = 4000;
const uint32 kDanceBeatSlowMs = 1000;	// the tempo climbs...
const uint32 kDanceBeatFastMs = 650;	// ...to here by the time the round ends
// The window a press has to land in to count.  The old rule was that any
// press between one chip and the next was a hit, which made the dance-off a
// reaction test wearing a rhythm game's clothes -- and a reaction test that
// paid three times as much as any other mode.  A beat you can be early for
// and a beat you can be late for is what makes it a game.
const float kDanceWindowScale = 0.22f;	// the window, as a share of the beat
const uint32 kDanceWindowMinMs = 90;
const uint32 kDanceWindowMaxMs = 240;
const int kDanceHitPay = 2;		// the hit money is a participation fee, not a prize
const int kDanceWinPot = 500;		// the same as the other modes' pots

// How a press landed on the beat.
enum eDanceGrade
{
	DANCE_GRADE_NONE,
	DANCE_GRADE_GOOD,
	DANCE_GRADE_PERFECT,
	DANCE_GRADE_EARLY,
	DANCE_GRADE_LATE
};

// The dance-off: the party bobbing on a spot to a beat that keeps climbing.
// The prompts are real actions -- jump, duck, the nod -- so the dancing
// is the party's own bodies; the game's own dance loops are script data this
// side of the engine cannot name.
struct DanceState
{
	bool active;
	bool finished;
	uint32 startAt;
	uint32 beatAt;		// the nominal time of the beat the chip is for
	bool beatClicked;	// this beat's click has been played
	uint32 issueAt;		// when the next chip comes up
	uint32 judgeAt;		// when the chip is judged: the beat plus the window
	uint32 shownAt;		// when this chip came up: the beat bar is drawn from it
	uint32 finishAt;
	uint32 rearmAt;
	uint32 lastDuck[NUMPLAYERS];
	CVector centre;
	CVector ring[kDanceRingMarks];
	int prompt[NUMPLAYERS];
	bool promptHit[NUMPLAYERS];
	uint32 pressAt[NUMPLAYERS];	// when the prompted button was last pressed
	int grade[NUMPLAYERS];
	uint32 gradeAt[NUMPLAYERS];
	uint32 hitFlash[NUMPLAYERS];
	uint32 missFlash[NUMPLAYERS];
	int score[NUMPLAYERS];
	int combo[NUMPLAYERS];
	int winner;
	bool triangleHeld[NUMPLAYERS];
	// REVC-50: how many chips of each kind were offered this round.  The old
	// picker never returned the last free prompt, so the nod was never asked
	// for on a clean pad; the round's log line shows all three are now offered.
	int promptsGiven[DANCE_PROMPTS];
};
DanceState s_dance;

// --- cops & robbers' numbers -------------------------------------------------

const float kCnRGatherRange = 12.0f;	// the knot that arms it
const float kCnRGetawayDist = 18.0f;	// the getaway marker from the middle
const float kCnRGrabRange = 2.5f;	// on foot...
const float kCnRGrabRangeCar = 4.5f;	// ...and from a car
const float kCnRDeliverRange = 4.5f;
const int kCnRRingMarks = 12;		// the green mission ring round the getaway
const float kCnRBustRange = 5.0f;
const uint32 kCnRBustHoldMs = 1200;
const uint32 kCnRGraceMs = 3000;	// whoever picks the case up cannot be busted for this long
// Couch co-op: after a bust the case lies dead for this long -- nobody can
// pick it up and nobody can be pinned.  The old rules were two of them: the
// busted player could not take the case back for two seconds, and whoever
// took it next could not be busted for two seconds.  Two rules to remember in
// the middle of a chase is one rule too many, and the first of them had the
// busted player straight back on the case on the next frame.
const uint32 kCnRDeadMs = 3000;
// And the busted player is kept off the case for longer than that.  The dead
// time only stops anybody taking it for three seconds; after that the case
// lies at the carrier's feet, where the cop who busted them is standing --
// so the cop takes it, and the two of them have swapped sides.  Without this
// the busted player was the nearest player by definition and took the case
// straight back, and the same two roles stayed the same two roles for the
// whole match.
const uint32 kCnRBustLockMs = 6000;
const uint32 kCnRHoldMs = 600;		// the nod is held this long to start a match, not tapped
const uint32 kCnRNoteMs = 2000;		// "P3 BUSTED P1" stays on screen this long
const float kCnRArena = 34.0f;		// beyond this the case comes back
const uint32 kCnROutGraceMs = 3000;
const int kCnRWinScore = 3;
const uint32 kCnRCapMs = 300000;
const uint32 kCnRLingerMs = 4000;
const uint32 kCnRRearmMs = 12000;
const int kCnRPot = 500;

// Cops & robbers: the case is a position, not an object.  The briefcase model
// would need creating, carrying and attaching, and the corona-and-blip the
// other modes already speak in says where the score is just as well.
struct CnRState
{
	bool active;
	bool finished;
	uint32 startAt;
	uint32 finishAt;
	uint32 rearmAt;
	CVector centre;
	CVector getaway;
	CVector getawayRing[kCnRRingMarks];
	CVector casePos;
	bool carried;
	int carrier;
	int score[NUMPLAYERS];
	uint32 bustSince;
	int bustBy;
	// A bust drops the case at the carrier's feet, where they would be the
	// nearest player and take it straight back: the busted player is kept off
	// it for kCnRBustLockMs, so it is up for the others -- and the screen
	// says who busted whom.
	uint32 lockUntil;
	// The busted player, and only the busted player, is kept off the case
	// after the dead time.  This is what makes the roles swap: the cop who
	// busted the carrier is standing on the case, the carrier is stood off
	// it, and the next carrier is the cop.
	uint32 bustedUntil[NUMPLAYERS];
	// The other half of the same fix: whoever takes the case up is out of
	// reach of a bust for kCnRGraceMs, so the buster -- who is almost always
	// the one who picks it up -- is not busted by the player they just busted
	// 1.5 s later, and a pair glued together cannot trade the case, a point
	// each time, at the speed of the hold.
	uint32 graceUntil;
	int noteBuster;
	int noteBusted;
	uint32 noteAt;
	uint32 outSince;
	int winner;
	int32 caseBlip;
	int32 getawayBlip;
	// The nod that starts a match: when each player's press began (0 for not
	// down), and whether the press is one that cannot start anything -- it
	// began with a car in reach, or while a match or another mode was on, or
	// it has already been tried -- and so counts for nothing until it is let go.
	uint32 nodSince[NUMPLAYERS];
	bool nodSpent[NUMPLAYERS];
};
CnRState s_cnr;

// --- menu quick starts -------------------------------------------------------
// The menu's versions of the modes need a clear, known piece of ground.  The
// airport apron is the largest flat space on the map and carries the vehicle
// modes; the beaches are flat enough for the foot modes, and the two
// road/water starts are picked from the path graph below.
//
// A venue is a landmark, a name, and how much open ground the mode needs.
// The airport and the beach are known spots.  The others are bases the search
// walks out from -- a ring at a time, taking the first square that is dry and
// clear -- so an approximate coordinate still finds the place.  A venue that
// cannot be found falls back to the airport, which is the one piece of ground
// in the city that is known to be wide, flat and clear of traffic.
struct MenuVenue
{
	CVector pos;
	float heading;
	const char *name;
};
// REVC-45: this used to be (-1540,-1110).  A menu-started toy race that fell
// back to the airport put player 3 at (-1544,-1104), on the ap_gatesA jet
// bridge (model 868) 2 m above the apron: the log read "rc car 3 at -1544
// -1104 16" while the other three toys were at z 14.  The shared square is now
// the cleared apron square south of the terminal gates that REVC-44 verified
// for Caddy football (ground 13.83, whole 19.5 m ring clear of map collision).
const MenuVenue kAirportMenu = { CVector(-1524.0f, -1135.0f, 14.0f), 0.0f, "AIRPORT APRON" };
// The airport apron is the one piece of ground guaranteed to be wide, flat and
// clear of traffic; the old point was a roadway in Vice Point.  The world
// gesture still uses the nearest clear patch to wherever the party stands.
const MenuVenue kGolfMenu = { CVector(-700.0f, 1000.0f, 10.0f), 0.0f, "GOLF COURSE" };
// REVC-46: the base used to be (1250,-950), which is open sea in the opposite
// quadrant from the stadium: the stadium is at about (-1200,1330) and its
// plaza is on the south-east side, flat at ground 7.70.  Every toy race logged
// "no open ground near STADIUM CAR PARK, using the airport".  This spot is on
// dt_stadiumland_a's open plaza, south of the entrance canopy, 16 m ring clear
// in the collision map.
const MenuVenue kStadiumMenu = { CVector(-1120.0f, 1230.0f, 7.7f), 0.0f, "STADIUM CAR PARK" };
const MenuVenue kDocksMenu = { CVector(-1150.0f, -400.0f, 5.0f), 0.0f, "THE DOCKS" };
// REVC-46: the base used to be (700,-1450), which is about 25 m off the sand in
// the sea east of Ocean Beach (the sand's collision ends near x 677 there, and
// there is no collision at all at the old point).  Every dance-off and cops &
// robbers logged "no open ground near OCEAN BEACH, using the airport".  This
// spot is on the sand (miamiland_kb02), ground 11.52, 12 m ring clear.
const MenuVenue kBeachMenu = { CVector(540.0f, -1400.0f, 11.5f), 0.0f, "OCEAN BEACH" };
// The old CnR and shift venue was the boulevard in front of Ocean View
// Hospital.  It is a landmark, but it is also a live road with traffic, and a
// mode that starts there reads as an invisible patch of pavement rather than a
// deliberate arena.  The hill and the cops and robbers go to the docks and
// the beach instead; the shift still starts at the airport, where a cruiser
// and a siren are at least what you would expect.
const MenuVenue kKothMenu = kDocksMenu;
const MenuVenue kCnRMenu = kBeachMenu;
const MenuVenue kDanceMenu = kBeachMenu;
const MenuVenue kDerbyMenu = kAirportMenu;
// REVC-29: Caddy football is a vehicle mode like the derby, and the golf
// course is a hillside: the seat search put cars on a flat shelf and they
// rolled 20 m down a terrace edge before the seek could even start.  The
// airport apron is the documented flat venue for vehicle modes.
//
// REVC-44: Caddy football gets its own square on the open apron south of the
// terminal gates.  The shared kAirportMenu (-1540,-1110) was only 27 m from
// the ap_gatesA jet bridge (model 868, world x -1545.32..-1494.48, y
// -1107.62..-922.00), so ResolveMenuVenue's ring search settled on
// (-1524.3,-1090.5) and the pitch centre (-1520.3,-1090.5) landed on the
// bridge's south wall.  This square is flat apron (ground 13.83) and its
// whole 19.5 m ring is clear of every map collision; the loaners spawn 4 m
// to the right of their peds, so the pitch centre comes out at (-1520,-1135).
// REVC-45: this is now kAirportMenu's square too, so the airport fallback
// places every mode on the same cleared ground.
const MenuVenue kCaddyMenu = { CVector(-1524.0f, -1135.0f, 14.0f), 0.0f, "AIRPORT APRON" };
const MenuVenue kRcMenu = kStadiumMenu;
const CVector kShiftMenuBase = kAirportMenu.pos;
const CVector kRunMenuBase(-850.0f, -1250.0f, 0.0f);
// The run starts on the water, which the land search below would refuse: it
// is here for the name and for nothing else.
const MenuVenue kWaterMenu = { kRunMenuBase, 0.0f, "DOCKYARD" };

// The venue the party is about to be taken to, worked out when the mode is
// chosen so that the ready-up card can name it before anybody has moved.
MenuVenue s_menuVenue = { CVector(0.0f, 0.0f, 0.0f), 0.0f, "AIRPORT APRON" };

struct MenuPending
{
	int mode;
	uint32 requestedAt;
};
MenuPending s_menuPending = { -1, 0 };

// A world gesture does not start a mode on its own any more: it only puts a
// mode on the table.  The party then sees the mode, its objective and a ready
// state for every player; every player has to press A, and only then does the
// countdown run.  This is deliberately not a menu page -- the game is still
// live behind it -- but it turns an accidental horn/jump/brake into a
// deliberate decision instead of a takeover.
struct LobbyState
{
	bool active;
	bool fromMenu;
	int mode;
	uint32 until;
	uint32 startAt;
	uint32 coolUntil;
	bool ready[NUMPLAYERS];
	CVector centre;
	CVector forward;
	int players;
};
LobbyState s_lobby;

const char *s_startNotice;
uint32 s_startNoticeUntil;

// What the last mode paid out, so the result can say so.  The money goes to
// the party's one wallet -- player 1's, as the wanted level and the arsenal
// are -- and a player who won it used to see a name and no number, which
// read as "the other one got paid".
int s_resultPot;
// Couch co-op: how many modes each player has won.  The money a mode pays goes
// into the party's one wallet, so winning a mode does not, on its own, leave
// the winner better off than anybody else -- and a thing that is the same for
// everybody is not a thing anybody competes for.  This is: a count that is
// the winner's alone, and the one number a party remembers about an evening.
// It is for the session: a loaded game starts a new one, like the rest of
// the co-op session.
int s_trophies[NUMPLAYERS];

void
SetStartNotice(const char *notice, uint32 now)
{
	s_startNotice = notice;
	s_startNoticeUntil = now + 2000;
}

bool ModeActive(void);

// A ring built in an alley is worse than no ring.  Twelve spokes from the
// centre catch the walls and solid objects that the old ground-only checks
// missed; vehicles and peds are ignored because the party is standing there.
bool
AreaOpen(const CVector &centre, float radius)
{
	if(radius <= 0.0f)
		return true;
	for(int i = 0; i < 12; i++){
		const float angle = 2.0f*PI*(float)i/12.0f;
		CVector a = centre;
		CVector b = centre + CVector(Cos(angle), Sin(angle), 0.0f)*radius;
		a.z = VenueProbeZ(centre.z);
		b.z = VenueProbeZ(centre.z);
		if(!CWorld::GetIsLineOfSightClear(a, b, true, false, false, true, false, false))
			return false;
	}
	return true;
}

bool
ArmStart(int mode, uint32 now, const CVector &centre, const CVector &forward, int players,
	bool fromMenu = false)
{
	if(s_lobby.active)
		return false;
	if(!fromMenu && now < s_lobby.coolUntil){
		SetStartNotice("WAIT A MOMENT", now);
		return false;
	}
	if(!CoopMinigames || !CCoop::PairActive() || ModeActive())
		return false;
	// What the last mode paid is not what this one paid.  The result line
	// is read while a mode is finished, and a mode that pays nothing -- a
	// football abandoned because the party walked away from it -- used to
	// show the pot of the mode before it.
	s_resultPot = 0;
	if(!fromMenu && mode != MENU_SHIFT && mode != MENU_RUN){
		float radius = 0.0f;
		switch(mode){
		case MENU_DERBY: radius = kDerbyRadius; break;
		case MENU_RC: radius = kRcRadius; break;
		case MENU_DANCE: radius = kDanceFloor; break;
		case MENU_CNR: radius = 12.0f; break;
		case MENU_PITCH: radius = kPitchRingRadius; break;
		case MENU_KOTH: radius = kKothRadius; break;
		default: break;
		}
		if(!AreaOpen(centre, radius)){
			// Once, not every frame: the gesture that asks (a held nod, a pair of
			// jumps) stays true for a second and a half, and this line was written
			// on all ~90 frames of it -- 180 copies across two jump windows in one
			// session.  The notice below is what the player sees; this is for the log.
			static uint32 s_refusedAt;
			static int s_refusedMode = -1;
			if(s_refusedMode != mode || now - s_refusedAt >= 1000){
				s_refusedMode = mode;
				s_refusedAt = now;
				COOP_LOG("WII coop: mode %d needs open ground\n", mode);
			}
			SetStartNotice("NEED OPEN GROUND", now);
			return false;
		}
		if(mode == MENU_CNR){
			CVector dir = forward;
			dir.z = 0.0f;
			if(dir.Magnitude() > 0.01f){
				dir.Normalise();
				if(!AreaOpen(centre + dir*kCnRGetawayDist, 8.0f)){
					static uint32 s_getawayAt;
					if(now - s_getawayAt >= 1000){
						s_getawayAt = now;
						COOP_LOG("WII coop: cops & robbers getaway is blocked\n");
					}
					SetStartNotice("GETAWAY IS BLOCKED", now);
					return false;
				}
			}
		}
	}
	s_lobby.active = true;
	s_lobby.fromMenu = fromMenu;
	s_lobby.mode = mode;
	s_lobby.until = now + 8000;
	s_lobby.startAt = 0;
	s_lobby.centre = centre;
	s_lobby.forward = forward;
	s_lobby.players = players;
	for(int i = 0; i < NUMPLAYERS; i++)
		s_lobby.ready[i] = false;
	COOP_LOG("WII coop: lobby armed for mode %d\n", mode);
	// The toys take a moment to stream in on the console; the ready-up is the
	// time to spend on it.
	if(mode == MENU_RC && !fromMenu)
		CStreaming::RequestModel(MI_RCBANDIT, 0);
	return true;
}

void ReleaseLoaner(int player);
void MenuLeaveVehicle(CPlayerPed *ped);
bool SeatMenuDriver(CPlayerPed *ped, CVehicle *car);

// --- what a mode tells the party when it arms --------------------------------

// Every mode starts from something the party does in passing -- a honk, a pair
// of jumps, a held press of the nod -- and the help box's mode name is all the game
// says about it, for a second and a half.  So the first time a mode arms in a
// session it also puts one line on the screen, a few seconds long, saying how
// it is played and how it ends.  It is drawn, not told through the help box:
// that is the one-and-a-half-second "quick" box, and it waits behind whatever
// else is in it.  A rematch is not interrupted by it again; the flags go with
// the session (see CCoopModes::Update).
enum eExplainer
{
	EXPLAIN_SHIFT,
	EXPLAIN_RUN,
	EXPLAIN_DERBY,
	EXPLAIN_RC,
	EXPLAIN_DANCE,
	EXPLAIN_CNR,
	EXPLAIN_PITCH,
	EXPLAIN_KOTH,
	EXPLAIN_COUNT
};

const uint32 kExplainMs = 7000;

struct ExplainState
{
	bool seen[EXPLAIN_COUNT];
	int showing;
	uint32 until;
};
ExplainState s_explain;

void
ShowExplainer(int mode, uint32 now)
{
	if(s_explain.seen[mode])
		return;
	s_explain.seen[mode] = true;
	s_explain.showing = mode;
	s_explain.until = now + kExplainMs;
}

// One world mode at a time: every one of these arms from something the party
// does in the world, and two at once would be two modes fighting over the same
// players.
bool
ModeActive(void)
{
	return s_shift.active || s_run.active || s_derby.active || s_rc.active || s_dance.active || s_cnr.active ||
	       s_pitch.active || s_koth.active;
}

// Whether the mode that is running has been decided and is only lingering, with
// its result on the screen.  There is nothing left to forfeit: the pot is
// paid, and the only thing the forfeit could still do was wipe the result a
// second and a half after it appeared.
bool
ModeLingering(void)
{
	return s_derby.finished || s_pitch.finished || s_koth.finished || s_rc.finished ||
	       s_dance.finished || s_cnr.finished;
}

// Where a player is for these purposes: their car while they are in one, so a
// crew chasing in cars is measured car to car.
CVector
PlayerCoors(int player)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(player);
	if(ped == nil)
		return CVector(0.0f, 0.0f, 0.0f);
	if(ped->bInVehicle && ped->m_pMyVehicle != nil)
		return ped->m_pMyVehicle->GetPosition();
	return ped->GetPosition();
}

int
CountPlayersIn(CVehicle *vehicle)
{
	int count = 0;
	for(int player = 0; player < NUMPLAYERS; player++){
		CPlayerPed *ped = CCoop::GetPlayerPed(player);
		if(ped != nil && ped->bInVehicle && ped->m_pMyVehicle == vehicle)
			count++;
	}
	return count;
}

// A car or boat gunner can only fight with a submachine gun, and a partner who
// arrives with none -- or with an empty one -- would have nothing to do in the
// passenger or escort seat.  The modes that use one hand out a small kit once:
//   * no SMG at all: an Uzi with two clips, or a partner's SMG kind if they
//     have one, so the shared pool is not handed a different weapon;
//   * an SMG below one clip: enough ammo to fill the clip back up, or to the
//     count a partner already has of that same SMG.  The shared pool follows
//     player 1, and this keeps a larger partner count from being cut down.
// Nothing is taken away afterwards.  This is how the game itself hands out
// mission weapons -- a gift that stays in the inventory -- and it avoids
// tracking a "before" weapon to restore.  The first kit can add a gun; a repeat
// run only brings an existing SMG back up to the floor or a partner's own
// count, so it does not hand out a fresh two clips every time.
const int kCoverGunAmmo = 60;
const int kCoverGunFloor = 30;
void
EnsureCoverGun(CPlayerPed *ped)
{
	if(ped == nil)
		return;
	const uint8 slot = WEAPONSLOT_SUBMACHINEGUN;
	if(!ped->HasWeaponSlot(slot)){
		// If a partner already has an SMG, issue the same kind with at least
		// their count: the co-op ammo pool follows player 1, and a smaller new
		// pool would quietly cut the partner's ammo down to it.  With no SMG in
		// the party, an Uzi and two clips.
		eWeaponType type = WEAPONTYPE_UZI;
		uint32 ammo = kCoverGunAmmo;
		bool found = false;
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *other = CCoop::GetPlayerPed(i);
			if(other == nil || other == ped || !other->HasWeaponSlot(slot))
				continue;
			CWeapon &theirs = other->GetWeapon(slot);
			// Keep the kind a partner already has even when it is nearly empty:
			// the arsenal passes player 1's new gun on to everyone, and a
			// different kind in the same slot would replace theirs.
			if(!found || theirs.m_nAmmoTotal > ammo){
				type = theirs.m_eWeaponType;
				ammo = Max(ammo, (uint32)theirs.m_nAmmoTotal);
				found = true;
			}
		}
		const CWeaponInfo *info = CWeaponInfo::GetWeaponInfo(type);
		if(info != nil && info->m_nModelId != -1)
			CStreaming::RequestModel(info->m_nModelId, STREAMFLAGS_DEPENDENCY);
		if(info != nil && info->m_nModel2Id != -1)
			CStreaming::RequestModel(info->m_nModel2Id, STREAMFLAGS_DEPENDENCY);
		const int added = ped->GiveWeapon(type, ammo, true);
		// In a car or boat the new gun is the job; put it in hand rather than
		// leaving the player holding fists and wondering why COVER does
		// nothing.  On foot, only take over an empty hand.
		if(added == slot && (ped->bInVehicle ||
		   ped->m_nSelectedWepSlot == ped->GetWeaponSlot(WEAPONTYPE_UNARMED)))
			ped->m_nSelectedWepSlot = added;
		return;
	}
	CWeapon &weapon = ped->GetWeapon(slot);
	uint32 target = kCoverGunFloor;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *other = CCoop::GetPlayerPed(i);
		if(other == nil || other == ped || !other->HasWeaponSlot(slot))
			continue;
		CWeapon &theirs = other->GetWeapon(slot);
		if(theirs.m_eWeaponType == weapon.m_eWeaponType &&
		   theirs.m_nAmmoTotal > (int32)target)
			target = theirs.m_nAmmoTotal;
	}
	if(weapon.m_nAmmoTotal < (int32)target)
		ped->GrantAmmo(weapon.m_eWeaponType, target - weapon.m_nAmmoTotal);
	// The same rule for an SMG they already had: in a car or boat it is the
	// cover gun, so draw it rather than leaving a pistol or fists selected.
	if((ped->bInVehicle ||
	    ped->m_nSelectedWepSlot == ped->GetWeaponSlot(WEAPONTYPE_UNARMED)) &&
	   ped->m_nSelectedWepSlot != slot)
		ped->m_nSelectedWepSlot = slot;
}

void
ArmModePlayers(bool *given)
{
	for(int player = 0; player < NUMPLAYERS; player++){
		if(given[player])
			continue;
		CPlayerPed *ped = CCoop::GetPlayerPed(player);
		if(ped == nil)
			continue;
		EnsureCoverGun(ped);
		given[player] = true;
	}
}

// Whether a player is in the vehicle or on the way into it.  Deleting a
// vehicle takes its occupants with it -- ~CVehicle flags them to be destroyed --
// so a mode that means to delete one asks this first.
bool
PlayerUsingVehicle(CVehicle *vehicle)
{
	if(CountPlayersIn(vehicle) > 0)
		return true;
	for(int player = 0; player < NUMPLAYERS; player++){
		CPlayerPed *ped = CCoop::GetPlayerPed(player);
		if(ped != nil && ped->m_carInObjective == vehicle &&
		   (ped->m_nPedState == PED_SEEK_CAR || ped->m_nPedState == PED_ENTER_CAR || ped->m_nPedState == PED_CARJACK))
			return true;
	}
	return false;
}

// A mode's own car, handed back to the world: it becomes ordinary traffic,
// unlocked, and the world counts one more random car for it.
//
// The engine's CleanUpThisVehicle does that, and also takes a mission car off
// the count.  A mode's car was never on that count -- only the script's
// CREATE_CAR puts one there -- so that half of it is wrong here, and wrong
// every time.  The shift's suspect showed it: a case every ten seconds or
// so, and each one took the city's mission-car budget down a step and put the
// random count up, until the city was carrying more cars than it should.
void
HandBackToTraffic(CVehicle *vehicle)
{
	if(vehicle == nil)
		return;
	if(vehicle->VehicleCreatedBy != MISSION_VEHICLE)
		return;
	vehicle->bIsLocked = false;
	CCarCtrl::RemoveFromInterestingVehicleList(vehicle);
	vehicle->VehicleCreatedBy = RANDOM_VEHICLE;
	++CCarCtrl::NumRandomCars;
}

// A mode's own vehicle, handed back when the mode is over.
//
// The engine's CleanUpThisVehicle is not the right door for it.  It
// un-missions the car and unlocks it, so the car stands there for ever as
// ordinary traffic -- a pile of Bloodring Bangers, a Caddy, an RC toy -- and
// the save keeps it, because it is not a mission vehicle any more.  It also
// moves the traffic counters, which are for cars the traffic system owns: a
// mode's car was never in that system, so every mode that ended left the
// city one random car richer and one mission car poorer -- and the mission
// count went below zero, which is a number the city uses to decide whether
// it may put more cars on the street.
//
// So: nobody in it, out of the world; somebody in it, handed back to the
// world, which is what happens to a mission car -- with the counters it
// moved put back, because they count cars the traffic system owns and this
// one it never had.
void
ReleaseModeVehicle(CVehicle *vehicle)
{
	if(vehicle == nil)
		return;
	if(PlayerUsingVehicle(vehicle)){
		HandBackToTraffic(vehicle);
		return;
	}
	CCarCtrl::RemoveFromInterestingVehicleList(vehicle);
	CWorld::Remove(vehicle);
	CWorld::RemoveReferencesToDeletedObject(vehicle);
	delete vehicle;
}

// --- REVC-51: clearing the arena ---------------------------------------------
//
// A mode played in the middle of the city had the city in it: ordinary traffic
// and pedestrians stood inside the ring and drove through it.  When a mode
// starts, the ordinary vehicles and peds inside its ring are removed with the
// engine's own destructors -- so the vehicle and population counters go down
// with them -- and the population manager puts new ones back outside the ring,
// and after the mode ends.  A mode's own vehicles and the party are never
// touched; the rule itself is in ArenaClear.h and is host-tested in
// tests/wii_arena_clear_test.cpp.

const uint32 kArenaRefillLogMs = 5000;

bool s_arenaCleared;
uint32 s_arenaEndedAt;
bool s_arenaRefillLogged;

struct ArenaCounts
{
	int poolCars;
	int poolPeds;
	int randomCars;
	int parkedCars;
	int missionCars;
	int lawCars;
	uint32 totalPeds;
};

ArenaCounts
ReadArenaCounts(void)
{
	ArenaCounts c;
	c.poolCars = CPools::GetVehiclePool()->GetNoOfUsedSpaces();
	c.poolPeds = CPools::GetPedPool()->GetNoOfUsedSpaces();
	c.randomCars = CCarCtrl::NumRandomCars;
	c.parkedCars = CCarCtrl::NumParkedCars;
	c.missionCars = CCarCtrl::NumMissionCars;
	c.lawCars = CCarCtrl::NumLawEnforcerCars;
	c.totalPeds = CPopulation::ms_nTotalPeds;
	return c;
}

void
LogArenaCounts(const char *when, const ArenaCounts &c)
{
	COOP_LOG("WII coop: arena %s cars=%d peds=%d (traffic random=%d parked=%d mission=%d law=%d, total peds=%u)\n",
	         when, c.poolCars, c.poolPeds, c.randomCars, c.parkedCars,
	         c.missionCars, c.lawCars, c.totalPeds);
}

void
ClearArena(const CVector &centre, float radius)
{
	if(radius <= 0.0f)
		return;
	LogArenaCounts("before clear", ReadArenaCounts());

	int carsRemoved = 0;
	int pedsRemoved = 0;

	// Vehicles first.  An ordinary car inside the ring goes, and its ordinary
	// occupants are taken out first through CPopulation::RemovePed so the ped
	// counters follow and no occupant pointer is left behind.  A mode's own
	// vehicles (MISSION/PERMANENT, IsModeVehicle), a player's vehicle and a
	// vehicle carrying a mission ped stay, and so does the engine's own
	// CanBeDeleted veto.
	CVehiclePool *vehiclePool = CPools::GetVehiclePool();
	for(int i = 0; i < vehiclePool->GetSize(); i++){
		CVehicle *vehicle = vehiclePool->GetSlot(i);
		if(vehicle == nil)
			continue;
		const CVector pos = vehicle->GetPosition();
		const bool inRing = ArenaInRing(pos.x, pos.y, centre.x, centre.y, radius);
		if(!inRing)
			continue;
		const bool isModeVehicle =
			CCoopModes::IsModeVehicle(vehicle) ||
			vehicle->VehicleCreatedBy == MISSION_VEHICLE ||
			vehicle->VehicleCreatedBy == PERMANENT_VEHICLE;
		bool hasPlayer = PlayerUsingVehicle(vehicle);
		bool hasMissionOccupant = false;
		if(vehicle->pDriver != nil){
			if(vehicle->pDriver->IsPlayer())
				hasPlayer = true;
			if(vehicle->pDriver->CharCreatedBy != RANDOM_CHAR)
				hasMissionOccupant = true;
		}
		for(int j = 0; j < vehicle->m_nNumMaxPassengers; j++){
			CPed *passenger = vehicle->pPassengers[j];
			if(passenger == nil)
				continue;
			if(passenger->IsPlayer())
				hasPlayer = true;
			if(passenger->CharCreatedBy != RANDOM_CHAR)
				hasMissionOccupant = true;
		}
		if(!ArenaShouldRemoveVehicle(inRing, isModeVehicle, hasPlayer,
		                              hasMissionOccupant, vehicle->CanBeDeleted()))
			continue;
		if(vehicle->pDriver != nil)
			CPopulation::RemovePed(vehicle->pDriver);
		for(int j = 0; j < vehicle->m_nNumMaxPassengers; j++){
			if(vehicle->pPassengers[j] != nil)
				CPopulation::RemovePed(vehicle->pPassengers[j]);
		}
		CCarCtrl::RemoveFromInterestingVehicleList(vehicle);
		CWorld::Remove(vehicle);
		CWorld::RemoveReferencesToDeletedObject(vehicle);
		delete vehicle;
		carsRemoved++;
	}

	// Then the pedestrians on foot inside the ring.  Anyone still in a vehicle
	// is riding in one that stayed (a player's car, a mode's car, a mission's).
	CPedPool *pedPool = CPools::GetPedPool();
	for(int i = 0; i < pedPool->GetSize(); i++){
		CPed *ped = pedPool->GetSlot(i);
		if(ped == nil)
			continue;
		const CVector pos = ped->GetPosition();
		const bool inRing = ArenaInRing(pos.x, pos.y, centre.x, centre.y, radius);
		if(!inRing)
			continue;
		if(!ArenaShouldRemovePed(inRing, ped->IsPlayer(),
		                          ped->CharCreatedBy != RANDOM_CHAR,
		                          ped->bInVehicle, ped->CanBeDeleted()))
			continue;
		CPopulation::RemovePed(ped);
		pedsRemoved++;
	}

	COOP_LOG("WII coop: arena cleared cars=%d peds=%d\n", carsRemoved, pedsRemoved);
	LogArenaCounts("after clear", ReadArenaCounts());

	s_arenaCleared = true;
	s_arenaEndedAt = 0;
	s_arenaRefillLogged = false;
}

void
ClearArenaForMode(int mode, const CVector &centre)
{
	const float radius = ArenaClearRadius(mode);
	if(radius <= 0.0f)
		return;
	ClearArena(centre, radius);
}

// The mode that cleared the arena has turned off: log the city's counters
// now, and one more time a few seconds later to show that the population
// manager is putting traffic and pedestrians back and the counters were not
// left broken.
void
ArenaModeEnded(uint32 now)
{
	if(!s_arenaCleared)
		return;
	LogArenaCounts("at mode end", ReadArenaCounts());
	s_arenaEndedAt = now;
}

void
UpdateArenaRefill(uint32 now)
{
	if(!s_arenaCleared || s_arenaEndedAt == 0 || s_arenaRefillLogged)
		return;
	if(now - s_arenaEndedAt < kArenaRefillLogMs)
		return;
	LogArenaCounts("refilled", ReadArenaCounts());
	s_arenaRefillLogged = true;
}

// Whether the nod would put this player into a vehicle.  On foot the nod is
// the enter-vehicle button: CPlayerInfo::Process (and CCoop for a partner)
// takes the nearest car within ten metres on the flat that is neither wrecked
// nor on its roof.  This is that reach, a metre generous.  A press with a car
// in reach is somebody getting in, not somebody starting a game.
bool
VehicleInReach(CPlayerPed *ped)
{
	const CVector pos = ped->GetPosition();
	for(int i = CPools::GetVehiclePool()->GetSize() - 1; i >= 0; i--){
		CVehicle *vehicle = CPools::GetVehiclePool()->GetSlot(i);
		if(vehicle == nil || !vehicle->bUsesCollision)
			continue;
		if(vehicle->GetStatus() == STATUS_WRECKED || vehicle->GetStatus() == STATUS_TRAIN_MOVING)
			continue;
		if(vehicle->GetUp().z <= 0.3f && !vehicle->IsBike())
			continue;
		const CVector centre = vehicle->GetBoundCentre();
		if(Abs(centre.z - pos.z) > 4.0f)
			continue;
		if((centre - pos).Magnitude2D() <= 11.0f)
			return true;
	}
	return false;
}

// Whether anyone in the party is wanted.  The heat is the party's: the level the
// police read is player 1's, and the partners carry it with them, but a partner
// on a record of their own is as much the party's problem, so everyone in the
// world is asked.  The toy race, the dance-off and cops & robbers all start
// from something the party does in passing, and a party with the police after
// it is doing it for another reason -- a jump to clear a fence, a duck behind a
// car, a press of the nod at a door.  The cop shift and the smuggling run are
// not held back by this: the police are what they are about.
// How many of the party are in the world and able to play.
int
PlayersPresent(void)
{
	int count = 0;
	for(int player = 0; player < NUMPLAYERS; player++){
		CPlayerPed *ped = CCoop::GetPlayerPed(player);
		if(ped != nil && !ped->DyingOrDead() && ped->m_nPedState != PED_ARRESTED)
			count++;
	}
	return count;
}

// What a mode is worth.  A pot that does not care how many people are
// playing makes a four-player game worth less for each of them than a
// two-player one, and a party picks the game with the most people in it.
int
PotFor(int base, int players)
{
	if(players < 2)
		players = 2;
	return base + (base/2)*(players - 2);
}

bool
PartyWanted(void)
{
	for(int player = 0; player < NUMPLAYERS; player++){
		CPlayerPed *ped = CCoop::GetPlayerPed(player);
		if(ped != nil && ped->m_pWanted != nil && ped->m_pWanted->GetWantedLevel() > 0){
			// Said once, not once a frame: the arming paths ask this every
			// frame, and a test needs to be able to tell "the game refused"
			// from "the gesture was not read".
			static uint32 lastTold = 0;
			const uint32 now = CTimer::GetTimeInMilliseconds();
			if(now - lastTold > 2000){
				lastTold = now;
				COOP_LOG("WII coop: the party is wanted, a mode will not arm\n");
			}
			return true;
		}
	}
	return false;
}

// A law car the party is riding in -- two or more players, a player driving.
// The siren is asked separately: it is both how a shift arms and how it is
// stood down.
CVehicle *
FindCrewedLawCar(bool requireSiren)
{
	CVehicle *best = nil;
	int bestCount = 0;
	for(int player = 0; player < NUMPLAYERS; player++){
		CPlayerPed *ped = CCoop::GetPlayerPed(player);
		if(ped == nil || !ped->bInVehicle || ped->m_pMyVehicle == nil)
			continue;
		CVehicle *veh = ped->m_pMyVehicle;
		if(!veh->bIsLawEnforcer || !veh->IsCar())
			continue;
		if(veh->GetStatus() == STATUS_WRECKED || veh->IsUpsideDown() ||
		   veh->bIsInWater)
			continue;
		if(veh->pDriver == nil || !veh->pDriver->IsPlayer() ||
		   veh->pDriver->DyingOrDead() ||
		   veh->pDriver->m_nPedState == PED_ARRESTED)
			continue;
		if(requireSiren && !veh->m_bSirenOrAlarm)
			continue;
		int count = 0;
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *other = CCoop::GetPlayerPed(i);
			if(other != nil && other->bInVehicle && other->m_pMyVehicle == veh &&
			   !other->DyingOrDead() && other->m_nPedState != PED_ARRESTED)
				count++;
		}
		if(count >= 2 && count > bestCount){
			bestCount = count;
			best = veh;
		}
	}
	return best;
}

float
NearestPlayerDist(const CVector &pos)
{
	float best = 1000000.0f;
	for(int player = 0; player < NUMPLAYERS; player++){
		CPlayerPed *ped = CCoop::GetPlayerPed(player);
		if(ped == nil)
			continue;
		const float dist = (PlayerCoors(player) - pos).Magnitude();
		if(dist < best)
			best = dist;
	}
	return best;
}

CEntity *
NearestPlayerPed(const CVector &pos)
{
	CPlayerPed *best = nil;
	float bestDist = 1000000.0f;
	for(int player = 0; player < NUMPLAYERS; player++){
		CPlayerPed *ped = CCoop::GetPlayerPed(player);
		if(ped == nil)
			continue;
		const float dist = (ped->GetPosition() - pos).Magnitude();
		if(dist < bestDist){
			bestDist = dist;
			best = ped;
		}
	}
	return best;
}

CVector
CrewCentre(void)
{
	CVector sum(0.0f, 0.0f, 0.0f);
	int count = 0;
	for(int player = 0; player < NUMPLAYERS; player++){
		if(CCoop::GetPlayerPed(player) == nil)
			continue;
		sum += PlayerCoors(player);
		count++;
	}
	if(count == 0)
		return CVector(0.0f, 0.0f, 0.0f);
	return sum / (float)count;
}

bool
FindCarNodeNear(const CVector &point, float radius, CVector &out)
{
	const int32 node = ThePaths.FindNodeClosestToCoors(point, PATH_CAR, radius);
	if(node < 0)
		return false;
	out = ThePaths.m_pathNodes[node].GetPosition();
	return true;
}

// Sends the suspect away from the crew: a destination down the road in the
// direction it is already leaving in, re-pathed on a clock.  This is
// COMMAND_CAR_GOTO_COORDINATES' recipe, nothing more -- the suspect has no
// idea where the players are, it simply keeps going.
void
DriveSuspectAway(uint32 now)
{
	CVehicle *car = s_shift.suspectCar;
	if(car == nil)
		return;
	const CVector carPos = car->GetPosition();
	CVector away = carPos - CrewCentre();
	away.z = 0.0f;
	if(away.Magnitude() < 1.0f)
		away = car->GetForward();
	away.Normalise();

	const CVector destPoint = carPos + away * 800.0f;
	CVector dest;
	if(!FindCarNodeNear(destPoint, 400.0f, dest))
		dest = destPoint;

	if(CCarCtrl::JoinCarWithRoadSystemGotoCoors(car, dest, false))
		car->AutoPilot.m_nCarMission = MISSION_GOTOCOORDS_STRAIGHT;
	else
		car->AutoPilot.m_nCarMission = MISSION_GOTOCOORDS;
	car->SetStatus(STATUS_PHYSICS);
	car->bEngineOn = true;
	car->AutoPilot.m_nCruiseSpeed = car->AutoPilot.m_fMaxTrafficSpeed = 25;
	car->AutoPilot.m_nAntiReverseTimer = now;
	s_shift.nextRetargetAt = now + kRetargetMs;
}

// COMMAND_CREATE_CAR and COMMAND_CREATE_CHAR, then
// COMMAND_WARP_CHAR_INTO_CAR: the suspect is a mission car and a mission ped
// by the book, so every system that protects or cleans up script creations
// protects and cleans up this one.
bool
SpawnSuspect(uint32 now)
{
	const CVector crew = CrewCentre();

	CVector spawnPos;
	bool found = false;
	for(int attempt = 0; attempt < 4 && !found; attempt++){
		const float angle = DEGTORAD((float)CGeneral::GetRandomNumberInRange(0, 360));
		const CVector dir(Cos(angle), Sin(angle), 0.0f);
		found = FindCarNodeNear(crew + dir * kSpawnDistance, 45.0f, spawnPos);
	}
	if(!found)
		return false;

	CAutomobile *car = new CAutomobile(s_shift.spawnCarModel, MISSION_VEHICLE);
	if(car == nil)
		return false;
	spawnPos.z += 4.0f;
	car->SetPosition(spawnPos);
	CTheScripts::ClearSpaceForMissionEntity(spawnPos, car);
	car->SetStatus(STATUS_ABANDONED);
	car->bIsLocked = true;
	CCarCtrl::JoinCarWithRoadSystem(car);
	car->AutoPilot.m_nCarMission = MISSION_NONE;
	car->AutoPilot.m_nTempAction = TEMPACT_NONE;
	car->AutoPilot.m_nDrivingStyle = DRIVINGSTYLE_AVOID_CARS;
	car->AutoPilot.m_nCruiseSpeed = car->AutoPilot.m_fMaxTrafficSpeed = 25;
	car->AutoPilot.m_nCurrentLane = car->AutoPilot.m_nNextLane = 0;
	car->bEngineOn = true;
	car->m_nZoneLevel = CTheZones::GetLevelFromPosition(&spawnPos);
	car->bHasBeenOwnedByPlayer = true;

	CVector away = spawnPos - crew;
	away.z = 0.0f;
	away.Normalise();
	car->GetForward() = CVector(away.x, away.y, 0.0f);
	car->GetRight() = CVector(away.y, -away.x, 0.0f);
	car->GetUp() = CVector(0.0f, 0.0f, 1.0f);
	CWorld::Add(car);

	CCivilianPed *ped = new CCivilianPed(PEDTYPE_CIVMALE, s_shift.spawnPedModel);
	if(ped == nil){
		CWorld::Remove(car);
		CWorld::RemoveReferencesToDeletedObject(car);
		delete car;
		return false;
	}
	ped->CharCreatedBy = MISSION_CHAR;
	ped->bRespondsToThreats = false;
	ped->bAllowMedicsToReviveMe = false;
	ped->bIsPlayerFriend = false;
	CVector pedPos = car->GetPosition();
	pedPos.z += 1.0f;
	ped->SetPosition(pedPos);
	ped->SetOrientation(0.0f, 0.0f, 0.0f);
	CWorld::Add(ped);
	ped->m_nZoneLevel = CTheZones::GetLevelFromPosition(&pedPos);
	++CPopulation::ms_nTotalMissionPeds;
	ped->SetObjective(OBJECTIVE_ENTER_CAR_AS_DRIVER, car);
	ped->WarpPedIntoCar(car);

	car->RegisterReference((CEntity**)&s_shift.suspectCar);
	ped->RegisterReference((CEntity**)&s_shift.suspectPed);
	s_shift.suspectCar = car;
	s_shift.suspectPed = ped;

	DriveSuspectAway(now);
	CRadar::SetEntityBlip(BLIP_CAR, CPools::GetVehiclePool()->GetIndex(car), 0, BLIP_DISPLAY_BOTH);

	s_shift.caseActive = true;
	s_shift.caseStartAt = now;
	s_shift.stoppedSince = 0;
	s_shift.closeRetargetAt = now;
	return true;
}

// The ped and the car go away together: RemoveThisPed handles the seat and
// the mission-ped count, and the car takes the DELETE_CAR door.  A car a player
// has climbed into during the cleanup delay -- the takedown leaves it standing
// there for them -- is theirs instead and goes back to the world like an
// escaped one: deleting it would delete them.
void
RemoveSuspect(void)
{
	CPed *ped = s_shift.suspectPed;
	CVehicle *car = s_shift.suspectCar;
	if(ped != nil){
		ped->CleanUpOldReference((CEntity**)&s_shift.suspectPed);
		s_shift.suspectPed = nil;
		CTheScripts::RemoveThisPed(ped);
	}
	if(car != nil){
		car->CleanUpOldReference((CEntity**)&s_shift.suspectCar);
		s_shift.suspectCar = nil;
		if(PlayerUsingVehicle(car)){
			HandBackToTraffic(car);
			return;
		}
		CWorld::Remove(car);
		CWorld::RemoveReferencesToDeletedObject(car);
		delete car;
	}
}

// They got away: the world takes them back, the way a mission hands a car
// back to the traffic system.  The suspect simply becomes traffic again.
void
ReleaseSuspect(void)
{
	CPed *ped = s_shift.suspectPed;
	CVehicle *car = s_shift.suspectCar;
	if(ped != nil){
		CTheScripts::CleanUpThisPed(ped);
		ped->CleanUpOldReference((CEntity**)&s_shift.suspectPed);
		s_shift.suspectPed = nil;
	}
	if(car != nil){
		HandBackToTraffic(car);
		car->CleanUpOldReference((CEntity**)&s_shift.suspectCar);
		s_shift.suspectCar = nil;
	}
}

void
RunCleanup(void)
{
	if(s_shift.escaped)
		ReleaseSuspect();
	else
		RemoveSuspect();
	s_shift.cleanupPending = false;
}

void
CloseCase(uint32 now, bool caught, const char *why)
{
	if(caught){
		s_shift.streak++;
		// The streak is a reward and not an income that grows without end: the
		// bonus stops at kShiftStreakBonusCap cases, which is $500 a catch.
		const uint32 pay = 100 + 50 * (uint32)Min((int)s_shift.streak - 1, kShiftStreakBonusCap);
		CWorld::Players[CWorld::PlayerInFocus].m_nMoney += pay;
		s_shift.resultAt = now;
		s_shift.resultKind = SHIFT_RESULT_CAUGHT;
		s_shift.resultPay = pay;
		// The money: a case caught is the one moment in a shift that pays.
		// REVC-49: say what the takedown was, and what it paid, in the log,
		// so an unattended run shows the takedown and the wallet.
		ModeSound(SOUND_PICKUP_MONEY);
		COOP_LOG("WII coop: case closed (%s), streak %u, pay +$%u, money $%d\n",
		         why, (unsigned)s_shift.streak, (unsigned)pay,
		         CWorld::Players[CWorld::PlayerInFocus].m_nMoney);
	}else{
		s_shift.streak = 0;
		s_shift.resultAt = now;
		s_shift.resultKind = SHIFT_RESULT_AWAY;
		COOP_LOG("WII coop: case lost (%s)\n", why);
	}
	if(s_shift.suspectCar != nil)
		CRadar::ClearBlipForEntity(BLIP_CAR, CPools::GetVehiclePool()->GetIndex(s_shift.suspectCar));
	s_shift.caseActive = false;
	s_shift.stoppedSince = 0;
	s_shift.escaped = !caught;
	s_shift.cleanupPending = true;
	s_shift.cleanupAt = now + (caught ? kCleanupDelayMs : 0);
	s_shift.nextCaseAt = s_shift.cleanupAt + kCaseCooldownMs;
}

void
UpdateSpawnRequest(uint32 now)
{
	if(CStreaming::ms_aInfoForModel[s_shift.spawnCarModel].m_loadState != STREAMSTATE_LOADED ||
	   CStreaming::ms_aInfoForModel[s_shift.spawnPedModel].m_loadState != STREAMSTATE_LOADED){
		if(now - s_shift.spawnRequestAt > 4000){
			// Nothing came of it; try again later rather than stall the shift.
			s_shift.spawnPending = false;
			s_shift.nextCaseAt = now + kCaseCooldownMs;
		}
		return;
	}
	s_shift.spawnPending = false;
	if(!SpawnSuspect(now))
		s_shift.nextCaseAt = now + kCaseCooldownMs;
}

void
UpdateCase(uint32 now)
{
	CVehicle *car = s_shift.suspectCar;
	CPed *ped = s_shift.suspectPed;
	if(car == nil && ped == nil){
		CloseCase(now, false, "gone");
		return;
	}

	// A wreck, or a driver who is not getting up, closes it.
	if(car != nil && car->GetStatus() == STATUS_WRECKED){
		CloseCase(now, true, "wrecked");
		return;
	}
	if(ped != nil && ped->m_nPedState == PED_DEAD){
		CloseCase(now, true, "ped down");
		return;
	}

	// Once the driver is out of the car the case is the runner.
	const bool onFoot = car == nil || (car->pDriver == nil && ped != nil);
	const CVector target = (onFoot && ped != nil) ? ped->GetPosition() : car->GetPosition();

	if(onFoot && ped->m_nPedState != PED_FLEE_ENTITY)
		ped->SetFlee(NearestPlayerPed(target), 60000);

	const float nearest = NearestPlayerDist(target);
	if(nearest > kCaseLeash){
		CloseCase(now, false, "leash");
		return;
	}
	if(now - s_shift.caseStartAt > kCaseTimeoutMs){
		CloseCase(now, false, "timeout");
		return;
	}

	// Cornered: held still with a player on top of it.
	const float speed = onFoot ? ped->m_vecMoveSpeed.Magnitude() : car->GetMoveSpeed().Magnitude();
	if(nearest < kStopRange && speed < kStopSpeed){
		if(s_shift.stoppedSince == 0)
			s_shift.stoppedSince = now;
		else if(now - s_shift.stoppedSince >= kStopHoldMs){
			CloseCase(now, true, onFoot ? "cornered on foot" : "cornered");
			return;
		}
	}else{
		s_shift.stoppedSince = 0;
	}

	// Keep it running away: on a clock, and sooner when the crew is close.
	if(!onFoot && (now >= s_shift.nextRetargetAt ||
	   (nearest < kCloseRange && now >= s_shift.closeRetargetAt))){
		DriveSuspectAway(now);
		s_shift.closeRetargetAt = now + kCloseRetargetMs;
	}
}

void
StartCase(uint32 now)
{
	s_shift.spawnCarModel = kCaseCars[CGeneral::GetRandomNumberInRange(0, ARRAY_SIZE(kCaseCars))];
	s_shift.spawnPedModel = MI_MALE01;
	// REVC-49: STREAMFLAGS_PRIORITY, not a plain request.  CStreaming::Update
	// drops every request that is still queued at the end of the frame
	// unless it carries KEEP_IN_MEMORY or PRIORITY, and only one channel
	// read starts per frame, so the ped dff and the car dff/txd/anim
	// requests of a case were cancelled before they could load.  The case
	// then sat in "case open" retrying every cooldown for as long as the
	// shift lasted, and only spawned when the random car model happened to
	// be loaded already by traffic.  Priority requests are kept in the
	// queue and read first.
	CStreaming::RequestModel(s_shift.spawnCarModel, STREAMFLAGS_PRIORITY);
	CStreaming::RequestModel(s_shift.spawnPedModel, STREAMFLAGS_PRIORITY);
	s_shift.spawnPending = true;
	s_shift.spawnRequestAt = now;
	COOP_LOG("WII coop: case open\n");
}

void
EndShift(uint32 now, const char *why, int result)
{
	if(result != SHIFT_RESULT_NONE){
		s_shift.resultAt = now;
		s_shift.resultKind = result;
	}
	if(s_shift.caseActive){
		if(s_shift.suspectCar != nil)
			CRadar::ClearBlipForEntity(BLIP_CAR, CPools::GetVehiclePool()->GetIndex(s_shift.suspectCar));
		s_shift.caseActive = false;
		s_shift.escaped = true;
		s_shift.cleanupPending = true;
		s_shift.cleanupAt = now;
	}
	s_shift.spawnPending = false;
	s_shift.active = false;
	s_shift.streak = 0;
	s_shift.crewLostAt = 0;
	s_shift.stoppedSince = 0;
	s_shift.rearmAt = now + kShiftRearmMs;
	// The menu's police car goes back to the traffic system with the shift.
	for(int i = 0; i < NUMPLAYERS; i++)
		ReleaseLoaner(i);
	COOP_LOG("WII coop: cop shift off (%s)\n", why);
}

void
BeginShift(uint32 now)
{
	s_shift.active = true;
	for(int i = 0; i < NUMPLAYERS; i++)
		s_shift.gunGiven[i] = false;
	s_shift.streak = 0;
	s_shift.crewLostAt = 0;
	s_shift.resultAt = 0;
	s_shift.nextCaseAt = now + kShiftStartDelayMs;
	COOP_LOG("WII coop: cop shift on\n");
	CCoop::Notify("WII_CSH");
	ShowExplainer(EXPLAIN_SHIFT, now);
}

void
TryStartShift(uint32 now)
{
	if(!CoopMinigames || !CCoop::PairActive())
		return;
	if(ModeActive())
		return;
	if(now < s_shift.rearmAt)
		return;
	// The law's view of the party: nobody starts a shift with a record.
	if(PartyWanted())
		return;
	if(FindCrewedLawCar(true) == nil)
		return;

	ArmStart(MENU_SHIFT, now, CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 0.0f), 0);
}

// --- the smuggling run -------------------------------------------------------

// A path node on water.  Boats live on the car network's water-flagged nodes,
// and asking for one is how every point below stays on navigable water.
bool
FindWaterNodeNear(const CVector &point, float radius, CVector &out)
{
	const int32 node = ThePaths.FindNodeClosestToCoors(point, PATH_CAR, radius, false, false, false, true);
	if(node < 0)
		return false;
	out = ThePaths.m_pathNodes[node].GetPosition();
	return true;
}

// The boat player 1 is driving, if it is one a run can be sailed in.  The run
// is armed by player 1, because the world is streamed round player 1 and the
// whole party is held to them.  Nobody else can be aboard: a boat has no door
// frames, so the game gives it one passenger seat at most, and that seat is on
// top of the driver's (see CCoopModes::EscortBoat).  The Skimmer is a boat that
// flies, and holding it "slow in the ring" means nothing.  Only the arming uses
// this; once the run is on, each player's boat is whichever one they are
// driving.
CVehicle *
FindLeadBoat(void)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(0);
	if(ped == nil || ped->DyingOrDead() || !ped->bInVehicle || ped->m_pMyVehicle == nil)
		return nil;
	CVehicle *veh = ped->m_pMyVehicle;
	if(veh->GetVehicleAppearance() != VEHICLE_APPEARANCE_BOAT || veh->GetModelIndex() == MI_SKIMMER)
		return nil;
	if(veh->pDriver != ped || veh->GetStatus() == STATUS_WRECKED)
		return nil;
	return veh;
}

// The boat a player is driving, or nil.  Whether it is one the run made for them
// or one of their own makes no difference: the run starts when player 1 honks,
// and a partner may already be at the wheel.  The same goes for the boat they
// are in later; a crate belongs to a player, not to a hull.
CVehicle *
BoatOfPlayer(int player)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(player);
	if(ped == nil || ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED ||
	   !ped->bInVehicle || ped->m_pMyVehicle == nil)
		return nil;
	CVehicle *veh = ped->m_pMyVehicle;
	if(!veh->IsBoat() || veh->pDriver != ped || veh->GetStatus() == STATUS_WRECKED)
		return nil;
	return veh;
}

// A boat of the crew to measure from, for the heat that spawns round it and the
// boats made beside it: player 1's if they are at a wheel, otherwise the first
// partner's.  The run is the crew's and not any one boat's -- a boat that sinks
// takes its crate with it and the others sail on -- so it ends only when there
// is no boat at all.
CVehicle *
CrewReferenceBoat(void)
{
	for(int player = 0; player < NUMPLAYERS; player++){
		CVehicle *boat = BoatOfPlayer(player);
		if(boat != nil)
			return boat;
	}
	return nil;
}

void
SetRunBoat(CVehicle *boat)
{
	if(s_run.boat == boat)
		return;
	if(s_run.boat != nil)
		s_run.boat->CleanUpOldReference((CEntity**)&s_run.boat);
	s_run.boat = boat;
	if(boat != nil)
		boat->RegisterReference((CEntity**)&s_run.boat);
}

bool
BoatInDropRing(CVehicle *boat)
{
	if(boat == nil)
		return false;
	return (boat->GetPosition() - s_run.drop).Magnitude2D() < kDropRadius &&
	       boat->GetMoveSpeed().Magnitude() < kDropSpeed;
}

int
CountFlags(const bool *flags)
{
	int count = 0;
	for(int player = 0; player < NUMPLAYERS; player++)
		if(flags[player])
			count++;
	return count;
}

// The leg's crates are gone: a new leg, or the end of the run.
void
ClearLegCrates(void)
{
	for(int player = 0; player < NUMPLAYERS; player++){
		s_run.hasCrate[player] = false;
		s_run.loaded[player] = false;
		s_run.delivered[player] = false;
		s_run.unloadBoat[player] = -1;
		s_run.unloadSince[player] = 0;
	}
}

bool
AnyUnloading(void)
{
	for(int player = 0; player < NUMPLAYERS; player++)
		if(s_run.unloadSince[player] != 0)
			return true;
	return false;
}

// Water for one player's boat: to a side of the boat it is made beside and
// astern of it, further out for each player, then the other side, then straight
// astern.  It has to be water -- the same test the regroup uses for a boat it
// puts back -- and clear of anything standing at the surface, a pier or a moored
// boat, the boat it is beside and the other players' own included; a spot that
// fails either is not used, and a player with none waits as they would for any
// boat ride.  Player 1 is asked for a boat too, when theirs has been sunk.  The
// test is a sphere that reaches two metres under the surface, no deeper: a boat
// is not turned away from the shallows of a bay, only from what it would hit.
// Nothing is ever cleared from the spot (CTheScripts::ClearSpaceForMissionEntity
// deletes the vehicles it finds there, and the lead boat is one).
bool
FindEscortSpot(int player, CVehicle *lead, CVector &out)
{
	CVector right = lead->GetRight();
	CVector forward = lead->GetForward();
	right.z = 0.0f;
	forward.z = 0.0f;
	if(right.Magnitude() < 0.1f || forward.Magnitude() < 0.1f){
		right = CVector(1.0f, 0.0f, 0.0f);
		forward = CVector(0.0f, 1.0f, 0.0f);
	}
	right.Normalise();
	forward.Normalise();

	// Player 1 shares player 2's lane, on the other side of the boat.
	const int slot = player > 0 ? player - 1 : 0;
	const float lane = (float)slot;
	const float side = (player & 1) ? 1.0f : -1.0f;
	const float wide = kEscortGap * (1.0f + 0.8f*(float)(slot/2));
	const float back = kEscortBack + 6.0f*lane;
	const float offsets[4][2] = {
		{ side*wide, back },
		{ -side*wide, back },
		{ 0.0f, back + kEscortGap },
		{ 0.0f, back + 2.0f*kEscortGap },
	};
	for(int i = 0; i < 4; i++){
		CVector pos = lead->GetPosition() + right*offsets[i][0] - forward*offsets[i][1];
		float level;
		if(!CWaterLevel::GetWaterLevel(pos, &level, true))
			continue;
		pos.z = level;
		if(CWorld::TestSphereAgainstWorld(CVector(pos.x, pos.y, level + 2.0f), 4.0f, nil, true, true, false, true, false, false) != nil)
			continue;
		out = pos;
		return true;
	}
	return false;
}

// Lets go of a partner's boat the way the world takes back the Predators: it
// becomes any other boat on the water.  Never deleted here, so nobody sitting
// in it goes with it.
void
ReleaseEscort(int player)
{
	CVehicle *boat = s_run.escort[player];
	if(boat != nil){
		boat->CleanUpOldReference((CEntity**)&s_run.escort[player]);
		s_run.escort[player] = nil;
		ReleaseModeVehicle(boat);
	}
}

// The end of the run: the party's boats are handed back.  A partner at the
// wheel of one is taken out of the world first -- CCoop::Suspend, the same
// door a change of clothes uses -- and comes back by the usual rules: beside
// player 1 on foot, or after the boat ride if player 1 is still sailing.  Left
// where they were they would be stuck at the wheel of a boat at sea, which has
// no exit button for them while it floats.  Player 1 is not taken out; the boat
// they are in, if the run made it, simply becomes an ordinary boat.
void
ReleaseEscorts(void)
{
	bool crewed = false;
	for(int player = 1; player < NUMPLAYERS; player++){
		if(s_run.escort[player] != nil && s_run.escort[player]->pDriver != nil)
			crewed = true;
		// A partner may also keep their own boat for the run.  It is not in
		// s_run.escort[], but ending the run must still lift them out of it
		// rather than leave them stranded at sea.
		CPlayerPed *ped = CCoop::GetPlayerPed(player);
		if(ped != nil && ped->bInVehicle && ped->m_pMyVehicle != nil &&
		   ped->m_pMyVehicle->IsBoat() && ped->m_pMyVehicle->pDriver == ped)
			crewed = true;
	}
	if(crewed)
		CCoop::Suspend("smuggling run over");
	for(int player = 0; player < NUMPLAYERS; player++)
		ReleaseEscort(player);
}

// The drop marker: a radar blip in the game's target red, and a corona over
// the water so the ring is visible from the boat.  The corona is registered
// every frame while a drop is live and fades on its own once it stops being.
// SetCoordBlip takes a colour and ignores it -- every blip it makes is magenta
// -- so the colour is set after.
void
ClearDropMarker(void)
{
	if(s_run.blip >= 0){
		CRadar::ClearBlip(s_run.blip);
		s_run.blip = -1;
	}
}

void
PlaceDropMarker(void)
{
	s_run.blip = CRadar::SetCoordBlip(BLIP_COORD, s_run.drop, RADAR_TRACE_RED, BLIP_DISPLAY_BOTH);
	CRadar::ChangeBlipColour(s_run.blip, RADAR_TRACE_RED);
}

// A boat with its crate aboard, on the radar in the game's green.  Before a
// pickup the crate itself is the yellow coordinate marker; once it is aboard,
// this is the boat that has to reach the ring.
void
ClearObjectiveMarker(int player)
{
	if(s_run.objectiveBlip[player] >= 0){
		CRadar::ClearBlip(s_run.objectiveBlip[player]);
		s_run.objectiveBlip[player] = -1;
	}
	s_run.objectiveHandle[player] = -1;
}

void
ClearObjectiveMarkers(void)
{
	for(int player = 0; player < NUMPLAYERS; player++)
		ClearObjectiveMarker(player);
}

void
UpdateObjectiveMarker(int player, CVehicle *boat)
{
	const int32 handle = boat != nil ? CPools::GetVehiclePool()->GetIndex(boat) : -1;
	if(handle == s_run.objectiveHandle[player] && s_run.objectiveBlip[player] >= 0)
		return;
	ClearObjectiveMarker(player);
	if(handle < 0)
		return;
	s_run.objectiveBlip[player] = CRadar::SetEntityBlip(BLIP_CAR, handle,
		RADAR_TRACE_GREEN, BLIP_DISPLAY_BOTH);
	CRadar::ChangeBlipColour(s_run.objectiveBlip[player], RADAR_TRACE_GREEN);
	s_run.objectiveHandle[player] = handle;
}

// A crate nobody has yet.  A coordinate blip is enough on the radar; the corona
// is what makes it findable in the water ahead.  Four crates a few boat lengths
// apart are one smear on the radar and four stars on the water.
void
ClearCargoMarker(int player)
{
	if(s_run.cargoBlip[player] >= 0){
		CRadar::ClearBlip(s_run.cargoBlip[player]);
		s_run.cargoBlip[player] = -1;
	}
}

void
ClearCargoMarkers(void)
{
	for(int player = 0; player < NUMPLAYERS; player++)
		ClearCargoMarker(player);
}

void
UpdateCargoMarker(int player, bool show)
{
	if(!show){
		ClearCargoMarker(player);
		return;
	}
	if(s_run.cargoBlip[player] < 0){
		s_run.cargoBlip[player] = CRadar::SetCoordBlip(BLIP_COORD, s_run.cargoPos[player],
			RADAR_TRACE_YELLOW, BLIP_DISPLAY_BOTH);
		CRadar::ChangeBlipColour(s_run.cargoBlip[player], RADAR_TRACE_YELLOW);
	}
}

void
RegisterCargoCorona(int player)
{
	CCoronas::RegisterCorona((uintptr)&s_run + 0x40 + player,
		255, 220, 90, 255,
		s_run.cargoPos[player], 4.0f, 500.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
		CCoronas::FLARE_NONE, CCoronas::REFLECTION_ON,
		CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
}

void
RegisterDropCorona(void)
{
	CCoronas::RegisterCorona((uintptr)&s_run,
		255, 170, 70, 255,
		s_run.drop, 5.0f, 500.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
		CCoronas::FLARE_NONE, CCoronas::REFLECTION_ON,
		CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
}

// Three drops, each a leg on from the last and turning from the boat's own
// heading, each on water: the run follows the coast wherever it starts.  The
// nearest water node to a point three hundred metres out can be a node right
// beside where the leg started -- a narrow channel, a dock -- so a drop that
// lands within kMinDropSeparation of the boat or of an earlier drop is not
// taken, and another heading is tried.
bool
PlanRoute(CVehicle *boat)
{
	const CVector start = boat->GetPosition();
	CVector prev = start;
	CVector dir = boat->GetForward();
	dir.z = 0.0f;
	if(dir.Magnitude() < 0.1f)
		dir = CVector(1.0f, 0.0f, 0.0f);
	dir.Normalise();

	for(int leg = 0; leg < kDrops; leg++){
		bool found = false;
		for(int attempt = 0; attempt < 6 && !found; attempt++){
			const float turn = DEGTORAD((float)CGeneral::GetRandomNumberInRange(-70, 70));
			const float c = Cos(turn);
			const float s = Sin(turn);
			const CVector ndir(dir.x * c - dir.y * s, dir.x * s + dir.y * c, 0.0f);
			if(!FindWaterNodeNear(prev + ndir * kLegDistance, kDropSearch, s_run.dropPos[leg]))
				continue;
			bool tooClose = (s_run.dropPos[leg] - start).Magnitude2D() < kMinDropSeparation;
			for(int earlier = 0; earlier < leg && !tooClose; earlier++)
				tooClose = (s_run.dropPos[leg] - s_run.dropPos[earlier]).Magnitude2D() < kMinDropSeparation;
			if(!tooClose){
				dir = ndir;
				found = true;
			}
		}
		if(!found)
			return false;
		prev = s_run.dropPos[leg];
	}
	return true;
}

// The police boats are worth seeing on the radar even when they are behind the
// cargo boats.  They are light-blue entity blips, a colour the drop, the crates
// and the loaded boats do not use, and the only marker on the run that follows
// a moving thing besides the loaded boats.
void
ClearPursuerBlip(int index)
{
	if(s_run.pursuerBlip[index] >= 0){
		CRadar::ClearBlip(s_run.pursuerBlip[index]);
		s_run.pursuerBlip[index] = -1;
	}
}

void
PlacePursuerBlip(int index, CVehicle *boat)
{
	ClearPursuerBlip(index);
	if(boat == nil)
		return;
	const int32 handle = CPools::GetVehiclePool()->GetIndex(boat);
	if(handle < 0)
		return;
	s_run.pursuerBlip[index] = CRadar::SetEntityBlip(BLIP_CAR, handle,
		RADAR_TRACE_LIGHT_BLUE, BLIP_DISPLAY_BOTH);
	if(s_run.pursuerBlip[index] >= 0)
		CRadar::ChangeBlipColour(s_run.pursuerBlip[index], RADAR_TRACE_LIGHT_BLUE);
}

// The heat goes the way the suspect does: the world takes the boats back when
// the run is over, so a Predator drifts off as another boat on the water.
void
ReleasePursuers(void)
{
	for(int i = 0; i < 2; i++){
		CPed *cop = s_run.pursuerDriver[i];
		CVehicle *boat = s_run.pursuer[i];
		ClearPursuerBlip(i);
		if(cop != nil){
			CTheScripts::CleanUpThisPed(cop);
			cop->CleanUpOldReference((CEntity**)&s_run.pursuerDriver[i]);
			s_run.pursuerDriver[i] = nil;
		}
		if(boat != nil){
			// Let the released Predator drift as ordinary water traffic
			// instead of keeping the last chase order in its autopilot.
			boat->AutoPilot.m_nCarMission = MISSION_NONE;
			boat->AutoPilot.m_nTempAction = TEMPACT_NONE;
			boat->AutoPilot.m_nCruiseSpeed = 0;
			boat->CleanUpOldReference((CEntity**)&s_run.pursuer[i]);
			s_run.pursuer[i] = nil;
			// Out of the world, like the rest of the mode's vehicles: a
			// Predator left drifting in the bay is a boat for the rest of
			// the game, and the traffic counters it moved were never right.
			ReleaseModeVehicle(boat);
		}
	}
}

// Chase the smuggling boat: COMMAND_BOAT_GOTO_COORDS' recipe, on a water node
// beside the boat, re-aimed on a clock.  Not the car recipe: the road-system
// call searches the car network without ever looking at the vehicle it was
// given, so it would route a boat along roads; the boat mission steers
// straight at the destination, over water.
void
DrivePursuer(int index, uint32 now, CVehicle *boat)
{
	CVehicle *predator = s_run.pursuer[index];
	if(predator == nil || boat == nil || predator->GetStatus() == STATUS_WRECKED)
		return;
	CVector dest;
	if(!FindWaterNodeNear(boat->GetPosition(), 150.0f, dest))
		dest = boat->GetPosition();
	predator->AutoPilot.m_vecDestinationCoors = dest;
	predator->AutoPilot.m_nCarMission = MISSION_GOTOCOORDS_ASTHECROWSWIMS;
	predator->SetStatus(STATUS_PHYSICS);
	predator->bEngineOn = true;
	predator->AutoPilot.m_nCruiseSpeed = predator->AutoPilot.m_fMaxTrafficSpeed = 25;
	predator->AutoPilot.m_nAntiReverseTimer = now;
}

// A Predator's twin machine guns are its threat, not its decoration.  It only
// fires when the target is inside the arc ahead of its nose, which leaves the
// crew a blind side to shoot from or a hull to ram, and it pauses between
// bursts so the boat can be driven out of range.  The target is the nearest
// boat with a crate aboard; the rest of the crew can break the chase or put the
// police boat down.
void
FirePursuer(int index, uint32 now, CVehicle *target)
{
	CVehicle *predator = s_run.pursuer[index];
	if(predator == nil || target == nil || predator->pDriver == nil)
		return;
	if(predator->pDriver->DyingOrDead() ||
	   predator->pDriver->m_nPedState == PED_ARRESTED)
		return;
	if(predator->GetStatus() == STATUS_WRECKED || now < s_run.nextFireAt[index])
		return;

	const CVector toTarget = target->GetPosition() - predator->GetPosition();
	if(toTarget.Magnitude2D() > kPursuerFireRange)
		return;
	CVector flatTarget(toTarget.x, toTarget.y, 0.0f);
	if(flatTarget.Magnitude() < 0.1f)
		return;
	flatTarget.Normalise();
	CVector flatForward = predator->GetForward();
	flatForward.z = 0.0f;
	if(flatForward.Magnitude() < 0.1f)
		return;
	flatForward.Normalise();
	if(DotProduct(flatForward, flatTarget) < kPursuerFireCone)
		return;

	CVector aim = target->GetPosition();
	aim.z += 0.8f;
	predator->FireFixedMachineGunsAt(aim, kPursuerFireDamage);
	s_run.nextFireAt[index] = now + kPursuerFireMs;
	if(now >= s_run.nextFireLogAt){
		s_run.nextFireLogAt = now + 2000;
		COOP_LOG("WII coop dbg: police boat %d fires at %.0f %.0f from %.0f m\n",
		         index + 1, target->GetPosition().x, target->GetPosition().y,
		         (target->GetPosition() - predator->GetPosition()).Magnitude2D());
	}
}

// One police boat's worth of heat: the Predator is the game's own police
// boat, a cop drives it, and both halves are requested when the run arms so
// the first drop finds them in memory.  Each slot is sent once; a wrecked
// Predator does not come back, so putting one down is a real win for cover.
void
SpawnPursuer(uint32 now, CVehicle *boat, int index)
{
	if(s_run.pursuerSent[index] || s_run.pursuer[index] != nil || boat == nil)
		return;
	if(!CStreaming::HasModelLoaded(MI_PREDATOR) || !CStreaming::HasModelLoaded(MI_COP))
		return;

	CVector spawnPos;
	bool found = false;
	for(int attempt = 0; attempt < 8 && !found; attempt++){
		const float angle = DEGTORAD((float)CGeneral::GetRandomNumberInRange(0, 360));
		const CVector dir(Cos(angle), Sin(angle), 0.0f);
		CVector candidate;
		if(!FindWaterNodeNear(boat->GetPosition() + dir * kPursuerDistance, 200.0f, candidate))
			continue;
		// The 200 m search radius is wider than the 130 m it aims for, so the
		// nearest water node can be the one under the crew.  Spawning the
		// Predator on top of a crew boat crashed the run (seed-1 boot: spawn
		// at -604,-1280, exactly player 1's boat).  Check every crew boat.
		float crewX[NUMPLAYERS];
		float crewY[NUMPLAYERS];
		int crewCount = 0;
		for(int p = 0; p < NUMPLAYERS; p++){
			CVehicle *crewBoat = BoatOfPlayer(p);
			if(crewBoat == nil)
				continue;
			crewX[crewCount] = crewBoat->GetPosition().x;
			crewY[crewCount] = crewBoat->GetPosition().y;
			crewCount++;
		}
		if(!RunSpawnClearOfCrew(candidate.x, candidate.y, crewX, crewY,
		                         crewCount, kPursuerMinDistance))
			continue;
		spawnPos = candidate;
		found = true;
	}
	if(!found)
		return;

	CBoat *predator = new CBoat(MI_PREDATOR, MISSION_VEHICLE);
	if(predator == nil)
		return;
	spawnPos.z += predator->GetDistanceFromCentreOfMassToBaseOfModel();
	predator->SetPosition(spawnPos);
	predator->SetOrientation(0.0f, 0.0f, boat->GetForward().Heading());
	predator->GetMatrix().UpdateRW();
	predator->UpdateRwFrame();
	CTheScripts::ClearSpaceForMissionEntity(spawnPos, predator);
	predator->SetStatus(STATUS_ABANDONED);
	predator->bIsLocked = true;
	// A stock Predator is a 1,000-point hull.  This one has to be a threat the
	// one-time cover kit can answer rather than a wall the escort can only ram,
	// so the run's boats are lighter.  Ramming still works; a concentrated
	// burst now does too.
	predator->m_fHealth = 600.0f;
	predator->m_nAmmoInClip = 20;
	predator->AutoPilot.m_nCarMission = MISSION_NONE;
	predator->AutoPilot.m_nTempAction = TEMPACT_NONE;
	predator->AutoPilot.m_nCruiseSpeed = predator->AutoPilot.m_fMaxTrafficSpeed = 25;
	predator->bEngineOn = true;
	predator->m_nZoneLevel = CTheZones::GetLevelFromPosition(&spawnPos);
	CWorld::Add(predator);

	CCopPed *cop = new CCopPed(COP_STREET);
	if(cop == nil){
		CWorld::Remove(predator);
		CWorld::RemoveReferencesToDeletedObject(predator);
		delete predator;
		return;
	}
	cop->CharCreatedBy = MISSION_CHAR;
	cop->bRespondsToThreats = false;
	cop->bAllowMedicsToReviveMe = false;
	cop->bIsPlayerFriend = false;
	CVector copPos = predator->GetPosition();
	copPos.z += 1.0f;
	cop->SetPosition(copPos);
	cop->SetOrientation(0.0f, 0.0f, 0.0f);
	CWorld::Add(cop);
	cop->m_nZoneLevel = CTheZones::GetLevelFromPosition(&copPos);
	++CPopulation::ms_nTotalMissionPeds;
	// CPed::SetObjective refuses to give a non-player an ENTER_CAR_AS_DRIVER
	// order for a boat unless the ped is already standing on it (PedAI.cpp,
	// the boat guard in the ENTER_CAR case), and WarpPedIntoCar then seats
	// nobody in the driver's place.  The cop was left bInVehicle with
	// predator->pDriver nil, so DrivePursuer sailed the Predator but
	// FirePursuer returned at its pDriver check: the heat never fired a shot.
	// The cop is being warped straight into the boat, so stand it on the boat
	// for the order and restore its surface afterwards.
	CPhysical *savedSurface = cop->m_pCurrentPhysSurface;
	cop->m_pCurrentPhysSurface = predator;
	cop->SetObjective(OBJECTIVE_ENTER_CAR_AS_DRIVER, predator);
	cop->m_pCurrentPhysSurface = savedSurface;
	cop->WarpPedIntoCar(predator);

	predator->RegisterReference((CEntity**)&s_run.pursuer[index]);
	cop->RegisterReference((CEntity**)&s_run.pursuerDriver[index]);
	s_run.pursuer[index] = predator;
	s_run.pursuerDriver[index] = cop;
	s_run.pursuerSent[index] = true;
	PlacePursuerBlip(index, predator);
	DrivePursuer(index, now, boat);
	COOP_LOG("WII coop: heat on the water\n");
	float nearest = -1.0f;
	for(int p = 0; p < NUMPLAYERS; p++){
		CVehicle *crewBoat = BoatOfPlayer(p);
		if(crewBoat == nil)
			continue;
		const float d = (spawnPos - crewBoat->GetPosition()).Magnitude2D();
		if(nearest < 0.0f || d < nearest)
			nearest = d;
	}
	COOP_LOG("WII coop: police boat %d at %.0f %.0f, %.0f m from the crew\n",
	         index + 1, spawnPos.x, spawnPos.y, nearest);
}

// The boat the heat goes for, from where a police boat is: the nearest with a
// crate aboard, and until anybody has one, the nearest of the crew.  A boat that
// has unloaded is out of it.
CVehicle *
ChaseTarget(const CVector &from)
{
	CVehicle *best = nil;
	float bestDist = 0.0f;
	for(int pass = 0; pass < 2 && best == nil; pass++){
		for(int player = 0; player < NUMPLAYERS; player++){
			if(pass == 0 && !s_run.loaded[player])
				continue;
			/* The fallback pass must still respect the comment above: a boat
			 * that already unloaded, or lost its crate, is out of the hunt. */
			if(pass == 1 && (s_run.delivered[player] || !s_run.hasCrate[player]))
				continue;
			CVehicle *boat = BoatOfPlayer(player);
			if(boat == nil)
				continue;
			const float dist = (boat->GetPosition() - from).Magnitude2D();
			if(best == nil || dist < bestDist){
				best = boat;
				bestDist = dist;
			}
		}
	}
	return best;
}

void
UpdatePursuers(uint32 now)
{
	const bool retarget = now >= s_run.nextRetargetAt;
	if(retarget)
		s_run.nextRetargetAt = now + kPursuerRetargetMs;
	for(int i = 0; i < 2; i++){
		CVehicle *predator = s_run.pursuer[i];
		if(predator == nil || predator->GetStatus() == STATUS_WRECKED){
			// A police boat sunk.  Putting the heat down is worth something
			// of its own: the Predators shoot the boats with a crate aboard,
			// so a boat that sat in a corner would otherwise be paid the same
			// as the ones that fought, and a Predator that went down was
			// worth nothing at all.  The money is the party's; the log says
			// who was nearest.
			if(s_run.pursuerSent[i] && !s_run.pursuerPaid[i]){
				s_run.pursuerPaid[i] = true;
				int shooter = -1;
				float bestDist = 0.0f;
				for(int p = 0; p < NUMPLAYERS; p++){
					CPlayerPed *ped = CCoop::GetPlayerPed(p);
					if(ped == nil || ped->DyingOrDead())
						continue;
					const float dist = (PlayerCoors(p) - s_run.pursuerPos[i]).Magnitude2D();
					if(shooter < 0 || dist < bestDist){
						shooter = p;
						bestDist = dist;
					}
				}
				CWorld::Players[CWorld::PlayerInFocus].m_nMoney += kPursuerPay;
				s_run.policeDownAt = now;
				COOP_LOG("WII coop: player %d sank a police boat, +$%d\n",
					shooter + 1, kPursuerPay);
			}
			ClearPursuerBlip(i);
			continue;
		}
		s_run.pursuerPos[i] = predator->GetPosition();
		CVehicle *target = ChaseTarget(predator->GetPosition());
		if(target == nil)
			continue;
		if(retarget)
			DrivePursuer(i, now, target);
		FirePursuer(i, now, target);
	}
}

void ReleaseLoaner(int player);

// The crates wait about ninety metres short of the drop, on the line from the
// middle of the crew: nobody starts with one in their lap, and every boat has
// its own to steer for.  They lie in a line across the route, a few boat
// lengths apart, so that the whole crew gathers at one spot to load and nobody
// has to leave the others behind to fetch theirs -- the party is held within
// fifty metres of player 1 on the water, and this is what makes that a rule the
// run can be played inside.  Each player is given the crate on their own side of
// the route, so the boats do not cross to reach them.  It is planned when a leg
// actually begins, because on the menu start the escort boats do not exist yet
// when the run arms, and by then every player who has a boat has one.
void
PlanCargoForLeg(void)
{
	ClearLegCrates();

	int haulers[NUMPLAYERS];
	CVehicle *boats[NUMPLAYERS];
	int count = 0;
	CVector mid(0.0f, 0.0f, 0.0f);
	for(int player = 0; player < NUMPLAYERS; player++){
		CVehicle *boat = BoatOfPlayer(player);
		if(boat == nil)
			continue;
		haulers[count] = player;
		boats[count] = boat;
		mid += boat->GetPosition();
		count++;
	}
	if(count == 0)
		return;
	mid = mid * (1.0f/(float)count);

	const CVector drop = s_run.dropPos[s_run.leg];
	CVector dir = drop - mid;
	dir.z = 0.0f;
	if(dir.Magnitude() < 1.0f)
		dir = CVector(1.0f, 0.0f, 0.0f);
	dir.Normalise();
	const CVector right(dir.y, -dir.x, 0.0f);

	// The middle of the line.  The nearest water to a point on the route can be
	// the drop itself near a coast, and a crate in the unload ring would be
	// unloaded the moment it was loaded; the drop is the last resort.
	CVector centre = drop;
	CVector planned;
	if(FindWaterNodeNear(drop - dir*kCargoDistance, kCargoSearch, planned) &&
	   (planned - drop).Magnitude2D() >= kCargoMinFromDrop)
		centre = planned;

	// Left to right across the route, by where the boats are now.
	float lateral[NUMPLAYERS];
	int order[NUMPLAYERS];
	for(int i = 0; i < count; i++){
		lateral[i] = DotProduct(boats[i]->GetPosition() - mid, right);
		order[i] = i;
	}
	for(int i = 1; i < count; i++){
		const int k = order[i];
		int j = i - 1;
		for(; j >= 0 && lateral[order[j]] > lateral[k]; j--)
			order[j + 1] = order[j];
		order[j + 1] = k;
	}

	for(int slot = 0; slot < count; slot++){
		const int player = haulers[order[slot]];
		const float lateral = ((float)slot - 0.5f*(float)(count - 1))*kCargoSpacing;
		CVector at = centre + right*lateral;
		float level;
		// A crate beside the middle can be dry near a coast, or nearer the ring
		// than the middle is: it shares the middle's spot instead.
		if(!CWaterLevel::GetWaterLevel(at, &level, true) ||
		   (at - drop).Magnitude2D() < kCargoMinFromDrop)
			at = centre;
		else
			at.z = level;
		s_run.cargoPos[player] = at;
		// The matching spot just inside the ring, on the same side of the
		// route and nearer the middle: the scripted seek sails each boat
		// straight from its crate to its own unloading point, so four boats do
		// not cross or pile up.  All four are within 16 m of the ring centre.
		float unloadX, unloadY;
		RunUnloadPoint(drop.x, drop.y, dir.x, dir.y, lateral, unloadX, unloadY);
		CVector unload(unloadX, unloadY, drop.z);
		float unloadLevel;
		if(CWaterLevel::GetWaterLevel(unload, &unloadLevel, true))
			unload.z = unloadLevel;
		s_run.unloadPos[player] = unload;
		s_run.hasCrate[player] = true;
	}
	COOP_LOG("WII coop: drop %d, %d crates\n", s_run.leg + 1, count);
	COOP_LOG("WII coop: drop %d at %.0f %.0f\n", s_run.leg + 1, drop.x, drop.y);
	for(int player = 0; player < NUMPLAYERS; player++){
		if(s_run.hasCrate[player])
			COOP_LOG("WII coop: crate for player %d at %.0f %.0f, unload at %.0f %.0f\n",
			         player + 1, s_run.cargoPos[player].x, s_run.cargoPos[player].y,
			         s_run.unloadPos[player].x, s_run.unloadPos[player].y);
	}
}

bool
StartRunAt(uint32 now, CVehicle *boat)
{
	if(boat == nil || !PlanRoute(boat))
		return false;

	ClearObjectiveMarkers();
	ClearCargoMarkers();
	CStreaming::RequestModel(MI_PREDATOR, 0);
	CStreaming::RequestModel(MI_COP, 0);

	SetRunBoat(boat);
	s_run.active = true;
	s_run.leg = 0;
	for(int i = 0; i < NUMPLAYERS; i++)
		s_run.gunGiven[i] = false;
	s_run.cargoPlanned = false;
	s_run.firstHeat = false;
	s_run.pursuerSent[0] = false;
	s_run.pursuerSent[1] = false;
	s_run.pursuerPaid[0] = false;
	s_run.pursuerPaid[1] = false;
	s_run.policeDownAt = 0;
	s_run.drop = s_run.dropPos[0];
	ClearLegCrates();
	s_run.crewLostAt = 0;
	s_run.resultAt = 0;
	s_run.resultKind = 0;
	s_run.nextRetargetAt = now;
	s_run.nextFireAt[0] = 0;
	s_run.nextFireAt[1] = 0;
	s_run.nextFireLogAt = 0;
	PlaceDropMarker();
	COOP_LOG("WII coop: smuggling run on\n");
	CCoop::Notify("WII_CSR");
	ShowExplainer(EXPLAIN_RUN, now);
	return true;
}

// Every player who is up gets a boat to haul in.  Anyone already driving a boat
// keeps it; anyone else -- on the dock or in a car when a world-started run
// begins, or in the water since their boat went down -- is moved to a boat
// beside the one given, the way SpawnPartner does for a partner who arrives
// later.  This is where a sunk boat is replaced: at the start of a leg, not
// halfway through one, and the player is counted in again by the crates being
// laid out after it.
void
SeatRunCrew(CVehicle *beside)
{
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil || ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)
			continue;
		CVehicle *current = ped->bInVehicle ? ped->m_pMyVehicle : nil;
		if(current != nil && current->IsBoat() && current->pDriver == ped &&
		   current->GetStatus() != STATUS_WRECKED)
			continue;
		if(ped->bInVehicle)
			MenuLeaveVehicle(ped);
		CVehicle *escort = CCoopModes::EscortBoat(i, beside);
		if(escort != nil && !SeatMenuDriver(ped, escort))
			COOP_LOG("WII coop: could not seat run player %d\n", i + 1);
	}
}

void
BeginRunWorld(uint32 now)
{
	CVehicle *boat = FindLeadBoat();
	if(boat == nil || !StartRunAt(now, boat))
		return;
	SeatRunCrew(boat);
}

void
TryStartRun(uint32 now)
{
	if(!CoopMinigames || !CCoop::PairActive())
		return;
	if(ModeActive())
		return;
	if(now < s_run.rearmAt)
		return;
	// Player 1 at the wheel of a boat and the horn: the rest of the party is
	// given boats of their own beside it as they come into the world, by
	// CCoopModes::EscortBoat.
	CVehicle *boat = FindLeadBoat();
	if(boat == nil)
		return;
	CPad *pad = GetPadFromVehicleDriver(boat);
	if(pad == nil || !pad->GetHorn())
		return;
	ArmStart(MENU_RUN, now, CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 0.0f), 0);
}

void
EndRun(uint32 now, const char *why)
{
	ClearDropMarker();
	ClearObjectiveMarkers();
	ClearCargoMarkers();
	ReleasePursuers();
	ReleaseEscorts();
	SetRunBoat(nil);
	// A lead boat the menu made is a loaner and goes back with the run; a
	// player's own boat was never in this slot and is left alone.
	ReleaseLoaner(0);
	s_run.active = false;
	s_run.resultAt = now;
	s_run.resultKind = strcmp(why, "delivered") == 0 ? 1 : 2;
	s_run.rearmAt = now + kRearmMs;
	ClearLegCrates();
	s_run.crewLostAt = 0;
	COOP_LOG("WII coop: smuggling run off (%s)\n", why);
}

// One boat has unloaded in the ring.  The pay is the party's, and each boat
// that gets its crate there earns it: three boats make three times the money of
// one, which is what a crew is for.
void
DeliverCrate(int player)
{
	s_run.loaded[player] = false;
	s_run.delivered[player] = true;
	s_run.unloadBoat[player] = -1;
	s_run.unloadSince[player] = 0;
	ClearObjectiveMarker(player);
	ClearCargoMarker(player);
	CWorld::Players[CWorld::PlayerInFocus].m_nMoney += kDropPay;
	ModeSound(SOUND_PICKUP_MONEY);
	COOP_LOG("WII coop: player %d unloaded\n", player + 1);
	COOP_LOG("WII coop: drop pay +$%d, money $%d\n", kDropPay,
	         CWorld::Players[CWorld::PlayerInFocus].m_nMoney);
}

// Every crate of the leg that is still owed has been unloaded: the leg is
// done, and the run moves on to the next drop.
void
CompleteDrop(uint32 now)
{
	ClearObjectiveMarkers();
	ClearCargoMarkers();
	ClearLegCrates();
	CPlayerPed *lead = FindPlayerPed();
	if(lead != nil && lead->m_pWanted != nil && lead->m_pWanted->GetWantedLevel() < 3)
		lead->m_pWanted->SetWantedLevel(lead->m_pWanted->GetWantedLevel() + 1);

	s_run.leg++;
	s_run.cargoPlanned = false;
	COOP_LOG("WII coop: drop %d of %d\n", s_run.leg, kDrops);
	if(s_run.leg >= kDrops){
		CWorld::Players[CWorld::PlayerInFocus].m_nMoney += 300;
		COOP_LOG("WII coop: smuggling cache +$300, money $%d\n",
		         CWorld::Players[CWorld::PlayerInFocus].m_nMoney);
		if(lead != nil){
			if(lead->DoesPlayerWantNewWeapon(WEAPONTYPE_UZI, true))
				lead->GiveWeapon(WEAPONTYPE_UZI, 120, true);
			else
				lead->GrantAmmo(WEAPONTYPE_UZI, 120);
		}
		EndRun(now, "delivered");
		return;
	}

	ClearDropMarker();
	s_run.drop = s_run.dropPos[s_run.leg];
	PlaceDropMarker();
	// The second Predator joins on the second drop.  A boat that has already
	// been sent is not replaced if the crew put it down; the pair is the run's
	// heat, not an endless supply.
	//
	// The second Predator is not spawned here.  It used to be, on the one
	// frame the second drop began, and if the model was not loaded or there
	// was no water near the boat it never came at all.  The run asks for it
	// every frame until it turns up.
	//
	// Neither are the crates laid out here: the next frame does it, after
	// SeatRunCrew has given a boat to anyone who lost theirs.
}

void
UpdateRun(uint32 now)
{
	if(!s_run.active){
		TryStartRun(now);
		return;
	}
	if(!CCoop::PairActive()){
		EndRun(now, "session");
		return;
	}

	// The run is the crew's, not any one boat's: it goes on while anybody is at
	// the wheel of a boat.  A boat that is sunk takes its crate with it and its
	// player swims until the next leg, when a new boat is made for them; the
	// others sail on.  It used to be tied to player 1's boat -- lose it, or step
	// ashore for five seconds, and the run was over for everybody -- and the
	// partner only ever covered for whoever carried the one crate.
	CVehicle *boat = CrewReferenceBoat();
	SetRunBoat(boat);
	if(boat == nil){
		if(s_run.crewLostAt == 0){
			s_run.crewLostAt = now;
		}else if(now - s_run.crewLostAt >= kCrewGraceMs){
			EndRun(now, "crew lost");
			return;
		}
		// A halt while nobody is aboard does not keep counting towards an
		// unload.
		for(int player = 0; player < NUMPLAYERS; player++)
			s_run.unloadSince[player] = 0;
		UpdatePursuers(now);
		return;
	}
	s_run.crewLostAt = 0;

	// One Predator from the first leg: the crew has heat on the way to the
	// crates, so there is something to cover from the start.  After this the
	// drops bring the rest of the heat.
	if(!s_run.firstHeat && s_run.leg == 0){
		SpawnPursuer(now, boat, 0);
		if(s_run.pursuer[0] != nil)
			s_run.firstHeat = true;
	}

	// The second Predator, from the second drop onwards.  It used to be
	// spawned on the one frame the second drop began: if the model was not
	// loaded yet, or there was no water near the boat, the boat never came
	// and the run went on without it for the rest of the way.  It is asked
	// for every frame until it turns up.
	if(s_run.leg >= 1)
		SpawnPursuer(now, boat, 1);

	// A leg begins with a boat for everyone who is up and a crate for each boat.
	if(!s_run.cargoPlanned){
		SeatRunCrew(boat);
		PlanCargoForLeg();
		s_run.cargoPlanned = true;
		ClearObjectiveMarkers();
		ClearCargoMarkers();
	}

	// The cargo: every boat fetches its own crate and takes it to the ring, and
	// the cops chase whichever loaded boat is nearest.  A boat that is lost
	// during the leg -- sunk, or left -- takes its crate with it, and the leg goes
	// on without that player; they are not owed a delivery, and have a boat and
	// a crate again on the next leg.
	for(int player = 0; player < NUMPLAYERS; player++){
		if(!s_run.hasCrate[player] || s_run.delivered[player]){
			ClearObjectiveMarker(player);
			ClearCargoMarker(player);
			s_run.unloadSince[player] = 0;
			continue;
		}
		CVehicle *crewBoat = BoatOfPlayer(player);
		if(crewBoat == nil){
			s_run.hasCrate[player] = false;
			s_run.loaded[player] = false;
			s_run.unloadBoat[player] = -1;
			s_run.unloadSince[player] = 0;
			ClearObjectiveMarker(player);
			ClearCargoMarker(player);
			COOP_LOG("WII coop: player %d lost their boat, and their cargo\n", player + 1);
			continue;
		}

		if(!s_run.loaded[player] &&
		   (crewBoat->GetPosition() - s_run.cargoPos[player]).Magnitude2D() < kCargoRadius){
			s_run.loaded[player] = true;
			s_run.unloadBoat[player] = -1;
			s_run.unloadSince[player] = 0;
			ClearCargoMarker(player);
			COOP_LOG("WII coop: player %d has the cargo\n", player + 1);
		}

		UpdateObjectiveMarker(player, s_run.loaded[player] ? crewBoat : nil);
		UpdateCargoMarker(player, !s_run.loaded[player]);
		if(!s_run.loaded[player]){
			RegisterCargoCorona(player);
			s_run.unloadBoat[player] = -1;
			s_run.unloadSince[player] = 0;
			continue;
		}

		// A boat unloads its own crate, and it has to hold still in the ring to
		// do it.  The others' unloading goes on beside it.
		const int32 handle = CPools::GetVehiclePool()->GetIndex(crewBoat);
		if(handle != s_run.unloadBoat[player]){
			s_run.unloadBoat[player] = handle;
			s_run.unloadSince[player] = 0;
		}
		if(BoatInDropRing(crewBoat)){
			if(s_run.unloadSince[player] == 0)
				s_run.unloadSince[player] = now;
			else if(now - s_run.unloadSince[player] >= kUnloadMs)
				DeliverCrate(player);
		}else{
			s_run.unloadSince[player] = 0;
		}
	}

	// The leg is done when every crate that is still owed is in the ring.
	int owed = 0;
	int unloaded = 0;
	for(int player = 0; player < NUMPLAYERS; player++){
		if(!s_run.hasCrate[player])
			continue;
		if(s_run.delivered[player])
			unloaded++;
		else
			owed++;
	}
	if(owed == 0){
		if(unloaded > 0){
			CompleteDrop(now);
			return;
		}
		// Every crate of the leg went down with its boat, and somebody is
		// still afloat: lay the leg out again, with new boats for the rest.
		s_run.cargoPlanned = false;
	}

	UpdatePursuers(now);
	RegisterDropCorona();
}

// --- the Bloodring derby -----------------------------------------------------

// The derby is ramming only: the fire button reads as off for the duration,
// the same way the one-operator rule keeps a driver from firing under a
// gunner.  The button is the one CPad::GetWeapon reads for this pad's control
// mode, and nothing else -- on the Wii's own layout that is B, while A keeps
// accelerating.  Cleared after CPad::UpdatePads, before the world processes.
void
SuppressFire(CPad *pad)
{
	const int mode = CPad::IsAffectedByController ? pad->Mode : 0;
	switch(mode){
	case 2: pad->NewState.Cross = false; break;
	case 3: pad->NewState.RightShoulder1 = false; break;
	default: pad->NewState.Circle = false; break;
	}
}

// A mission-style ring on the ground: a circle of coronas marking a pitch,
// a stage or a drop-off, the way the derby and the hill already mark theirs.
// The caller owns the key block; ids below it are for the mode's other marks.
void
RegisterGroundRing(uintptr key, const CVector *points, int count, CRGBA colour, float size)
{
	for(int i = 0; i < count; i++)
		CCoronas::RegisterCorona(key + i, colour.r, colour.g, colour.b, 255,
			points[i], size, 250.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
			CCoronas::FLARE_NONE, CCoronas::REFLECTION_OFF,
			CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
}

// A marker that can be seen over a crowd and from further than a ground
// corona: three stars stacked into a short column.  The HUD's objective tag
// still works past the corona draw distance; this is the in-world part.
void
RegisterBeacon(uintptr key, const CVector &at, const CRGBA &colour, float size)
{
	for(int level = 0; level < 3; level++){
		CVector point = at;
		point.z += 2.0f + level*3.2f;
		CCoronas::RegisterCorona(key + level, colour.r, colour.g, colour.b, 255,
			point, size*(1.0f - level*0.18f), 250.0f,
			gpCoronaTexture[CCoronas::TYPE_STAR],
			CCoronas::FLARE_NONE, CCoronas::REFLECTION_OFF,
			CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
	}
}

// The target each mode is actually asking the player to reach.  Kept next to
// the update code so the blips, the in-world beacons and the HUD's arrow all
// agree on one place instead of each choosing its own.
void
RegisterObjectiveBeacons(void)
{
	if(s_shift.active && s_shift.caseActive){
		if(s_shift.suspectCar != nil)
			RegisterBeacon((uintptr)&s_shift + 0x100, s_shift.suspectCar->GetPosition(),
				CRGBA(255, 90, 80, 255), 3.5f);
		else if(s_shift.suspectPed != nil)
			RegisterBeacon((uintptr)&s_shift + 0x100, s_shift.suspectPed->GetPosition(),
				CRGBA(255, 90, 80, 255), 3.5f);
	}

	// The ring is always marked; each crate not yet aboard is marked in the colour
	// of the player it belongs to.
	if(s_run.active){
		RegisterBeacon((uintptr)&s_run + 0x100, s_run.drop, CRGBA(255, 190, 90, 255), 4.0f);
		for(int i = 0; i < NUMPLAYERS; i++){
			if(s_run.hasCrate[i] && !s_run.loaded[i] && !s_run.delivered[i])
				RegisterBeacon((uintptr)&s_run + 0x110 + i*8, s_run.cargoPos[i],
					kCoopColours[i], 3.0f);
		}
	}

	if(s_derby.active && !s_derby.finished)
		RegisterBeacon((uintptr)&s_derby + 0x100, s_derby.centre,
			CRGBA(255, 220, 90, 255), 3.5f);

	if(s_pitch.active && !s_pitch.finished)
		RegisterBeacon((uintptr)&s_pitch + 0x100,
			s_pitch.ball != nil ? s_pitch.ball->GetPosition() : s_pitch.centre,
			CRGBA(255, 230, 120, 255), 3.8f);

	if(s_koth.active && !s_koth.finished)
		RegisterBeacon((uintptr)&s_koth + 0x100, s_koth.centre,
			CRGBA(255, 215, 80, 255), 3.5f);

	if(s_dance.active && !s_dance.finished)
		RegisterBeacon((uintptr)&s_dance + 0x100, s_dance.centre,
			CRGBA(245, 110, 210, 255), 3.0f);

	if(s_cnr.active && !s_cnr.finished){
		RegisterBeacon((uintptr)&s_cnr + 0x100, s_cnr.casePos,
			CRGBA(255, 130, 70, 255), 3.2f);
		RegisterBeacon((uintptr)&s_cnr + 0x110, s_cnr.getaway,
			CRGBA(120, 255, 130, 255), 3.2f);
	}

	if(s_rc.active && !s_rc.finished){
		for(int i = 0; i < NUMPLAYERS; i++){
			if(s_rc.nextGate[i] < 0)
				continue;
			RegisterBeacon((uintptr)&s_rc + 0x100 + i*8,
				s_rc.gate[s_rc.nextGate[i]], kCoopColours[i], 3.0f);
		}
	}

	// The first seconds of a mode mark the place it started.  The gesture
	// starts are not fixed pads, so this is the only in-world proof that the
	// pavement under the party is the start and not an invisible trigger.
	if(s_explain.until != 0 && CTimer::GetTimeInMilliseconds() < s_explain.until)
		RegisterBeacon((uintptr)&s_explain + 0x200, CrewCentre(),
			CRGBA(255, 255, 255, 255), 3.2f);
}

// Lets go of a player's loaner: the world takes it back, like the suspect and
// the Predators.
void
ReleaseLoaner(int player)
{
	CVehicle *car = s_derby.loaner[player];
	if(car != nil){
		car->CleanUpOldReference((CEntity**)&s_derby.loaner[player]);
		s_derby.loaner[player] = nil;
		if(car->bIsLawEnforcer){
			car->ChangeLawEnforcerState(false);
			// The siren goes with the badge.  An ordinary car left standing
			// in the street with its siren going is a car the police still
			// think is one of theirs, and one nobody has switched off.
			car->m_bSirenOrAlarm = false;
		}
		ReleaseModeVehicle(car);
	}
}

// A Bloodring Banger beside a player who needs one, parked, locked, ready.
// Handed back to the world when the derby is over.  A loaner that was wrecked
// in an earlier round is let go and replaced: this is only asked of a player
// with no running car, and a wreck standing there would leave them without.
void
SpawnLoaner(int player)
{
	if(!CStreaming::HasModelLoaded(MI_BLOODRA))
		return;
	CPlayerPed *ped = CCoop::GetPlayerPed(player);
	if(ped == nil)
		return;
	if(s_derby.loaner[player] != nil && s_derby.loaner[player]->GetStatus() == STATUS_WRECKED)
		ReleaseLoaner(player);
	if(s_derby.loaner[player] != nil)
		return;

	CVector pos = ped->GetPosition() + ped->GetRight()*4.0f;
	bool found = false;
	const float ground = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 2.0f, &found);
	pos.z = found ? ground : ped->GetPosition().z;

	CAutomobile *car = new CAutomobile(MI_BLOODRA, MISSION_VEHICLE);
	if(car == nil)
		return;
	pos.z += car->GetDistanceFromCentreOfMassToBaseOfModel();
	car->SetPosition(pos);
	car->SetOrientation(0.0f, 0.0f, 0.0f);
	car->GetMatrix().UpdateRW();
	car->UpdateRwFrame();
	// Not ClearSpaceForMissionEntity: an empty player car on this square is
	// not a reason to delete it.  The loaner can settle against the collision.
	car->SetStatus(STATUS_ABANDONED);
	car->bIsLocked = true;
	car->AutoPilot.m_nCarMission = MISSION_NONE;
	car->AutoPilot.m_nTempAction = TEMPACT_NONE;
	car->bEngineOn = true;
	car->m_nZoneLevel = CTheZones::GetLevelFromPosition(&pos);
	CWorld::Add(car);
	car->RegisterReference((CEntity**)&s_derby.loaner[player]);
	s_derby.loaner[player] = car;
}

bool
PlayerInDerbyCar(int player, CVehicle **out)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(player);
	if(ped == nil || !ped->bInVehicle || ped->m_pMyVehicle == nil)
		return false;
	CVehicle *veh = ped->m_pMyVehicle;
	if(veh == s_pitch.ball || !veh->IsCar() || veh->bIsLawEnforcer ||
	   veh->pDriver != ped || veh->GetStatus() == STATUS_WRECKED ||
	   veh->IsUpsideDown() || veh->bIsInWater)
		return false;
	*out = veh;
	return true;
}

bool PlayerInPitchCar(int player, CVehicle **out);

// Puts a player at the wheel of a car the menu made.  This is the same order
// and warp the game's own warp-player-into-car command uses; WarpPedIntoCar
// only sits them down if the enter objective took first.
bool
SeatMenuDriver(CPlayerPed *ped, CVehicle *car)
{
	if(ped == nil || car == nil || car->pDriver != nil || ped->bInVehicle)
		return false;
	ped->SetPedState(PED_IDLE);
	ped->SetMoveState(PEDMOVE_STILL);
	ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	ped->SetObjective(OBJECTIVE_ENTER_CAR_AS_DRIVER, car);
	if(ped->m_objective != OBJECTIVE_ENTER_CAR_AS_DRIVER)
		return false;
	ped->WarpPedIntoCar(car);
	ped->SetObjective(OBJECTIVE_NONE);
	// REVC-69: the car is parked for the menu start.  CVehicle::SetDriver also
	// applies a weight-transfer torque from the ped's pre-seat position; the
	// car must not carry any of it into the first physics frame.
	car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
	return ped->bInVehicle && car->pDriver == ped;
}

CVector
MenuGround(const CVector &point, float lift)
{
	CVector out = point;
	bool found = false;
	const float ground = CWorld::FindGroundZFor3DCoord(point.x, point.y, point.z + 5.0f, &found);
	out.z = (found ? ground : point.z) + lift;
	return out;
}

// The menu teleports across the map, so the destination's collision has to be
// there before anybody is put down on it.  This is the blocking pair the
// shortcut taxi uses; the frame is already past the world update.
void
MenuLoadScene(const CVector &at)
{
	CStreaming::LoadSceneCollision(at);
	CStreaming::LoadScene(at);
}

// The scene switch drops models that are merely requested, so a mode's own
// car or boat is asked for again after the collision is in place and loaded
// before anything is made out of it.
bool
MenuEnsureModel(int model)
{
	CStreaming::RequestModel(model, STREAMFLAGS_DEPENDENCY);
	CStreaming::LoadAllRequestedModels(false);
	return CStreaming::HasModelLoaded(model);
}

bool
MenuVenueOnLand(const MenuVenue &venue, CVector *out)
{
	bool found = false;
	const float ground = CWorld::FindGroundZFor3DCoord(venue.pos.x, venue.pos.y,
	                                                  venue.pos.z + 10.0f, &found);
	if(!found)
		return false;
	float water = 0.0f;
	if(CWaterLevel::GetWaterLevel(venue.pos, &water, true) && ground < water + 0.5f)
		return false;
	if(out != nil){
		*out = venue.pos;
		out->z = ground;
	}
	return true;
}

// How many scenes the venue search is allowed to load before it gives up and
// uses the airport.  Loading a scene is not cheap, and a party that has stood
// in a loading screen for a second has already paid enough.
const int kVenueSceneLoads = 4;

// The venue for a mode, and how much open ground that mode needs around it.
const MenuVenue *
MenuVenueFor(int mode, float &openness)
{
	switch(mode){
	case MENU_DERBY: openness = kDerbyRadius; return &kDerbyMenu;
	case MENU_PITCH: openness = kPitchRingRadius; return &kCaddyMenu;
	case MENU_RC: openness = kRcRadius; return &kRcMenu;
	case MENU_DANCE: openness = kDanceFloor; return &kDanceMenu;
	case MENU_CNR: openness = 12.0f; return &kCnRMenu;
	case MENU_KOTH: openness = kKothRadius; return &kKothMenu;
	case MENU_SHIFT: openness = 12.0f; return &kAirportMenu;
	case MENU_RUN: openness = 12.0f; return &kWaterMenu;
	default: openness = 12.0f; return &kAirportMenu;
	}
}

// The venue, worked out: the base itself if it is open, dry ground, and
// otherwise the first square near it that is.  The search walks out in rings
// and takes the first that passes, so a base that is only approximately
// where it should be still finds the place.  The airport is the fallback: it
// is the one piece of ground in the city that is known to be wide, flat and
// clear of traffic.
//
// The search is bounded, because a scene has to be loaded before a square can
// be tested and loading a scene is not cheap.  A handful of candidates is
// worth the wait; past that the airport is the better answer, and a party
// that has stood in a loading screen for a second has already paid enough.
MenuVenue
ResolveMenuVenue(const MenuVenue &venue, float openness)
{
	MenuVenue actual = venue;
	MenuLoadScene(actual.pos);
	// REVC-46: test the base at its real ground height, not at the guessed z
	// in the table.  AreaOpen probes 1.2 m above the position it is given, so
	// a base whose z is below the terrain failed its own clearance test even
	// when the square was open.  MenuVenueOnLand already looked the ground up;
	// keep it.
	CVector ground = actual.pos;
	const bool onLand = MenuVenueOnLand(actual, &ground);
	if(onLand && AreaOpen(ground, openness)){
		actual.pos = ground;
		COOP_LOG("WII coop: %s venue at %.0f %.0f\n", venue.name, actual.pos.x, actual.pos.y);
		return actual;
	}

	// Look for ground at the base's own height, not up to 60 m above it: the
	// stadium's canopy roof is 25 m over the plaza, and probing from +60 put
	// the party on the roof (REVC-46).
	const float queryZ = VenueRingQueryZ(onLand, ground.z, venue.pos.z);
	int loads = 0;
	for(int ring = 0; ring <= 2 && loads < kVenueSceneLoads; ring++){
		const float dist = ring*25.0f;
		const int spokes = ring == 0 ? 1 : 12;
		for(int i = 0; i < spokes && loads < kVenueSceneLoads; i++){
			const float angle = 2.0f*PI*(float)i/(float)spokes + ring*0.37f;
			CVector at = venue.pos + CVector(Cos(angle), Sin(angle), 0.0f)*dist;
			bool found = false;
			const float groundZ = CWorld::FindGroundZFor3DCoord(at.x, at.y, queryZ, &found);
			if(!found)
				continue;
			at.z = groundZ;
			float water = 0.0f;
			if(CWaterLevel::GetWaterLevel(at, &water, true) && at.z < water + 0.6f)
				continue;
			// The collision around this square has to be in before it can
			// be tested: the scene that was loaded is the base's, and the
			// search walks out of it.
			MenuLoadScene(at);
			loads++;
			if(!AreaOpen(at, openness))
				continue;
			COOP_LOG("WII coop: %s venue at %.0f %.0f\n", venue.name, at.x, at.y);
			actual.pos = at;
			return actual;
		}
	}
	COOP_LOG("WII coop: no open ground near %s, using the airport\n", venue.name);
	actual = kAirportMenu;
	MenuLoadScene(actual.pos);
	return actual;
}

CVector
MenuSlot(const MenuVenue &venue, int player, float gap)
{
	const CVector forward(-Sin(venue.heading), Cos(venue.heading), 0.0f);
	const CVector right(Cos(venue.heading), Sin(venue.heading), 0.0f);
	const float side = (player & 1) ? gap : -gap;
	const float ahead = (player & 2) ? gap : -gap;
	return venue.pos + right*side + forward*ahead;
}

// Leaves whatever the player is in the way an ordinary exit does, without
// playing the door animation: the vehicle is not being kept, and the ped is
// about to be teleported anyway.  PedSetOutCarCB is the engine's own final
// step; the manual clear afterwards is only because it leaves m_pMyVehicle
// behind for its caller to nil.
void
MenuLeaveVehicle(CPlayerPed *ped)
{
	if(ped == nil || !ped->bInVehicle || ped->m_pMyVehicle == nil)
		return;
	CVehicle *vehicle = ped->m_pMyVehicle;
	ped->SetPedState(PED_EXIT_CAR);
	ped->RemoveInCarAnims();
	CPed::PedSetOutCarCB(nil, ped);
	if(ped->m_pMyVehicle != nil){
		ped->m_pMyVehicle->CleanUpOldReference((CEntity**)&ped->m_pMyVehicle);
		ped->m_pMyVehicle = nil;
	}
	ped->bInVehicle = false;
	ped->bUsesCollision = true;
	ped->SetPedState(PED_IDLE);
	ped->SetMoveState(PEDMOVE_STILL);
	if(vehicle != nil && vehicle->pDriver == nil && vehicle->GetStatus() != STATUS_WRECKED)
		vehicle->SetStatus(STATUS_ABANDONED);
}

void
MenuPlacePed(CPlayerPed *ped, const CVector &at, float heading)
{
	CVector pos = at;
	if(!CPedPlacement::FindZCoorForPed(&pos))
		pos = MenuGround(at, 0.0f);
	ped->Teleport(pos);
	ped->m_fRotationCur = heading;
	ped->m_fRotationDest = heading;
	ped->SetHeading(heading);
	ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	ped->bIsStanding = true;
}

void
MenuPlaceCar(CVehicle *car, const CVector &at, float heading)
{
	CVector pos = MenuGround(at, 0.0f);
	pos.z += car->GetDistanceFromCentreOfMassToBaseOfModel();
	car->Teleport(pos);
	car->SetOrientation(0.0f, 0.0f, heading);
	car->GetMatrix().UpdateRW();
	car->UpdateRwFrame();
	car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
	car->bIsHandbrakeOn = true;
	car->bEngineOn = true;
}

#define WII_PITCH_FIX_WHEELCONTACT 1

// Candidate fixes for the "menu-seated car does not move" diagnostic.  Every
// branch below is compiled out by default; DOLPHIN-DEBUGGING.md, "Why a
// menu-seated car may not move", says which branch of the decision tree each
// one serves and what the one-run diagnostic has to read first.  Define one
// (or more) for a debugging build only.
void
MenuSettleCar(CPlayerPed *ped, CVehicle *car)
{
	if(ped == nil || car == nil)
		return;
#ifdef WII_PITCH_FIX_CONTROLS
	// Branch: acc = 0 -- the pad reports no gas.
	GetPadFromPlayer(ped)->DisablePlayerControls = PLAYERCONTROL_ENABLED;
	COOP_LOG("WII coop dbg: controls re-enabled\n");
#endif
#ifdef WII_PITCH_FIX_PEDSTATE
	// Branch: acc > 0 but gas = 0 -- the car's own ped-state gate zeroed it.
	ped->SetPedState(PED_DRIVING);
	ped->SetObjective(OBJECTIVE_NONE);
	COOP_LOG("WII coop dbg: driver state forced to driving\n");
#endif
#ifdef WII_PITCH_FIX_UPRIGHT
	// Branch: gas > 0, upz < 0.7 -- the car came to rest on its side.
	if(car->GetUp().z < 0.7f){
		CVector pos = MenuGround(car->GetPosition(), 0.0f);
		pos.z += car->GetDistanceFromCentreOfMassToBaseOfModel();
		car->Teleport(pos);
		car->SetOrientation(0.0f, 0.0f, car->GetForward().Heading());
		car->GetMatrix().UpdateRW();
		car->UpdateRwFrame();
		COOP_LOG("WII coop dbg: car stood upright\n");
	}
#endif
#ifdef WII_PITCH_FIX_WHEELCONTACT
	// Branch: gas > 0, upz ~ 1, speed 0 -- no wheel contact.
	//
	// REVC-29: the readings showed the seat itself can be the trap.  A car put
	// down where the terrain steps (front wheels on a slope 1.5 m higher, drive
	// wheels hanging at rest ratio) never gets load on its drive wheels, and no
	// amount of pedal moves it.  So validate the spot before seating: project
	// the four wheel offsets from the car's heading, query the ground under
	// each, and take the first spot (nearest first, in rings) where the four
	// agree within kSeatTolerance.
	//
	// Two more rules come from the first validated run, which put a car on a
	// flat spot and then watched it roll off a 20 m terrace edge:
	// - every query starts from kGroundProbeZ, not from the car's own z, because
	//   FindGroundZFor3DCoord only looks down and a low car misses the terrace
	//   it stands on;
	// - the spot must be on the car's own terrace and must not have a drop
	//   within a car length of its footprint.
	{
		constexpr float kSeatTolerance = 0.05f;
		constexpr float kSeatClearance = 6.0f;
		constexpr float kGroundProbeZ = 200.0f;
		constexpr float kTerraceStep = 2.0f;
		CVehicleModelInfo *mi = (CVehicleModelInfo*)CModelInfo::GetModelInfo(car->GetModelIndex());
		CVector wheel[4];
		for(int i = 0; i < 4; i++)
			mi->GetWheelPosn(i, wheel[i]);
		const CVector base = car->GetPosition();
		const float heading = car->GetForward().Heading();
		const float ch = Cos(heading);
		const float sh = Sin(heading);
		bool baseFound = false;
		float baseGround = CWorld::FindGroundZFor3DCoord(base.x, base.y, kGroundProbeZ, &baseFound);
		// An overhead structure is not the terrace the car stands on: the
		// apron has bridges over it (a query from 200 m finds the bridge deck
		// at 23.14 while every wheel sees the apron at 13.83).  When the
		// surface from high up is far above the car, ask again from just
		// above the car.
		if(baseFound && baseGround > base.z + 2.0f){
			baseGround = CWorld::FindGroundZFor3DCoord(base.x, base.y, base.z + 2.0f, &baseFound);
			if(!baseFound)
				baseGround = base.z;
		}
		const float halfLen = car->GetColModel()->boundingBox.max.y;
		const float halfWid = car->GetColModel()->boundingBox.max.x;
		CVector seat = base;
		float seatGround = base.z;
		float seatSpread = 1.0e9f;
		float seatHeight[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		bool accepted = false;
		for(int ring = 0; ring <= 6 && !accepted; ring++){
			const float radius = ring*2.0f;
			const int steps = ring == 0 ? 1 : 8;
			for(int step = 0; step < steps && !accepted; step++){
				const float angle = step*(2.0f*PI/steps);
				const CVector spot = base + CVector(Cos(angle)*radius, Sin(angle)*radius, 0.0f);
				bool clear = true;
				for(int k = 0; k < NUMPLAYERS; k++){
					CPlayerPed *other = CCoop::GetPlayerPed(k);
					if(other == nil || other == ped || other->m_pMyVehicle == nil)
						continue;
					if((other->m_pMyVehicle->GetPosition() - spot).Magnitude2D() < kSeatClearance){
						clear = false;
						break;
					}
				}
				if(!clear)
					continue;
				float height[4];
				float low = 1.0e9f, high = -1.0e9f;
				bool allFound = true;
				for(int i = 0; i < 4; i++){
					bool found = false;
					const float x = spot.x + wheel[i].x*ch - wheel[i].y*sh;
					const float y = spot.y + wheel[i].x*sh + wheel[i].y*ch;
					height[i] = CWorld::FindGroundZFor3DCoord(x, y, kGroundProbeZ, &found);
					if(!found){
						allFound = false;
						break;
					}
					low = Min(low, height[i]);
					high = Max(high, height[i]);
				}
				if(!allFound)
					continue;
				const float mid = (low + high)*0.5f;
				if(baseFound && Abs(mid - baseGround) > kTerraceStep)
					continue;
				bool edge = false;
				for(int corner = 0; corner < 4 && !edge; corner++){
					bool found = false;
					const CVector at = spot + CVector(ch, sh, 0.0f)*((corner & 2) ? halfWid + 3.0f : -(halfWid + 3.0f))
					                        + CVector(-sh, ch, 0.0f)*((corner & 1) ? halfLen + 3.0f : -(halfLen + 3.0f));
					const float g = CWorld::FindGroundZFor3DCoord(at.x, at.y, kGroundProbeZ, &found);
					if(found && g < low - kTerraceStep)
						edge = true;
				}
				if(edge)
					continue;
				const float spread = high - low;
				if(spread < seatSpread){
					seatSpread = spread;
					seat = spot;
					seatGround = mid;
					for(int i = 0; i < 4; i++)
						seatHeight[i] = height[i];
				}
				if(spread <= kSeatTolerance){
					accepted = true;
					seat = spot;
					seatGround = mid;
					for(int i = 0; i < 4; i++)
						seatHeight[i] = height[i];
				}
			}
		}
		seat.z = seatGround + car->GetDistanceFromCentreOfMassToBaseOfModel();
		car->Teleport(seat);
		car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
		car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
		car->GetMatrix().UpdateRW();
		car->UpdateRwFrame();
		COOP_LOG("WII coop dbg: seat %s at %.1f %.1f ground %.2f base %.2f wheels %.2f %.2f %.2f %.2f spread %.2f\n",
		         accepted ? "OK" : "BEST", seat.x, seat.y, seatGround, baseGround,
		         seatHeight[0], seatHeight[1], seatHeight[2], seatHeight[3], seatSpread);
	}
#endif
	(void)ped;
	(void)car;
}

bool
MenuStoreLoaner(CVehicle *vehicle)
{
	if(vehicle == nil)
		return false;
	for(int i = 0; i < NUMPLAYERS; i++){
		if(s_derby.loaner[i] == nil){
			vehicle->RegisterReference((CEntity**)&s_derby.loaner[i]);
			s_derby.loaner[i] = vehicle;
			return true;
		}
	}
	return false;
}

bool
MenuSeatPassenger(CPlayerPed *ped, CVehicle *car)
{
	if(ped == nil || car == nil || car->pDriver == nil || ped->bInVehicle)
		return false;
	ped->SetPedState(PED_IDLE);
	ped->SetMoveState(PEDMOVE_STILL);
	for(int i = 0; i < car->m_nNumMaxPassengers; i++){
		if(car->pPassengers[i] != nil)
			continue;
		if(!car->AddPassenger(ped, i))
			return false;
		ped->m_pMyVehicle = car;
		ped->m_pMyVehicle->RegisterReference((CEntity**)&ped->m_pMyVehicle);
		ped->bInVehicle = true;
		ped->SetPedState(PED_DRIVING);
		ped->bUsesCollision = false;
		ped->AddInCarAnims(car, false);
		// REVC-69: AddPassenger's weight-transfer torque uses the passenger's
		// pre-seat position too; clear any residual spin before the first step.
		car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
		car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
		return true;
	}
	return false;
}

// The foot modes start in a loose square.  The beach is wide enough for the
// rings the modes draw and close enough that the menu's own start checks pass.
bool
MenuPrepareFoot(const MenuVenue &venue)
{
	MenuLoadScene(venue.pos);
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		if(ped->bInVehicle)
			MenuLeaveVehicle(ped);
		MenuPlacePed(ped, MenuSlot(venue, i, 4.0f), venue.heading);
	}
	CCoop::ClearTeleportWatch();
	return true;
}

// Caddy football and the derby need everyone at a wheel.  Existing eligible
// cars are brought along; anyone else leaves what they are in and gets a
// Bloodring loaner at the venue.  This is the "if they are not in that
// vehicle, put them in one" half of the menu.
bool
MenuPrepareCars(const MenuVenue &venue, bool caddy)
{
	MenuLoadScene(venue.pos);
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		CVehicle *car = nil;
		const bool ready = caddy ? PlayerInPitchCar(i, &car) : PlayerInDerbyCar(i, &car);
		if(ready && car != nil && car->GetStatus() != STATUS_WRECKED){
			MenuPlaceCar(car, MenuSlot(venue, i, 8.0f), venue.heading);
			MenuSettleCar(ped, car);
			continue;
		}
		if(ped->bInVehicle)
			MenuLeaveVehicle(ped);
		MenuPlacePed(ped, MenuSlot(venue, i, 8.0f), venue.heading);
	}

	bool loanerModelReady = false;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil || ped->bInVehicle)
			continue;
		if(!loanerModelReady){
			if(!MenuEnsureModel(MI_BLOODRA))
				return false;
			loanerModelReady = true;
		}
		SpawnLoaner(i);
		CVehicle *car = s_derby.loaner[i];
		if(car == nil || !SeatMenuDriver(ped, car))
			return false;
		MenuSettleCar(ped, car);
	}
	CCoop::ClearTeleportWatch();
	return true;
}

void
ReleaseMenuLoaners(void)
{
	for(int i = 0; i < NUMPLAYERS; i++)
		ReleaseLoaner(i);
}

// The party out of the cars a menu start put them in.  A ped left standing
// in a car that is about to be deleted is a ped the engine has to deal with,
// so this comes before the cars go.
void
MenuLeaveParty(void)
{
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped != nil && ped->bInVehicle)
			MenuLeaveVehicle(ped);
	}
}

// A menu start that failed half way has already moved the party to the venue
// and put them in cars of its own making.  Those are given back: the party is
// out of them, and the cars go back to the world.  A police cruiser left on
// the apron with its siren on would be worse than a wasted menu row -- it
// would also be a shift waiting to arm itself, the party still sitting in it.
void
UndoMenuStart(void)
{
	COOP_LOG("WII coop: menu start undone\n");
	MenuLeaveParty();
	ReleaseMenuLoaners();
}

void
StartDerby(uint32 now, const CVector &centre)
{
	s_derby.active = true;
	s_derby.counting = true;
	s_derby.finished = false;
	s_derby.countdownAt = now + kDerbyCountdownMs;
	s_derby.startAt = now;
	s_derby.centre = centre;
	// The ring, once: where it stands on the ground is a collision query, so
	// it is worked out here and not every frame it is drawn.
	for(int i = 0; i < kDerbyRingMarks; i++){
		const float angle = 2.0f*PI*(float)i/(float)kDerbyRingMarks;
		CVector mark = centre + CVector(Cos(angle), Sin(angle), 0.0f)*kDerbyRadius;
		bool found = false;
		const float ground = CWorld::FindGroundZFor3DCoord(mark.x, mark.y, mark.z + 2.0f, &found);
		mark.z = (found ? ground : centre.z) + 1.0f;
		s_derby.ring[i] = mark;
	}
	s_derby.round = 0;
	s_derby.roundStartAt = 0;
	s_derby.matchWinner = -1;
	s_derby.bells = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		s_derby.roundWins[i] = 0;
		s_derby.running[i] = false;
		s_derby.outSince[i] = 0;
		s_derby.footSince[i] = 0;
		s_derby.hornSince[i] = 0;
		s_derby.hornSpent[i] = false;
	}
	CStreaming::RequestModel(MI_BLOODRA, 0);
	COOP_LOG("WII coop: derby on\n");
	ClearArenaForMode(MENU_DERBY, s_derby.centre);
	CCoop::Notify("WII_CSD");
	ShowExplainer(EXPLAIN_DERBY, now);
}

// Whoever has the most rounds takes the match, if anyone has any.
void
FinishDerby(uint32 now)
{
	int best = -1;
	int bestWins = 0;
	int tied = 0;
	for(int i = 0; i < NUMPLAYERS; i++)
		if(s_derby.roundWins[i] > bestWins){
			bestWins = s_derby.roundWins[i];
			best = i;
			tied = 1;
		}else if(s_derby.roundWins[i] == bestWins && bestWins > 0)
			tied++;
	// A tie is a tie.  The old code took the first player with the best
	// score, so a match that ended level was won by whoever was player one.
	if(tied > 1)
		best = -1;
	if(best >= 0){
		s_derby.matchWinner = best;
		CCoopModes::AwardTrophy(best);
		s_resultPot = PotFor(500, PlayersPresent());
		CWorld::Players[CWorld::PlayerInFocus].m_nMoney += s_resultPot;
		COOP_LOG("WII coop: derby to player %d, +$%d\n", best + 1, s_resultPot);
	}else if(bestWins > 0){
		// A tie: the pot goes into the party's wallet and nobody gets the
		// trophy.  A match nobody won a round of is not a tie, it is nobody
		// playing, and pays nothing.
		s_resultPot = PotFor(500, PlayersPresent());
		CWorld::Players[CWorld::PlayerInFocus].m_nMoney += s_resultPot;
		COOP_LOG("WII coop: derby draw, +$%d\n", s_resultPot);
	}else{
		s_resultPot = 0;
		COOP_LOG("WII coop: derby, nobody won a round\n");
	}
	s_derby.finished = true;
	s_derby.finishAt = now + 4000;
}

// A Bloodring Banger for anyone whose car is gone: between rounds, and again
// while a round waits for somebody to find one.
void
GiveDerbyLoaners(void)
{
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		CVehicle *own = nil;
		const bool inOwnCar = PlayerInDerbyCar(i, &own);
		CVehicle *raw = (ped->bInVehicle && ped->m_pMyVehicle != nil) ?
			ped->m_pMyVehicle : nil;
		const bool needsLoaner = !inOwnCar || raw == nil ||
			raw->GetStatus() == STATUS_WRECKED || raw->IsUpsideDown();
		if(needsLoaner &&
		   (ped->GetPosition() - s_derby.centre).Magnitude2D() <= kDerbyJoinRange + 20.0f)
			SpawnLoaner(i);
	}
}

// A partner parked outside the ring keeps the bell refused for ever, and the
// match cap is then the only thing that ends the match.  Put them back in the
// ring instead -- their own car where they are the driver of one, themselves
// otherwise -- in distinct spots so two do not land on each other.  Only the
// ones who have done nothing on their pad since the bells started: a partner
// pressing things is sitting it out on purpose, and is left where they are
// (the bell then waits to the match cap, as it did before).
void
BringStragglersBack(void)
{
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil || s_derby.running[i])
			continue;
		if(s_derby.lastInput[i] >= s_derby.waitStart){
			COOP_LOG("WII coop: derby player %d stays out (pressing)\n", i + 1);
			continue;
		}
		const float angle = PI * 0.5f * (float)i;
		const CVector at = s_derby.centre + CVector(Cos(angle), Sin(angle), 0.0f)*5.0f;
		CVehicle *veh = (ped->bInVehicle && ped->m_pMyVehicle != nil) ?
			ped->m_pMyVehicle : nil;
		if(veh != nil && veh->pDriver == ped){
			MenuPlaceCar(veh, at, veh->GetForward().Heading());
			COOP_LOG("WII coop: derby put player %d's car back in the ring\n", i + 1);
		}else if(veh == nil){
			MenuPlacePed(ped, at, ped->GetForward().Heading());
			COOP_LOG("WII coop: derby put player %d back in the ring\n", i + 1);
		}
	}
}

void
StartDerbyRound(uint32 now)
{
	s_derby.counting = false;
	for(int i = 0; i < NUMPLAYERS; i++){
		s_derby.running[i] = false;
		s_derby.outSince[i] = 0;
		s_derby.footSince[i] = 0;
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		// The driver of their own eligible car is the entry.  A passenger in
		// somebody else's car is not a second running car, exactly as in the
		// Caddy pitch.
		CVehicle *veh = nil;
		if(!PlayerInDerbyCar(i, &veh))
			continue;
		if(veh->GetStatus() == STATUS_WRECKED)
			continue;
		// The bell wants the car inside the ring, not merely inside the join
		// range: a car parked between the two is "running" for exactly the
		// three seconds of the out grace and then eliminated, which wasted a
		// round every time (the voids below).  A car driving in is picked up by
		// the next bell ten seconds later.
		if((veh->GetPosition() - s_derby.centre).Magnitude2D() > kDerbyRadius)
			continue;
		s_derby.running[i] = true;
	}

	int running = 0;
	for(int i = 0; i < NUMPLAYERS; i++)
		if(s_derby.running[i])
			running++;
	if(running < 2){
		// Nobody is in a car yet.  That is not the end of the match: it is
		// a player who has not got back into one after the last round, and
		// the old rule ended a first-to-two match over it -- a car to find,
		// a door to open and a drive to the ring in six seconds.  The round
		// waits instead, and the match only ends when there is nobody left
		// to wait for.
		bool somebodyHere = false;
		for(int i = 0; i < NUMPLAYERS; i++)
			if(CCoop::GetPlayerPed(i) != nil)
				somebodyHere = true;
		if(somebodyHere){
			s_derby.counting = true;
			s_derby.countdownAt = now + kDerbyIntermissionMs;
			GiveDerbyLoaners();
			if(s_derby.bells == 0)
				s_derby.waitStart = now;
			const unsigned int bells = ++s_derby.bells;
			if(bells >= kDerbyBringBackBells){
				s_derby.bells = 0;
				BringStragglersBack();
			}
			COOP_LOG("WII coop: derby waiting for a car (%d in the ring, bell %u)\n",
			         running, bells);
			return;
		}
		// Nobody to race; the match goes to whoever has wins.
		FinishDerby(now);
		return;
	}
	// Counted only once the round can actually start: the wait above re-enters
	// here every ten seconds, and it used to bump the number each time, so the
	// first real round after a wait was announced as round six.
	s_derby.round++;
	s_derby.roundStartAt = now;
	s_derby.bells = 0;
	COOP_LOG("WII coop: derby round %d\n", s_derby.round);
}

void
EndDerby(uint32 now, const char *why)
{
	for(int i = 0; i < NUMPLAYERS; i++)
		ReleaseLoaner(i);
	s_derby.active = false;
	s_derby.counting = false;
	s_derby.finished = false;
	s_derby.rearmAt = now + kDerbyRearmMs;
	COOP_LOG("WII coop: derby off (%s)\n", why);
	ArenaModeEnded(now);
}

void
TryStartDerby(uint32 now)
{
	// The same rule the toy race, the dance-off, cops & robbers, the football
	// and the hill keep: nobody starts a game with a record.  A derby with
	// the police after it is a chase, not a race.
	const bool base = CoopMinigames && CCoop::PairActive() && !ModeActive() &&
	                   now >= s_derby.rearmAt && !PartyWanted();

	// The party, parked in a knot: two or more of their own cars, all stopped,
	// all within arm's length of the middle.
	CVehicle *car[NUMPLAYERS];
	CVector sum(0.0f, 0.0f, 0.0f);
	int count = 0;
	bool parked = true;
	for(int i = 0; i < NUMPLAYERS; i++){
		car[i] = nil;
		if(!PlayerInDerbyCar(i, &car[i]))
			continue;
		sum += car[i]->GetPosition();
		count++;
		if(car[i]->GetMoveSpeed().Magnitude() > kDerbyParkedSpeed)
			parked = false;
	}
	bool gathered = base && count >= 2 && parked;
	if(gathered){
		const CVector centre = sum / (float)count;
		for(int i = 0; i < NUMPLAYERS; i++){
			if(car[i] == nil)
				continue;
			if((car[i]->GetPosition() - centre).Magnitude2D() > kDerbyGatherRange)
				gathered = false;
		}
	}

	// A honk from any of them is the go-ahead -- held, not tapped, and the
	// press has to begin once the party is already parked together.  The horn
	// is an ordinary driving button: a tap on it at a traffic light used to
	// put a ready-up card on the screen, and the card is a piece of the
	// world stopping to ask two people whether they want to play.  A press
	// begun while driving stays spent at the light until it is released.
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(car[i] == nil){
			// Not a derby car: a horn held here is not a derby ask, and
			// getting in while holding it does not turn it into one.
			s_derby.hornSince[i] = 0;
			s_derby.hornSpent[i] = ped != nil && GetPadFromPlayer(ped)->GetHorn();
			continue;
		}
		CPad *pad = GetPadFromVehicleDriver(car[i]);
		const bool held = pad != nil && pad->GetHorn();
		const eArmHold step = ArmGestureHoldStep(held,
			ArmHoldEligible(CoopMinigames, CCoop::PairActive(), ModeActive(),
			                 PartyWanted(), now >= s_derby.rearmAt,
			                 true, parked, gathered),
			now, s_derby.hornSince[i], s_derby.hornSpent[i], kDerbyHornHoldMs);
		if(step == ARM_HOLD_ARMED){
			ArmStart(MENU_DERBY, now, sum / (float)count, CVector(0.0f, 0.0f, 0.0f), count);
			return;
		}
	}
}

// The ring itself: a circle of red coronas on the ground round the middle,
// registered every frame it stands, from the countdown to the last bell.  It
// is the edge the round is judged by -- three seconds outside it and a player
// is out -- so it has to be seen.
void
RegisterDerbyCoronas(void)
{
	for(int i = 0; i < kDerbyRingMarks; i++)
		CCoronas::RegisterCorona((uintptr)&s_derby + i, 255, 60, 40, 255,
			s_derby.ring[i], 3.0f, 150.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
			CCoronas::FLARE_NONE, CCoronas::REFLECTION_OFF,
			CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
}

void
UpdateDerby(uint32 now)
{
	if(!s_derby.active){
		TryStartDerby(now);
		return;
	}
	if(!CCoop::PairActive()){
		EndDerby(now, "session");
		return;
	}
	if(s_derby.finished){
		if(now >= s_derby.finishAt)
			EndDerby(now, "over");
		return;
	}
	// A match that cannot end is not a match.  There was a cap on a round but
	// none on the match, and a round that ran out of time awarded nobody, so
	// two careful drivers could keep it alive in three-minute loops for ever.
	// The leader on rounds takes it.
	if(now - s_derby.startAt >= kDerbyMatchCapMs){
		FinishDerby(now);
		return;
	}
	RegisterDerbyCoronas();

	// Ramming only, for everyone, for the whole match.
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		SuppressFire(GetPadFromPlayer(ped));
		// When each player last did anything on their pad.  The bring-back
		// below leaves alone a partner who is pressing things, the same
		// "just stands there" the free-roam regroup acts on.
		if(GetPadFromPlayer(ped)->NewState.IsAnyButtonPressed())
			s_derby.lastInput[i] = now;
	}

	if(s_derby.counting){
		CountdownBeep(s_derby.countdownAt, kCountdownBeepMs, now);
		if(now >= s_derby.countdownAt)
			StartDerbyRound(now);
		return;
	}

	// The round: wrecked, out of the ring for a moment, or out of the car for
	// a moment, and a player is done.
	int alive = 0;
	int survivor = -1;
	for(int i = 0; i < NUMPLAYERS; i++){
		if(!s_derby.running[i])
			continue;
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil){
			s_derby.running[i] = false;
			continue;
		}
		if(!DeathFlowPlayerCompetes(true, ped->DyingOrDead(), ped->m_nPedState == PED_ARRESTED)){
			s_derby.running[i] = false;
			continue;
		}
		CVehicle *rawVeh = (ped->bInVehicle && ped->m_pMyVehicle != nil) ?
			ped->m_pMyVehicle : nil;
		if(rawVeh != nil && (rawVeh->GetStatus() == STATUS_WRECKED ||
		   rawVeh->IsUpsideDown() || rawVeh->bIsInWater)){
			s_derby.running[i] = false;
			continue;
		}
		CVehicle *veh = nil;
		const bool inOwnCar = PlayerInDerbyCar(i, &veh);
		const CVector pos = (ped->bInVehicle && ped->m_pMyVehicle != nil) ?
			ped->m_pMyVehicle->GetPosition() : ped->GetPosition();
		if((pos - s_derby.centre).Magnitude2D() > kDerbyRadius){
			if(s_derby.outSince[i] == 0)
				s_derby.outSince[i] = now;
			else if(now - s_derby.outSince[i] >= kDerbyOutGraceMs){
				s_derby.running[i] = false;
				continue;
			}
		}else{
			s_derby.outSince[i] = 0;
		}
		// A passenger in a partner's car, or somebody in a law car, is not
		// driving a derby car.  Give them the same moment to get back to their
		// own wheel as somebody who stepped out on foot.
		if(!inOwnCar){
			if(s_derby.footSince[i] == 0)
				s_derby.footSince[i] = now;
			else if(now - s_derby.footSince[i] >= kDerbyFootGraceMs){
				s_derby.running[i] = false;
				continue;
			}
		}else{
			s_derby.footSince[i] = 0;
		}
		alive++;
		// Only a driver in their own car can take the round.  A player in the
		// foot-grace period is still counted so a round does not end the
		// instant they step out, but they cannot inherit the win in that gap.
		if(inOwnCar)
			survivor = i;
	}

	if(alive > 1 && now - s_derby.roundStartAt <= kDerbyRoundCapMs)
		return;

	// The round is over: the survivor takes it, a round that ran out of time
	// or ends with only a player in their foot-grace takes nobody.
	COOP_LOG("WII coop dbg: derby round end alive=%d survivor=%d running=%d%d%d%d out=%d%d%d%d foot=%d%d%d%d\n",
	         alive, survivor,
	         s_derby.running[0] ? 1 : 0, s_derby.running[1] ? 1 : 0,
	         s_derby.running[2] ? 1 : 0, s_derby.running[3] ? 1 : 0,
	         s_derby.outSince[0] ? 1 : 0, s_derby.outSince[1] ? 1 : 0,
	         s_derby.outSince[2] ? 1 : 0, s_derby.outSince[3] ? 1 : 0,
	         s_derby.footSince[0] ? 1 : 0, s_derby.footSince[1] ? 1 : 0,
	         s_derby.footSince[2] ? 1 : 0, s_derby.footSince[3] ? 1 : 0);
	if(alive == 1 && survivor >= 0 &&
	   now - s_derby.roundStartAt >= kDerbyMinAwardMs){
		s_derby.roundWins[survivor]++;
		CWorld::Players[CWorld::PlayerInFocus].m_nMoney += 150;
		COOP_LOG("WII coop: derby round to player %d, $150 to the party\n", survivor + 1);
	}else if(alive == 1 && survivor >= 0){
		COOP_LOG("WII coop: derby round void, over before it raced (%ums)\n",
		         now - s_derby.roundStartAt);
	}

	int bestWins = 0;
	for(int i = 0; i < NUMPLAYERS; i++)
		if(s_derby.roundWins[i] > bestWins)
			bestWins = s_derby.roundWins[i];
	if(bestWins >= kDerbyWinsNeeded){
		FinishDerby(now);
		return;
	}

	// Intermission: a Banger for anyone whose car is gone, then another round.
	GiveDerbyLoaners();
	s_derby.counting = true;
	s_derby.countdownAt = now + kDerbyIntermissionMs;
}

// --- Caddy football ----------------------------------------------------------

// A player's own car, driven by them, that is not a law car and not one of the
// heavy things that would turn the Caddy into a pancake.
bool
PlayerInPitchCar(int player, CVehicle **out)
{
	if(!PlayerInDerbyCar(player, out))
		return false;
	switch((*out)->GetModelIndex()){
	case MI_RHINO:
	case MI_FIRETRUCK:
	case MI_AMBULAN:
	case MI_ENFORCER:
	case MI_BARRACKS:
		return false;
	default:
		return true;
	}
}

// REVC-44: a solid-world probe for the space a pitch car or the Caddy ball
// occupies.  The old probe used GetIsLineOfSightClear(..., ignoreSomeObjects
// = true) at one height; on that path CWorld::GetIsLineOfSightSectorListClear
// calls CWorld::CameraToIgnoreThisObject, which casts every entity to CObject
// and reads CObject's m_bCameraToAvoidThisObject.  A CBuilding (every map
// model, ap_gatesA included) is far smaller than a CObject, so the read is not
// 1 and the building is skipped: the probe reported the airport pitch centre
// clear while it sat on the ap_gatesA jet bridge.  Solid collision is the same
// query a car's collision sees: buildings and objects, not see-through, and
// no entity ignored.
bool
PitchSolidClear(const CVector &from, const CVector &to)
{
	return CWorld::GetIsLineOfSightClear(from, to, true, false, false, true, false, false, false);
}

// A footprint around a pitch point.  The Caddy's own collision box is
// 1.82 m wide and 2.61 m long (vehicles.col: -0.888..0.914 by -1.304..1.306),
// and when it is seated its origin is ground+0.94, so its box reaches from
// about ground+0.54 to ground+2.30.  A 3x3 grid over the footprint, probed
// vertically from ground+0.25 to ground+2.4, catches a wall standing on or
// beside the spot, which a single horizontal line at ground+1 does not.
bool
PitchFootprintClear(const CVector &spot, const CVector &forward, float ground,
                     float halfWidth, float halfLength)
{
	const CVector right(forward.y, -forward.x, 0.0f);
	const float low = ground + 0.25f;
	const float high = ground + 2.4f;
	for(int ix = -1; ix <= 1; ix++){
		for(int iy = -1; iy <= 1; iy++){
			const CVector at = spot + right*(ix*halfWidth) + forward*(iy*halfLength);
			if(!PitchSolidClear(CVector(at.x, at.y, low), CVector(at.x, at.y, high)))
				return false;
		}
	}
	return true;
}

// A spot near the middle that is not inside a player's car or the world.  The
// party arms from a loose group, so the middle is usually clear; this matters
// when they stop almost on top of each other or on a map structure.
CVector
PitchBallSpot(void)
{
	const CVector right(s_pitch.forward.y, -s_pitch.forward.x, 0.0f);
	CVector spot = s_pitch.centre;
	int chosen = 0;
	// Seven tries: the middle, then five, ten and fifteen metres either side.
	// The last is still inside the ring; a twentieth metre would spawn the
	// ball outside the out-of-play line and reset it forever.
	// The shift moves the whole sequence one candidate on: a ball that keeps
	// being reset as stuck tries the next spot instead of the same one.  It
	// wraps around the seven candidates: REVC-40 found the shift running past
	// the last one, which put the ball 20 m out -- beyond the ring -- where the
	// leash check reset it to the same out-of-play spot every frame forever.
	for(int attempt = 0; attempt < kPitchSpotCount; attempt++){
		const int index = PitchSpotIndex(attempt, s_pitchBallShift);
		const float offset = PitchSpotOffset(index, kPitchClearance);
		spot = offset == 0.0f ? s_pitch.centre : s_pitch.centre + right*offset;
		chosen = index;
		bool clear = true;
		for(int i = 0; i < NUMPLAYERS; i++){
			if(CCoop::GetPlayerPed(i) == nil)
				continue;
			if((PlayerCoors(i) - spot).Magnitude2D() < kPitchClearance){
				clear = false;
				break;
			}
		}
		if(clear){
			// REVC-44: the world has to be clear too, and the old probe could
			// not see map buildings (see PitchSolidClear).  The airport pitch
			// centre -1520.3 -1090.5 sat on the ap_gatesA (model 868) south
			// wall -- world x -1545.32..-1494.48, y -1107.62..-922.00, z
			// 13.40..26.25; the wall is x -1524.46..-1518.53, y
			// -1090.83..-1090.52, z 13.73..17.16 -- so the Caddy spawned at
			// z 14.83 instead of 14.47, colliding with 868, and waited for the
			// 6 s stuck reset.
			bool found = false;
			const float ground = CWorld::FindGroundZFor3DCoord(spot.x, spot.y, spot.z + 2.0f, &found);
			if(PitchFootprintClear(spot, s_pitch.forward, found ? ground : spot.z, 1.0f, 1.2f))
				break;
		}
	}
	s_pitchBallShift = chosen;
	COOP_LOG("WII coop dbg: pitch ball spot %d at %.1f %.1f\n", chosen, spot.x, spot.y);
	return spot;
}

void
ReleasePitchBall(void)
{
	if(s_pitch.ball != nil){
		CVehicle *ball = s_pitch.ball;
		ball->CleanUpOldReference((CEntity**)&s_pitch.ball);
		s_pitch.ball = nil;
		ReleaseModeVehicle(ball);
	}
}

// The Caddy: a mission vehicle with nobody in it, locked so the world leaves
// it alone, bulletproof and fireproof so a stray shot or a hot exhaust does
// not end the match, and handbrake off so it rolls when it is hit.
bool
SpawnPitchBall(void)
{
	if(s_pitch.ball != nil)
		return true;
	if(!CStreaming::HasModelLoaded(MI_CADDY)){
		// The model can be evicted while the pitch is waiting for it.
		CStreaming::RequestModel(MI_CADDY, 0);
		return false;
	}

	CVector pos = PitchBallSpot();
	bool found = false;
	const float ground = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 2.0f, &found);
	if(found)
		pos.z = ground;

	CAutomobile *ball = new CAutomobile(MI_CADDY, MISSION_VEHICLE);
	if(ball == nil)
		return false;
	pos.z += ball->GetDistanceFromCentreOfMassToBaseOfModel();
#ifdef WII_PITCH_FIX_WHEELCONTACT
	// A car seated with its base exactly on the surface starts penetrated and
	// is collision-blocked every frame; give the ball a little air to settle.
	pos.z += 0.3f;
#endif
	ball->SetPosition(pos);
	ball->SetOrientation(0.0f, 0.0f, s_pitch.forward.Heading());
	// The pitch spot is chosen clear of the players.  Do not delete an empty
	// player car that happens to be parked in it.
	ball->GetMatrix().UpdateRW();
	ball->UpdateRwFrame();
	ball->SetStatus(STATUS_ABANDONED);
	ball->bIsLocked = true;
	ball->m_nDoorLock = CARLOCK_LOCKED;
	ball->bEngineOn = false;
	ball->bIsHandbrakeOn = false;
	ball->bBulletProof = true;
	ball->bFireProof = true;
	ball->m_fHealth = 1000.0f;
	ball->AutoPilot.m_nCarMission = MISSION_NONE;
	ball->AutoPilot.m_nTempAction = TEMPACT_NONE;
	ball->m_nZoneLevel = CTheZones::GetLevelFromPosition(&pos);
	CWorld::Add(ball);
	ball->RegisterReference((CEntity**)&s_pitch.ball);
	s_pitch.ball = ball;
	return true;
}

void
ResetPitchBall(void)
{
	if(s_pitch.ball == nil || s_pitch.ball->GetStatus() == STATUS_WRECKED){
		ReleasePitchBall();
		SpawnPitchBall();
		return;
	}
	CVector pos = PitchBallSpot();
	bool found = false;
	const float ground = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 2.0f, &found);
	if(found)
		pos.z = ground;
	// REVC-43: the same seat as SpawnPitchBall.  A reset ball put with its
	// origin ON the ground is buried by the model's centre-of-mass height:
	// it comes back "stuck 1 safepos 0", vibrates in place and no push moves
	// it -- which is why no second goal could follow the first.  Teleport
	// also re-registers the car with the world, which a bare SetPosition
	// does not.
	pos.z += s_pitch.ball->GetDistanceFromCentreOfMassToBaseOfModel();
#ifdef WII_PITCH_FIX_WHEELCONTACT
	pos.z += 0.3f;
#endif
	s_pitch.ball->Teleport(pos);
	// A ball that has just been put back is not stuck: the clock starts again
	// where it is.
	s_pitch.ballStillSince = 0;
	s_pitch.ballStillPos = pos;
	s_pitch.ball->SetMoveSpeed(0.0f, 0.0f, 0.0f);
	s_pitch.ball->SetTurnSpeed(0.0f, 0.0f, 0.0f);
	s_pitch.ball->SetOrientation(0.0f, 0.0f, s_pitch.forward.Heading());
	s_pitch.ball->GetMatrix().UpdateRW();
	s_pitch.ball->UpdateRwFrame();
	s_pitch.ball->SetStatus(STATUS_ABANDONED);
	s_pitch.ball->bIsHandbrakeOn = false;
	s_pitch.ball->bEngineOn = false;
	// A ball that has taken a few hits but is not wrecked comes back whole:
	// the reset is a fresh ball, not one hit from a wreck.
	s_pitch.ball->m_fHealth = 1000.0f;
}

void
RegisterPitchCoronas(void)
{
	RegisterGroundRing((uintptr)&s_pitch + 8, s_pitch.ring, kPitchRingMarks,
		CRGBA(255, 225, 130, 255), 2.2f);

	const int goals = s_pitch.players == 3 ? 3 : 2;
	for(int g = 0; g < goals; g++){
		CRGBA colour(255, 255, 255, 255);
		if(s_pitch.players == 3 && s_pitch.goalOwner[g] >= 0)
			colour = kCoopColours[s_pitch.goalOwner[g]];
		else if(s_pitch.players != 3 && g < 2)
			colour = kCoopColours[g];
		CCoronas::RegisterCorona((uintptr)&s_pitch + g, colour.r, colour.g, colour.b, 255,
			s_pitch.goal[g], kPitchGoalRadius, 250.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
			CCoronas::FLARE_NONE, CCoronas::REFLECTION_OFF,
			CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
	}
}

void
FinishPitch(uint32 now, int winner, int winnerTeam)
{
	s_pitch.finished = true;
	s_pitch.finishAt = now + kPitchFinishMs;
	s_pitch.winner = winner;
	s_pitch.winnerTeam = winnerTeam;
	// A team win is a win for each of its players, not only for the one the
	// result line names first: the trophy count is the one score that belongs
	// to a player alone, and a 2v2 where only one of the two winners is
	// credited is a scoreboard that lies.  The match's sting plays once.
	if(winnerTeam >= 0){
		bool sounded = false;
		for(int i = 0; i < NUMPLAYERS; i++){
			if(CCoop::GetPlayerPed(i) == nil || s_pitch.team[i] != winnerTeam)
				continue;
			s_trophies[i]++;
			if(!sounded){
				ModeSound(SOUND_PART_MISSION_COMPLETE);
				sounded = true;
			}
			COOP_LOG("WII coop: player %d has won %d mode(s)\n", i + 1, s_trophies[i]);
		}
	}else
		CCoopModes::AwardTrophy(winner);
	// A team whose last player left before the whistle has no one to pay, and
	// no pot to show: what was paid is what the result says was paid.
	if(winner >= 0){
		s_resultPot = PotFor(500, PlayersPresent());
		CWorld::Players[CWorld::PlayerInFocus].m_nMoney += s_resultPot;
	}
	if(winner >= 0)
		COOP_LOG("WII coop: caddy football to %s %d, +$%d\n",
			winnerTeam >= 0 ? "team" : "player",
			winnerTeam >= 0 ? winnerTeam + 1 : winner + 1, s_resultPot);
	else
		COOP_LOG("WII coop: caddy football abandoned, +$%d\n", s_resultPot);
}

#ifdef WII_PITCH_FIX_WHEELCONTACT
bool s_pitchCarPlaced;

// REVC-33: the apron has structures over parts of it - the first pitch
// middle had a bridge deck at 23.14 m overhead, which forced the car's
// validated seat four metres off the goal line.  A spot is clear when a
// ground query from high up and one from just above the surface return the
// same height, along the ball-to-goal line as well as at the middle.  Nearest
// clear spot first; if none is clear, the flattest.
CVector
PitchClearCentre(const CVector &from, const CVector &forward)
{
	CVector best = from;
	CVector seat = from;
	float bestWorst = 1.0e9f;
	bool accepted = false;
	int solidBlocked = 0;
	bool f0 = false;
	const float g0 = CWorld::FindGroundZFor3DCoord(from.x, from.y, 200.0f, &f0);
	for(int ring = 0; ring <= 12 && !accepted; ring++){
		const float radius = ring*3.0f;
		const int steps = ring == 0 ? 1 : 8;
		for(int step = 0; step < steps && !accepted; step++){
			const float angle = step*(2.0f*PI/steps);
			const CVector spot = from + CVector(Cos(angle)*radius, Sin(angle)*radius, 0.0f);
			float worst = 0.0f;
			bool solid = true;
			for(int k = -2; k <= 4 && worst < 100.0f && solid; k++){
				const CVector at = spot + forward*(k*4.0f);
				bool fh = false, fl = false;
				const float h = CWorld::FindGroundZFor3DCoord(at.x, at.y, 200.0f, &fh);
				const float l = CWorld::FindGroundZFor3DCoord(at.x, at.y, h + 2.0f, &fl);
				if(!fh || !fl){
					worst = 100.0f;
					break;
				}
				worst = Max(worst, Abs(h - l));
				// REVC-44: the overhead height test is blind to a wall that
				// stands at the spot (the high and low queries both hit the
				// same roof, or both find the apron under it).  The corridor
				// the ball and the pushing car travel from 8 m behind the
				// centre to 14 m ahead of it must also be empty at car height.
				bool fg = false;
				const float g = CWorld::FindGroundZFor3DCoord(at.x, at.y, from.z + 2.0f, &fg);
				if(!PitchFootprintClear(at, forward, fg ? g : from.z, 1.3f, 2.0f))
					solid = false;
			}
			if(worst >= 100.0f || !solid){
				if(!solid)
					solidBlocked++;
				continue;
			}
			bool f1 = false;
			const float g1 = CWorld::FindGroundZFor3DCoord(spot.x, spot.y, 200.0f, &f1);
			if(f0 && f1 && Abs(g1 - g0) > 3.0f)
				continue;
			if(worst < bestWorst){
				bestWorst = worst;
				best = spot;
			}
			if(worst <= 0.05f){
				accepted = true;
				seat = spot;
			}
		}
	}
	if(!accepted)
		seat = best;
	COOP_LOG("WII coop dbg: pitch centre %s %.1f %.1f -> %.1f %.1f (worst overhead %.2f, solid blocked %d)\n",
	         accepted ? "moved" : "best", from.x, from.y, seat.x, seat.y, bestWorst, solidBlocked);
	return seat;
}
#endif

void
StartPitch(uint32 now, const CVector &centre, const CVector &forward, int players)
{
#ifdef WII_PITCH_FIX_WHEELCONTACT
	s_pitchCarPlaced = false;
	s_pitchBallShift = 0;
#endif
	if(s_pitch.ball != nil)
		ReleasePitchBall();

	s_pitch.active = true;
	s_pitch.counting = true;
	s_pitch.finished = false;
	s_pitch.startAt = now;
	s_pitch.countdownAt = now + kPitchCountdownMs;
	s_pitch.resetAt = 0;
	s_pitch.finishAt = 0;
	s_pitch.rearmAt = 0;
	CVector pitchCentre = centre;
#ifdef WII_PITCH_FIX_WHEELCONTACT
	pitchCentre = PitchClearCentre(centre, forward);
#endif
	s_pitch.centre = pitchCentre;
	s_pitch.forward = forward;
	s_pitch.players = players;
	s_pitch.lastTouch = -1;
	s_pitch.lastGoalBy = -1;
	s_pitch.lastGoalOwn = false;
	s_pitch.lastGoalAt = 0;
	s_pitch.winner = -1;
	s_pitch.winnerTeam = -1;
	s_pitch.teamScore[0] = 0;
	s_pitch.teamScore[1] = 0;
	int teamSlot = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		s_pitch.brakeSince[i] = 0;
		s_pitch.brakeSpent[i] = false;
		s_pitch.inMatch[i] = CCoop::GetPlayerPed(i) != nil;
		// Team numbers follow the players actually present, not their world
		// slot: with player 2 absent, player 1 and player 3 are still a 1v1.
		s_pitch.team[i] = s_pitch.inMatch[i] ?
			(players == 3 ? i : teamSlot % 2) : -1;
		if(s_pitch.inMatch[i])
			teamSlot++;
		s_pitch.score[i] = 0;
	}
	for(int g = 0; g < 3; g++){
		s_pitch.goalOwner[g] = -1;
		s_pitch.goalTeam[g] = -1;
	}

	if(players == 3){
		// Three goals on a triangle, each player defending the one nearest
		// where they stopped.  Nearest-first, so a loose start still gives
		// everyone one goal and no one two.
		const float heading = forward.Heading();
		for(int g = 0; g < 3; g++){
			const float angle = heading + 2.0f*PI*(float)g/3.0f;
			CVector goal = pitchCentre + CVector(Cos(angle), Sin(angle), 0.0f)*kPitchTriangleRadius;
			bool found = false;
			const float ground = CWorld::FindGroundZFor3DCoord(goal.x, goal.y, goal.z + 2.0f, &found);
			goal.z = (found ? ground : pitchCentre.z) + 1.0f;
			s_pitch.goal[g] = goal;
		}
		bool assigned[NUMPLAYERS] = { false };
		for(int g = 0; g < 3; g++){
			int best = -1;
			float bestDist = 1000000.0f;
			for(int i = 0; i < NUMPLAYERS; i++){
				if(CCoop::GetPlayerPed(i) == nil || assigned[i])
					continue;
				const float dist = (PlayerCoors(i) - s_pitch.goal[g]).Magnitude2D();
				if(dist < bestDist){
					bestDist = dist;
					best = i;
				}
			}
			if(best >= 0){
				s_pitch.goalOwner[g] = best;
				assigned[best] = true;
			}
		}
	}else{
		// Two goals: team 0 defends the one behind the middle, team 1 the one
		// ahead.
		for(int g = 0; g < 2; g++){
			CVector goal = pitchCentre + (g == 0 ? forward*-1.0f : forward)*kPitchRadius;
			bool found = false;
			const float ground = CWorld::FindGroundZFor3DCoord(goal.x, goal.y, goal.z + 2.0f, &found);
			goal.z = (found ? ground : pitchCentre.z) + 1.0f;
			s_pitch.goal[g] = goal;
			s_pitch.goalTeam[g] = g;
		}
	}

	// The pitch's own ring, outside both goal layouts: the goals say where
	// to score, this says how far the game reaches.
	for(int i = 0; i < kPitchRingMarks; i++){
		const float angle = 2.0f*PI*(float)i/(float)kPitchRingMarks;
		CVector mark = pitchCentre + CVector(Cos(angle), Sin(angle), 0.0f)*kPitchRingRadius;
		bool found = false;
		const float ground = CWorld::FindGroundZFor3DCoord(mark.x, mark.y, mark.z + 2.0f, &found);
		mark.z = (found ? ground : pitchCentre.z) + 1.0f;
		s_pitch.ring[i] = mark;
	}

	CStreaming::RequestModel(MI_CADDY, 0);
	COOP_LOG("WII coop: caddy football on (%d players)\n", players);
	ClearArenaForMode(MENU_PITCH, s_pitch.centre);
	CCoop::Notify("WII_CSP");
	ShowExplainer(EXPLAIN_PITCH, now);
}

#ifdef WII_PITCH_FIX_WHEELCONTACT
// REVC-31 debug aid: put player 1's car just behind the ball on the
// ball-to-goal line, facing the goal, and let the validated seat put it on
// flat ground.  A short forward push then tests the goal machinery without
// the blind seek.  Once per match.
void
PlacePitchCarBehindBall(void)
{
	if(s_pitchCarPlaced || s_pitch.ball == nil)
		return;
	s_pitchCarPlaced = true;
	CPlayerPed *ped = CCoop::GetPlayerPed(0);
	if(ped == nil || !ped->bInVehicle || ped->m_pMyVehicle == nil)
		return;
	CVehicle *car = ped->m_pMyVehicle;
	const CVector ball = s_pitch.ball->GetPosition();
	CVector toGoal(s_pitch.goal[1].x - ball.x, s_pitch.goal[1].y - ball.y, 0.0f);
	if(toGoal.MagnitudeSqr() < 1.0f)
		return;
	toGoal.Normalise();
	const CVector right(toGoal.y, -toGoal.x, 0.0f);
	// Six metres behind the ball, on the line.  Deliberately no MenuSettleCar
	// here: its ring search may move the car sideways to find flat ground (it
	// ended four metres east on the last runs), and a car off the line drives
	// past the ball.  A longer runway was tried (18 m) and was worse: the car
	// ran into the airport geometry before it reached the ball.
	//
	// REVC-36: the push measured off-line, so the start is shifted laterally
	// by the error the last run showed (positive is right of the goal line).
	// Measured lat at each shift (goal in brackets): 0.0 -> -0.029 [yes],
	// -1.0 -> -0.031 [no], +0.5 -> -0.001..+0.025 [no], +1.0 -> +0.013..+0.028
	// [no].  The sign is confirmed and +0.5 aims closest to zero, but only 0
	// has ever scored, so 0 is kept.
	//
	// REVC-40: the seat has to be clear of the world, not just on the line.
	// The REVC-40 trace found the car pinned at full gas (speed 0.02) with
	// its collision record naming apron object 959: it was teleported into
	// geometry four metres behind the ball, so it never reached the ball and
	// no second goal could ever happen.  Try the line first, then shortened
	// and fanned seats, and take the first with a clear run to the ball.
	static const float kSeats[][2] = {
		{ 6.0f, 0.0f }, { 4.5f, 0.0f }, { 6.0f, 2.5f }, { 6.0f, -2.5f },
		{ 4.5f, 2.5f }, { 4.5f, -2.5f }, { 8.0f, 0.0f }, { 8.0f, 3.0f }, { 8.0f, -3.0f },
		{ 10.0f, 0.0f }, { 10.0f, 3.0f }, { 10.0f, -3.0f }, { 3.0f, 0.0f }, { 3.0f, 2.0f }, { 3.0f, -2.0f },
	};
	// The ball's own ground: a seat on a different level is a roof or a kerb
	// top, and the car cannot drive down from it (run 2 sat at z 18 with the
	// apron at 14 and never moved).  A clear line of sight does not see that.
	bool ballFound = false;
	const float ballGround = CWorld::FindGroundZFor3DCoord(ball.x, ball.y, ball.z + 2.0f, &ballFound);
	CVector spot = ball - toGoal*6.0f;
	bool found = false;
	float ground = 0.0f;
	int seat = -1;
	for(int i = 0; i < (int)(sizeof(kSeats)/sizeof(kSeats[0])); i++){
		spot = ball - toGoal*kSeats[i][0] + right*kSeats[i][1];
		found = false;
		ground = CWorld::FindGroundZFor3DCoord(spot.x, spot.y, spot.z + 5.0f, &found);
		if(!found)
			continue;
		const float drop = ground > ballGround ? ground - ballGround : ballGround - ground;
		if(ballFound && drop > 1.5f)
			continue;
		const float probe = ground + 1.0f;
		if(CWorld::GetIsLineOfSightClear(CVector(spot.x, spot.y, probe),
		                                CVector(ball.x, ball.y, probe),
		                                true, false, false, true, false, false)){
			seat = i;
			break;
		}
	}
	if(seat < 0){
		seat = 0;
		spot = ball - toGoal*6.0f;
		found = false;
		ground = CWorld::FindGroundZFor3DCoord(spot.x, spot.y, spot.z + 5.0f, &found);
	}
	spot.z = (found ? ground : ball.z) + car->GetDistanceFromCentreOfMassToBaseOfModel();
	car->Teleport(spot);
	// Face the ball from wherever the seat ended up: an offset seat that still
	// faces the goal would drive past the ball.
	const CVector toBall(ball.x - spot.x, ball.y - spot.y, 0.0f);
	car->SetOrientation(0.0f, 0.0f, toBall.Heading());
	car->GetMatrix().UpdateRW();
	car->UpdateRwFrame();
	car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
	// REVC-43: this is a mode placement, not someone being moved across the
	// map.  Without clearing the co-op teleport watch the party regroup takes
	// every goal as "player 1 was moved" and pulls players 2-4 out of their
	// cars (player 2 ends up riding along, players 3-4 on foot) -- so a
	// four-player pitch had only one driver left after the first goal.
	CCoop::ClearTeleportWatch();
	COOP_LOG("WII coop dbg: pitch car behind the ball at %.1f %.1f facing %.0f (seat %d: %.1f/%.1f, ground %.2f)\n",
	         spot.x, spot.y, toBall.Heading()*180.0f/PI, seat,
	         kSeats[seat][0], kSeats[seat][1], ground);
}
#endif

void
TryStartPitch(uint32 now, bool held, bool menuStart = false)
{
	if(!held)
		return;
	// Every present player holding aim is asking for the hill, not a pitch.
	// One player's brake is the football; a partial group is not a hill ask.
	// A menu choice is already a decision, so it is allowed through even if
	// the party happens to be aiming while choosing it.
	if(s_koth.groupAll && !menuStart)
		return;
	if(!CoopMinigames || !CCoop::PairActive())
		return;
	if(ModeActive())
		return;
	if(now < s_pitch.rearmAt)
		return;
	if(PartyWanted())
		return;

	CVehicle *car[NUMPLAYERS];
	CVector sum(0.0f, 0.0f, 0.0f);
	CVector forward(0.0f, 0.0f, 0.0f);
	int count = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		car[i] = nil;
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		if(ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)
			return;
		if(!PlayerInPitchCar(i, &car[i]))
			return;
		sum += car[i]->GetPosition();
		forward += car[i]->GetForward();
		count++;
	}
	if(count < 2)
		return;

	const CVector centre = sum / (float)count;
	for(int i = 0; i < NUMPLAYERS; i++){
		if(car[i] == nil)
			continue;
		if(car[i]->GetMoveSpeed().Magnitude() > kPitchParkedSpeed)
			return;
		if((car[i]->GetPosition() - centre).Magnitude2D() > kPitchGatherRange)
			return;
	}

	forward.z = 0.0f;
	if(forward.Magnitude() < 0.1f)
		forward = CVector(1.0f, 0.0f, 0.0f);
	forward.Normalise();
	if(menuStart)
		StartPitch(now, centre, forward, count);
	else
		ArmStart(MENU_PITCH, now, centre, forward, count);
}

void
EndPitch(uint32 now, const char *why)
{
	ReleasePitchBall();
	// Loaners the menu made for the pitch go back to the world with it.
	for(int i = 0; i < NUMPLAYERS; i++)
		ReleaseLoaner(i);
	s_pitch.active = false;
	s_pitch.counting = false;
	s_pitch.finished = false;
	s_pitch.rearmAt = now + kPitchRearmMs;
	COOP_LOG("WII coop: caddy football off (%s)\n", why);
	ArenaModeEnded(now);
}

#ifdef WII_PITCH_FIX_WHEELCONTACT
// REVC-40: the post-goal trace.  Once a second through the whole match -- the
// goal gate included -- it prints the match state and the geometry that decides
// whether the next push can happen: where the ball was just put, where the
// pushing car is, how fast it goes, and whether the scripted seek is still
// driving at the goal or has arrived and is braking.
static void
PitchTrace(uint32 now, CVehicle *ball)
{
	static uint32 s_pitchTraceAt;
	if(now - s_pitchTraceAt < 1000)
		return;
	s_pitchTraceAt = now;

	CPlayerPed *ped = CCoop::GetPlayerPed(0);
	CVehicle *car = (ped != nil && ped->bInVehicle) ? ped->m_pMyVehicle : nil;

	float seekX = 0.0f, seekY = 0.0f, seekDistance = -1.0f;
	bool seekArrived = false, seekActive = false;
	WiiPadSeekStatus(1, seekX, seekY, seekDistance, seekArrived, seekActive);

	const int gate = now < s_pitch.resetAt ? (int)(s_pitch.resetAt - now) : 0;
	COOP_LOG("WII pitch trace: t %u gate %d score %d-%d touch %d shift %d placed %d seek act %d arr %d sd %.1f st %.1f %.1f\n",
	         now, gate, s_pitch.teamScore[0], s_pitch.teamScore[1],
	         s_pitch.lastTouch, s_pitchBallShift, s_pitchCarPlaced ? 1 : 0,
	         seekActive ? 1 : 0, seekArrived ? 1 : 0, seekDistance, seekX, seekY);
	COOP_LOG("WII pitch trace: ball %.2f %.2f %.2f v %.3f still %u stk %d safe %d | car %.2f %.2f v %.3f db %.1f dg0 %.1f dg1 %.1f\n",
	         ball->GetPosition().x, ball->GetPosition().y, ball->GetPosition().z,
	         ball->GetMoveSpeed().Magnitude(),
	         s_pitch.ballStillSince != 0 ? now - s_pitch.ballStillSince : 0,
	         ball->bIsStuck ? 1 : 0, ball->bIsInSafePosition ? 1 : 0,
	         car != nil ? car->GetPosition().x : 0.0f,
	         car != nil ? car->GetPosition().y : 0.0f,
	         car != nil ? car->GetMoveSpeed().Magnitude() : -1.0f,
	         car != nil ? (car->GetPosition() - ball->GetPosition()).Magnitude2D() : -1.0f,
	         (ball->GetPosition() - s_pitch.goal[0]).Magnitude2D(),
	         (ball->GetPosition() - s_pitch.goal[1]).Magnitude2D());
	// What the ball is touching, and where those things are: the model index
	// alone could not be matched to the map in REVC-40/41.
	for(int k = 0; k < ball->m_nCollisionRecords && k < 4; k++){
		CEntity *hit = ball->m_aCollisionRecords[k];
		if(hit == nil)
			continue;
		COOP_LOG("WII pitch trace: ball hits model %d at %.1f %.1f %.1f\n",
		         (int)hit->GetModelIndex(), hit->GetPosition().x, hit->GetPosition().y,
		         hit->GetPosition().z);
	}
}
#endif

void
UpdatePitch(uint32 now)
{
	// The brake in a car starts it.  The nod is the exit-vehicle button and
	// the horn is the derby's start, so neither can be the football's; the
	// brake is the car's own "we are parked" signal, and the match only starts
	// when every car is stopped anyway.  It is tracked press by press, and a
	// press that began on foot, during another mode, or while the car was
	// still moving counts for nothing until it is let go: otherwise braking
	// to a stop at a traffic light and keeping the brake down arms a card
	// nobody asked for.
	CVehicle *pitchCar[NUMPLAYERS];
	CVector pitchSum(0.0f, 0.0f, 0.0f);
	int pitchPresent = 0;
	bool pitchParked = true;
	for(int i = 0; i < NUMPLAYERS; i++){
		pitchCar[i] = nil;
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		pitchPresent++;
		if(ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED){
			pitchParked = false;
			continue;
		}
		if(!PlayerInPitchCar(i, &pitchCar[i])){
			pitchParked = false;
			continue;
		}
		pitchSum += pitchCar[i]->GetPosition();
		if(pitchCar[i]->GetMoveSpeed().Magnitude() > kPitchParkedSpeed)
			pitchParked = false;
	}
	if(pitchPresent < 2)
		pitchParked = false;
	if(pitchParked){
		const CVector pitchCentre = pitchSum / (float)pitchPresent;
		for(int i = 0; i < NUMPLAYERS; i++){
			if(pitchCar[i] != nil &&
			   (pitchCar[i]->GetPosition() - pitchCentre).Magnitude2D() > kPitchGatherRange)
				pitchParked = false;
		}
	}
	bool held = false;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil){
			s_pitch.brakeSince[i] = 0;
			s_pitch.brakeSpent[i] = false;
			continue;
		}
		CPad *pad = GetPadFromPlayer(ped);
		const bool inCar = ped->bInVehicle && ped->m_pMyVehicle != nil;
		const bool stopped = inCar && ped->m_pMyVehicle->GetMoveSpeed().Magnitude() <= kPitchParkedSpeed;
		const eArmHold step = ArmGestureHoldStep(pad->NewState.RightShoulder1 != 0,
			ArmHoldEligible(CoopMinigames, CCoop::PairActive(), ModeActive(),
			                 PartyWanted(), now >= s_pitch.rearmAt,
			                 inCar, stopped, pitchParked),
			now, s_pitch.brakeSince[i], s_pitch.brakeSpent[i], kPitchHoldMs);
		if(step == ARM_HOLD_ARMED){
			held = true;
			s_pitch.brakeSpent[i] = true;
		}
	}

	if(!s_pitch.active){
		TryStartPitch(now, held);
		return;
	}
	if(!CCoop::PairActive()){
		EndPitch(now, "session");
		return;
	}
	if(s_pitch.finished){
		if(now >= s_pitch.finishAt)
			EndPitch(now, "over");
		return;
	}
	if(now - s_pitch.startAt >= kPitchMatchCapMs){
		FinishPitch(now, -1, -1);
		return;
	}

	// Ramming only, as in the derby: the fire button belongs to the match,
	// countdown included.
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped != nil)
			SuppressFire(GetPadFromPlayer(ped));
	}
	// The pitch reads from the countdown on, not only after the first whistle.
	RegisterPitchCoronas();

	if(s_pitch.counting){
		// Hold the lights until the Caddy is actually in the world: the
		// countdown is not worth starting with an empty pitch.
		if(s_pitch.ball == nil){
			SpawnPitchBall();
			s_pitch.countdownAt = now + kPitchCountdownMs;
			return;
		}
#ifdef WII_PITCH_FIX_WHEELCONTACT
		PlacePitchCarBehindBall();
#endif
		CountdownBeep(s_pitch.countdownAt, kCountdownBeepMs, now);
		if(now >= s_pitch.countdownAt)
			s_pitch.counting = false;
		return;
	}

	if(s_pitch.ball == nil){
		SpawnPitchBall();
		return;
	}
	if(s_pitch.ball->GetStatus() == STATUS_WRECKED || s_pitch.ball->GetUp().z < 0.3f ||
	   (s_pitch.ball->GetPosition() - s_pitch.centre).Magnitude2D() > kPitchLeash){
		ResetPitchBall();
		s_pitch.lastTouch = -1;
		return;
	}

	// Last touch: the nearest player car within reach of the Caddy.  It is a
	// proximity credit, not a collision callback -- a few lines, and exact
	// enough for who gets the goal.
	CVehicle *ball = s_pitch.ball;
	// A ball that has stopped moving is stuck: wedged under a car, pinned in
	// a corner, or simply parked against something.  A football match with no
	// way to restart it is a match that ends in nobody scoring, and the
	// ramming-only rules give a wedged ball nobody a way to free it.
	if(s_pitch.ballStillSince == 0){
		s_pitch.ballStillSince = now;
		s_pitch.ballStillPos = ball->GetPosition();
	}else if((ball->GetPosition() - s_pitch.ballStillPos).Magnitude2D() > 1.0f){
		s_pitch.ballStillPos = ball->GetPosition();
		s_pitch.ballStillSince = now;
	}else if(now - s_pitch.ballStillSince > kPitchStuckMs){
		float nearest = 9999.0f;
		int nearestPlayer = -1;
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped == nil)
				continue;
			const CVector at = (ped->bInVehicle && ped->m_pMyVehicle != nil) ?
				ped->m_pMyVehicle->GetPosition() : ped->GetPosition();
			const float distance = (at - ball->GetPosition()).Magnitude2D();
			if(distance < nearest){
				nearest = distance;
				nearestPlayer = i;
			}
		}
		// REVC-40: a ball nobody is near is parked, not wedged.  Without this
		// the spot cycle ran every six seconds with no car in sight and walked
		// the ball off the pitch.  Restart the clock and leave it be.  (The
		// ball's own bIsStuck flag is not a usable signal here: a healthy
		// parked Caddy reports it set.)
		if(nearest > kPitchStuckRange){
			s_pitch.ballStillSince = now;
			s_pitch.ballStillPos = ball->GetPosition();
		}else{
#ifdef WII_PITCH_FIX_WHEELCONTACT
			// A ball that is stuck in geometry goes to the next candidate spot, not
			// back into the same one.
			if(ball->bIsStuck)
				s_pitchBallShift++;
#endif
			ResetPitchBall();
			s_pitch.lastTouch = -1;
			COOP_LOG("WII coop: the ball was stuck at %.1f %.1f (nearest player %d at %.1f m), back to the middle (spot %d)\n",
			         ball->GetPosition().x, ball->GetPosition().y, nearestPlayer + 1, nearest, s_pitchBallShift);
#ifdef WII_PITCH_FIX_WHEELCONTACT
			// The ball may have moved: put the pushing car back behind it, or the
			// push lines up with nothing.
			s_pitchCarPlaced = false;
			PlacePitchCarBehindBall();
#endif
			return;
		}
	}
	int best = -1;
	float bestDist = kPitchTouchRange;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil || !s_pitch.inMatch[i] || ped->DyingOrDead() ||
		   ped->m_nPedState == PED_ARRESTED)
			continue;
		// The last touch belongs to a driver in an eligible car.  A
		// passenger in a partner's car, or somebody who has climbed into a
		// Rhino or a law car after the start, is not playing the football.
		CVehicle *touchCar = nil;
		if(!PlayerInPitchCar(i, &touchCar))
			continue;
		// A touch is a collision, not just being near the ball: a car parked
		// on the line used to steal the credit for a ball it never touched.
		bool contacted = false;
		for(int k = 0; k < ball->m_nCollisionRecords; k++)
			if(ball->m_aCollisionRecords[k] == touchCar)
				contacted = true;
		if(!contacted)
			continue;
		const float dist = (touchCar->GetPosition() - ball->GetPosition()).Magnitude2D();
		if(dist < bestDist){
			bestDist = dist;
			best = i;
		}
	}
	if(best >= 0)
		s_pitch.lastTouch = best;

#ifdef WII_PITCH_FIX_WHEELCONTACT
	PitchTrace(now, ball);
#endif

	if(now < s_pitch.resetAt){
		RegisterPitchCoronas();
		return;
	}

	const int goals = s_pitch.players == 3 ? 3 : 2;
	// Debug aid: where the ball is against goal 1, and the last touch.
	{
		static uint32 s_ballLogAt;
		if(now - s_ballLogAt >= 5000){
			s_ballLogAt = now;
			int ballHit[4] = { -1, -1, -1, -1 };
			for(int k = 0; k < ball->m_nCollisionRecords && k < 4; k++)
				ballHit[k] = ball->m_aCollisionRecords[k] != nil ? (int)ball->m_aCollisionRecords[k]->GetModelIndex() : -2;
			// The push measured: the ball's velocity along the ball->goal line
			// and to the side of it (positive is right of the goal direction).
			CVector ballVel = ball->GetMoveSpeed();
			ballVel.z = 0.0f;
			CVector toGoal1 = s_pitch.goal[1] - ball->GetPosition();
			toGoal1.z = 0.0f;
			if(toGoal1.MagnitudeSqr() > 0.01f)
				toGoal1.Normalise();
			else
				toGoal1 = s_pitch.forward;
			const float along = DotProduct(ballVel, toGoal1);
			const float lat = toGoal1.x*ballVel.y - toGoal1.y*ballVel.x;
			COOP_LOG("WII coop dbg: pitch ball %.1f %.1f (goal1 %.1f %.1f) touch %d status %d static %d speed %.3f vx %.3f vy %.3f along %.3f lat %.3f model %d recs %d hits %d,%d,%d,%d brake %.2f frozen %d stuck %d safepos %d\n",
			         ball->GetPosition().x, ball->GetPosition().y,
			         s_pitch.goal[1].x, s_pitch.goal[1].y, s_pitch.lastTouch,
			         (int)ball->GetStatus(), ball->GetIsStatic() ? 1 : 0,
			         ball->GetMoveSpeed().Magnitude(), ballVel.x, ballVel.y, along, lat,
			         (int)ball->GetModelIndex(),
			         (int)ball->m_nCollisionRecords,
			         ballHit[0], ballHit[1], ballHit[2], ballHit[3],
			         ball->m_fBrakePedal, (int)ball->bIsFrozen, (int)ball->bIsStuck,
			         (int)ball->bIsInSafePosition);
			// REVC-32: is player 1's car actually in contact with the Caddy?
			CPlayerPed *carPed = CCoop::GetPlayerPed(0);
			CVehicle *car1 = (carPed != nil && carPed->bInVehicle) ? carPed->m_pMyVehicle : nil;
			if(car1 != nil){
				int carHit[4] = { -1, -1, -1, -1 };
				for(int k = 0; k < car1->m_nCollisionRecords && k < 4; k++)
					carHit[k] = car1->m_aCollisionRecords[k] != nil ? (int)car1->m_aCollisionRecords[k]->GetModelIndex() : -2;
				COOP_LOG("WII coop dbg: pitch car1 d %.2f speed %.3f recs %d hits %d,%d,%d,%d\n",
				         (car1->GetPosition() - ball->GetPosition()).Magnitude2D(),
				         car1->GetMoveSpeed().Magnitude(), (int)car1->m_nCollisionRecords,
				         carHit[0], carHit[1], carHit[2], carHit[3]);
			}
		}
	}
	for(int g = 0; g < goals; g++){
		if((ball->GetPosition() - s_pitch.goal[g]).Magnitude2D() >= kPitchGoalRadius)
			continue;

		const int shooter = s_pitch.lastTouch;
		if(shooter < 0){
			// Traffic, a kerb or a stray shove rolled it in.  Nobody touched
			// it, so nobody scores; a player can still push it out or in.
			RegisterPitchCoronas();
			return;
		}
		s_pitch.lastGoalAt = now;
		s_pitch.lastGoalBy = shooter;
		// A goal is the football's moment: it should be heard as well as
		// seen, from the screen, in both directions at once.
		ModeSound(SOUND_PICKUP_BONUS);
		if(s_pitch.players == 3){
			const bool own = shooter == s_pitch.goalOwner[g];
			s_pitch.lastGoalOwn = own;
			if(shooter >= 0 && !own){
				s_pitch.score[shooter]++;
				COOP_LOG("WII coop: pitch goal to player %d\n", shooter + 1);
				if(s_pitch.score[shooter] >= kPitchGoalsToWin){
					FinishPitch(now, shooter, -1);
					return;
				}
			}
		}else{
			const int scoringTeam = 1 - s_pitch.goalTeam[g];
			s_pitch.lastGoalOwn = shooter >= 0 && s_pitch.team[shooter] == s_pitch.goalTeam[g];
			s_pitch.teamScore[scoringTeam]++;
			COOP_LOG("WII coop: pitch goal to team %d (score %d-%d)\n",
			         scoringTeam + 1, s_pitch.teamScore[0], s_pitch.teamScore[1]);
			if(s_pitch.teamScore[scoringTeam] >= kPitchGoalsToWin){
				int winner = -1;
				for(int i = 0; i < NUMPLAYERS; i++)
					if(CCoop::GetPlayerPed(i) != nil && s_pitch.team[i] == scoringTeam){
						winner = i;
						break;
					}
				FinishPitch(now, winner, scoringTeam);
				return;
			}
		}

		// A goal is a clean kickoff: the ball goes back to the middle spot,
		// not to wherever the stuck cycle had walked it.
		s_pitchBallShift = 0;
		ResetPitchBall();
		s_pitch.resetAt = now + kPitchResetMs;
		s_pitch.lastTouch = -1;
#ifdef WII_PITCH_FIX_WHEELCONTACT
		// The ball is back in the middle: line the pushing car up again so the
		// next seek can score too.
		s_pitchCarPlaced = false;
		PlacePitchCarBehindBall();
#endif
		return;
	}

	RegisterPitchCoronas();
}

// --- King of the Hill --------------------------------------------------------

// A hill centre needs real ground under the whole ring, must not be in water,
// and should not be the middle of a car path.  The road test uses the path
// graph's car nodes: a point within a few metres of one is roadway, while a
// beach, park or broad forecourt is clear.  The node is chosen by the path
// graph's own metric; the distance kept is ordinary ground distance.
bool
KothSpot(const CVector &at, float &roadDistance, CVector &out)
{
	bool found = false;
	const float ground = CWorld::FindGroundZFor3DCoord(at.x, at.y, at.z + 3.0f, &found);
	if(!found)
		return false;

	float water = 0.0f;
	if(CWaterLevel::GetWaterLevel(at, &water, true) && ground < water + 0.4f)
		return false;

	// The ring's own marks have to find ground too; a point on a pier or a
	// rooftop over water is not an arena.
	for(int i = 0; i < kKothRingMarks; i++){
		const float angle = 2.0f*PI*(float)i/(float)kKothRingMarks;
		const CVector mark = at + CVector(Cos(angle), Sin(angle), 0.0f)*kKothRadius;
		bool markFound = false;
		const float markGround = CWorld::FindGroundZFor3DCoord(mark.x, mark.y, at.z + 3.0f, &markFound);
		if(!markFound)
			return false;
		float markWater = 0.0f;
		if(CWaterLevel::GetWaterLevel(mark, &markWater, true) && markGround < markWater + 0.4f)
			return false;
	}

	out = CVector(at.x, at.y, ground);
	const int node = ThePaths.FindNodeClosestToCoors(out, PATH_CAR, 1000000.0f,
	                                                 false, false, false, false);
	if(node < 0){
		roadDistance = 1000.0f;
		return true;
	}
	const CVector nodePos = ThePaths.FindNodeCoorsForScript(node);
	roadDistance = (out - nodePos).Magnitude2D();
	return true;
}

// The ring is drawn on open ground, not wherever the party happens to be
// standing.  If they are in the roadway, look for the nearest clear spot within
// a short walk; if there is none, do not arm rather than put a fight in traffic.
bool
FindKothCentre(const CVector &from, CVector &out)
{
	static const float distances[] = { 0.0f, 6.0f, 12.0f, kKothShiftLimit };
	for(int d = 0; d < (int)(sizeof(distances)/sizeof(distances[0])); d++){
		const int directions = distances[d] == 0.0f ? 1 : 16;
		for(int i = 0; i < directions; i++){
			const float angle = 2.0f*PI*(float)i/(float)directions;
			const CVector candidate = from +
				CVector(Cos(angle), Sin(angle), 0.0f)*distances[d];
			float roadDistance = 0.0f;
			CVector spot;
			if(!KothSpot(candidate, roadDistance, spot))
				continue;
			if(roadDistance >= kKothOpenRoad){
				out = spot;
				return true;
			}
		}
	}
	return false;
}

void
StartKothAt(uint32 now, const CVector &centre)
{
	s_koth.active = true;
	s_koth.counting = true;
	s_koth.finished = false;
	s_koth.countdownAt = now + kKothCountdownMs;
	s_koth.endAt = s_koth.countdownAt + kKothRoundMs;
	s_koth.finishAt = 0;
	s_koth.rearmAt = 0;
	s_koth.groupSince = 0;
	s_koth.groupAll = false;
	s_koth.groupSpent = true;
	s_koth.centre = centre;
	s_koth.lastScoreAt = s_koth.countdownAt;
	s_koth.aloneSince = 0;
	s_koth.holder = -1;
	s_koth.winner = -1;
	for(int i = 0; i < NUMPLAYERS; i++){
		s_koth.scoreMs[i] = 0;
		s_koth.downSince[i] = 0;
	}

	for(int i = 0; i < kKothRingMarks; i++){
		const float angle = 2.0f*PI*(float)i/(float)kKothRingMarks;
		CVector mark = centre + CVector(Cos(angle), Sin(angle), 0.0f)*kKothRadius;
		bool found = false;
		const float ground = CWorld::FindGroundZFor3DCoord(mark.x, mark.y, mark.z + 2.0f, &found);
		mark.z = (found ? ground : centre.z) + 1.0f;
		s_koth.ring[i] = mark;
	}

	COOP_LOG("WII coop: king of the hill on at %.0f %.0f\n", centre.x, centre.y);
	ClearArenaForMode(MENU_KOTH, s_koth.centre);
	CCoop::Notify("WII_CSK");
	ShowExplainer(EXPLAIN_KOTH, now);
}

void
TryStartKoth(uint32 now, bool menuStart)
{
	if(!CoopMinigames || !CCoop::PairActive())
		return;
	if(ModeActive())
		return;
	if(now < s_koth.rearmAt)
		return;
	// The hill is a fight, and a party with the police after it is doing
	// something else.  The same rule the toy race, the dance-off, cops &
	// robbers and the football keep: nobody starts a game with a record.
	if(PartyWanted())
		return;

	CVector centre = CrewCentre();
	int present = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		if(ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)
			return;
		// The hill is on foot.  A player who stays in a car is a spectator:
		// a passenger seat must not be a second scoring position, and a car
		// must not turn a fight into a demolition derby.
		if(ped->bInVehicle)
			return;
		present++;
	}
	if(present < 2)
		return;

	// Move the ring out of the roadway if that is where the party stopped.
	// The party may have to walk a few steps to it; a fight in traffic is
	// worse than a short walk.  The menu already put them on the airport
	// apron, which is known clear ground, so it does not need the search.
	if(!menuStart){
		if(!FindKothCentre(centre, centre)){
			COOP_LOG("WII coop: king of the hill needs open ground\n");
			// A held button asks once, not every retry interval.  Let go and
			// try again on open ground.
			s_koth.groupSpent = true;
			return;
		}
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped != nil &&
			   ((ped->GetPosition() - centre).Magnitude2D() > kKothGatherRange + kKothShiftLimit ||
			    Abs(ped->GetPosition().z - centre.z) > 4.0f))
				return;
		}
	}

	if(menuStart)
		StartKothAt(now, centre);
	else if(ArmStart(MENU_KOTH, now, centre, CVector(0.0f, 0.0f, 0.0f), present))
		s_koth.groupSpent = true;
}

void
RegisterKothCoronas(void)
{
	// Gold while the hill is open, the holder's colour while one player has
	// it, red while it is contested: the ring itself says who is scoring.
	// Contested is two people on the point, not two in the ring: the hill is
	// the point, and somebody standing at the edge of it is not fighting for
	// it.
	CRGBA colour(255, 215, 80, 255);
	if(s_koth.contested)
		colour = CRGBA(255, 90, 80, 255);
	else if(s_koth.holder >= 0)
		colour = kCoopColours[s_koth.holder];
	for(int i = 0; i < kKothRingMarks; i++)
		CCoronas::RegisterCorona((uintptr)&s_koth + i, colour.r, colour.g, colour.b, 255,
			s_koth.ring[i], 2.5f, 250.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
			CCoronas::FLARE_NONE, CCoronas::REFLECTION_OFF,
			CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
}

void
FinishKoth(uint32 now)
{
	int best = -1;
	uint32 bestScore = 0;
	bool tie = false;
	for(int i = 0; i < NUMPLAYERS; i++){
		// A player in the middle of the hill's own revive still has the time
		// they held; the scorer is not "not in the world" at the bell.
		if(s_koth.scoreMs[i] > bestScore){
			bestScore = s_koth.scoreMs[i];
			best = i;
			tie = false;
		}else if(s_koth.scoreMs[i] == bestScore && s_koth.scoreMs[i] > 0)
			tie = true;
	}
	if(!tie && best >= 0){
		s_koth.winner = best;
		CCoopModes::AwardTrophy(best);
		s_resultPot = PotFor(kKothPay, PlayersPresent());
		CWorld::Players[CWorld::PlayerInFocus].m_nMoney += s_resultPot;
		COOP_LOG("WII coop: king of the hill to player %d, +$%d (%u ms held)\n",
		         best + 1, s_resultPot, s_koth.scoreMs[best]);
	}else{
		// A tie on the clock: the pot goes into the party's wallet and nobody
		// gets the trophy, the same as everywhere else.  A hill nobody held
		// is not a tie, it is nobody playing, and pays nothing -- 90 seconds
		// of standing about would otherwise be worth the whole pot.
		s_koth.winner = -1;
		if(bestScore > 0){
			s_resultPot = PotFor(kKothPay, PlayersPresent());
			CWorld::Players[CWorld::PlayerInFocus].m_nMoney += s_resultPot;
			COOP_LOG("WII coop: king of the hill draw, +$%d\n", s_resultPot);
		}else{
			s_resultPot = 0;
			COOP_LOG("WII coop: king of the hill, nobody held it\n");
		}
	}
	s_koth.holder = -1;
	s_koth.finished = true;
	s_koth.finishAt = now + kKothFinishMs;
}

// A burning, bombed or still-airborne vehicle is not a revive spot.
bool
KothVehicleSafe(CVehicle *vehicle)
{
	if(vehicle == nil || vehicle->GetStatus() == STATUS_WRECKED)
		return false;
	if(vehicle->m_pCarFire != nil || vehicle->m_fHealth < 250.0f || vehicle->m_nBombTimer > 0)
		return false;
	bool found = false;
	const CVector pos = vehicle->GetPosition();
	const float ground = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 2.0f, &found);
	// Five metres: still clearly in the air, not just a kerb or a jump.
	return found && pos.z - ground <= 5.0f;
}

// A spot beside a car the lead died in: the car is left abandoned, so putting
// the player back on its centre would put them inside the roof or the tank.
CVector
KothLeadSpot(const CVector &base, const CVector &right, const CVector &forward)
{
	const CVector offsets[4] = {
		right*4.0f, right*-4.0f, forward*4.0f, forward*-4.0f
	};
	for(int i = 0; i < 4; i++){
		CVector pos = base + offsets[i];
		bool found = false;
		const float ground = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 2.0f, &found);
		if(found){
			pos.z = ground;
			return pos;
		}
	}
	return base;
}

// Player 1 comes back at the body, not at a hospital.  The engine's own
// resurrection routine is used with its world-clearing step off: clearing a
// four-thousand-metre area here would delete the other players' cars and the
// hill around them.  The vehicle he died in is let go first, as the normal
// death path does, so it does not keep a dead driver.
void
ReviveKothLead(void)
{
	CPlayerPed *lead = CWorld::Players[0].m_pPed;
	if(lead == nil)
		return;

	CVector at = lead->GetPosition();
	const float angle = lead->m_fRotationCur;
	if(lead->bInVehicle && lead->m_pMyVehicle != nil){
		CVehicle *vehicle = lead->m_pMyVehicle;
		if(KothVehicleSafe(vehicle)){
			at = KothLeadSpot(vehicle->GetPosition(), vehicle->GetRight(), vehicle->GetForward());
		}else{
			// Do not come back under a burning or falling car: the hill's
			// centre is the safe ground the round is about.
			at = s_koth.centre;
			bool found = false;
			const float ground = CWorld::FindGroundZFor3DCoord(at.x, at.y, at.z + 2.0f, &found);
			if(found)
				at.z = ground;
		}
		if(vehicle->pDriver == lead){
			if(vehicle->GetStatus() == STATUS_PLAYER_DISABLED)
				vehicle->bIsHandbrakeOn = false;
			vehicle->pDriver = nil;
			if(vehicle->GetStatus() != STATUS_WRECKED)
				vehicle->SetStatus(STATUS_ABANDONED);
		}else
			vehicle->RemovePassenger(lead);
	}

	CGameLogic::RestorePlayerStuffDuringResurrection(lead, at, angle, false);
	// The resurrection puts the body back where it was and the health back
	// to full, but it does not clear an arrest: the ped would come back
	// still in the cop's hands, and the hill would go on counting a player
	// who is not there.
	lead->SetPedState(PED_IDLE);
	COOP_LOG("WII coop: king of the hill player 1 back\n");
}

void
EndKoth(uint32 now, const char *why)
{
	s_koth.active = false;
	s_koth.counting = false;
	s_koth.finished = false;
	s_koth.groupSince = 0;
	s_koth.groupAll = false;
	s_koth.aloneSince = 0;
	s_koth.holder = -1;
	for(int i = 0; i < NUMPLAYERS; i++)
		s_koth.downSince[i] = 0;
	s_koth.rearmAt = now + kKothRearmMs;
	COOP_LOG("WII coop: king of the hill off (%s)\n", why);
	ArenaModeEnded(now);
}

void
UpdateKoth(uint32 now)
{
	// Every present player holds aim on foot: the group gesture.  RightShoulder1
	// is also the car brake, so a party sitting in cars with the brake on is
	// not asking for the hill.  Keeping the gesture on foot also leaves the
	// brake free to arm Caddy football.
	int present = 0;
	int holding = 0;
	bool allOnFoot = true;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		present++;
		if(ped->bInVehicle)
			allOnFoot = false;
		if(GetPadFromPlayer(ped)->NewState.RightShoulder1 != 0)
			holding++;
	}
	s_koth.groupHold = holding;
	s_koth.groupAll = present >= 2 && holding == present && allOnFoot;

	if(!s_koth.active){
		if(holding == 0)
			s_koth.groupSpent = false;
		if(s_koth.groupSpent){
			s_koth.groupSince = 0;
			return;
		}
		if(present >= 2 && holding == present){
			if(s_koth.groupSince == 0)
				s_koth.groupSince = now;
			else if(now - s_koth.groupSince >= kKothHoldMs){
				s_koth.groupSince = 0;
				TryStartKoth(now, false);
			}
		}else
			s_koth.groupSince = 0;
		return;
	}

	if(!CCoop::PairActive()){
		EndKoth(now, "session");
		return;
	}
	RegisterKothCoronas();

	if(s_koth.finished){
		if(now >= s_koth.finishAt)
			EndKoth(now, "over");
		return;
	}

	// A downed or arrested partner is brought back at the body after a few
	// seconds, so the hill does not turn into a two-player game the moment
	// somebody loses a fight.  The ordinary co-op revive is still there for
	// the players who reach a body sooner; this is the mode's own floor.
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil){
			s_koth.downSince[i] = 0;
			continue;
		}
		if(i == 0){
			if(ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED){
				if(s_koth.downSince[0] == 0)
					s_koth.downSince[0] = now;
				else if(now - s_koth.downSince[0] >= kKothReviveMs){
					ReviveKothLead();
					s_koth.downSince[0] = 0;
				}
			}else
				s_koth.downSince[0] = 0;
			continue;
		}
		if(ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED){
			if(s_koth.downSince[i] == 0)
				s_koth.downSince[i] = now;
			else if(now - s_koth.downSince[i] >= kKothReviveMs){
				if(CCoop::ReviveDownedPlayer(i))
					s_koth.downSince[i] = 0;
			}
		}else
			s_koth.downSince[i] = 0;
	}

	// A revive removes the ped for a frame or two, and a player walking out of
	// the party removes theirs for good.  The gap is not the round ending; a
	// player who never comes back is.
	if(present < 2){
		if(s_koth.aloneSince == 0)
			s_koth.aloneSince = now;
		else if(now - s_koth.aloneSince >= kKothAloneGraceMs){
			EndKoth(now, "alone");
			return;
		}
	}else
		s_koth.aloneSince = 0;

	if(s_koth.counting){
		CountdownBeep(s_koth.countdownAt, kCountdownBeepMs, now);
		if(now < s_koth.countdownAt)
			return;
		s_koth.counting = false;
		s_koth.lastScoreAt = now;
	}

	// Who is on the hill?  Only a player on foot is a contender.  A car is a
	// way to arrive, not a second scoring position, and two players in one car
	// must not make the hill look contested without anybody standing on it.
	//
	// The hill is a point and not the whole ring: the player nearest the
	// centre holds it.  Two people standing in the ring are not a contest --
	// only one of them is on the point -- so a challenger cannot stand in
	// the ring and stop the holder scoring.  To take the hill they have to
	// take the point, which is a fight and not a queue.
	int inside = 0;
	int occupant = -1;
	float closest = 0.0f;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil || ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)
			continue;
		if(ped->bInVehicle)
			continue;
		const CVector at = ped->GetPosition();
		const float dist = (at - s_koth.centre).Magnitude2D();
		if(dist <= kKothRadius && Abs(at.z - s_koth.centre.z) <= 3.0f){
			inside++;
			if(occupant < 0 || dist < closest){
				occupant = i;
				closest = dist;
			}
		}
	}

	// A contest is two people on the point, not two people in the

	// ring: the hill is a point and only one of them is on it.

	s_koth.contested = false;

	for(int i = 0; i < NUMPLAYERS; i++){

		if(i == occupant)

			continue;

		CPlayerPed *ped = CCoop::GetPlayerPed(i);

		if(ped == nil || ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)

			continue;

		if(ped->bInVehicle)

			continue;

		const CVector at = ped->GetPosition();

		if((at - s_koth.centre).Magnitude2D() <= 3.0f &&

		   Abs(at.z - s_koth.centre.z) <= 3.0f)

			s_koth.contested = true;

	}

	// The hold belongs to the hill, and it is lost when the hill changes hands
	// or is left empty.  A hill that is won by whoever reaches it first is a
	// hill nobody can take, and a hill nobody can take is a camp: the
	// challenger's only way in was the four seconds a knocked-down player
	// spends on the ground, which is not a way to win a ninety-second round.
	// So the round is decided by who is holding the point when the bell goes,
	// and every second of the hill is worth holding on to.
	if(occupant != s_koth.holder){
		for(int i = 0; i < NUMPLAYERS; i++)
			s_koth.scoreMs[i] = 0;
	}
	if(occupant >= 0){
		s_koth.holder = occupant;
		if(s_koth.scoreMs[occupant] < kKothRoundMs){
			const uint32 room = kKothRoundMs - s_koth.scoreMs[occupant];
			const uint32 delta = now - s_koth.lastScoreAt;
			s_koth.scoreMs[occupant] += Min(delta, room);
		}
	}else
		s_koth.holder = -1;
	s_koth.lastScoreAt = now;

	if(now >= s_koth.endAt)
		FinishKoth(now);
}

// --- the RC race -------------------------------------------------------------

bool
PlayerInRcCar(int player, CVehicle **out)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(player);
	if(ped == nil || !ped->bInVehicle || ped->m_pMyVehicle == nil)
		return false;
	// Each racer is the driver of their own toy.  A passenger in somebody
	// else's car, or a player who has taken a normal car, is not a racer.
	if(s_rc.car[player] != ped->m_pMyVehicle || ped->m_pMyVehicle->pDriver != ped)
		return false;
	*out = ped->m_pMyVehicle;
	return true;
}

// A normal-sized ped in a toy car is a normal-sized ped through a toy car's
// roof; the car is the thing being driven, so the driver is not drawn.  The
// engine puts them back when they get out.
void
SuppressRcBody(CPlayerPed *ped)
{
	ped->bRenderPedInCar = false;
}

// Put a racer at the wheel of their toy rather than asking them to open a door
// the RC Bandit does not have.  Its model has no door components, and the
// normal walk-in path is for cars that do; the toy race seats the racer the way
// the game's own remote-control car seats nobody -- directly.
void
SeatRcRacer(int player)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(player);
	CVehicle *car = s_rc.car[player];
	if(ped == nil || car == nil || ped->bInVehicle || car->pDriver != nil ||
	   ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)
		return;
	// WarpPedIntoCar only takes a seat when the objective says which one.
	ped->SetObjective(OBJECTIVE_ENTER_CAR_AS_DRIVER, car);
	if(ped->m_objective != OBJECTIVE_ENTER_CAR_AS_DRIVER)
		return;
	ped->WarpPedIntoCar(car);
	ped->SetObjective(OBJECTIVE_NONE);
	// REVC-70: the toy is parked for the grid.  WarpPedIntoCar's SetDriver
	// applies the same weight-transfer torque from the racer's pre-seat
	// position (RcSlot puts the toy 2.5 m ahead), so clear any residual spin
	// before the first physics frame.
	car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
	if(car->pDriver == ped)
		COOP_LOG("WII coop: player %d seated in rc car\n", player + 1);
}

void
ReleaseRcCars(void)
{
	for(int i = 0; i < NUMPLAYERS; i++){
		CVehicle *car = s_rc.car[i];
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		// A player still in a toy must come out before the toy is handed back.
		// Otherwise EndRc leaves them seated in a random RC car, body hidden,
		// and the next race cannot seat them in a new one.
		if(ped != nil && car != nil && ped->bInVehicle && ped->m_pMyVehicle == car)
			CCoopModes::LeaveRcCar(ped);
		if(car != nil){
			// The toy goes out of the world with the race: an RC model has
			// no doors, and a locked one standing in the street is litter
			// the player walks into for the rest of the game.
			car->CleanUpOldReference((CEntity**)&s_rc.car[i]);
			s_rc.car[i] = nil;
			ReleaseModeVehicle(car);
		}
		if(ped != nil)
			ped->bRenderPedInCar = true;
	}
}

void
EndRc(uint32 now, const char *why)
{
	ReleaseRcCars();
	s_rc.active = false;
	s_rc.grid = false;
	s_rc.counting = false;
	s_rc.finished = false;
	s_rc.rearmAt = now + kRcRearmMs;
	COOP_LOG("WII coop: rc race off (%s)\n", why);
	ArenaModeEnded(now);
}

bool
SpawnRcCar(int player, const CVector &slot, const CVector &forward)
{
	if(s_rc.car[player] != nil)
		return true;
	if(!CStreaming::HasModelLoaded(MI_RCBANDIT))
		return false;
	CVector pos = slot;
	bool found = false;
	const float ground = CWorld::FindGroundZFor3DCoord(pos.x, pos.y, pos.z + 2.0f, &found);
	if(found)
		pos.z = ground;
	CAutomobile *car = new CAutomobile(MI_RCBANDIT, MISSION_VEHICLE);
	if(car == nil)
		return false;
	pos.z += car->GetDistanceFromCentreOfMassToBaseOfModel();
	// Not ClearSpaceForMissionEntity: it deletes what it finds under the new
	// entity, and two racers in a knot can drop their toys on the same square.
	// The second call then deleted the first toy while s_rc.car still held it.
	// A toy is small and the grid is a few metres of clear apron.
	car->SetPosition(pos);
	// A toy is small enough that a matrix left in the constructor's orientation
	// reads as sideways at this distance.  Set the heading through the entity's
	// orientation and flush the frame after it.
	car->SetOrientation(0.0f, 0.0f, forward.Heading());
	car->GetMatrix().UpdateRW();
	car->UpdateRwFrame();
	car->SetStatus(STATUS_ABANDONED);
	car->bIsLocked = true;
	car->m_nDoorLock = CARLOCK_LOCKED;
	car->AutoPilot.m_nCarMission = MISSION_NONE;
	car->AutoPilot.m_nTempAction = TEMPACT_NONE;
	car->bEngineOn = true;
	car->m_nZoneLevel = CTheZones::GetLevelFromPosition(&pos);
	CWorld::Add(car);
	car->RegisterReference((CEntity**)&s_rc.car[player]);
	s_rc.car[player] = car;
	COOP_LOG("WII coop: rc car %d at %.0f %.0f %.0f\n",
	         player + 1, pos.x, pos.y, pos.z);
	return true;
}

void
RcSlot(int player, CVector &out)
{
	// Put the toy just in front of its racer rather than in a line at the centre:
	// at the airport the line put some cars behind the camera, and a car on the
	// apron markings looked like it had spawned sideways.  The player is already
	// on the grid square, so this is both visible and immediately reachable.
	//
	// Two racers standing in a knot would have had their toys dropped on the
	// same square: a toy is longer than the gap between them, so the collision
	// resolver threw them apart -- or flipped them -- on the first physics
	// step, and the grid, which waits for the toys to be still, never settled.
	// A toy whose square is taken is put to one side of it.
	CPlayerPed *ped = CCoop::GetPlayerPed(player);
	if(ped != nil){
		CVector forward = ped->GetForward();
		forward.z = 0.0f;
		if(forward.Magnitude() < 0.1f)
			forward = s_rc.forward;
		forward.Normalise();
		const CVector right(forward.y, -forward.x, 0.0f);
		const CVector base = ped->GetPosition() + forward*2.5f;
		static const float kOffsets[] = { 0.0f, -3.5f, 3.5f, -7.0f, 7.0f };
		for(uint32 attempt = 0; attempt < ARRAY_SIZE(kOffsets); attempt++){
			out = base + right*kOffsets[attempt];
			bool clear = true;
			for(int other = 0; other < NUMPLAYERS; other++){
				if(other == player)
					continue;
				CPlayerPed *rival = CCoop::GetPlayerPed(other);
				if(rival == nil)
					continue;
				if((rival->GetPosition() - out).Magnitude2D() < 4.0f){
					clear = false;
					break;
				}
			}
			if(clear)
				break;
		}
		return;
	}
	const CVector right(s_rc.forward.y, -s_rc.forward.x, 0.0f);
	out = s_rc.centre + right*((player - 1.5f) * 5.0f);
}

// A wrecked or lost toy is replaced beside the driver, once they are on their
// feet: the engine does the leaving itself, so there is no half-in, half-out
// ped to untangle, and the laps already driven stay.  The replacement seats
// them directly, for the same reason the grid does.
void
RespawnRcCar(int player)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(player);
	if(ped == nil)
		return;
	CVehicle *old = s_rc.car[player];
	if(old != nil){
		if(ped->bInVehicle && ped->m_pMyVehicle == old)
			CCoopModes::LeaveRcCar(ped);
		old->CleanUpOldReference((CEntity**)&s_rc.car[player]);
		s_rc.car[player] = nil;
		// Out of the world, not handed to the traffic: a wrecked toy used
		// to stay in the street for the rest of the game.
		ReleaseModeVehicle(old);
	}
	SpawnRcCar(player, ped->GetPosition() + ped->GetRight()*4.0f, s_rc.forward);
	SeatRcRacer(player);
}

void
StartRc(uint32 now, const CVector &centre, const CVector &forward)
{
	s_rc.active = true;
	s_rc.grid = true;
	s_rc.counting = false;
	s_rc.finished = false;
	s_rc.gridAt = now;
	s_rc.gridReadyAt = 0;
	s_rc.winner = -1;
	s_rc.centre = centre;
	s_rc.forward = forward;

	// One gate ahead, then round the ring at right angles.
	const CVector right(forward.y, -forward.x, 0.0f);
	const CVector dirs[kRcGates] = { forward, right, forward*-1.0f, right*-1.0f };
	for(int i = 0; i < kRcGates; i++){
		CVector gate = centre + dirs[i]*kRcRadius;
		bool found = false;
		const float ground = CWorld::FindGroundZFor3DCoord(gate.x, gate.y, gate.z + 2.0f, &found);
		gate.z = (found ? ground : centre.z) + 1.0f;
		s_rc.gate[i] = gate;
	}
	for(int i = 0; i < NUMPLAYERS; i++){
		s_rc.nextGate[i] = -1;
		s_rc.lap[i] = 0;
		s_rc.footSince[i] = 0;
	}
	// The toys are made out of this model, and a grid it has not reached is a
	// race with no cars.  The request used to be a plain one, and nothing
	// afterwards asked again: a model that had not arrived by the time the grid
	// opened, or was dropped on the way, left the racers standing at the start
	// with no toys until the grid timed out.  Loaded now, the way a menu start
	// does it; the grid asks again below if even that fell through.
	const bool haveModel = MenuEnsureModel(MI_RCBANDIT);
	COOP_LOG("WII coop: rc race armed (toy model %s)\n", haveModel ? "loaded" : "NOT loaded");
	ClearArenaForMode(MENU_RC, s_rc.centre);
	CCoop::Notify("WII_CSC");
	ShowExplainer(EXPLAIN_RC, now);
}

void
TryStartRc(uint32 now)
{
	// The party on foot, at rest, in a knot, and two or more of them jump
	// together: one person hopping about is not a race.  Jump is also an
	// ordinary button (and cannot be held), so a jump while running or in a
	// car is dropped rather than remembered for the 1.5 s window.
	CVector sum(0.0f, 0.0f, 0.0f);
	CVector forward(0.0f, 0.0f, 0.0f);
	int count = 0;
	bool onFoot = true;
	bool atRest = true;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		if(!DeathFlowPlayerCompetes(true, ped->DyingOrDead(), ped->m_nPedState == PED_ARRESTED))
			return;
		if(ped->bInVehicle){
			onFoot = false;
			continue;
		}
		if(ped->GetMoveSpeed().Magnitude2D() > kGestureRestSpeed)
			atRest = false;
		sum += ped->GetPosition();
		forward += ped->GetForward();
		count++;
	}
	if(count < 2)
		return;
	const CVector centre = sum / (float)count;
	bool gathered = true;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped != nil && (ped->GetPosition() - centre).Magnitude2D() > kRcGatherRange)
			gathered = false;
	}
	if(!ArmTapEligible(CoopMinigames, CCoop::PairActive(), ModeActive(),
	                    PartyWanted(), now >= s_rc.rearmAt,
	                    onFoot, atRest, gathered)){
		for(int i = 0; i < NUMPLAYERS; i++)
			s_rc.lastJump[i] = 0;
		return;
	}
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped != nil && GetPadFromPlayer(ped)->JumpJustDown())
			s_rc.lastJump[i] = now;
	}
	int jumped = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped != nil && s_rc.lastJump[i] != 0 && now - s_rc.lastJump[i] <= kRcJumpWindowMs)
			jumped++;
	}
	if(jumped < 2)
		return;
	CVector dir = forward;
	dir.z = 0.0f;
	if(dir.Magnitude() < 0.1f)
		dir = CVector(1.0f, 0.0f, 0.0f);
	dir.Normalise();
	ArmStart(MENU_RC, now, centre, dir, count);
}

// The gates glow for everyone, and each driver's own next gate glows in their
// own colour: four gates in a ring only mean a race if you know which is
// yours.
void
RegisterRcCoronas(void)
{
	for(int i = 0; i < kRcGates; i++)
		CCoronas::RegisterCorona((uintptr)&s_rc + i, 120, 200, 255, 255,
			s_rc.gate[i], 4.0f, 200.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
			CCoronas::FLARE_NONE, CCoronas::REFLECTION_OFF,
			CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
	for(int i = 0; i < NUMPLAYERS; i++){
		if(s_rc.nextGate[i] < 0)
			continue;
		const CRGBA &colour = kCoopColours[i];
		CCoronas::RegisterCorona((uintptr)&s_rc + kRcGates + i, colour.r, colour.g, colour.b, 255,
			s_rc.gate[s_rc.nextGate[i]], 2.5f, 150.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
			CCoronas::FLARE_NONE, CCoronas::REFLECTION_OFF,
			CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
	}
}

void
UpdateRc(uint32 now)
{
	if(!s_rc.active){
		TryStartRc(now);
		return;
	}
	if(!CCoop::PairActive()){
		EndRc(now, "session");
		return;
	}
	if(s_rc.finished){
		if(now >= s_rc.finishAt)
			EndRc(now, "over");
		return;
	}

	if(s_rc.grid){
		// The grid fills as the model arrives; the lights come down once two
		// or more are seated and still.
		//
		// The gates are drawn from the grid onwards.  They used to be drawn
		// only once the race was under way, which meant the course appeared
		// at the word GO: the players had the toys seated, the lights
		// counted down, and the first thing they saw of the track was the
		// first corner.
		RegisterRcCoronas();
		int seated = 0;
		bool moving = false;
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped == nil)
				continue;
			if(s_rc.car[i] == nil){
				// Asked for again every frame it is missing, with the flag that
				// keeps it from being dropped as unused before the toys exist.
				if(!CStreaming::HasModelLoaded(MI_RCBANDIT))
					CStreaming::RequestModel(MI_RCBANDIT, STREAMFLAGS_DEPENDENCY);
				CVector slot;
				RcSlot(i, slot);
				SpawnRcCar(i, slot, s_rc.forward);
			}
			SeatRcRacer(i);
			CVehicle *car;
			if(PlayerInRcCar(i, &car)){
				seated++;
				if(car->GetMoveSpeed().Magnitude() > kRcSeatedSpeed)
					moving = true;
				SuppressRcBody(ped);
			}
		}
		if(seated >= 2 && !moving){
			if(s_rc.gridReadyAt == 0)
				s_rc.gridReadyAt = now;
			else if(now - s_rc.gridReadyAt >= kRcGridHoldMs){
				s_rc.grid = false;
				s_rc.counting = true;
				s_rc.countdownAt = now + kRcCountdownMs;
			}
		}else{
			s_rc.gridReadyAt = 0;
		}
		if(now - s_rc.gridAt > kRcGridTimeoutMs){
			SetStartNotice("COULD NOT SET UP THE RACE", now);
			EndRc(now, "no grid");
		}
		return;
	}

	if(s_rc.counting){
		CountdownBeep(s_rc.countdownAt, kCountdownBeepMs, now);
		RegisterRcCoronas();
		if(now < s_rc.countdownAt)
			return;
		s_rc.counting = false;
		// The racing clock starts when the lights go down; the grid had a
		// timeout of its own.
		s_rc.startAt = now;
		int racers = 0;
		for(int i = 0; i < NUMPLAYERS; i++){
			CVehicle *car;
			if(PlayerInRcCar(i, &car)){
				s_rc.nextGate[i] = 0;
				s_rc.lap[i] = 0;
				racers++;
			}else{
				s_rc.nextGate[i] = -1;
			}
		}
		if(racers < 2){
			EndRc(now, "no grid");
			return;
		}
		COOP_LOG("WII coop: rc race on\n");
		return;
	}

	// The race: gates in order, three laps, first across takes it.  Only the
	// driver of their own toy is racing: a passenger in a partner's car or a
	// player who has taken a normal car must not advance a lap.
	//
	// And a race that cannot end is not a race: there was a timeout on the
	// grid but none on the racing, so a toy wedged on a kerb, or a racer
	// stranded on foot, kept it alive for ever.  Whoever is furthest round
	// the gates takes it.
	if(now - s_rc.startAt >= kRcMatchCapMs){
		// A tie is not a win for player 1, and a race nobody moved in is not
		// a race: it used to hand the full pot and the trophy to player 1
		// with every racer still at gate 0 (REVC-45).  Same rule as the
		// other matches: a unique best above zero wins, a shared best above
		// zero draws the pot, and nobody past the first gate pays nothing.
		int progress[NUMPLAYERS];
		for(int i = 0; i < NUMPLAYERS; i++){
			progress[i] = s_rc.nextGate[i] < 0 ? -1 :
				s_rc.lap[i]*kRcGates + s_rc.nextGate[i];
		}
		const RcTimeCapResult result = RcResultAtTimeCap(progress, NUMPLAYERS);
		s_rc.winner = result.winner;
		s_resultPot = 0;
		if(result.pay){
			s_resultPot = PotFor(kRcPot, PlayersPresent());
			CWorld::Players[CWorld::PlayerInFocus].m_nMoney += s_resultPot;
		}
		if(result.winner >= 0){
			CCoopModes::AwardTrophy(result.winner);
			COOP_LOG("WII coop: rc race over on time, player %d wins, +$%d\n",
			         result.winner + 1, s_resultPot);
		}else if(result.pay)
			COOP_LOG("WII coop: rc race over on time, draw, +$%d\n", s_resultPot);
		else
			COOP_LOG("WII coop: rc race over on time, nobody raced\n");
		s_rc.finished = true;
		s_rc.finishAt = now + kRcLingerMs;
		return;
	}
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil){
			s_rc.nextGate[i] = -1;
			continue;
		}
		if(!DeathFlowPlayerCompetes(true, ped->DyingOrDead(), ped->m_nPedState == PED_ARRESTED))
			continue;
		CVehicle *car = nil;
		const bool inOwnCar = PlayerInRcCar(i, &car);
		if(!inOwnCar){
			// A player in a car that is not their toy is not racing.  They
			// can get out and their own toy will be brought back below.
			if(ped->bInVehicle)
				continue;
			// On foot.  A toy is put beside the racer once -- at once if theirs
			// is gone or wrecked, after a few seconds of walking if it is not --
			// and then they are seated in it.  Doing this every frame released
			// the last toy and raised a new one, dozens a second, until the
			// racer sat in one.  One on its way into a toy is not asking for
			// another.  The body is drawn again while they are out of it.
			//
			// Their gate is not given to them here.  A racer who was in a toy
			// and lost it keeps the gate they had -- that is what this used
			// to be for -- but a player who never had a toy was given gate
			// zero, and a gate objective and a lap bar with it, while they
			// were standing on the pavement not racing.  They get their gate
			// when they are seated in the toy, below.
			ped->bRenderPedInCar = true;
			if(ped->m_nPedState == PED_SEEK_CAR || ped->EnteringCar()){
				s_rc.footSince[i] = now;
				continue;
			}
			CVehicle *toy = s_rc.car[i];
			const bool first = s_rc.footSince[i] == 0;
			if(first)
				s_rc.footSince[i] = now;
			const bool gone = toy == nil || toy->GetStatus() == STATUS_WRECKED;
			if((first && gone) || now - s_rc.footSince[i] >= kRcFootGraceMs){
				s_rc.footSince[i] = now;
				RespawnRcCar(i);
			}
			continue;
		}
		if(s_rc.nextGate[i] < 0)
			s_rc.nextGate[i] = 0;
		if(car->GetStatus() == STATUS_WRECKED)
			continue;	// the driver gets out first; the replacement waits
		s_rc.footSince[i] = 0;
		SuppressRcBody(ped);
		if((car->GetPosition() - s_rc.gate[s_rc.nextGate[i]]).Magnitude2D() < kRcGateRange){
			s_rc.nextGate[i]++;
			if(s_rc.nextGate[i] >= kRcGates){
				s_rc.nextGate[i] = 0;
				s_rc.lap[i]++;
				if(s_rc.lap[i] >= kRcLaps){
					s_rc.winner = i;
					CCoopModes::AwardTrophy(i);
					s_resultPot = PotFor(kRcPot, PlayersPresent());
					CWorld::Players[CWorld::PlayerInFocus].m_nMoney += s_resultPot;
					s_rc.finished = true;
					s_rc.finishAt = now + kRcLingerMs;
					COOP_LOG("WII coop: rc race to player %d, +$%d\n", i + 1, s_resultPot);
					return;
				}
			}
		}
	}
	RegisterRcCoronas();
}

// --- the dance-off -----------------------------------------------------------

uint32
DanceBeatInterval(uint32 now)
{
	float progress = (float)(now - s_dance.startAt) / (float)kDanceRoundMs;
	progress = Clamp(progress, 0.0f, 1.0f);
	// In float: the beat gets shorter, so fast minus slow is negative, and as
	// the unsigned milliseconds the constants are it wraps to four billion --
	// one beat, then nothing for the rest of the round.
	const float slow = (float)kDanceBeatSlowMs;
	const float fast = (float)kDanceBeatFastMs;
	return (uint32)(slow + (fast - slow)*progress);
}

// How wide the window is on this beat.  It is a share of the beat, so the
// window closes as the tempo climbs: the same beat is harder to land on
// when it comes round twice as fast.
uint32
DanceWindow(uint32 interval)
{
	const float scaled = (float)interval*kDanceWindowScale;
	if(scaled < (float)kDanceWindowMinMs)
		return kDanceWindowMinMs;
	if(scaled > (float)kDanceWindowMaxMs)
		return kDanceWindowMaxMs;
	return (uint32)scaled;
}

// A prompt the player can answer.  Never ask for a button they are already
// holding: a button that is down has no edge left to give, so the prompt
// would be a miss the player could not have avoided -- and the dance is
// armed by ducking, which is one of the three.  A player holding all three
// gets no prompt at all, which is the point: the mash does not score.
int
DancePickPrompt(int player)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(player);
	if(ped == nil)
		return -1;
	CPad *pad = GetPadFromPlayer(ped);
	if(pad == nil)
		return -1;
	bool free[DANCE_PROMPTS];
	free[DANCE_JUMP] = pad->NewState.Square == 0;
	free[DANCE_DUCK] = pad->NewState.LeftShock == 0;
	free[DANCE_TWO] = pad->NewState.Triangle == 0;
	// The nod is also the enter-vehicle button.  A dancer with a car in
	// reach is given jump or duck instead, or the prompt would walk them
	// off the floor and into it.
	if(free[DANCE_TWO] && VehicleInReach(ped))
		free[DANCE_TWO] = false;
	// REVC-50: the roll is count-wide (0..count-1), not GetRandomNumberInRange's
	// 0..count-2: its high bound is never returned.  See DancePrompt.h.
	return DancePickPromptFromRandom(free, CGeneral::GetRandomNumber(), MYRAND_MAX);
}

// The stage: a ring in the four players' colours, the same colours the
// prompts come up in.
void
RegisterDanceCoronas(void)
{
	for(int i = 0; i < kDanceRingMarks; i++){
		const int player = i/(kDanceRingMarks/4);
		const CRGBA &colour = kCoopColours[player];
		CCoronas::RegisterCorona((uintptr)&s_dance + i,
			colour.r, colour.g, colour.b, 255,
			s_dance.ring[i], 2.5f, 150.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
			CCoronas::FLARE_NONE, CCoronas::REFLECTION_OFF,
			CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
	}
}

void
EndDance(uint32 now, const char *why)
{
	for(int i = 0; i < NUMPLAYERS; i++){
		s_dance.prompt[i] = -1;
		s_dance.promptHit[i] = false;
		s_dance.pressAt[i] = 0;
		s_dance.score[i] = 0;
		s_dance.grade[i] = DANCE_GRADE_NONE;
		s_dance.lastDuck[i] = 0;
		// Whether the nod was down when the round ended.  It is read to work
		// out whether the nod has just gone down, and it was only ever written
		// while a round was running -- so it kept the last round's value, and
		// a player still holding the nod at the bell started the next round
		// with it stale: every nod prompt then read as a miss while the
		// button was down, and the run of hits could not build.
		s_dance.triangleHeld[i] = false;
	}
	s_dance.active = false;
	s_dance.finished = false;
	s_dance.rearmAt = now + kDanceRearmMs;
	COOP_LOG("WII coop: dance-off off (%s)\n", why);
	ArenaModeEnded(now);
}

void
FinishDance(uint32 now)
{
	int totalHits = 0;
	int best = -1;
	int bestScore = 0;
	bool tie = false;
	for(int i = 0; i < NUMPLAYERS; i++){
		totalHits += s_dance.score[i];
		if(s_dance.score[i] > bestScore){
			bestScore = s_dance.score[i];
			best = i;
			tie = false;
		}else if(s_dance.score[i] == bestScore && s_dance.score[i] > 0)
			tie = true;
	}
	s_dance.winner = tie ? -1 : best;
	CWorld::Players[CWorld::PlayerInFocus].m_nMoney += kDanceHitPay*totalHits;
	COOP_LOG("WII coop: dance-off, %d hits\n", totalHits);
	COOP_LOG("WII coop: dance-off prompts jump=%d duck=%d nod=%d\n",
	         s_dance.promptsGiven[DANCE_JUMP], s_dance.promptsGiven[DANCE_DUCK],
	         s_dance.promptsGiven[DANCE_TWO]);
	if(best >= 0 && !tie){
		CWorld::Players[CWorld::PlayerInFocus].m_nMoney += PotFor(kDanceWinPot, PlayersPresent());
		CCoopModes::AwardTrophy(best);
		// What the round actually paid: the hit money as well as the pot.
		// Every other mode's headline is the money that left the wallet, and
		// this one said the pot alone -- so a good round that banked hundreds
		// of dollars of hits read on screen as the two hundred it won.
		s_resultPot = kDanceHitPay*totalHits + PotFor(kDanceWinPot, PlayersPresent());
		COOP_LOG("WII coop: dance-off to player %d, +$%d\n", best + 1, s_resultPot);
	}else if(totalHits > 0){
		// A tie pays the hits and the pot into the party's wallet but wins
		// no trophy.  The pot is what the round earned by being played; the
		// trophy is the prize for winning it.  A round where nobody landed
		// a chip is not a tie, it is nobody playing, and pays nothing: the
		// pot would otherwise be there for anyone who armed the dance and
		// stood still.
		s_resultPot = kDanceHitPay*totalHits + PotFor(kDanceWinPot, PlayersPresent());
		CWorld::Players[CWorld::PlayerInFocus].m_nMoney += PotFor(kDanceWinPot, PlayersPresent());
		COOP_LOG("WII coop: dance-off draw, +$%d\n", s_resultPot);
	}else{
		s_resultPot = 0;
		COOP_LOG("WII coop: dance-off, nobody hit a chip\n");
	}
	s_dance.finished = true;
	s_dance.finishAt = now + kDanceLingerMs;
}

void
StartDance(uint32 now, const CVector &centre)
{
	s_dance.active = true;
	s_dance.finished = false;
	s_dance.startAt = now;
	s_dance.beatAt = now + kDanceBeatSlowMs;
	// The first chip comes up straight away and the first beat is a beat
	// later: the chip always comes up before the beat it is for.
	s_dance.issueAt = now;
	s_dance.judgeAt = s_dance.beatAt + DanceWindow(kDanceBeatSlowMs);
	s_dance.shownAt = now;
	s_dance.beatClicked = false;
	s_dance.centre = centre;
	s_dance.winner = -1;
	for(int i = 0; i < DANCE_PROMPTS; i++)
		s_dance.promptsGiven[i] = 0;
	for(int i = 0; i < kDanceRingMarks; i++){
		const float angle = 2.0f*PI*(float)i/(float)kDanceRingMarks;
		CVector mark = centre + CVector(Cos(angle), Sin(angle), 0.0f)*kDanceFloor;
		bool found = false;
		const float ground = CWorld::FindGroundZFor3DCoord(mark.x, mark.y, mark.z + 2.0f, &found);
		mark.z = (found ? ground : centre.z) + 1.0f;
		s_dance.ring[i] = mark;
	}
	for(int i = 0; i < NUMPLAYERS; i++){
		s_dance.prompt[i] = -1;
		s_dance.promptHit[i] = false;
		s_dance.pressAt[i] = 0;
		s_dance.grade[i] = DANCE_GRADE_NONE;
		s_dance.gradeAt[i] = 0;
		s_dance.hitFlash[i] = 0;
		s_dance.missFlash[i] = 0;
		s_dance.score[i] = 0;
		s_dance.combo[i] = 0;
		// The arming gesture's own state.  It was only ever written while a
		// dance was being armed, so it kept the last dance's value, and a
		// party that armed a dance within a second and a half of the last
		// one got it armed for them.
		s_dance.lastDuck[i] = 0;
		// The nod's own state, for the reason given in EndDance.
		s_dance.triangleHeld[i] = false;
	}
	COOP_LOG("WII coop: dance-off on\n");
	ClearArenaForMode(MENU_DANCE, s_dance.centre);
	CCoop::Notify("WII_CSF");
	ShowExplainer(EXPLAIN_DANCE, now);
}

void
TryStartDance(uint32 now)
{
	// The party on foot, at rest, in a knot, and every one of them ducking
	// together: the whole floor gets down, so the whole floor starts it.  Duck
	// is also an ordinary button (and cannot be held), so a duck while running
	// or in a car is dropped rather than remembered for the window.
	CVector sum(0.0f, 0.0f, 0.0f);
	int count = 0;
	bool onFoot = true;
	bool atRest = true;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		if(!DeathFlowPlayerCompetes(true, ped->DyingOrDead(), ped->m_nPedState == PED_ARRESTED))
			return;
		if(ped->bInVehicle){
			onFoot = false;
			continue;
		}
		if(ped->GetMoveSpeed().Magnitude2D() > kGestureRestSpeed)
			atRest = false;
		sum += ped->GetPosition();
		count++;
	}
	if(count < 2)
		return;
	const CVector centre = sum / (float)count;
	bool gathered = true;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped != nil && (ped->GetPosition() - centre).Magnitude2D() > kDanceGatherRange)
			gathered = false;
	}
	if(!ArmTapEligible(CoopMinigames, CCoop::PairActive(), ModeActive(),
	                    PartyWanted(), now >= s_dance.rearmAt,
	                    onFoot, atRest, gathered)){
		for(int i = 0; i < NUMPLAYERS; i++)
			s_dance.lastDuck[i] = 0;
		return;
	}
	int ducked = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		if(GetPadFromPlayer(ped)->DuckJustDown())
			s_dance.lastDuck[i] = now;
		if(s_dance.lastDuck[i] != 0 && now - s_dance.lastDuck[i] <= kDanceGestureWindowMs)
			ducked++;
	}
	if(ducked < count)
		return;
	ArmStart(MENU_DANCE, now, centre, CVector(0.0f, 0.0f, 0.0f), count);
}

void
UpdateDance(uint32 now)
{
	if(!s_dance.active){
		TryStartDance(now);
		return;
	}
	if(!CCoop::PairActive()){
		EndDance(now, "session");
		return;
	}
	if(s_dance.finished){
		if(now >= s_dance.finishAt)
			EndDance(now, "over");
		return;
	}
	if(now - s_dance.startAt >= kDanceRoundMs){
		FinishDance(now);
		return;
	}

	// On the floor: on foot, near the middle.
	bool onFloor[NUMPLAYERS];
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		onFloor[i] = ped != nil &&
			DeathFlowPlayerCompetes(true, ped->DyingOrDead(), ped->m_nPedState == PED_ARRESTED) &&
			!ped->bInVehicle &&
			(ped->GetPosition() - s_dance.centre).Magnitude2D() <= kDanceLeaveRange;
	}

	// The reads.  Jump and duck are the pad's own pulses; the nod is a
	// held state here, so its edge is tracked by hand.  The press is kept
	// with its time, because where it landed on the beat is the whole game:
	// the last press before the judgement is the attempt.
	//
	// The reads come first, so a press made on the very frame the beat is
	// judged is still the press that beat is judged on.  A press made after
	// the judgement belongs to the next beat, which is right: the chip for
	// that beat has not come up yet, so the press was blind.
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		CPad *pad = GetPadFromPlayer(ped);
		const bool triangle = pad->NewState.Triangle != 0;
		const bool triangleDown = triangle && !s_dance.triangleHeld[i];
		s_dance.triangleHeld[i] = triangle;

		if(!onFloor[i] || s_dance.prompt[i] < 0)
			continue;
		bool pressed = false;
		switch(s_dance.prompt[i]){
		case DANCE_JUMP: pressed = pad->JumpJustDown(); break;
		case DANCE_DUCK: pressed = pad->DuckJustDown(); break;
		default: pressed = triangleDown; break;
		}
		if(pressed)
			s_dance.pressAt[i] = now;
	}

	// The beat itself: the game's own clock tick.  There is no music this
	// side of the engine that a minigame can play on cue, so the tick is the
	// drum track -- and a rhythm game whose beat cannot be heard is a
	// guessing game with a bar on it.
	if(!s_dance.beatClicked && now >= s_dance.beatAt){
		s_dance.beatClicked = true;
		ModeSound(SOUND_CLOCK_TICK);
	}

	// The judgement: a press has to land near the beat to count.  The chip
	// came up a beat early and is judged on the beat plus the window, so a
	// player can see the beat coming, and can be early for it or late for
	// it.  The old rule -- any press between one chip and the next was a
	// hit -- meant the chip had to be read and a button pressed, and that
	// was all: the fastest way to win was to hold every button down.
	if(now >= s_dance.judgeAt){
		const uint32 window = DanceWindow(DanceBeatInterval(now));
		bool anyHit = false;
		for(int i = 0; i < NUMPLAYERS; i++){
			if(s_dance.prompt[i] < 0 || s_dance.promptHit[i])
				continue;
			const uint32 press = s_dance.pressAt[i];
			uint32 error = 0;
			bool hit = false;
			if(press != 0){
				error = (press > s_dance.beatAt) ? press - s_dance.beatAt : s_dance.beatAt - press;
				hit = error <= window;
			}
			if(hit){
				s_dance.promptHit[i] = true;
				s_dance.score[i]++;
				s_dance.combo[i]++;
				s_dance.hitFlash[i] = now;
				s_dance.grade[i] = (error*2 <= window) ? DANCE_GRADE_PERFECT : DANCE_GRADE_GOOD;
				anyHit = true;
			}else{
				s_dance.combo[i] = 0;
				s_dance.missFlash[i] = now;
				s_dance.grade[i] = (press == 0) ? DANCE_GRADE_NONE :
					((press < s_dance.beatAt) ? DANCE_GRADE_EARLY : DANCE_GRADE_LATE);
			}
			s_dance.gradeAt[i] = now;
		}
		// One chime for the beat, not one for each player: at the fast end
		// of the tempo that would be a chord, and the screen says who hit.
		if(anyHit)
			ModeSound(SOUND_PICKUP_BONUS);
		// The next beat, and the window it will be judged on.
		const uint32 interval = DanceBeatInterval(now);
		s_dance.beatAt += interval;
		s_dance.beatClicked = false;
		s_dance.judgeAt = s_dance.beatAt + DanceWindow(interval);
		s_dance.issueAt = now;
	}

	// The chip comes up before the beat it is for, and stays up until that
	// beat has been judged.
	if(now >= s_dance.issueAt){
		s_dance.issueAt = s_dance.judgeAt;
		s_dance.shownAt = now;
		for(int i = 0; i < NUMPLAYERS; i++){
			s_dance.prompt[i] = -1;
			s_dance.promptHit[i] = false;
			s_dance.pressAt[i] = 0;
			if(onFloor[i]){
				s_dance.prompt[i] = DancePickPrompt(i);
				if(s_dance.prompt[i] >= 0)
					s_dance.promptsGiven[s_dance.prompt[i]]++;
			}
		}
	}

	RegisterDanceCoronas();
}

// --- cops & robbers ----------------------------------------------------------

void
ClearCaseMarker(void)
{
	if(s_cnr.caseBlip >= 0){
		CRadar::ClearBlip(s_cnr.caseBlip);
		s_cnr.caseBlip = -1;
	}
	if(s_cnr.carrier >= 0){
		CPlayerPed *ped = CCoop::GetPlayerPed(s_cnr.carrier);
		if(ped != nil)
			CRadar::ClearBlipForEntity(BLIP_CHAR, CPools::GetPedPool()->GetIndex(ped));
	}
}

// The radar calls take a colour and ignore it (a coordinate blip is always
// magenta, a character's yellow), so each is set after, or the case and the
// getaway would look the same.
void
ShowLooseCase(void)
{
	s_cnr.caseBlip = CRadar::SetCoordBlip(BLIP_COORD, s_cnr.casePos, RADAR_TRACE_RED, BLIP_DISPLAY_BOTH);
	CRadar::ChangeBlipColour(s_cnr.caseBlip, RADAR_TRACE_RED);
}

void
ShowCarriedCase(void)
{
	CPlayerPed *ped = s_cnr.carrier >= 0 ? CCoop::GetPlayerPed(s_cnr.carrier) : nil;
	if(ped != nil){
		const int32 blip = CRadar::SetEntityBlip(BLIP_CHAR, CPools::GetPedPool()->GetIndex(ped), RADAR_TRACE_RED, BLIP_DISPLAY_BOTH);
		CRadar::ChangeBlipColour(blip, RADAR_TRACE_RED);
	}
}

void
DropCase(void)
{
	ClearCaseMarker();
	s_cnr.carried = false;
	s_cnr.carrier = -1;
	s_cnr.bustSince = 0;
	s_cnr.bustBy = -1;
	// The out-of-field clock belongs to the carrier, and the carrier is gone.
	s_cnr.outSince = 0;
	ShowLooseCase();
}

void
RegisterCnRCoronas(void)
{
	CCoronas::RegisterCorona((uintptr)&s_cnr, 255, 130, 70, 255,
		s_cnr.casePos, 3.0f, 200.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
		CCoronas::FLARE_NONE, CCoronas::REFLECTION_OFF,
		CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
	CCoronas::RegisterCorona((uintptr)&s_cnr + 1, 120, 255, 130, 255,
		s_cnr.getaway, 4.5f, 250.0f, gpCoronaTexture[CCoronas::TYPE_STAR],
		CCoronas::FLARE_NONE, CCoronas::REFLECTION_OFF,
		CCoronas::LOSCHECK_OFF, CCoronas::STREAK_OFF, 0.0f);
	RegisterGroundRing((uintptr)&s_cnr + 8, s_cnr.getawayRing, kCnRRingMarks,
		CRGBA(120, 255, 130, 255), 2.2f);
}

void
EndCnR(uint32 now, const char *why)
{
	ClearCaseMarker();
	if(s_cnr.getawayBlip >= 0){
		CRadar::ClearBlip(s_cnr.getawayBlip);
		s_cnr.getawayBlip = -1;
	}
	s_cnr.active = false;
	s_cnr.finished = false;
	s_cnr.rearmAt = now + kCnRRearmMs;
	COOP_LOG("WII coop: cops & robbers off (%s)\n", why);
	ArenaModeEnded(now);
}

void
FinishCnR(uint32 now, int winner)
{
	if(winner >= 0){
		s_cnr.winner = winner;
		CCoopModes::AwardTrophy(winner);
		s_resultPot = PotFor(kCnRPot, PlayersPresent());
		CWorld::Players[CWorld::PlayerInFocus].m_nMoney += s_resultPot;
		COOP_LOG("WII coop: cops & robbers to player %d, +$%d\n", winner + 1, s_resultPot);
	}else{
		// A tie: the pot goes into the party's wallet and nobody gets the
		// trophy.  A match nobody scored in is not a tie, it is nobody
		// playing, and pays nothing.
		bool anyScore = false;
		for(int i = 0; i < NUMPLAYERS; i++)
			if(s_cnr.score[i] > 0)
				anyScore = true;
		if(anyScore){
			s_resultPot = PotFor(kCnRPot, PlayersPresent());
			CWorld::Players[CWorld::PlayerInFocus].m_nMoney += s_resultPot;
			COOP_LOG("WII coop: cops & robbers draw, +$%d\n", s_resultPot);
		}else{
			s_resultPot = 0;
			COOP_LOG("WII coop: cops & robbers, nobody scored\n");
		}
	}
	s_cnr.finished = true;
	s_cnr.finishAt = now + kCnRLingerMs;
}

void
StartCnR(uint32 now, const CVector &centre, const CVector &forward)
{
	s_cnr.active = true;
	s_cnr.finished = false;
	s_cnr.startAt = now;
	s_cnr.centre = centre;
	s_cnr.casePos = centre;
	s_cnr.carried = false;
	s_cnr.carrier = -1;
	s_cnr.bustSince = 0;
	s_cnr.bustBy = -1;
	s_cnr.lockUntil = 0;
	s_cnr.graceUntil = 0;
	s_cnr.noteAt = 0;
	s_cnr.outSince = 0;
	s_cnr.winner = -1;
	s_cnr.caseBlip = -1;
	for(int i = 0; i < NUMPLAYERS; i++){
		s_cnr.score[i] = 0;
		s_cnr.bustedUntil[i] = 0;
	}

	CVector dir = forward;
	dir.z = 0.0f;
	if(dir.Magnitude() < 0.1f)
		dir = CVector(1.0f, 0.0f, 0.0f);
	dir.Normalise();
	s_cnr.getaway = centre + dir*kCnRGetawayDist;
	bool found = false;
	const float ground = CWorld::FindGroundZFor3DCoord(s_cnr.getaway.x, s_cnr.getaway.y, s_cnr.getaway.z + 2.0f, &found);
	s_cnr.getaway.z = (found ? ground : centre.z) + 1.0f;

	for(int i = 0; i < kCnRRingMarks; i++){
		const float angle = 2.0f*PI*(float)i/(float)kCnRRingMarks;
		CVector mark = s_cnr.getaway + CVector(Cos(angle), Sin(angle), 0.0f)*kCnRDeliverRange;
		bool ringFound = false;
		const float ringGround = CWorld::FindGroundZFor3DCoord(mark.x, mark.y, mark.z + 2.0f, &ringFound);
		mark.z = (ringFound ? ringGround : s_cnr.getaway.z) + 1.0f;
		s_cnr.getawayRing[i] = mark;
	}

	s_cnr.getawayBlip = CRadar::SetCoordBlip(BLIP_COORD, s_cnr.getaway, RADAR_TRACE_GREEN, BLIP_DISPLAY_BOTH);
	CRadar::ChangeBlipColour(s_cnr.getawayBlip, RADAR_TRACE_GREEN);
	ShowLooseCase();
	COOP_LOG("WII coop: cops & robbers on\n");
	ClearArenaForMode(MENU_CNR, s_cnr.centre);
	CCoop::Notify("WII_CSN");
	ShowExplainer(EXPLAIN_CNR, now);
}

void
TryStartCnR(uint32 now, bool held)
{
	// Every present player holding aim is the hill's.  See UpdateKoth.
	if(s_koth.groupAll)
		return;
	if(!CoopMinigames || !CCoop::PairActive())
		return;
	if(ModeActive())
		return;
	if(now < s_cnr.rearmAt)
		return;
	if(PartyWanted())
		return;
	if(!held)
		return;

	// The party on foot in a knot; the nod (Triangle) held for kCnRHoldMs starts it.
	CVector sum(0.0f, 0.0f, 0.0f);
	CVector forward(0.0f, 0.0f, 0.0f);
	int count = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		if(ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)
			return;
		if(ped->bInVehicle)
			return;
		sum += ped->GetPosition();
		forward += ped->GetForward();
		count++;
	}
	if(count < 2)
		return;
	const CVector centre = sum / (float)count;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped != nil && (ped->GetPosition() - centre).Magnitude2D() > kCnRGatherRange)
			return;
	}
	ArmStart(MENU_CNR, now, centre, forward, count);
}

void
UpdateCnR(uint32 now)
{
	// The nod is held, not tapped, to start a match: it is the enter-vehicle
	// button on foot, a prompt in the dance-off, and a tap as likely as not
	// meant for something else.  It is tracked every frame, press by press.  A
	// press that begins with a vehicle in reach is somebody getting in, and one
	// that begins during a match, another mode or the cool-down is somebody's
	// for another reason; neither starts anything, however long it is held, and
	// nor does one that has already been tried -- a button held down asks
	// once, not every frame.  Each is spent until it is let go.
	bool held = false;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil || GetPadFromPlayer(ped)->NewState.Triangle == 0){
			s_cnr.nodSince[i] = 0;
			s_cnr.nodSpent[i] = false;
			continue;
		}
		if(s_cnr.nodSpent[i])
			continue;
		if(s_cnr.nodSince[i] == 0){
			if(s_cnr.active || ModeActive() || now < s_cnr.rearmAt || VehicleInReach(ped))
				s_cnr.nodSpent[i] = true;
			else
				s_cnr.nodSince[i] = now;
		}else if(now - s_cnr.nodSince[i] >= kCnRHoldMs){
			held = true;
			s_cnr.nodSince[i] = 0;
			s_cnr.nodSpent[i] = true;
		}
	}

	if(!s_cnr.active){
		TryStartCnR(now, held);
		return;
	}
	if(!CCoop::PairActive()){
		EndCnR(now, "session");
		return;
	}
	if(s_cnr.finished){
		if(now >= s_cnr.finishAt)
			EndCnR(now, "over");
		return;
	}
	if(now - s_cnr.startAt >= kCnRCapMs){
		int best = -1;
		int bestScore = 0;
		bool tie = false;
		for(int i = 0; i < NUMPLAYERS; i++){
			if(s_cnr.score[i] > bestScore){
				best = i;
				bestScore = s_cnr.score[i];
				tie = false;
			}else if(s_cnr.score[i] == bestScore && s_cnr.score[i] > 0)
				tie = true;
		}
		FinishCnR(now, tie ? -1 : best);
		return;
	}

	// The case goes where its carrier goes; a carrier who is gone or down
	// drops it where it was.
	if(s_cnr.carried){
		CPlayerPed *carrier = s_cnr.carrier >= 0 ? CCoop::GetPlayerPed(s_cnr.carrier) : nil;
		if(carrier == nil || carrier->DyingOrDead() ||
		   carrier->m_nPedState == PED_ARRESTED)
			DropCase();
		else
			s_cnr.casePos = PlayerCoors(s_cnr.carrier);
	}

	// Loose: the closest player in reach takes it.
	if(!s_cnr.carried){
		int best = -1;
		float bestDist = 0.0f;
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped == nil || ped->DyingOrDead() ||
			   ped->m_nPedState == PED_ARRESTED)
				continue;
			// Just busted: the case is dead for a moment, so it lies where it
			// fell.  Not straight off their own feet, where they would be the
			// nearest player by definition and would take it back on the next
			// frame -- and the buster would score again 1.5 s after that.
			if(now < s_cnr.lockUntil)
				continue;
			// And the player who was busted is stood off the case for longer
			// than the dead time, so the case goes to the other one and the
			// two of them swap sides.
			if(now < s_cnr.bustedUntil[i])
				continue;
			const float reach = (ped->bInVehicle && ped->m_pMyVehicle != nil) ? kCnRGrabRangeCar : kCnRGrabRange;
			const float dist = (PlayerCoors(i) - s_cnr.casePos).Magnitude2D();
			if(dist < reach && (best < 0 || dist < bestDist)){
				best = i;
				bestDist = dist;
			}
		}
		if(best >= 0){
			ClearCaseMarker();
			s_cnr.carrier = best;
			s_cnr.carried = true;
			s_cnr.casePos = PlayerCoors(best);
			ShowCarriedCase();
			s_cnr.bustSince = 0;
			s_cnr.bustBy = -1;
			s_cnr.graceUntil = now + kCnRGraceMs;
			// The out-of-field clock starts when the case is picked up.  It
			// was left over from whoever had it before, so a carrier who had
			// been out of the field and dropped it took the case back and
			// was teleported to the middle on the same frame.
			s_cnr.outSince = 0;
			COOP_LOG("WII coop: case to player %d\n", best + 1);
		}
	}

	if(s_cnr.carried){
		// Delivered to the getaway.
		if((s_cnr.casePos - s_cnr.getaway).Magnitude2D() < kCnRDeliverRange){
			const int scorer = s_cnr.carrier;
			s_cnr.score[scorer]++;
			// The case is home: the money for it, in the room.
			ModeSound(SOUND_PICKUP_MONEY);
			COOP_LOG("WII coop: case delivered by player %d\n", scorer + 1);
			ClearCaseMarker();
			s_cnr.carried = false;
			s_cnr.carrier = -1;
			s_cnr.casePos = s_cnr.centre;
			ShowLooseCase();
			s_cnr.bustSince = 0;
			s_cnr.bustBy = -1;
			if(s_cnr.score[scorer] >= kCnRWinScore)
				FinishCnR(now, scorer);
			return;
		}

		// Busted: a cop holds them for a moment.  Not in the first kCnRGraceMs
		// after the case was picked up -- nobody is pinning anyone then, so the
		// hold below starts when the grace is over and not before.
		int pin = -1;
		float pinDist = kCnRBustRange;
		for(int i = 0; i < NUMPLAYERS && now >= s_cnr.graceUntil; i++){
			if(i == s_cnr.carrier)
				continue;
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped == nil || ped->DyingOrDead() ||
			   ped->m_nPedState == PED_ARRESTED)
				continue;
			const float dist = (PlayerCoors(i) - s_cnr.casePos).Magnitude2D();
			if(dist < pinDist){
				pinDist = dist;
				pin = i;
			}
		}
		if(pin >= 0){
			if(pin != s_cnr.bustBy){
				s_cnr.bustBy = pin;
				s_cnr.bustSince = now;
			}else if(now - s_cnr.bustSince >= kCnRBustHoldMs){
				const int busted = s_cnr.carrier;
				s_cnr.score[pin]++;
				// The bust is an arrest, and the game has a sound for one.
				ModeSound(SOUND_PED_ARREST_COP);
				COOP_LOG("WII coop: player %d busted player %d\n", pin + 1, busted + 1);
				DropCase();
				// The dead time: the case lies where it fell and nobody is
				// pinned while it does.
				s_cnr.lockUntil = now + kCnRDeadMs;
				s_cnr.graceUntil = now + kCnRDeadMs;
				// And the busted player is stood off it for longer than that,
				// so the case goes to the cop and the sides swap.
				s_cnr.bustedUntil[busted] = now + kCnRBustLockMs;
				s_cnr.noteBuster = pin;
				s_cnr.noteBusted = busted;
				s_cnr.noteAt = now;
				if(s_cnr.score[pin] >= kCnRWinScore)
					FinishCnR(now, pin);
				return;
			}
		}else{
			s_cnr.bustSince = 0;
			s_cnr.bustBy = -1;
		}

		// Out of the field: the case comes back, no score either way.
		if((s_cnr.casePos - s_cnr.centre).Magnitude2D() > kCnRArena){
			if(s_cnr.outSince == 0)
				s_cnr.outSince = now;
			else if(now - s_cnr.outSince >= kCnROutGraceMs){
				ClearCaseMarker();
				s_cnr.carried = false;
				s_cnr.carrier = -1;
				s_cnr.casePos = s_cnr.centre;
				s_cnr.outSince = 0;
				ShowLooseCase();
			}
		}else{
			s_cnr.outSince = 0;
		}
	}

	RegisterCnRCoronas();
}

// --- the screen marks --------------------------------------------------------

// Where a player's mark sits along the bottom lane: the cops & robbers, derby
// and race bars and the dance chips all keep the same slots, so a player is
// in the same place whichever mode it is.
//
// The numbers, at 640x448 (4:3 or 16:9 -- the framebuffer is the same and a
// wide TV stretches it, with SCREEN_SCALE_X narrowing everything drawn by 3/4
// to match): the lanes are centred on x = 176, 272, 368 and 464.  The radar
// disc ends at x = 128 (96 at 16:9) and a bar starts at 144 (151 at 16:9), so
// they never touch, and the widest dance chip, the remote's D-PAD DOWN,
// starts at 129 (140): clear by a pixel at 4:3.  Vertically the lane is
// y = 365..388 with the tag above it and the caption below, 345..404, and
// the game's own subtitle starts at y = 348 and takes about 21 px a line --
// so while one is up the whole lane steps above it, to y = 285..345.  The
// zone and vehicle names, which would otherwise be there, are held back by
// the HUD for as long as a subtitle is.
void
LaneSlot(int player, float &cx, float &cy)
{
	cx = SCREEN_WIDTH*(0.5f + (player - 1.5f)*0.15f);
	cy = SCREEN_HEIGHT*0.84f;
	if(CHud::m_Message[0] != 0)
		cy -= SCREEN_SCALE_Y(64.0f);
}

// A few characters, centred on x, in the colour given.  The text is plain
// ASCII on purpose -- a number, P2, GO, or one short status line.  AsciiToUnicode
// does not look at the size of what it writes into, so the buffer is generous
// and callers must still keep their line under it.
void
PrintCentred(float x, float y, const char *ascii, const CRGBA &colour, float scaleX, float scaleY)
{
	wchar text[128];
	AsciiToUnicode(ascii, text);
	CFont::SetPropOn();
	CFont::SetBackgroundOff();
	CFont::SetScale(SCREEN_SCALE_X(scaleX), SCREEN_SCALE_Y(scaleY));
	CFont::SetJustifyOff();
	CFont::SetCentreOn();
	CFont::SetCentreSize(SCREEN_SCALE_X(560.0f));
	CFont::SetFontStyle(FONT_STANDARD);
	CFont::SetDropShadowPosition(1);
	CFont::SetDropColor(CRGBA(0, 0, 0, 255));
	CFont::SetColor(colour);
	CFont::PrintString(x, y, text);
	CFont::SetCentreOff();
}

// The label colour that reads on a fill: black on a light one, white on a dark
// one.  The player colours are all pastels, and white on them does not read.
CRGBA
InkFor(const CRGBA &fill)
{
	const int luma = (fill.r*299 + fill.g*587 + fill.b*114)/1000;
	return luma >= 128 ? CRGBA(0, 0, 0, 255) : CRGBA(255, 255, 255, 255);
}

// A player's name over their lane, in their colour.  The colour alone is a
// code nobody has been given the key to.
void
DrawLaneTag(int player, const char *text)
{
	float cx, cy;
	LaneSlot(player, cx, cy);
	PrintCentred(cx, cy - SCREEN_SCALE_Y(33.0f), text, kCoopColours[player], 0.55f, 0.85f);
}

// A player's bar in the lane, in their colour, filled to a fraction.  It is
// cut into one cell for each thing being counted -- a round to win, a point,
// a lap -- with a gap between them, so that a bar that is half full reads as
// one of two and not as half of something; and over it, the player's name.
char s_laneNoteText[NUMPLAYERS][32];
const char *s_laneNote[NUMPLAYERS];

void
DrawLaneBar(int player, float fill, int cells)
{
	float cx, cy;
	LaneSlot(player, cx, cy);
	const float hw = SCREEN_SCALE_X(30.0f);
	const float hh = SCREEN_SCALE_Y(10.0f);
	const float gap = 2.0f;
	CSprite2d::DrawRect(CRect(cx - hw - 2.0f, cy - hh - 2.0f, cx + hw + 2.0f, cy + hh + 2.0f), CRGBA(0, 0, 0, 255));
	fill = Clamp(fill, 0.0f, 1.0f)*(float)cells;
	for(int cell = 0; cell < cells; cell++){
		const float left = cx - hw + 2.0f*hw*(float)cell/(float)cells + (cell > 0 ? gap*0.5f : 0.0f);
		const float right = cx - hw + 2.0f*hw*(float)(cell + 1)/(float)cells - (cell < cells - 1 ? gap*0.5f : 0.0f);
		CSprite2d::DrawRect(CRect(left, cy - hh, right, cy + hh), CRGBA(70, 70, 70, 255));
		const float part = Clamp(fill - (float)cell, 0.0f, 1.0f);
		if(part > 0.0f)
			CSprite2d::DrawRect(CRect(left, cy - hh, left + (right - left)*part, cy + hh), kCoopColours[player]);
	}
	char name[32];
	if(s_laneNote[player] != nil)
		strncpy(name, s_laneNote[player], sizeof(name) - 1);
	else
		sprintf(name, "P%d", player + 1);
	name[sizeof(name) - 1] = '\0';
	DrawLaneTag(player, name);
}

// The mode's headline, near the top and out of the way of the help box and
// the money.
void
DrawStatus(const char *line, const CRGBA &colour)
{
	PrintCentred(SCREEN_WIDTH*0.5f, SCREEN_SCALE_Y(36.0f), line, colour, 0.7f, 1.0f);
}

// The seconds left to a bell, large, under the headline.  Nothing once it has
// rung.
void
DrawCountdown(uint32 now, uint32 bellAt)
{
	if(now >= bellAt)
		return;
	char digits[16];
	sprintf(digits, "%u", (unsigned)((bellAt - now + 999)/1000));
	PrintCentred(SCREEN_WIDTH*0.5f, SCREEN_SCALE_Y(70.0f), digits, CRGBA(255, 255, 255, 255), 1.6f, 2.2f);
}

// "GO" for the first second after the bell.
void
DrawGo(uint32 now, uint32 bellAt)
{
	if(now >= bellAt && now - bellAt < 1000)
		PrintCentred(SCREEN_WIDTH*0.5f, SCREEN_SCALE_Y(70.0f), "GO", CRGBA(120, 255, 130, 255), 1.6f, 2.2f);
}

// Who took it, in their colour, for as long as the mode lingers after the end.
void
DrawWinner(int winner)
{
	if(winner < 0 || winner >= NUMPLAYERS){
		// A draw is not an empty result.  The pot goes into the party's
		// wallet and the screen says so: it used to say NO WINNER, which
		// reads as a mode that went wrong rather than one that ended level.
		if(s_resultPot > 0){
			char line[32];
			sprintf(line, "DRAW   PARTY +$%d", s_resultPot);
			DrawStatus(line, CRGBA(255, 255, 255, 255));
		}else
			DrawStatus("NO WINNER", CRGBA(255, 255, 255, 255));
		return;
	}
	char line[48];
	// The count of modes won, which is the winner's alone: the money went into
	// the party's one wallet, so this is the part of winning that is theirs.
	const int wins = CCoopModes::TrophyCount(winner);
	if(s_resultPot > 0){
		if(wins > 1)
			sprintf(line, "P%d WINS   PARTY +$%d   %d WINS", winner + 1, s_resultPot, wins);
		else
			sprintf(line, "P%d WINS   PARTY +$%d", winner + 1, s_resultPot);
	}else{
		if(wins > 1)
			sprintf(line, "P%d WINS   %d WINS", winner + 1, wins);
		else
			sprintf(line, "P%d WINS", winner + 1);
	}
	DrawStatus(line, kCoopColours[winner]);
}

// The first-arming explainer: one line under the headline and the countdown,
// on a dim band so it reads over sky and sea alike, for as long as the mode it
// is for is still on.  Each is written from the rules in this file -- what
// scores, what drops a player out, what ends it -- and has to be short enough
// to read in kExplainMs.  It scales itself down to fit the screen if it must.
void
DrawExplainer(uint32 now)
{
	static const char *const kLines[EXPLAIN_COUNT] = {
		"CHASE THE RADAR BLIP. ONE DRIVES, ONE SHOOTS THE DRIVER. STOP IT OR WRECK IT. SIREN OFF TO QUIT",
		"EVERY BOAT FETCHES ITS OWN CRATE AND UNLOADS IT IN THE RING. 3 DROPS. SINK THE POLICE FOR CASH",
		"RAMMING ONLY, NO SHOOTING. LAST CAR IN THE RING WINS THE ROUND. FIRST TO 2",
		"EVERY RACER DRIVES THREE LAPS OF FOUR GATES. FIRST TO THREE LAPS WINS. NOT WHILE WANTED",
		"THE CHIP COMES UP BEFORE THE BEAT. PRESS THE BUTTON AS IT LANDS. MOST HITS WINS. NOT WHILE WANTED",
		"ONE PLAYER HOLD NOD. GRAB THE CASE, RUN IT TO THE GREEN MARKER. COPS STAY CLOSE TO BUST. AFTER A BUST THE SIDES SWAP. FIRST TO 3",
		"EACH IN A CAR; ONE HOLDS BRAKE. PUSH THE CADDY INTO A GOAL. 3 GOALS WINS. NOT WHILE WANTED",
		"ALL HOLD AIM ON FOOT. THE ONE NEAREST THE MIDDLE HOLDS THE HILL. TAKE IT AND KEEP IT TIL THE BELL. 90 SECONDS. DAMAGE ON"
	};

	if(s_explain.until == 0 || now >= s_explain.until)
		return;
	bool live;
	switch(s_explain.showing){
	case EXPLAIN_SHIFT: live = s_shift.active; break;
	case EXPLAIN_RUN: live = s_run.active; break;
	case EXPLAIN_DERBY: live = s_derby.active; break;
	case EXPLAIN_RC: live = s_rc.active; break;
	case EXPLAIN_DANCE: live = s_dance.active; break;
	case EXPLAIN_CNR: live = s_cnr.active; break;
	case EXPLAIN_PITCH: live = s_pitch.active; break;
	case EXPLAIN_KOTH: live = s_koth.active; break;
	default: live = false; break;
	}
	if(!live)
		return;

	wchar text[128];
	AsciiToUnicode(kLines[s_explain.showing], text);
	CFont::SetPropOn();
	CFont::SetBackgroundOff();
	CFont::SetJustifyOff();
	CFont::SetFontStyle(FONT_STANDARD);
	float scaleX = SCREEN_SCALE_X(0.4f);
	const float scaleY = SCREEN_SCALE_Y(0.82f);
	CFont::SetScale(scaleX, scaleY);
	float width = CFont::GetStringWidth(text, true);
	const float room = SCREEN_WIDTH - SCREEN_SCALE_X(40.0f);
	if(width > room){
		scaleX *= room/width;
		width = room;
		CFont::SetScale(scaleX, scaleY);
	}

	const float x = SCREEN_WIDTH*0.5f;
	// Below the countdown's digits (y = 65..106) and the wanted stars at the
	// top right (to y = 107).
	const float y = SCREEN_SCALE_Y(124.0f);
	const float pad = SCREEN_SCALE_X(8.0f);
	CSprite2d::DrawRect(CRect(x - width*0.5f - pad, y - 3.0f, x + width*0.5f + pad, y + 20.0f*scaleY + 3.0f), CRGBA(0, 0, 0, 150));
	CFont::SetCentreOn();
	CFont::SetCentreSize(room);
	CFont::SetDropShadowPosition(1);
	CFont::SetDropColor(CRGBA(0, 0, 0, 255));
	CFont::SetColor(CRGBA(255, 255, 255, 255));
	CFont::PrintString(x, y, text);
	CFont::SetCentreOff();
}

// The cop shift's marks: the streak and the seconds the open case has left,
// and for a moment after a case closes or the shift stands down, what it came
// to.  The result sits in the countdown's place, under the headline.
void
DrawShiftMarks(uint32 now)
{
	if(s_shift.active){
		char line[32];
		if(s_shift.streak > 0)
			sprintf(line, "COP SHIFT x%u", (unsigned)s_shift.streak);
		else
			sprintf(line, "COP SHIFT");
		bool late = false;
		if(s_shift.caseActive){
			const uint32 age = now - s_shift.caseStartAt;
			const uint32 left = age < kCaseTimeoutMs ? (kCaseTimeoutMs - age + 999)/1000 : 0;
			sprintf(line + strlen(line), "  %us", (unsigned)left);
			late = left <= 15;
			// How far off the suspect is.  The blip is on the radar, but a
			// blip is a mark and a distance is a direction: the driver has
			// to know which way to go, and the shooter has to know whether
			// the case is in range to be shot at.
			if(s_shift.suspectCar != nil){
				const float dist = (s_shift.suspectCar->GetPosition() - CrewCentre()).Magnitude2D();
				sprintf(line + strlen(line), "  %dm", (int)dist);
			}
		}
		DrawStatus(line, late ? CRGBA(255, 200, 90, 255) : CRGBA(255, 255, 255, 255));
	}

	if(s_shift.resultAt == 0 || now - s_shift.resultAt >= kShiftResultMs)
		return;
	char result[24];
	CRGBA colour(255, 255, 255, 255);
	switch(s_shift.resultKind){
	case SHIFT_RESULT_CAUGHT:
		sprintf(result, "CAUGHT  $%u", (unsigned)s_shift.resultPay);
		colour = CRGBA(120, 255, 130, 255);
		break;
	case SHIFT_RESULT_AWAY:
		sprintf(result, "GOT AWAY");
		colour = CRGBA(255, 200, 90, 255);
		break;
	case SHIFT_RESULT_SIREN:
		sprintf(result, "SIREN OFF");
		break;
	case SHIFT_RESULT_STOOD_DOWN:
		sprintf(result, "OFF DUTY");
		break;
	default:
		return;
	}
	PrintCentred(SCREEN_WIDTH*0.5f, SCREEN_SCALE_Y(70.0f), result, colour, 1.0f, 1.5f);
}

// A label for one objective: name and distance on a dark plate, either at the
// target itself or on the screen edge with an arrow pointing to it.  The
// target can be a hundred metres away and still be the thing the player has
// to reach; the radar blips alone do not say which mark is the current job.
void
DrawObjectiveLabel(float x, float y, const char *ascii, const CRGBA &colour, float scale)
{
	wchar text[64];
	AsciiToUnicode(ascii, text);
	const float scaleX = SCREEN_SCALE_X(0.42f*scale);
	const float scaleY = SCREEN_SCALE_Y(0.68f*scale);
	CFont::SetPropOn();
	CFont::SetBackgroundOff();
	CFont::SetScale(scaleX, scaleY);
	CFont::SetJustifyOff();
	CFont::SetCentreOn();
	CFont::SetCentreSize(SCREEN_SCALE_X(560.0f));
	CFont::SetFontStyle(FONT_STANDARD);
	const float width = CFont::GetStringWidth(text, true);
	const float height = 20.0f*scaleY;
	CSprite2d::DrawRect(CRect(x - width*0.5f - 4.0f, y - 2.0f,
		x + width*0.5f + 4.0f, y + height + 2.0f), CRGBA(0, 0, 0, 180));
	CFont::SetDropShadowPosition(1);
	CFont::SetDropColor(CRGBA(0, 0, 0, 255));
	CFont::SetColor(colour);
	CFont::PrintString(x, y, text);
	CFont::SetCentreOff();
}

const char *const kLobbyTitles[MENU_KOTH + 1] = {
	"COP SHIFT", "SMUGGLING RUN", "BLOODRING", "RC RACE",
	"DANCE-OFF", "COPS & ROBBERS", "CADDY FOOTBALL", "KING OF THE HILL"
};
const char *const kLobbyObjectives[MENU_KOTH + 1] = {
	"CHASE THE SUSPECT. DRIVER AND SHOOTER.",
	"RACE FOR THE CRATE. THREE DROPS.",
	"LAST CAR RUNNING. FIRST TO TWO ROUNDS.",
	"THREE LAPS OF FOUR GATES. FIRST TO FINISH.",
	"PRESS THE CHIP ON THE BEAT. MOST HITS WINS.",
	"GRAB THE CASE. REACH THE GETAWAY.",
	"PUSH THE CADDY INTO A GOAL.",
	"HOLD THE MIDDLE. WHOEVER HOLDS IT AT THE BELL WINS."
};

void
DrawLobby(uint32 now)
{
	CSprite2d::DrawRect(CRect(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT),
		CRGBA(0, 0, 0, 120));
	const float cx = SCREEN_WIDTH*0.5f;
	PrintCentred(cx, SCREEN_SCALE_Y(76.0f), "MINIGAME READY",
		CRGBA(255, 255, 255, 255), 0.7f, 1.0f);
	PrintCentred(cx, SCREEN_SCALE_Y(100.0f), kLobbyTitles[s_lobby.mode],
		CRGBA(255, 255, 255, 255), 1.0f, 1.5f);
	PrintCentred(cx, SCREEN_SCALE_Y(128.0f), kLobbyObjectives[s_lobby.mode],
		CRGBA(220, 220, 220, 255), 0.55f, 0.8f);
	// Where the party is going.  A menu start has a venue worked out before
	// the card; a world gesture starts where they are standing.
	const char *venue = s_lobby.fromMenu ? s_menuVenue.name : "WHERE YOU STAND";
	PrintCentred(cx, SCREEN_SCALE_Y(148.0f), venue,
		CRGBA(170, 200, 220, 255), 0.45f, 0.7f);
	// The session's scoreboard.  The money a mode pays goes into the party's
	// one wallet, so this count -- how many each of them has won -- is the one
	// number that is theirs alone, and it is the thing a party keeps count of.
	{
		char tally[64];
		int written = 0;
		tally[0] = '\0';
		for(int i = 0; i < NUMPLAYERS; i++){
			const int wins = CCoopModes::TrophyCount(i);
			if(wins == 0)
				continue;
			char part[16];
			sprintf(part, "%sP%d %d", written > 0 ? "   " : "WINS  ", i + 1, wins);
			strcat(tally, part);
			written++;
		}
		if(written > 0)
			PrintCentred(cx, SCREEN_SCALE_Y(162.0f), tally,
				CRGBA(200, 200, 200, 255), 0.45f, 0.7f);
	}

	int present = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		char line[32];
		sprintf(line, "P%d  %s", i + 1, s_lobby.ready[i] ? "READY" : "PRESS A");
		PrintCentred(cx, SCREEN_SCALE_Y(176.0f + 20.0f*present), line,
			s_lobby.ready[i] ? kCoopColours[i] : CRGBA(255, 255, 255, 255),
			0.55f, 0.8f);
		present++;
	}

	if(s_lobby.startAt != 0){
		char count[48];
		const uint32 left = s_lobby.startAt > now ? (s_lobby.startAt - now + 999)/1000 : 0;
		sprintf(count, "STARTING IN %u", left);
		PrintCentred(cx, SCREEN_SCALE_Y(276.0f), count,
			CRGBA(255, 220, 90, 255), 0.9f, 1.3f);
	}else if(s_lobby.fromMenu)
		// The row was the press: a menu start readies the party itself and
		// leaves only the way out.
		PrintCentred(cx, SCREEN_SCALE_Y(276.0f), "B: CANCEL",
			CRGBA(200, 200, 200, 255), 0.65f, 0.9f);
	else
		PrintCentred(cx, SCREEN_SCALE_Y(276.0f), "A: READY    B: CANCEL",
			CRGBA(200, 200, 200, 255), 0.65f, 0.9f);
}

void
DrawObjectiveTag(const CVector &target, int fromPlayer, const char *name,
	const CRGBA &colour, float scale, bool showDistance = false)
{
	CPlayerPed *from = CCoop::GetPlayerPed(fromPlayer);
	if(from == nil)
		return;
	const CVector playerPos = PlayerCoors(fromPlayer);
	const float distance = (target - playerPos).Magnitude2D();
	char label[64];
	if(!showDistance)
		sprintf(label, "%s", name);
	else if(distance < 2.0f)
		sprintf(label, "%s HERE", name);
	else
		sprintf(label, "%s %dm", name, (int)distance);

	const float left = SCREEN_SCALE_X(30.0f);
	const float right = SCREEN_WIDTH - SCREEN_SCALE_X(30.0f);
	const float top = SCREEN_SCALE_Y(92.0f);
	const float bottom = SCREEN_HEIGHT - SCREEN_SCALE_Y(90.0f);

	CVector screen;
	float sw = 0.0f, sh = 0.0f;
	const bool projected = CSprite::CalcScreenCoors(target, &screen, &sw, &sh, false);
	const bool onScreen = projected && screen.x >= left && screen.x <= right &&
		screen.y >= top && screen.y <= bottom;

	float x, y;
	if(onScreen){
		x = screen.x;
		y = screen.y - SCREEN_SCALE_Y(20.0f);
		if(y < top)
			y = screen.y + SCREEN_SCALE_Y(10.0f);
	}else{
		// Off screen or behind the camera.  The horizontal bearing relative to
		// the camera's facing is enough to point at it; the arrow sits on a
		// ring inside the screen edge and the label follows it.
		CVector to = target - TheCamera.GetPosition();
		to.z = 0.0f;
		CVector facing = TheCamera.GetForward();
		facing.z = 0.0f;
		float bearing = 0.0f;
		if(to.MagnitudeSqr() > 0.01f && facing.MagnitudeSqr() > 0.01f){
			bearing = Atan2(to.x, to.y) - Atan2(facing.x, facing.y);
			while(bearing >= PI) bearing -= 2.0f*PI;
			while(bearing < -PI) bearing += 2.0f*PI;
		}
		const float dx = Sin(bearing);
		const float dy = -Cos(bearing);
		const float cx = SCREEN_WIDTH*0.5f;
		const float cy = SCREEN_HEIGHT*0.5f;
		x = Clamp(cx + dx*SCREEN_WIDTH*0.38f, left, right);
		y = Clamp(cy + dy*SCREEN_HEIGHT*0.27f, top, bottom);

		const float px = -dy;
		const float py = dx;
		const float length = SCREEN_SCALE_X(11.0f);
		const float halfWidth = SCREEN_SCALE_Y(7.0f);
		const float tipX = x + dx*length;
		const float tipY = y + dy*length;
		const float baseX = x - dx*length*0.35f;
		const float baseY = y - dy*length*0.35f;
		CSprite2d::DrawAnyRect(tipX, tipY,
			baseX + px*halfWidth, baseY + py*halfWidth,
			baseX - dx*length*0.25f, baseY - dy*length*0.25f,
			baseX - px*halfWidth, baseY - py*halfWidth,
			colour, colour, colour, colour);
		// The arrow's point is the direction; the text goes above the ring.
		y = y < top + SCREEN_SCALE_Y(28.0f) ? y + SCREEN_SCALE_Y(22.0f) : y - SCREEN_SCALE_Y(14.0f);
	}

	DrawObjectiveLabel(x, y, label, colour, scale);
}

bool
ObjectiveForPlayer(int player, CVector &target)
{
	if(s_shift.active && s_shift.caseActive){
		if(s_shift.suspectCar != nil)
			target = s_shift.suspectCar->GetPosition();
		else if(s_shift.suspectPed != nil)
			target = s_shift.suspectPed->GetPosition();
		else
			return false;
		return true;
	}
	if(s_run.active){
		// Your crate until it is aboard, the ring after.  A player with no crate
		// this leg is with the others at the ring.
		const bool fetching = s_run.hasCrate[player] && !s_run.loaded[player] &&
			!s_run.delivered[player];
		target = fetching ? s_run.cargoPos[player] : s_run.drop;
		return true;
	}
	if(s_derby.active && !s_derby.finished){
		target = s_derby.centre;
		return true;
	}
	if(s_pitch.active && !s_pitch.finished){
		target = s_pitch.ball != nil ? s_pitch.ball->GetPosition() : s_pitch.centre;
		return true;
	}
	if(s_koth.active && !s_koth.finished){
		target = s_koth.centre;
		return true;
	}
	if(s_dance.active && !s_dance.finished){
		target = s_dance.centre;
		return true;
	}
	if(s_cnr.active && !s_cnr.finished){
		target = s_cnr.carried ? s_cnr.getaway : s_cnr.casePos;
		return true;
	}
	if(s_rc.active && !s_rc.finished && s_rc.nextGate[player] >= 0){
		target = s_rc.gate[s_rc.nextGate[player]];
		return true;
	}
	return false;
}

// Per-player distance to the same objective.  The tag on the target says what
// it is; this says how far it is from each player's own body, which the old
// single P1-relative number never did.
void
DrawObjectiveDistances(void)
{
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil || ped->DyingOrDead())
			continue;
		CVector target;
		if(!ObjectiveForPlayer(i, target))
			continue;
		const float distance = (target - PlayerCoors(i)).Magnitude2D();
		char line[16];
		if(distance < 2.0f)
			strcpy(line, "HERE");
		else
			sprintf(line, "%dm", (int)distance);
		float cx, cy;
		LaneSlot(i, cx, cy);
		PrintCentred(cx, cy - SCREEN_SCALE_Y(48.0f), line,
			kCoopColours[i], 0.38f, 0.58f);
	}
}

// All the mode objectives on screen at once.  A tag is deliberately small:
// the status line and bars already own the top and bottom, and this is the
// missing "which way, and which mark is mine" line.
void
DrawPlayerRole(int player, const char *role)
{
	float cx, cy;
	LaneSlot(player, cx, cy);
	PrintCentred(cx, cy - SCREEN_SCALE_Y(64.0f), role,
		kCoopColours[player], 0.38f, 0.58f);
}

void
DrawObjectiveMarks(void)
{
	DrawObjectiveDistances();
	if(s_shift.active){
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped == nil)
				continue;
			const char *role = "ON FOOT";
			if(ped->bInVehicle && ped->m_pMyVehicle != nil){
				role = ped->m_pMyVehicle->pDriver == ped ? "DRIVER" : "GUNNER";
			}
			DrawPlayerRole(i, role);
		}
	}
	if(s_run.active){
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped == nil)
				continue;
			// What each player is doing about their own crate.  A player with
			// no crate this leg is still afloat and covering the others, or
			// in the water until the next leg gives them a boat.
			const char *role;
			if(s_run.hasCrate[i] && s_run.delivered[i])
				role = "DELIVERED";
			else if(s_run.hasCrate[i] && s_run.loaded[i])
				role = "TO THE DROP";
			else if(s_run.hasCrate[i])
				role = "FETCH CARGO";
			else if(BoatOfPlayer(i) != nil)
				role = "COVER";
			else
				role = "NO BOAT";
			DrawPlayerRole(i, role);
		}
	}
	if(s_shift.active && s_shift.caseActive){
		if(s_shift.suspectCar != nil)
			DrawObjectiveTag(s_shift.suspectCar->GetPosition(), 0, "SUSPECT",
				CRGBA(255, 90, 80, 255), 1.0f);
		else if(s_shift.suspectPed != nil)
			DrawObjectiveTag(s_shift.suspectPed->GetPosition(), 0, "SUSPECT",
				CRGBA(255, 90, 80, 255), 1.0f);
	}

	if(s_run.active){
		DrawObjectiveTag(s_run.drop, 0, "DROP", CRGBA(255, 190, 90, 255), 1.0f);
		for(int i = 0; i < NUMPLAYERS; i++){
			if(!s_run.hasCrate[i] || s_run.loaded[i] || s_run.delivered[i])
				continue;
			char name[16];
			sprintf(name, "P%d CARGO", i + 1);
			DrawObjectiveTag(s_run.cargoPos[i], 0, name, kCoopColours[i], 0.8f);
		}
	}

	if(s_derby.active && !s_derby.finished)
		DrawObjectiveTag(s_derby.centre, 0, "RING", CRGBA(255, 220, 90, 255), 1.0f);

	if(s_pitch.active && !s_pitch.finished)
		DrawObjectiveTag(s_pitch.ball != nil ? s_pitch.ball->GetPosition() : s_pitch.centre,
			0, "CADDY", CRGBA(255, 230, 120, 255), 1.0f);

	if(s_koth.active && !s_koth.finished)
		DrawObjectiveTag(s_koth.centre, 0, "HILL", CRGBA(255, 215, 80, 255), 1.0f);

	if(s_dance.active && !s_dance.finished)
		DrawObjectiveTag(s_dance.centre, 0, "STAGE", CRGBA(245, 110, 210, 255), 0.9f);

	if(s_cnr.active && !s_cnr.finished){
		if(s_cnr.carried)
			DrawObjectiveTag(s_cnr.getaway, 0, "GETAWAY", CRGBA(120, 255, 130, 255), 1.0f);
		else{
			DrawObjectiveTag(s_cnr.casePos, 0, "CASE", CRGBA(255, 130, 70, 255), 1.0f);
			DrawObjectiveTag(s_cnr.getaway, 0, "GETAWAY", CRGBA(120, 255, 130, 255), 0.9f);
		}
	}

	if(s_rc.active && !s_rc.finished && !s_rc.grid && !s_rc.counting){
		for(int i = 0; i < NUMPLAYERS; i++){
			if(s_rc.nextGate[i] < 0)
				continue;
			char name[24];
			sprintf(name, "P%d GATE", i + 1);
			DrawObjectiveTag(s_rc.gate[s_rc.nextGate[i]], i, name, kCoopColours[i], 0.8f, true);
		}
	}

	// No mode is on: say what the party can do from where it is standing.  The
	// starts are gestures, not fixed pads, so without this a spot that happens
	// to meet a gesture's conditions looks like an invisible trigger.
	if(!ModeActive() && CoopMinigames && CCoop::PairActive() &&
	   !FrontEndMenuManager.GetIsMenuActive()){
		int present = 0, onFoot = 0, inCars = 0, inBoats = 0;
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped == nil)
				continue;
			if(ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)
				continue;
			present++;
			if(!ped->bInVehicle){
				onFoot++;
				continue;
			}
			if(ped->m_pMyVehicle != nil && ped->m_pMyVehicle->IsBoat())
				inBoats++;
			else
				inCars++;
		}
		const char *hint = nil;
		if(present >= 2 && onFoot == present)
			hint = "TRY:  JUMP RC   DUCK DANCE   HOLD NOD COPS   AIM KING";
		else if(present >= 2 && inCars == present)
			hint = FindCrewedLawCar(true) != nil ?
				"TRY:  SIREN COP   HORN DERBY   HOLD BRAKE CADDY" :
				"TRY:  HORN DERBY   HOLD BRAKE CADDY";
		else if(present >= 2 && inBoats == present)
			hint = "TRY:  HORN SMUGGLING RUN";
		if(hint != nil){
			DrawObjectiveLabel(SCREEN_WIDTH*0.5f,
				SCREEN_HEIGHT - SCREEN_SCALE_Y(54.0f), hint,
				CRGBA(255, 255, 255, 255), 0.75f);
		}
	}
	if(ModeActive())
		PrintCentred(SCREEN_WIDTH*0.5f, SCREEN_HEIGHT - SCREEN_SCALE_Y(18.0f),
			"HOLD SELECT OR L+R: END MODE", CRGBA(190, 190, 190, 255), 0.35f, 0.55f);
}

// The nearest live police boat to the thing being chased, for the run's
// warning line.  A wreck is no longer a threat; neither is a boat whose cop has
// been thrown out.
float
NearestPursuerDistance(const CVector &from)
{
	float best = -1.0f;
	for(int i = 0; i < 2; i++){
		CVehicle *predator = s_run.pursuer[i];
		if(predator == nil || predator->pDriver == nil ||
		   predator->GetStatus() == STATUS_WRECKED)
			continue;
		const float dist = (predator->GetPosition() - from).Magnitude2D();
		if(best < 0.0f || dist < best)
			best = dist;
	}
	return best;
}

// Everything a mode shows on screen that is not a chip: the headline, the
// countdown and the bars.  A mode that has ended keeps its marks for the
// moment it lingers, so the result is on screen and not just in the log.
void
DrawModeMarks(uint32 now)
{
	char line[64];
	const CRGBA white(255, 255, 255, 255);

	for(int i = 0; i < NUMPLAYERS; i++)
		s_laneNote[i] = nil;
	if(s_cnr.active && !s_cnr.finished && s_cnr.carried &&
	   s_cnr.carrier >= 0 && s_cnr.carrier < NUMPLAYERS){
		for(int i = 0; i < NUMPLAYERS; i++){
			if(CCoop::GetPlayerPed(i) == nil)
				continue;
			const bool robber = i == s_cnr.carrier;
			sprintf(s_laneNoteText[i], "P%d %s", i + 1, robber ? "ROBBER" : "COP");
			s_laneNote[i] = s_laneNoteText[i];
		}
	}
	if(s_derby.active && !s_derby.finished && !s_derby.counting && s_derby.round > 0){
		for(int i = 0; i < NUMPLAYERS; i++){
			if(CCoop::GetPlayerPed(i) == nil || s_derby.running[i])
				continue;
			sprintf(s_laneNoteText[i], "P%d OUT", i + 1);
			s_laneNote[i] = s_laneNoteText[i];
		}
	}
	if(s_pitch.active && !s_pitch.finished && s_pitch.players != 3){
		for(int i = 0; i < NUMPLAYERS; i++){
			if(!s_pitch.inMatch[i] || s_pitch.team[i] < 0)
				continue;
			sprintf(s_laneNoteText[i], "P%d T%d", i + 1, s_pitch.team[i] + 1);
			s_laneNote[i] = s_laneNoteText[i];
		}
	}

	// The cop shift: the streak, the case's clock, and what the last case came to.
	DrawShiftMarks(now);

	// The smuggling run: which drop, how many of the crates have been loaded and
	// how many unloaded, and when a boat is unloading.
	if(s_run.active){
		const int crates = CountFlags(s_run.hasCrate);
		int aboard = 0;
		for(int i = 0; i < NUMPLAYERS; i++)
			if(s_run.hasCrate[i] && (s_run.loaded[i] || s_run.delivered[i]))
				aboard++;
		const int unloaded = CountFlags(s_run.delivered);
		sprintf(line, "%s %d/%d  LOADED %d/%d  UNLOADED %d/%d",
			AnyUnloading() ? "UNLOADING" : "DROP", s_run.leg + 1, kDrops,
			aboard, crates, unloaded, crates);
		// A police boat going down is the crew's job done, and the screen
		// should say so: the money goes into a wallet nobody is watching.
		if(s_run.policeDownAt != 0 && now - s_run.policeDownAt < 3000)
			sprintf(line + strlen(line), "  POLICE DOWN");
		DrawStatus(line, AnyUnloading() ? CRGBA(255, 200, 90, 255) : white);

		// Where each boat stands: the distance to its crate before it has one,
		// to the ring after, and DONE once it has unloaded.  A player with no
		// crate this leg is not in it.
		char sub[96];
		sub[0] = '\0';
		for(int i = 0; i < NUMPLAYERS; i++){
			if(!s_run.hasCrate[i])
				continue;
			char part[24];
			if(s_run.delivered[i]){
				sprintf(part, "P%d DONE  ", i + 1);
			}else{
				CVehicle *crewBoat = BoatOfPlayer(i);
				if(crewBoat == nil)
					continue;
				const CVector &to = s_run.loaded[i] ? s_run.drop : s_run.cargoPos[i];
				sprintf(part, "P%d %s %dm  ", i + 1, s_run.loaded[i] ? "DROP" : "CARGO",
					(int)(crewBoat->GetPosition() - to).Magnitude2D());
			}
			strcat(sub, part);
		}
		// The chase is only a cover job if the crew can see it coming.
		bool away = false;
		CVehicle *chased = s_run.boat != nil ? ChaseTarget(s_run.boat->GetPosition()) : nil;
		if(chased != nil){
			const float policeDist = NearestPursuerDistance(chased->GetPosition());
			if(policeDist >= 0.0f && policeDist <= kPursuerWarnRange){
				char part[24];
				sprintf(part, "POLICE %dm", (int)policeDist);
				strcat(sub, part);
				away = policeDist <= kPursuerFireRange;
			}
		}
		if(sub[0] != '\0')
			PrintCentred(SCREEN_WIDTH*0.5f, SCREEN_SCALE_Y(58.0f), sub,
				away ? CRGBA(255, 200, 90, 255) : white, 0.45f, 0.7f);
	}

	// A run that just ended leaves its result on screen for a moment; the HUD
	// proper has no other place to say whether the third drop was delivered.
	if(!s_run.active && s_run.resultAt != 0 &&
	   now - s_run.resultAt < kRunResultMs){
		if(s_run.resultKind == 1)
			DrawStatus("SMUGGLING RUN COMPLETE", CRGBA(120, 255, 130, 255));
		else
			DrawStatus("SMUGGLING RUN OVER", CRGBA(255, 200, 90, 255));
	}

	// The derby: the round and the bell, then how many cars are still running;
	// a bar per player, a cell for each round they have won.
	if(s_derby.active){
		if(s_derby.finished){
			DrawWinner(s_derby.matchWinner);
		}else if(s_derby.counting){
			// The fire button is off for everyone for the whole match.  The
			// explainer says so once; this says so every time.
			sprintf(line, "ROUND %d  RAMMING ONLY", s_derby.round + 1);
			DrawStatus(line, white);
			// The wait between rounds is ten seconds, and only the last three
			// of them are a countdown: the rest of the time the screen says
			// what is happening and the room talks.  The voice counts down
			// over the same three seconds.
			if(s_derby.round == 0 || s_derby.countdownAt - now <= 3000)
				DrawCountdown(now, s_derby.countdownAt);
		}else{
			int left = 0;
			for(int i = 0; i < NUMPLAYERS; i++)
				if(s_derby.running[i])
					left++;
			sprintf(line, "ROUND %d  %d LEFT", s_derby.round, left);
			DrawStatus(line, white);
			DrawGo(now, s_derby.roundStartAt);
		}
		for(int i = 0; i < NUMPLAYERS; i++)
			if(CCoop::GetPlayerPed(i) != nil)
				DrawLaneBar(i, (float)s_derby.roundWins[i]/(float)kDerbyWinsNeeded, kDerbyWinsNeeded);
	}

	// Caddy football: the score, the lights, and the last goal.  The bar is a
	// cell a goal: in the three-goal game it is the player's own, in the team
	// games both members of a team carry the team's.
	if(s_pitch.active){
		if(s_pitch.finished){
			if(s_pitch.players == 3 || s_pitch.winnerTeam < 0){
				DrawWinner(s_pitch.winner);
			}else{
				sprintf(line, "TEAM %d WINS", s_pitch.winnerTeam + 1);
				DrawStatus(line, s_pitch.winner >= 0 ? kCoopColours[s_pitch.winner] : white);
			}
		}else if(s_pitch.counting){
			DrawStatus("CADDY FOOTBALL", white);
			DrawCountdown(now, s_pitch.countdownAt);
		}else{
			if(s_pitch.players == 3){
				line[0] = '\0';
				for(int i = 0; i < NUMPLAYERS; i++){
					if(CCoop::GetPlayerPed(i) == nil || !s_pitch.inMatch[i])
						continue;
					char part[16];
					sprintf(part, "P%d %d  ", i + 1, s_pitch.score[i]);
					strcat(line, part);
				}
			}else
				sprintf(line, "TEAM 1 %d  TEAM 2 %d", s_pitch.teamScore[0], s_pitch.teamScore[1]);
			DrawStatus(line, white);

			if(s_pitch.lastGoalAt != 0 && now - s_pitch.lastGoalAt < kPitchGoalNoteMs){
				if(s_pitch.lastGoalBy >= 0){
					if(s_pitch.players == 3){
						if(s_pitch.lastGoalOwn)
							sprintf(line, "OWN GOAL P%d", s_pitch.lastGoalBy + 1);
						else
							sprintf(line, "GOAL P%d", s_pitch.lastGoalBy + 1);
					}else{
						// Team mode: name the team that got the point and the
						// score, not just who touched it last.  An own goal
						// scores for the other team, as the scores beside it
						// already show.
						const int team = s_pitch.lastGoalOwn ?
							1 - s_pitch.team[s_pitch.lastGoalBy] : s_pitch.team[s_pitch.lastGoalBy];
						sprintf(line, "%s P%d  T%d %d-%d",
						        s_pitch.lastGoalOwn ? "OWN GOAL" : "GOAL",
						        s_pitch.lastGoalBy + 1, team + 1,
						        s_pitch.teamScore[0], s_pitch.teamScore[1]);
					}
					PrintCentred(SCREEN_WIDTH*0.5f, SCREEN_SCALE_Y(70.0f), line,
						s_pitch.lastGoalOwn ? CRGBA(255, 200, 90, 255) : kCoopColours[s_pitch.lastGoalBy],
						1.0f, 1.5f);
				}else
					PrintCentred(SCREEN_WIDTH*0.5f, SCREEN_SCALE_Y(70.0f), "GOAL", white, 1.0f, 1.5f);
			}
		}
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped == nil || !s_pitch.inMatch[i])
				continue;
			const int score = s_pitch.players == 3 ? s_pitch.score[i] : s_pitch.teamScore[s_pitch.team[i]];
			DrawLaneBar(i, (float)score/(float)kPitchGoalsToWin, kPitchGoalsToWin);
			// The pitch is driven.  A passenger in somebody else's car is not
			// in their own car and cannot score; say why their lane stays put.
			CVehicle *car = nil;
			if(!s_pitch.finished && !s_pitch.counting && !PlayerInPitchCar(i, &car)){
				float cx, cy;
				LaneSlot(i, cx, cy);
				PrintCentred(cx, cy + SCREEN_SCALE_Y(16.0f), "GET CAR", white, 0.45f, 0.7f);
			}
		}
	}

	// King of the Hill: the round clock and who is on the hill, then a bar per
	// player for the time they have held it alone.
	if(s_koth.active){
		if(s_koth.finished){
			char koth[48];
			if(s_koth.winner >= 0){
				snprintf(koth, sizeof(koth), "KING OF THE HILL  P%d WINS  +$%d  %us", s_koth.winner + 1, s_resultPot, s_koth.scoreMs[s_koth.winner]/1000);
				DrawStatus(koth, kCoopColours[s_koth.winner]);
			}else
				DrawStatus("KING OF THE HILL  DRAW", white);
		}else if(s_koth.counting){
			DrawStatus("KING OF THE HILL", white);
			DrawCountdown(now, s_koth.countdownAt);
		}else{
			char koth[48];
			const uint32 left = s_koth.endAt > now ? (s_koth.endAt - now + 999)/1000 : 0;
			if(s_koth.downSince[0] != 0 && now - s_koth.downSince[0] < kKothReviveMs){
				const uint32 wait = (kKothReviveMs - (now - s_koth.downSince[0]) + 999)/1000;
				snprintf(koth, sizeof(koth), "KING OF THE HILL  %us  P1 DOWN %us", left, wait);
				DrawStatus(koth, CRGBA(255, 200, 90, 255));
			}else if(s_koth.contested)
				snprintf(koth, sizeof(koth), "KING OF THE HILL  %us  CONTESTED", left);
			else if(s_koth.holder >= 0)
				snprintf(koth, sizeof(koth), "KING OF THE HILL  %us  P%d HOLDS", left, s_koth.holder + 1);
			else
				snprintf(koth, sizeof(koth), "KING OF THE HILL  %us  GET IN RING", left);
			if(s_koth.downSince[0] == 0 || now - s_koth.downSince[0] >= kKothReviveMs)
				DrawStatus(koth, s_koth.holder >= 0 ? kCoopColours[s_koth.holder] :
				           s_koth.contested ? CRGBA(255, 120, 120, 255) : white);
		}
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped == nil)
				continue;
			DrawLaneBar(i, (float)s_koth.scoreMs[i]/(float)kKothRoundMs, kKothBarCells);
			float cx, cy;
			LaneSlot(i, cx, cy);
			char secs[16];
			// A player in a car is out of the hill by rule.  Say so on their
			// lane instead of leaving a zero that looks like a scoring bug.
			if(ped->bInVehicle)
				sprintf(secs, "IN CAR");
			else
				sprintf(secs, "%us", s_koth.scoreMs[i]/1000);
			PrintCentred(cx, cy + SCREEN_SCALE_Y(16.0f), secs, white, 0.45f, 0.7f);
		}
	}

	// The race: the lights, then a bar per racer for how far round they are,
	// a cell to a lap, and which lap they are on.
	if(s_rc.active){
		if(s_rc.finished)
			DrawWinner(s_rc.winner);
		else if(s_rc.grid)
			DrawStatus("RC RACE  GET READY", white);
		else if(s_rc.counting){
			DrawStatus("RC RACE", white);
			DrawCountdown(now, s_rc.countdownAt);
		}else
			DrawGo(now, s_rc.countdownAt);
		for(int i = 0; i < NUMPLAYERS; i++){
			if(s_rc.nextGate[i] < 0)
				continue;
			DrawLaneBar(i, (float)(s_rc.lap[i]*kRcGates + s_rc.nextGate[i])/(float)(kRcLaps*kRcGates), kRcLaps);
			float cx, cy;
			LaneSlot(i, cx, cy);
			sprintf(line, "LAP %d/%d", Min(s_rc.lap[i] + 1, kRcLaps), kRcLaps);
			PrintCentred(cx, cy + SCREEN_SCALE_Y(16.0f), line, white, 0.45f, 0.7f);
		}
	}

	// The dance-off: the time left, then each dancer's name and hits above their
	// slot; the chips themselves are drawn by DrawHud.
	if(s_dance.active){
		if(s_dance.finished){
			DrawWinner(s_dance.winner);
		}else{
			const uint32 elapsed = now - s_dance.startAt;
			sprintf(line, "DANCE-OFF %u", (unsigned)(elapsed < kDanceRoundMs ? (kDanceRoundMs - elapsed + 999)/1000 : 0));
			DrawStatus(line, white);
		}
		for(int i = 0; i < NUMPLAYERS; i++){
			if(CCoop::GetPlayerPed(i) == nil)
				continue;
			sprintf(line, "P%d  %d", i + 1, s_dance.score[i]);
			DrawLaneTag(i, line);
		}
	}

	// Cops & robbers: who has the case, and each score as a bar of three cells,
	// three to win.  A bust is the headline for a moment: who busted whom.
	if(s_cnr.active){
		if(s_cnr.finished){
			DrawWinner(s_cnr.winner);
		}else if(s_cnr.noteAt != 0 && now - s_cnr.noteAt < kCnRNoteMs){
			sprintf(line, "P%d BUSTED P%d", s_cnr.noteBuster + 1, s_cnr.noteBusted + 1);
			DrawStatus(line, kCoopColours[s_cnr.noteBuster]);
		}else if(s_cnr.carried && s_cnr.carrier >= 0){
			sprintf(line, "P%d HAS THE CASE%s", s_cnr.carrier + 1, now < s_cnr.graceUntil ? "  SAFE" : "");
			DrawStatus(line, kCoopColours[s_cnr.carrier]);
		}else if(now < s_cnr.lockUntil){
			// The case is lying dead and nobody may have it.  Telling a
			// player to grab it when they cannot is the sort of small lie
			// that makes a mode feel broken.
			DrawStatus("THE CASE IS DEAD", white);
		}else{
			DrawStatus("GRAB THE CASE", white);
		}
		for(int i = 0; i < NUMPLAYERS; i++)
			if(CCoop::GetPlayerPed(i) != nil)
				DrawLaneBar(i, (float)s_cnr.score[i]/(float)kCnRWinScore, kCnRWinScore);
	}

	// The way to the job, and a mark on the job itself.  Drawn after the bars
	// and headline so a target in the middle of the screen cannot cover them.
	DrawObjectiveMarks();

	// And, the first time the mode armed this session, how it is played.
	DrawExplainer(now);
}

// --- the menu's starts -------------------------------------------------------

int
MenuRequiredModel(int mode)
{
	switch(mode){
	case MENU_SHIFT: return MI_POLICE;
	case MENU_RUN: return MI_SQUALO;
	case MENU_RC: return MI_RCBANDIT;
	case MENU_PITCH: return MI_CADDY;
	default: return -1;
	}
}

CVehicle *
MenuSpawnPolice(const CVector &at, float heading)
{
	if(!CStreaming::HasModelLoaded(MI_POLICE))
		return nil;
	CAutomobile *car = new CAutomobile(MI_POLICE, MISSION_VEHICLE);
	if(car == nil)
		return nil;

	CVector pos = MenuGround(at, 0.0f);
	// REVC-46: drop the cruiser onto the ground instead of pressing it into it:
	// seated exactly on the collision surface, its suspension launched it
	// 500 m into the sky on the first physics frames.
	pos.z += car->GetDistanceFromCentreOfMassToBaseOfModel() + 0.75f;
	car->SetPosition(pos);
	car->SetOrientation(0.0f, 0.0f, heading);
	CTheScripts::ClearSpaceForMissionEntity(pos, car);
	car->GetMatrix().UpdateRW();
	car->UpdateRwFrame();
	car->SetStatus(STATUS_ABANDONED);
	car->bIsLocked = false;
	car->AutoPilot.m_nCarMission = MISSION_NONE;
	car->AutoPilot.m_nTempAction = TEMPACT_NONE;
	car->bEngineOn = true;
	car->m_nZoneLevel = CTheZones::GetLevelFromPosition(&pos);
	if(!car->bIsLawEnforcer)
		car->ChangeLawEnforcerState(true);
	car->m_bSirenOrAlarm = true;
	CWorld::Add(car);
	if(!MenuStoreLoaner(car)){
		// The spawn failed.  The car is not the mode's to keep and not the
		// world's either: CleanUpThisVehicle handed it to the traffic
		// system, which left a police cruiser with the siren on standing
		// in the street.
		CWorld::Remove(car);
		CWorld::RemoveReferencesToDeletedObject(car);
		delete car;
		return nil;
	}
	return car;
}

CVehicle *
MenuSpawnBoat(const CVector &at, float heading)
{
	if(!CStreaming::HasModelLoaded(MI_SQUALO))
		return nil;
	CBoat *boat = new CBoat(MI_SQUALO, MISSION_VEHICLE);
	if(boat == nil)
		return nil;

	CVector pos = at;
	pos.z += boat->GetDistanceFromCentreOfMassToBaseOfModel();
	boat->SetPosition(pos);
	boat->SetOrientation(0.0f, 0.0f, heading);
	boat->GetMatrix().UpdateRW();
	boat->UpdateRwFrame();
	boat->SetStatus(STATUS_ABANDONED);
	boat->bIsLocked = true;
	boat->AutoPilot.m_nCarMission = MISSION_NONE;
	boat->AutoPilot.m_nTempAction = TEMPACT_NONE;
	boat->bEngineOn = true;
	boat->m_nZoneLevel = CTheZones::GetLevelFromPosition(&pos);
	CWorld::Add(boat);
	if(!MenuStoreLoaner(boat)){
		// The spawn failed: the boat goes away with the failure, rather
		// than being handed to the traffic system to sit in the bay for
		// the rest of the game.
		CWorld::Remove(boat);
		CWorld::RemoveReferencesToDeletedObject(boat);
		delete boat;
		return nil;
	}
	return boat;
}

bool
StartMenuShift(uint32 now)
{
	if(PartyWanted())
		return false;

	CVector spot;
	if(!FindCarNodeNear(kShiftMenuBase, 300.0f, spot))
		spot = kShiftMenuBase;
	MenuLoadScene(spot);
	if(!MenuEnsureModel(MI_POLICE))
		return false;
	spot = MenuGround(spot, 0.0f);

	CPlayerPed *lead = CCoop::GetPlayerPed(0);
	if(lead == nil)
		return false;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped != nil && ped->bInVehicle)
			MenuLeaveVehicle(ped);
	}

	CVehicle *car = MenuSpawnPolice(spot, 0.0f);
	if(car == nil || !SeatMenuDriver(lead, car)){
		UndoMenuStart();
		return false;
	}

	for(int i = 1; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		if(MenuSeatPassenger(ped, car))
			continue;
		// A full car is not a reason to leave somebody behind: a second
		// cruiser is still a crewed law car, and the shift's own check only
		// needs the largest one.  Put it beside the first on real ground,
		// rather than on a kerb that happens to be eight metres east.
		const CVector beside = MenuGround(CVector(spot.x + 8.0f, spot.y, spot.z), 0.0f);
		CVehicle *second = MenuSpawnPolice(beside, 0.0f);
		if(second == nil || !SeatMenuDriver(ped, second)){
			UndoMenuStart();
			return false;
		}
		car = second;
	}

	CCoop::ClearTeleportWatch();
	BeginShift(now);
	return s_shift.active;
}

bool
StartMenuRun(uint32 now)
{
	CVector water;
	if(!FindWaterNodeNear(kRunMenuBase, 500.0f, water))
		return false;
	MenuLoadScene(water);
	if(!MenuEnsureModel(MI_SQUALO))
		return false;

	CPlayerPed *lead = CCoop::GetPlayerPed(0);
	if(lead == nil)
		return false;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped != nil && ped->bInVehicle)
			MenuLeaveVehicle(ped);
	}

	CVehicle *boat = MenuSpawnBoat(water, 0.0f);
	if(boat == nil || !SeatMenuDriver(lead, boat)){
		UndoMenuStart();
		return false;
	}
	if(!StartRunAt(now, boat)){
		// The route could not be planned -- three water nodes far enough
		// apart, which a narrow channel does not always have.  The boat is
		// still the menu's and nobody is in it but the lead, so it goes back
		// to the world with them rather than being left in the bay.  Taking
		// the lead out here would put them in the water; hand the boat back
		// while they are still aboard.
		ReleaseMenuLoaners();
		return false;
	}

	for(int i = 1; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		CVehicle *escort = CCoopModes::EscortBoat(i, boat);
		if(escort == nil || !SeatMenuDriver(ped, escort)){
			// The party is out of the boats first, so the run's own cleanup
			// finds them empty and can take them away rather than handing
			// them to the world with somebody sitting in them.
			MenuLeaveParty();
			EndRun(now, "menu start");
			UndoMenuStart();
			return false;
		}
	}

	CCoop::ClearTeleportWatch();
	return true;
}

bool
StartMenuFoot(int mode, const MenuVenue &venue, uint32 now)
{
	if(PartyWanted())
		return false;

	// The venue was worked out when the mode was chosen, so the ready-up
	// card could name it.  It is checked again here: the world has moved on
	// since, and the sea is close enough to a wrong one to put the party in
	// water.  Load the venue first, then keep it only if there is real
	// ground above the waterline; the airport apron is the safe fallback.
	MenuVenue actual = venue;
	MenuLoadScene(actual.pos);
	CVector ground;
	if(!MenuVenueOnLand(actual, &ground)){
		COOP_LOG("WII coop: menu venue is water, using airport\n");
		actual = kAirportMenu;
		MenuLoadScene(actual.pos);
		if(!MenuVenueOnLand(actual, &ground))
			ground = actual.pos;
	}
	// REVC-46: put the party on the ground found, and test clearance 1.2 m
	// above that.  The old check used the venue table's z, which for a base
	// lower than the terrain put the probe underground.
	actual.pos = ground;
	const float venueRadius = mode == MENU_RC ? kRcRadius :
		mode == MENU_DANCE ? kDanceFloor :
		mode == MENU_CNR ? 12.0f : kKothRadius;
	if(!AreaOpen(actual.pos, venueRadius)){
		COOP_LOG("WII coop: menu venue is blocked, using airport\n");
		actual = kAirportMenu;
		MenuLoadScene(actual.pos);
		if(!MenuVenueOnLand(actual, &ground))
			ground = actual.pos;
		actual.pos = ground;
	}
	if(!MenuPrepareFoot(actual))
		return false;
	// The airport scene switch can drop a requested model that has not been
	// committed yet.  The toy race cannot start without its cars, so make sure
	// the model is here before the mode reports itself active.
	if(mode == MENU_RC && !MenuEnsureModel(MI_RCBANDIT))
		return false;
	const CVector centre = CrewCentre();
	const CVector forward(-Sin(actual.heading), Cos(actual.heading), 0.0f);

	switch(mode){
	case MENU_RC:
		if(PartyWanted())
			return false;
		s_rc.rearmAt = 0;
		StartRc(now, centre, forward);
		return s_rc.active;
	case MENU_DANCE:
		if(PartyWanted())
			return false;
		s_dance.rearmAt = 0;
		StartDance(now, centre);
		return s_dance.active;
	case MENU_CNR:
		if(PartyWanted())
			return false;
		s_cnr.rearmAt = 0;
		StartCnR(now, centre, forward);
		return s_cnr.active;
	case MENU_KOTH:
		s_koth.rearmAt = 0;
		TryStartKoth(now, true);
		return s_koth.active;
	default:
		return false;
	}
}

bool
StartMenuCars(int mode, uint32 now)
{
	const bool caddy = mode == MENU_PITCH;
	if(PartyWanted())
		return false;
	if(!MenuPrepareCars(s_menuVenue, caddy)){
		// The party may already be at the venue and some of them may
		// already be in loaners.  A failed row must not leave them
		// sitting in cars that belong to a match that never started.
		UndoMenuStart();
		return false;
	}

	if(caddy){
		// The ball is a Caddy model of its own, and a pitch with no ball is not
		// a match.  The airport scene switch can drop a request, so ensure it
		// after the scene is loaded as well as before the mode starts.
		if(!MenuEnsureModel(MI_CADDY)){
			// The party has already been moved to the golf course and put in
			// Bloodring Bangers by now, so they are taken back out of them
			// and the Bangers are given back: a menu row that fails must not
			// leave the party sitting in loaners in a field with no match.
			UndoMenuStart();
			return false;
		}
		// The gesture check gives King of the Hill first refusal on a group
		// aim-hold; a menu selection is already that decision.
		const bool group = s_koth.groupAll;
		s_koth.groupAll = false;
		s_pitch.rearmAt = 0;
		TryStartPitch(now, true, true);
		s_koth.groupAll = s_pitch.active ? false : group;
		if(!s_pitch.active){
			// The pitch refused after the party was already moved into
			// their loaners.  Give the loaners back rather than leaving
			// them standing on the golf course in a match that is not on.
			UndoMenuStart();
			return false;
		}
		return true;
	}

	s_derby.rearmAt = 0;
	StartDerby(now, CrewCentre());
	return s_derby.active;
}

bool
StartMenuMode(int mode, uint32 now)
{
	ReleaseMenuLoaners();

	int present = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		if(ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)
			return false;
		present++;
	}
	if(present < 2)
		return false;

	switch(mode){
	case MENU_SHIFT: return StartMenuShift(now);
	case MENU_RUN: return StartMenuRun(now);
	case MENU_DERBY: return StartMenuCars(MENU_DERBY, now);
	case MENU_RC: return StartMenuFoot(MENU_RC, s_menuVenue, now);
	case MENU_DANCE: return StartMenuFoot(MENU_DANCE, s_menuVenue, now);
	case MENU_CNR: return StartMenuFoot(MENU_CNR, s_menuVenue, now);
	case MENU_PITCH: return StartMenuCars(MENU_PITCH, now);
	case MENU_KOTH: return StartMenuFoot(MENU_KOTH, s_menuVenue, now);
	default: return false;
	}
}

// Kept out of CCoopModes::Update: its teleport/start paths are much too large
// to inline, and GCC 12's CFG cleanup chokes on the merged function.
__attribute__((noinline)) void
UpdateMenuPending(uint32 now)
{
	if(s_menuPending.mode < 0)
		return;
	// The page is still open: the player may be changing their mind or
	// backing out, and teleporting the world behind it is not a menu's job.
	// The clock is held too, so a long look at the page does not eat the
	// model-loading budget.
	if(FrontEndMenuManager.GetIsMenuActive()){
		s_menuPending.requestedAt = now;
		return;
	}
	if(!CoopMinigames || !CCoop::PairActive() || ModeActive()){
		s_menuPending.mode = -1;
		return;
	}

	const int model = MenuRequiredModel(s_menuPending.mode);
	if(model >= 0 && !CStreaming::HasModelLoaded(model)){
		CStreaming::RequestModel(model, 0);
		if(now - s_menuPending.requestedAt > 60000){
			COOP_LOG("WII coop: menu start model %d never arrived\n", model);
			s_menuPending.mode = -1;
		}
		return;
	}

	const int mode = s_menuPending.mode;
	// The venue is worked out now, before the ready-up card, so the card can
	// say where the party is going: "GOLF COURSE" is a place they can name,
	// where the old card said nothing at all.
	if(mode == MENU_RUN){
		// The run starts on the water, and the land search below would only
		// refuse it.  It has a name and a base of its own.
		s_menuVenue = kWaterMenu;
	}else{
		float openness = 12.0f;
		const MenuVenue *venue = MenuVenueFor(mode, openness);
		s_menuVenue = ResolveMenuVenue(*venue, openness);
	}
	if(ArmStart(mode, now, CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 0.0f), 0, true)){
		s_menuPending.mode = -1;
		return;
	}
	ReleaseMenuLoaners();
	COOP_LOG("WII coop: menu start %d failed\n", mode);
	s_menuPending.mode = -1;
}

void
CloseLobby(uint32 now, const char *why)
{
	s_lobby.active = false;
	s_lobby.fromMenu = false;
	s_lobby.startAt = 0;
	s_lobby.mode = -1;
	s_lobby.coolUntil = now + 4000;
	for(int i = 0; i < NUMPLAYERS; i++)
		s_lobby.ready[i] = false;
	COOP_LOG("WII coop: lobby closed (%s)\n", why);
}

bool
BeginLobbyStart(uint32 now)
{
	const int mode = s_lobby.mode;
	const CVector centre = s_lobby.centre;
	const CVector forward = s_lobby.forward;
	int players = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped != nil && !ped->DyingOrDead() && ped->m_nPedState != PED_ARRESTED)
			players++;
	}
	const bool fromMenu = s_lobby.fromMenu;
	s_lobby.active = false;
	s_lobby.fromMenu = false;
	s_lobby.startAt = 0;
	s_lobby.mode = -1;

	if(fromMenu){
		if(StartMenuMode(mode, now))
			return true;
		s_lobby.coolUntil = now + 4000;
		COOP_LOG("WII coop: menu lobby start failed\n");
		return false;
	}

	if(mode != MENU_SHIFT && mode != MENU_RUN){
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			if(ped != nil && (PlayerCoors(i) - centre).Magnitude2D() > 45.0f){
				s_lobby.coolUntil = now + 4000;
				COOP_LOG("WII coop: lobby aborted, player %d walked away\n", i + 1);
				return false;
			}
		}
	}

	// Pressing A to ready is also the enter/gas button.  A player can get into
	// a car during the countdown; do not start a foot mode with a spectator.
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil || ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)
			continue;
		if((mode == MENU_RC || mode == MENU_DANCE || mode == MENU_CNR || mode == MENU_KOTH) &&
		   ped->bInVehicle){
			s_lobby.coolUntil = now + 4000;
			SetStartNotice("BOTH PLAYERS MUST BE ON FOOT", now);
			COOP_LOG("WII coop: lobby aborted, player %d got into a car\n", i + 1);
			return false;
		}
		if((mode == MENU_DERBY || mode == MENU_PITCH)){
			CVehicle *car = nil;
			const bool ready = mode == MENU_DERBY ? PlayerInDerbyCar(i, &car) : PlayerInPitchCar(i, &car);
			if(!ready){
				s_lobby.coolUntil = now + 4000;
				SetStartNotice("BOTH PLAYERS MUST BE AT A WHEEL", now);
				COOP_LOG("WII coop: lobby aborted, player %d left their car\n", i + 1);
				return false;
			}
		}
	}

	switch(mode){
	case MENU_SHIFT:
		if(PartyWanted() || FindCrewedLawCar(true) == nil){
			s_lobby.coolUntil = now + 4000;
			COOP_LOG("WII coop: lobby shift lost its cruiser\n");
			return false;
		}
		BeginShift(now);
		return true;
	case MENU_RUN:
		BeginRunWorld(now);
		if(!s_run.active)
			s_lobby.coolUntil = now + 4000;
		return s_run.active;
	case MENU_DERBY:
		StartDerby(now, centre);
		return true;
	case MENU_RC:
		StartRc(now, centre, forward);
		return true;
	case MENU_DANCE:
		StartDance(now, centre);
		return true;
	case MENU_CNR:
		StartCnR(now, centre, forward);
		return true;
	case MENU_PITCH:
		StartPitch(now, centre, forward, players);
		return true;
	case MENU_KOTH:
		StartKothAt(now, centre);
		return true;
	default:
		s_lobby.coolUntil = now + 4000;
		return false;
	}
}

void
UpdateLobby(uint32 now)
{
	if(!s_lobby.active)
		return;
	// Opening the pause menu is not a reason to lose the lobby; it waits for
	// the players to come back, then gives them the full window again.
	if(FrontEndMenuManager.GetIsMenuActive()){
		s_lobby.until = now + 8000;
		return;
	}
	if(!CoopMinigames || !CCoop::PairActive()){
		CloseLobby(now, "session");
		return;
	}
	if(now >= s_lobby.until && s_lobby.startAt == 0){
		SetStartNotice("NO ONE READY", now);
		CloseLobby(now, "timed out");
		return;
	}

	int present = 0;
	bool allReady = true;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		// An empty slot is a player who is not in this session, not a
		// player who has not readied: with two of four slots filled the
		// other two used to hold allReady false forever, so the card could
		// never start a two-player game and timed out under their hands.
		if(ped == nil)
			continue;
		present++;
		if(ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED){
			allReady = false;
			continue;
		}
		CPad *pad = GetPadFromPlayer(ped);
		if(pad->GetCircleJustDown()){
			CloseLobby(now, "cancelled");
			return;
		}
		// A menu start is already a decision: the row was the press.  The
		// card is there to name the venue, not to ask the same question
		// twice, so it readies the party itself and counts down.
		if(s_lobby.fromMenu || pad->GetCrossJustDown())
			s_lobby.ready[i] = true;
		if(!s_lobby.ready[i])
			allReady = false;
	}
	if(present < 2){
		CloseLobby(now, "not enough players");
		return;
	}

	if(allReady){
		if(s_lobby.startAt == 0)
			s_lobby.startAt = now + 2500;
		else if(now >= s_lobby.startAt)
			BeginLobbyStart(now);
	}else
		s_lobby.startAt = 0;
}

uint32 s_endHold[NUMPLAYERS];

// The menu's ABANDON row only asks; see CCoopModes::Abandon.
bool s_abandonPending;

void
AbortActiveMode(uint32 now)
{
	if(s_shift.active)
		EndShift(now, "forfeit", SHIFT_RESULT_STOOD_DOWN);
	else if(s_run.active)
		EndRun(now, "forfeit");
	else if(s_derby.active)
		EndDerby(now, "forfeit");
	else if(s_rc.active)
		EndRc(now, "forfeit");
	else if(s_dance.active)
		EndDance(now, "forfeit");
	else if(s_cnr.active)
		EndCnR(now, "forfeit");
	else if(s_pitch.active)
		EndPitch(now, "forfeit");
	else if(s_koth.active)
		EndKoth(now, "forfeit");
	for(int i = 0; i < NUMPLAYERS; i++)
		s_endHold[i] = 0;
}

void
UpdateModeCancel(uint32 now)
{
	if(!ModeActive() || s_lobby.active){
		for(int i = 0; i < NUMPLAYERS; i++)
			s_endHold[i] = 0;
		return;
	}
	// A mode that has been decided is only lingering, with its result on the
	// screen.  Forfeiting it now would not end anything -- the pot is paid
	// and the round is over -- it would only take the result away a second
	// and a half after it appeared, which is the only moment the party hears
	// who won and what it paid.
	if(ModeLingering()){
		for(int i = 0; i < NUMPLAYERS; i++)
			s_endHold[i] = 0;
		return;
	}
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil){
			s_endHold[i] = 0;
			continue;
		}
		CPad *pad = GetPadFromPlayer(ped);
		const bool endButton = pad->NewState.Select != 0 ||
			(pad->NewState.LeftShoulder1 != 0 && pad->NewState.RightShoulder1 != 0);
		if(!endButton){
			s_endHold[i] = 0;
			continue;
		}
		if(s_endHold[i] == 0)
			s_endHold[i] = now;
		else if(now - s_endHold[i] >= 1500){
			AbortActiveMode(now);
			return;
		}
	}
}

// The other way out of a mode: the ABANDON row on the minigames page.  Holding
// the end button is not something a party finds by itself, and a mode that
// cannot be left except by dying is a party that has to take a wasted screen
// to get its game back.
//
// It waits for the menu to close, the way a start does.  Ending a mode hands
// cars back and puts people on foot, none of which is for a page that is still
// drawing the world behind it.  Everything the party could be in is covered: a
// mode that is running, a ready-up card that has not counted down, and a menu
// start that has not been carried out yet.
void
UpdateAbandon(uint32 now)
{
	if(!s_abandonPending || FrontEndMenuManager.GetIsMenuActive())
		return;
	s_abandonPending = false;
	s_menuPending.mode = -1;
	if(s_lobby.active)
		CloseLobby(now, "abandoned");
	// Not one that has been decided and is only showing its result: the pot is
	// paid, and abandoning it would only take the result off the screen.
	if(ModeActive() && !ModeLingering()){
		COOP_LOG("WII coop: mode abandoned from the menu\n");
		AbortActiveMode(now);
	}
}

} // namespace

// The RC Bandit is a remote-control model, not a car with doors.  The ordinary
// exit path asks for a door dummy and a door opening animation the model does
// not have; on hardware that is a crash when a player presses the exit button.
// This detaches the player directly, puts them on clear ground beside the toy,
// and lets UpdateRc bring a replacement on its usual five-second clock.  It is
// also the last line of defence for any other caller of SetExitCar.
bool
CCoopModes::IsRcVehicle(const CVehicle *vehicle)
{
	if(vehicle == nil)
		return false;
	const int model = vehicle->GetModelIndex();
	return model == MI_RCBANDIT || model == MI_RCBARON ||
	       model == MI_RCGOBLIN || model == MI_RCRAIDER;
}

bool
CCoopModes::IsPitchBall(const CVehicle *vehicle)
{
	return vehicle != nil && vehicle == s_pitch.ball;
}

bool
CCoopModes::GetPitchBallPosition(CVector &out, float *speed)
{
	if(!s_pitch.active || s_pitch.ball == nil)
		return false;
	out = s_pitch.ball->GetPosition();
	if(speed != nullptr)
		*speed = s_pitch.ball->GetMoveSpeed().Magnitude();
	return true;
}

bool
CCoopModes::GetPitchGoalPosition(int index, CVector &out)
{
	if(!s_pitch.active || index < 0 || index >= 3)
		return false;
	out = s_pitch.goal[index];
	return true;
}

bool
CCoopModes::GetShiftTarget(int player, CVector &out, float *speed, CVector *forward,
                            float *health, int *status)
{
	if(!s_shift.active || player < 0 || player >= NUMPLAYERS)
		return false;
	if(s_shift.suspectCar != nil){
		out = s_shift.suspectCar->GetPosition();
		if(speed != nullptr)
			*speed = s_shift.suspectCar->GetMoveSpeed().Magnitude();
		if(forward != nullptr)
			*forward = s_shift.suspectCar->GetForward();
		if(health != nullptr)
			*health = s_shift.suspectCar->m_fHealth;
		if(status != nullptr)
			*status = (int)s_shift.suspectCar->GetStatus();
		return true;
	}
	if(s_shift.suspectPed != nil){
		CPed *ped = s_shift.suspectPed;
		out = ped->GetPosition();
		if(speed != nullptr)
			*speed = ped->m_vecMoveSpeed.Magnitude();
		if(forward != nullptr)
			*forward = CVector(0.0f, 0.0f, 0.0f);
		if(health != nullptr)
			*health = ped->m_fHealth;
		if(status != nullptr)
			*status = (int)ped->m_nPedState;
		return true;
	}
	return false;
}

uint32
CCoopModes::GetShiftStreak(void)
{
	return s_shift.active ? s_shift.streak : 0;
}

int
CCoopModes::GetDancePrompt(int player)
{
	if(!s_dance.active || s_dance.finished || player < 0 || player >= NUMPLAYERS)
		return -1;
	return s_dance.prompt[player];
}

bool
CCoopModes::GetRunTarget(int player, CVector &out, bool &unloading)
{
	if(!s_run.active || player < 0 || player >= NUMPLAYERS)
		return false;
	if(!s_run.hasCrate[player] || s_run.delivered[player])
		return false;
	unloading = false;
	if(!s_run.loaded[player]){
		out = s_run.cargoPos[player];
		return true;
	}
	// Hold at the crate until the whole crew has its crate: the run keeps the
	// usual 50 m party leash, and four boats spread over the crate line and
	// pulling different ways would trip it.  This also leaves every boat in
	// formation before they all sail for the ring.
	if(RunHoldForCrew(s_run.hasCrate, s_run.loaded, s_run.delivered, NUMPLAYERS)){
		out = s_run.cargoPos[player];
		return true;
	}
	unloading = true;
	out = s_run.unloadPos[player];
	return true;
}

bool
CCoopModes::LeaveRcCar(CPlayerPed *ped)
{
	if(ped == nil || !ped->bInVehicle || ped->m_pMyVehicle == nil)
		return false;
	const int player = CCoop::GetPlayerIndex(ped);
	if(player < 0 || player >= NUMPLAYERS)
		return false;
	// The race's toy is the usual case.  Checking the model as well catches a
	// toy that is already on its way out of the mode, when its slot has been
	// cleared but the player is still seated for a frame, and the other RC
	// models have the same missing-door problem as the Bandit.
	if(s_rc.car[player] != ped->m_pMyVehicle &&
	   !IsRcVehicle(ped->m_pMyVehicle))
		return false;

	CVehicle *toy = ped->m_pMyVehicle;
	COOP_LOG("WII coop: player %d leaving rc car\n", player + 1);
	CVector at = toy->GetPosition() + toy->GetRight()*2.2f;
	bool found = false;
	const float ground = CWorld::FindGroundZFor3DCoord(at.x, at.y, at.z + 3.0f, &found);
	if(found)
		at.z = ground;

	// Move first, and clear the door node: PedSetOutCarCB checks the ped's
	// position against the world, and if it has to resolve a collision it must
	// not ask the toy for a door.  No door is the point of an RC model.
	ped->Teleport(at);
	ped->m_vehDoor = 0;
	MenuLeaveVehicle(ped);
	ped->bRenderPedInCar = true;
	ped->bUsesCollision = true;
	ped->SetPedState(PED_IDLE);
	ped->SetMoveState(PEDMOVE_STILL);
	s_rc.footSince[player] = CTimer::GetTimeInMilliseconds();
	COOP_LOG("WII coop: player %d left rc car\n", player + 1);
	return true;
}

void
CCoopModes::Init(void)
{
	s_menuPending.mode = -1;
	s_menuPending.requestedAt = 0;
	s_abandonPending = false;
	memset(&s_lobby, 0, sizeof(s_lobby));
	s_lobby.mode = -1;
	s_startNotice = nil;
	s_startNoticeUntil = 0;
	if(s_shift.suspectCar != nil)
		s_shift.suspectCar->CleanUpOldReference((CEntity**)&s_shift.suspectCar);
	if(s_shift.suspectPed != nil)
		s_shift.suspectPed->CleanUpOldReference((CEntity**)&s_shift.suspectPed);
	memset(&s_shift, 0, sizeof(s_shift));

	if(s_run.boat != nil)
		s_run.boat->CleanUpOldReference((CEntity**)&s_run.boat);
	for(int i = 0; i < NUMPLAYERS; i++){
		if(s_run.escort[i] != nil)
			s_run.escort[i]->CleanUpOldReference((CEntity**)&s_run.escort[i]);
	}
	for(int i = 0; i < 2; i++){
		if(s_run.pursuer[i] != nil)
			s_run.pursuer[i]->CleanUpOldReference((CEntity**)&s_run.pursuer[i]);
		if(s_run.pursuerDriver[i] != nil)
			s_run.pursuerDriver[i]->CleanUpOldReference((CEntity**)&s_run.pursuerDriver[i]);
	}
	memset(&s_run, 0, sizeof(s_run));
	// A cleared blip has to read as "none": id 0 is a real blip.
	s_run.blip = -1;
	for(int i = 0; i < NUMPLAYERS; i++){
		s_run.cargoBlip[i] = -1;
		s_run.objectiveBlip[i] = -1;
		s_run.objectiveHandle[i] = -1;
		s_run.unloadBoat[i] = -1;
	}
	s_run.pursuerBlip[0] = -1;
	s_run.pursuerBlip[1] = -1;
	s_run.cargoPlanned = false;
	s_run.firstHeat = false;

	for(int i = 0; i < NUMPLAYERS; i++){
		if(s_derby.loaner[i] != nil)
			s_derby.loaner[i]->CleanUpOldReference((CEntity**)&s_derby.loaner[i]);
	}
	memset(&s_derby, 0, sizeof(s_derby));
	s_derby.matchWinner = -1;

	for(int i = 0; i < NUMPLAYERS; i++){
		if(s_rc.car[i] != nil)
			s_rc.car[i]->CleanUpOldReference((CEntity**)&s_rc.car[i]);
	}
	memset(&s_rc, 0, sizeof(s_rc));
	s_rc.winner = -1;

	memset(&s_dance, 0, sizeof(s_dance));
	s_dance.winner = -1;
	for(int i = 0; i < NUMPLAYERS; i++)
		s_dance.prompt[i] = -1;

	memset(&s_cnr, 0, sizeof(s_cnr));
	s_cnr.carrier = -1;
	s_cnr.winner = -1;
	s_cnr.caseBlip = -1;
	s_cnr.getawayBlip = -1;
	s_cnr.noteBuster = -1;
	s_cnr.noteBusted = -1;

	if(s_pitch.ball != nil)
		s_pitch.ball->CleanUpOldReference((CEntity**)&s_pitch.ball);
	memset(&s_pitch, 0, sizeof(s_pitch));
	s_pitch.lastTouch = -1;
	s_pitch.lastGoalBy = -1;
	s_pitch.winner = -1;
	s_pitch.winnerTeam = -1;

	memset(&s_koth, 0, sizeof(s_koth));
	s_koth.holder = -1;
	s_koth.winner = -1;

	// The session's scoreboard belongs to the session: a loaded game starts a
	// new one, like the rest of the co-op state.
	memset(s_trophies, 0, sizeof(s_trophies));

	memset(&s_explain, 0, sizeof(s_explain));

	// REVC-51: the cleared arena belongs to the world that was just torn down.
	s_arenaCleared = false;
	s_arenaEndedAt = 0;
	s_arenaRefillLogged = false;
}

void
CCoopModes::Update(void)
{
	const uint32 now = CTimer::GetTimeInMilliseconds();

	// First, so that a start the party has just abandoned is not carried out
	// on the same frame.
	UpdateAbandon(now);
	// A row on the minigame page arms a start; this is the first point after
	// the menu has closed that can stream the destination and move anybody.
	UpdateMenuPending(now);
	UpdateLobby(now);
	UpdateModeCancel(now);
	RegisterObjectiveBeacons();
	UpdateArenaRefill(now);

	// A car or boat gunner needs a submachine gun to join the fight.  One kit
	// per mode, per player; a partner who joins late is armed on their first
	// frame in the world.
	if(s_shift.active)
		ArmModePlayers(s_shift.gunGiven);
	if(s_run.active)
		ArmModePlayers(s_run.gunGiven);

	// The explainers are for the first time a mode arms in a session.  The
	// session is what every mode below asks CCoop::PairActive about, and it is
	// over for a mission, a cutscene, player 1 down, or the party gone: the
	// next arming is a new session's, and is told again.
	if(!CCoop::PairActive())
		memset(&s_explain, 0, sizeof(s_explain));

	// The modes are independent; all ride the same session state.  King of the
	// Hill goes first: its group nod must claim the press before the
	// one-player nod modes can read the same hold.
	UpdateKoth(now);
	UpdateRun(now);
	UpdatePitch(now);
	UpdateDerby(now);
	UpdateRc(now);
	UpdateDance(now);
	UpdateCnR(now);

	// A resolved case lets go of its suspect on its own clock, shift or no
	// shift: the wreck and the body linger a moment before the world takes
	// over.
	if(s_shift.cleanupPending && now >= s_shift.cleanupAt)
		RunCleanup();

	if(!s_shift.active){
		TryStartShift(now);
		return;
	}

	if(!CCoop::PairActive()){
		EndShift(now, "session", SHIFT_RESULT_NONE);
		return;
	}

	// The siren is the switch.  The crew sitting in a law car with it off --
	// case or no case -- is the party standing down.
	if(FindCrewedLawCar(false) != nil && FindCrewedLawCar(true) == nil){
		EndShift(now, "siren off", SHIFT_RESULT_SIREN);
		return;
	}

	// A case that is still waiting for its models to stream in has no suspect
	// yet, so there is no case to update.  The request has to be driven from
	// here: it used to live inside UpdateCase, which only ever runs when a
	// case is already open, and a case is only open once the suspect exists,
	// which only happens when the request runs.  The shift armed, and then did
	// nothing at all, for as long as the party kept the siren on.
	if(s_shift.spawnPending){
		UpdateSpawnRequest(now);
		return;
	}

	if(s_shift.caseActive){
		UpdateCase(now);
		return;
	}

	// The switch gates what starts, and a case is what starts here: with
	// MINIGAMES off the open case was played out above and the shift is over,
	// rather than raising suspects for as long as the siren stays on.
	if(!CoopMinigames){
		EndShift(now, "switched off", SHIFT_RESULT_STOOD_DOWN);
		return;
	}

	// No case open: the shift lives on a crewed cruiser with the siren on.
	// Scattered or on foot, it has a moment to get back in.
	CVehicle *cruiser = FindCrewedLawCar(true);
	if(cruiser == nil){
		if(s_shift.crewLostAt == 0)
			s_shift.crewLostAt = now;
		else if(now - s_shift.crewLostAt >= 5000)
			EndShift(now, "no crew", SHIFT_RESULT_STOOD_DOWN);
		return;
	}
	s_shift.crewLostAt = 0;

	if(!s_shift.spawnPending && !s_shift.cleanupPending && now >= s_shift.nextCaseAt)
		StartCase(now);
}

bool
CCoopModes::OnDuty(CEntity *criminal, CEntity *victim, bool gunfire)
{
	// The party is playing a game, not committing crimes.  The event system
	// is what the modes themselves generate -- a car through a pedestrian in
	// the middle of a derby, a shot in a fight -- and it is what brought the
	// police to a round that was meant to be a race.  A script's own crimes,
	// an alarm or a bank robbery, are not the event system's and still count,
	// and the run's own heat is raised deliberately rather than by an event.
	//
	// The cop shift is the one mode where the police are the point, so it
	// keeps the ordinary law: the takedown is the job, and anything else the
	// party does there is a crime like anywhere else.
	if(ModeActive() && !s_shift.active){
		// Once a mode, not once a crime: a derby full of cars through
		// pedestrians would otherwise fill the log with the same line.
		static uint32 lastTold = 0;
		const uint32 now = CTimer::GetTimeInMilliseconds();
		if(now - lastTold > 2000){
			lastTold = now;
			COOP_LOG("WII coop: a crime in a mode is not a crime\n");
		}
		return true;
	}
	if(s_shift.suspectCar == nil && s_shift.suspectPed == nil)
		return false;
	if(victim != nil && (victim == s_shift.suspectCar || victim == s_shift.suspectPed))
		return true;
	if(gunfire && criminal != nil && s_shift.suspectCar != nil &&
	   (criminal->GetPosition() - s_shift.suspectCar->GetPosition()).Magnitude() < kGunfireRange)
		return true;
	return false;
}
CVehicle *
CCoopModes::EscortBoat(int player, CVehicle *lead)
{
	if(!s_run.active || lead == nil || !lead->IsBoat() || player < 0 || player >= NUMPLAYERS)
		return nil;
	if(lead->GetStatus() == STATUS_WRECKED || !CStreaming::HasModelLoaded(lead->GetModelIndex()))
		return nil;

	// The one this player was given before, if it is still afloat, empty, and
	// with the lead; a retry after a failed arrival must not make a boat each
	// time.
	CVehicle *old = s_run.escort[player];
	if(old != nil){
		if(old->GetStatus() != STATUS_WRECKED && old->pDriver == nil &&
		   (old->GetPosition() - lead->GetPosition()).Magnitude() < kEscortRange)
			return old;
		ReleaseEscort(player);
	}

	CVector spot;
	if(!FindEscortSpot(player, lead, spot))
		return nil;

	// The same model as the lead's, which is in memory because somebody is in
	// it.  A mission boat, locked and with nobody in it, made the way the
	// Predators are; the player is put at its wheel by the caller.
	CBoat *boat = new CBoat(lead->GetModelIndex(), MISSION_VEHICLE);
	if(boat == nil)
		return nil;
	spot.z += boat->GetDistanceFromCentreOfMassToBaseOfModel();
	boat->SetPosition(spot);
	boat->SetOrientation(0.0f, 0.0f, lead->GetForward().Heading());
	boat->GetMatrix().UpdateRW();
	boat->UpdateRwFrame();
	boat->SetStatus(STATUS_ABANDONED);
	boat->bIsLocked = true;
	boat->AutoPilot.m_nCarMission = MISSION_NONE;
	boat->AutoPilot.m_nTempAction = TEMPACT_NONE;
	boat->bEngineOn = true;
	boat->m_nZoneLevel = CTheZones::GetLevelFromPosition(&spot);
	// Keeping pace with the lead from the first frame, as a regrouped boat does.
	boat->m_vecMoveSpeed = lead->GetMoveSpeed();
	CWorld::Add(boat);
	boat->RegisterReference((CEntity**)&s_run.escort[player]);
	s_run.escort[player] = boat;
	COOP_LOG("WII coop: escort boat for player %d\n", player + 1);
	return boat;
}

bool
CCoopModes::SteadyView(void)
{
	// The derby, where every car is spinning, the toy race, where every car is
	// a twitchy little thing that would whip the view around, Caddy football,
	// where the pitch should hold still while four cars fight over one golf
	// cart, and King of the Hill, which is one fixed ring.  See
	// CCam::Process_WiiCoop.
	return s_derby.active || s_rc.active || s_pitch.active || s_koth.active;
}

bool
CCoopModes::MenuStart(int mode)
{
	if(!CoopMinigames || !CCoop::PairActive() || ModeActive() || s_lobby.active)
		return false;
	if(mode < MENU_SHIFT || mode > MENU_KOTH)
		return false;

	int present = 0;
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CCoop::GetPlayerPed(i);
		if(ped == nil)
			continue;
		if(ped->DyingOrDead() || ped->m_nPedState == PED_ARRESTED)
			return false;
		present++;
	}
	if(present < 2)
		return false;

	// Arm it and let Update do the work once the menu is out of the way.  The
	// scene load can block for a moment, and the menu is still drawing.
	s_menuPending.mode = mode;
	s_menuPending.requestedAt = CTimer::GetTimeInMilliseconds();
	const int model = MenuRequiredModel(mode);
	if(model >= 0)
		CStreaming::RequestModel(model, 0);
	COOP_LOG("WII coop: menu minigame %d armed\n", mode);
	return true;
}

bool
CCoopModes::Abandon(void)
{
	const uint32 now = CTimer::GetTimeInMilliseconds();
	const bool something = s_lobby.active || s_menuPending.mode >= 0 ||
		(ModeActive() && !ModeLingering());
	if(!something){
		// The row closes the menu either way, so the answer is on the screen
		// when it does: a press that does nothing and says nothing reads as
		// broken.
		SetStartNotice("NO MINIGAME TO ABANDON", now);
		return false;
	}
	s_abandonPending = true;
	COOP_LOG("WII coop: abandon asked for\n");
	return true;
}

bool
CCoopModes::Running(void)
{
	return ModeActive() && !ModeLingering();
}

bool
CCoopModes::FreeRoam(void)
{
	// The cop shift and cops & robbers are pursuits: the wall that holds the
	// party together has to stand aside or nobody can outrun anybody.  The RC
	// race needs the same room: a toy can be a hundred metres from player 1 on
	// the far side of the ring, and the leash must not pull it back mid-lap.
	// King of the Hill is a fight over a 12 m ring; two players at opposite
	// edges are already at the walking tether's limit, so the wall must not
	// settle the fight for them.  Caddy football is the same shape over a
	// 19.5 m pitch -- the players have to chase the ball wherever it rolls, and
	// two of them across the pitch are already 39 m apart, at the driving
	// leash's edge -- and a session showed the leash deleting and reseating
	// partners mid-match ("player 4 out (too far from player 1)", "in (riding
	// along)").  The smuggling run belongs with them: its four boats work a
	// 42 m crate line and a 35 m drop ring, so the 50 m driving leash caught
	// them in the middle of a run and teleported them back behind player 1
	// over and over (dolphin-revc47-final1.log: 31 "brought back" lines in
	// 153 s).  The run already ends only when the whole crew has no boat, and
	// its drop ring is shared.  See CCoop::LimitSeparation and NeedsRegroup.
	static bool s_last;
	const bool free = s_shift.active || s_cnr.active ||
	                  s_rc.active || s_koth.active || s_pitch.active ||
	                  RunStandsPartyWallAside(s_run.active);
	if(free != s_last){
		s_last = free;
		COOP_LOG("WII coop: the party wall %s\n",
		         free ? "stands aside for the mode" : "is back");
	}
	return free;
}

bool
CCoopModes::CameraHint(CVector &target)
{
	// The smuggling run needs no hint: the boats keep together, and the shared
	// camera frames the party.
	if(!s_cnr.active || s_cnr.finished)
		return false;
	if(s_cnr.carrier >= 0 && CCoop::GetPlayerPed(s_cnr.carrier) != nil)
		target = PlayerCoors(s_cnr.carrier);
	else
		target = s_cnr.casePos;
	return true;
}

bool
CCoopModes::ArenaFocus(CVector &centre, float &radius)
{
	// The modes with a fixed ring are played inside it, not from behind one
	// car's nose.  Framing the ring's centre (and opening far enough to keep
	// its edge on screen) is what makes the camera useful in the derby, the
	// RC race, Caddy football and King of the Hill.
	if(s_rc.active){
		centre = s_rc.centre;
		radius = kRcRadius + 5.0f;
		return true;
	}
	if(s_derby.active){
		centre = s_derby.centre;
		radius = kDerbyRadius + 5.0f;
		return true;
	}
	if(s_pitch.active){
		centre = s_pitch.centre;
		radius = kPitchRingRadius + 4.0f;
		return true;
	}
	if(s_koth.active){
		centre = s_koth.centre;
		radius = kKothRadius + 5.0f;
		return true;
	}
	return false;
}

bool
CCoopModes::KothLeadDown(void)
{
	CPlayerPed *lead = CWorld::Players[0].m_pPed;
	// An arrest counts as being down, the same as being dead.  The hill
	// brings player 1 back at the body either way, and until it does the
	// session must not shut down and take the partners with it.  It used to
	// cover only the dead: an arrest in the middle of a fight over a ring
	// -- which the hill invites, because the fight is forced on -- ended
	// the round and the match with it.
	return DeathFlowKothLeadDown(s_koth.active, s_koth.finished, lead != nil,
	                              lead != nil && lead->DyingOrDead(),
	                              lead != nil && lead->m_nPedState == PED_ARRESTED);
}

bool
CCoopModes::ModeOwnsDownedRevive(void)
{
	// The hill's own floor: a downed or arrested partner is brought back at
	// the body after kKothReviveMs.  The generic bleed-out in CCoop::Update
	// must not remove them first (it runs earlier in the frame).
	return s_koth.active && !s_koth.finished;
}

bool
CCoopModes::ForceFriendlyFire(void)
{
	// King of the Hill is a fight over a ring: the toggle is suspended for
	// the round, or a party with friendly fire off could stand in the ring
	// together and nobody could take it from anybody.  Once the bell has
	// gone, the round is over and the toggle is the party's again.
	return s_koth.active && !s_koth.finished;
}

int
CCoopModes::DownedBleedMs(int normal)
{
	// The hill brings a partner back at kKothReviveMs; the HUD's down bar has
	// to count the same clock, or it would still be showing seconds when they
	// are already on their feet.  After the bell the hill's revive is over,
	// so the ordinary bar is the honest one again.
	return (int)DeathFlowDownedPartnerBleedMs((unsigned int)normal, kKothReviveMs,
	                                          s_koth.active, s_koth.finished);
}

int
CCoopModes::TrophyCount(int player)
{
	if(player < 0 || player >= NUMPLAYERS)
		return 0;
	return s_trophies[player];
}

void
CCoopModes::AwardTrophy(int player)
{
	if(player < 0 || player >= NUMPLAYERS)
		return;
	s_trophies[player]++;
	// The sound of a game won: the game's own mission-complete sting, which
	// is the closest thing Vice City has to a bell for a job well done.  It
	// is the one sound every match ends on, and the jobs -- the shift and
	// the run -- never reach it, because they have no winner.
	ModeSound(SOUND_PART_MISSION_COMPLETE);
	COOP_LOG("WII coop: player %d has won %d mode(s)\n", player + 1, s_trophies[player]);
}

bool
CCoopModes::IsModeVehicle(const CVehicle *vehicle)
{
	if(vehicle == nil)
		return false;
	if(vehicle == s_shift.suspectCar)
		return true;
	for(int i = 0; i < NUMPLAYERS; i++){
		if(vehicle == s_derby.loaner[i] || vehicle == s_rc.car[i] || vehicle == s_run.escort[i])
			return true;
	}
	return vehicle == s_run.pursuer[0] || vehicle == s_run.pursuer[1] || vehicle == s_pitch.ball;
}

void
CCoopModes::DrawHud(void)
{
	const uint32 now = CTimer::GetTimeInMilliseconds();

	// World starts are nominations, not takeovers: while the readiness card is
	// up it is the only mode UI on screen.
	if(s_lobby.active){
		DrawLobby(now);
		return;
	}
	if(!ModeActive() && s_startNoticeUntil > now){
		PrintCentred(SCREEN_WIDTH*0.5f, SCREEN_HEIGHT - SCREEN_SCALE_Y(78.0f),
			s_startNotice, CRGBA(255, 210, 110, 255), 0.45f, 0.7f);
	}

	// The headlines, countdowns and bars, and what is left of them once a mode
	// has ended.
	DrawModeMarks(now);

	if(!s_dance.active || s_dance.finished)
		return;

	// What each prompt is called; the chip itself holds the button.
	static const char *const actionNames[DANCE_PROMPTS] = { "JUMP", "DUCK", "NOD" };

	for(int i = 0; i < NUMPLAYERS; i++){
		const bool missed = now - s_dance.missFlash[i] < 250;
		if(s_dance.prompt[i] < 0 && !missed)
			continue;
		float cx, cy;
		LaneSlot(i, cx, cy);
		const float hh = SCREEN_SCALE_Y(10.0f);

		// The player's own controller's button, when the label helper can name
		// it: jump is X, Y and 1 across the GameCube pad, the Classic and the
		// remote; duck R, ZL and D-pad down; the nod Y, X and 2.  A player the
		// helper cannot name keeps the action word.  When it can, the action
		// word goes under the chip, so a player is told what to do as well as
		// which button does it.
		wchar text[16];
		float hw = SCREEN_SCALE_X(30.0f);
		const char *named = nil;
		if(s_dance.prompt[i] >= 0){
			const char *label = actionNames[s_dance.prompt[i]];
#ifdef NINTENDO_WII
			const WiiPadPrompt button = s_dance.prompt[i] == DANCE_JUMP ? WII_PROMPT_JUMP :
			                            s_dance.prompt[i] == DANCE_DUCK ? WII_PROMPT_DUCK :
			                            WII_PROMPT_NOD;
			named = WiiPadPromptButton(i, button);
			if(named != nil)
				label = named;
#endif
			AsciiToUnicode(label, text);

			// The chip holds its label: the remote's duck, "D-PAD DOWN", draws
			// half again the base width, so it grows -- capped before two lanes
			// could ever touch.  Spaces count: the fixed-width font advances
			// them like any other character.
			CFont::SetPropOff();
			CFont::SetBackgroundOff();
			CFont::SetScale(SCREEN_SCALE_X(0.55f), SCREEN_SCALE_Y(1.0f));
			CFont::SetJustifyOff();
			CFont::SetCentreOn();
			CFont::SetCentreSize(9999.0f);
			CFont::SetFontStyle(FONT_STANDARD);
			hw = Clamp(CFont::GetStringWidth(text, true)*0.5f + SCREEN_SCALE_X(4.0f),
			           hw, SCREEN_SCALE_X(45.0f));
		}

		// A miss rings the slot red until the next prompt settles in.
		const CRGBA backdrop = missed ? CRGBA(170, 40, 40, 255) : CRGBA(0, 0, 0, 255);
		CSprite2d::DrawRect(CRect(cx - hw - 2.0f, cy - hh - 2.0f, cx + hw + 2.0f, cy + hh + 2.0f), backdrop);
		if(s_dance.prompt[i] < 0)
			continue;

		CRGBA fill = kCoopColours[i];
		if(now - s_dance.hitFlash[i] < 250)
			fill = CRGBA(255, 255, 255, 255);
		CSprite2d::DrawRect(CRect(cx - hw, cy - hh, cx + hw, cy + hh), fill);

		// The beat bar: the chip drains towards the beat, so the player can
		// see the beat coming instead of guessing at it.  There is no music
		// in this game to carry the beat -- the port has no sound effect
		// this side of the engine can fire -- so the screen has to be the
		// metronome, and a rhythm game that cannot show the beat is a
		// guessing game.
		if(s_dance.beatAt > s_dance.shownAt){
			float frac = (float)(s_dance.beatAt - now)/(float)(s_dance.beatAt - s_dance.shownAt);
			frac = Clamp(frac, 0.0f, 1.0f);
			const float barW = hw*2.0f*frac;
			CSprite2d::DrawRect(CRect(cx - hw, cy + hh - SCREEN_SCALE_Y(5.0f),
				cx - hw + barW, cy + hh - SCREEN_SCALE_Y(2.0f)), InkFor(fill));
		}

		// Dark on the light fill, no shadow: the player colours are pastels, and
		// a white label on them is about 1.4 to 2.5 to 1.  The label sits with
		// the middle of its capitals on the middle of the chip.
		CFont::SetDropShadowPosition(0);
		CFont::SetColor(InkFor(fill));
		CFont::PrintString(cx, cy - SCREEN_SCALE_Y(10.0f), text);
		CFont::SetCentreOff();
		CFont::SetDropShadowPosition(1);

		// The action under the chip, in the player's colour, with the run of hits
		// they are on once it is more than a couple -- and, for a moment after
		// the beat, the grade.  The grade is the only thing that tells a
		// player whether the press was early or late, and without it a
		// missed beat is just a missed beat.  It does not stay up long: the
		// run of hits is the reward, and it was being crowded out by the
		// feedback that teaches.
		const char *gradeText = nil;
		if(now - s_dance.gradeAt[i] < 350){
			switch(s_dance.grade[i]){
			case DANCE_GRADE_PERFECT: gradeText = "PERFECT"; break;
			case DANCE_GRADE_GOOD: gradeText = "GOOD"; break;
			case DANCE_GRADE_EARLY: gradeText = "EARLY"; break;
			case DANCE_GRADE_LATE: gradeText = "LATE"; break;
			}
		}
		if(gradeText != nil)
			PrintCentred(cx, cy + SCREEN_SCALE_Y(16.0f), gradeText, kCoopColours[i], 0.45f, 0.7f);
		else if(named != nil){
			char caption[24];
			if(s_dance.combo[i] >= 3)
				sprintf(caption, "%s x%d", actionNames[s_dance.prompt[i]], s_dance.combo[i]);
			else
				sprintf(caption, "%s", actionNames[s_dance.prompt[i]]);
			PrintCentred(cx, cy + SCREEN_SCALE_Y(16.0f), caption, kCoopColours[i], 0.45f, 0.7f);
		}
	}
}
