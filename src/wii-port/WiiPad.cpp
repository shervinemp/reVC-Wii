#include <cmath>
#include <cstdio>
#include <cstring>

#include <gccore.h>
#include <ogc/consol.h>
#include <ogc/lwp_watchdog.h>
#include <wiiuse/wpad.h>

#include "common.h"
#include "Camera.h"
#include "Coop.h"
#include "CoopModes.h"
#include "ControllerConfig.h"
#include "DancePrompt.h"
#include "Frontend.h"
#include "ModelIndices.h"
#include "Pad.h"
#include "PlayerPed.h"
#include "PathFind.h"
#include "RunFormation.h"
#include "ShiftChase.h"
#include "Timer.h"
#include "Vehicle.h"
#include "Automobile.h"
#include "Garages.h"
#include "GarageParty.h"
#include "Streaming.h"
#include "WiiPad.h"
#include "SeekMath.h"
#include "WiiPointerAim.h"
#include "WiiSpeaker.h"
#include "WiiTrace.h"
#include "GenericGameStorage.h"
#include "World.h"
#include "Wanted.h"
#include "crossplatform.h"
#include "platform.h"
#include "skeleton.h"

CPlayerPed *FindPlayerPed(void);

// Stick handling ported from the BetaPlusPlus Wii port (src/wii/wii/
// WiiPadState.cpp in the reference tree).  The failure modes it works around
// are the ones that only show up on real hardware, so the reasoning is kept
// with the code rather than rediscovered later.

namespace
{

// Every axis in CControllerState is measured against 128, not against the range
// the int16 holding it could carry.  CPad::LookAroundUpDown only starts turning
// the camera past 85 and treats 128 as the edge of the gate,
// CPad::GetSteeringLeftRight subtracts 35 and rescales by 128/(128 - 35),
// CPad::GetAnalogueUpDown weighs the stick against a D-pad worth 127, and every
// other joystick backend writes value*128*sensitivity (the XInput path in
// Pad.cpp, sdl2.cpp, glfw.cpp).  Filling the int16 range instead puts a barely
// moved stick two orders of magnitude past hard over, so all of those thresholds
// are already saturated and the first nudge reads as a full speed turn.
constexpr float kAxisFullScale = 128.0f;

// PAD_ScanPads() calls PAD_Read() and nothing else, so the sticks arrive
// unclamped: PAD_Stick* return the raw sample minus the calibrated origin, with
// neither the deadzone nor the gate PAD_Clamp() would have imposed.  Where that
// gate is written down is the useful part, because it is not a circle: PAD_Clamp
// subtracts a 15 count deadzone per axis and then clamps into an OCTAGON, with
// vertices at (72, 0) and (40, 40) for the main stick and (59, 0) and (31, 31)
// for the C-stick.  Adding the deadzone back gives the same gate in the raw
// counts this backend actually sees -- 87 out to a cardinal notch, 55 on each
// axis out to a diagonal one.
//
// Those are the limits every pad is guaranteed to reach, which is why they are
// what to normalise against: the ~100 counts the s8 could carry is a number many
// pads never report, so dividing by it leaves a stick held hard against the gate
// still reading as only two thirds deflected.
constexpr float kGameCubeStickRange = 87.0f;
constexpr float kGameCubeStickCorner = 55.0f;
constexpr float kGameCubeSubStickRange = 74.0f;
constexpr float kGameCubeSubStickCorner = 46.0f;

// A deadzone of one or more would divide the rescale in applyDeadzone by zero,
// and nothing validates the settings on the way in.
constexpr float kMaximumDeadzone = 0.9f;

constexpr float kDegreesToRadians = 3.14159265358979323846f/180.0f;

// --- the pointer as a camera ------------------------------------------------
// The hard part of a pointer on this engine: IR is ABSOLUTE and BOUNDED, it says
// where on the screen the player is aiming, while the camera is RELATIVE and
// UNBOUNDED, it wants how far to turn and can turn forever.  Differencing
// successive pointer positions is the obvious translation and it is wrong in a
// specific way: the total camera travel available becomes one screen width, so
// aiming into a corner and holding swings the view until the pointer clamps and
// then stops.  There is no way to keep turning without sweeping back and forth.
//
// So in game the offset from the centre of the screen is read as a RATE instead:
// direction and speed, not distance.  Hold the Wiimote up and right and the
// camera keeps going up and right, faster the further out it points.  In a MENU
// the pointer stays absolute, because there it really is a cursor and aiming at
// an option has to put the cursor on that option.
//
// Neutral is the centre of the screen, always.  Latching it to wherever the
// player happened to be aiming sounds friendlier and is not: close a menu with
// the pointer in a corner and the whole mapping is half a screen out, with
// nothing on screen to say that it happened or how to undo it.
//
// All three of these are fractions of half the screen HEIGHT, including the
// horizontal one -- see irPointerRate for why not each axis' own extent.
//
//   deadzone    how far off centre the player can aim before the camera moves.
//               Has to cover ordinary hand shake plus the sensor's own jitter or
//               the view drifts while they hold still, and it is also what keeps
//               a centred pointer from overriding the sticks.
//   saturation  where the turn rate reaches its maximum.  Deliberately short of
//               1.0: the pointer gets unreliable near the edge of the sensor's
//               field, and having to aim there to turn quickly is what makes a
//               rate camera feel like it is fighting the player.
//   curve       how much of the response is linear rather than quadratic.
//
// Halved, 0.22 -> 0.11, and this is the biggest single lever on how the aim feels.
//
// The dead zone and the aim box are two dead zones in series: the box stops the
// camera turning while the player aims inside the screen, and this stops it for a
// further stretch past the box edge.  They compound, and with the medium box at
// half-extent 0.27 they came to 0.27 + 0.22 = 0.49 of the available travel
// producing no camera movement at all, with only 0.23 of ramp left to carry the
// entire speed range.  That 0.23 is about 55 pixels at 640x480, so the whole
// control lived in a band 9% of the screen high, and reaching full speed took half
// that.  Measured like that, "coarse" is not a vague complaint: it is a control
// whose entire speed range is 55 pixels wide.
//
// Halving it roughly doubles the ramp without touching the aim area or the top
// speed, and without moving the saturation point, so both ends of the range are
// unchanged.  The cost is that pointer tremor within about 13 pixels of the box
// edge now nudges the camera.  That is the right way round for this complaint --
// coarse aim is something you live with, twitchy aim is something you fight -- and
// it is less bad than it sounds, because inside the box the reticle still tracks
// the pointer exactly, so the camera drift is cosmetic rather than disorienting.
constexpr float kPointerDeadzone = 0.11f;
// Where the linear ramp reaches full turn rate.
//
// Was 0.75, which is further than either axis can actually travel: at 640x448 the
// medium aim box leaves 0.77 half-heights horizontally past its edge but only
// 0.54 vertically, so horizontal saturated and vertical topped out around 63%.
// Two axes on two different parts of the same curve cannot be balanced by one
// pitch factor -- it is not a scale, it is a different shape. 0.45 is inside both
// ranges, so BOTH axes reach full rate and kPointerPitchScale becomes a plain
// balance between them.
constexpr float kPointerSaturation = 0.45f;
// When the pointer is off the sensor entirely the turn rate is held at this
// fraction of the maximum instead of running away, so losing the remote never
// spins the camera.
constexpr float kPointerOffScreenMaxFrac = 0.5f;

// Turn rate at full deflection, in the units GetMouseX and GetMouseY are read
// in, PER SECOND.  Per second and not per frame because this port's frame rate
// moves with the scene, and a per frame constant makes the camera turn faster in
// an empty street than in traffic, which reads as the sensitivity changing by
// itself.
//
// Cam.cpp turns a horizontal delta into 2.5*x*m_fMouseAccelHorzntl radians of
// yaw, so at the default sensitivity of 0.0025 one unit is 0.00625 rad and this
// works out to about 143 degrees per second at 60Hz.  The options screen's mouse
// sensitivity slider scales m_fMouseAccelHorzntl, and therefore scales the
// pointer with it, which is the control to reach for rather than this number:
// Frontend.cpp clamps it between 1/3200 and 1/200, so the pointer can be tuned
// across a factor of sixteen without touching the source.
constexpr float kPointerRatePerSec = 420.0f;

// The same delta pitches further than it yaws: Cam.cpp scales the vertical one
// by 4.0*m_fMouseAccelVertical against 2.5*m_fMouseAccelHorzntl for the
// horizontal, and m_fMouseAccelVertical is m_fMouseAccelHorzntl + 0.0005, so at
// the default settings pitch comes out about twice as fast as yaw.  This takes
// most of that back out but leaves the pitch still a little under the yaw, the
// way the stick path's own 0.6 factor in Cam.cpp does.  0.26 is the balance now
// that kPointerSaturation lets both axes reach full rate; it was 0.32 while the
// vertical axis topped out short of that, and 0.5 for one build that mistook an
// off-centre aim box (see kAimBoxes) for a slow pitch.
constexpr float kPointerPitchScale = 0.26f;
// The same balance for the car camera.  Process_FollowCar_SA applies one gain to both
// axes where the on-foot camera pitches about twice as fast as it yaws, so nothing has
// to be taken back out first: this is simply the ratio the factor above ends up at.
constexpr float kPointerPitchScaleCar = 0.5f;

// The pointer stops being tracked the moment it leaves the sensor bar's field,
// which is exactly what happens at the END of a long turn: the remote is still
// held out to the side and the player still wants to keep turning.  Freezing
// there caps a single turn at the sensor's field of view and forces them to saw
// the remote back and forth, so the last rate is held instead.
//
// Not held forever, though.  A remote set down, or pointed at the floor, looks
// identical from here, and a camera that keeps spinning until someone picks it
// back up reads as a hang rather than a feature.  This is long enough to finish
// any turn a player is actually in the middle of.
constexpr float kPointerHoldSeconds = 2.0f;

// Frame time clamp for the rate above.  A dt of zero (two polls inside one
// timebase tick) would freeze the camera and a huge one -- the first frame after
// a streaming stall -- would fling it, so the rate is only integrated over
// plausible frame times.
constexpr float kMinPointerDt = 1.0f/240.0f;
constexpr float kMaxPointerDt = 1.0f/15.0f;

// --- which controller is which player ----------------------------------------
// Worked out once per scan.  Player 1's rule is the one this backend has always
// had: a GameCube pad in port 1 owns the slot, and otherwise it is the first
// Wii Remote.  The partners -- couch co-op, CPad's PAD_COOP block -- are
// whichever controllers are there besides: see resolveDevices.
struct PadDevice
{
	enum Kind { NONE, GAMECUBE, WIIMOTE };
	Kind kind;
	int channel;
};
enum { PLAYER_ONE = 0, PLAYER_TWO, PLAYER_THREE, PLAYER_FOUR, NUM_PLAYERS };
PadDevice s_devices[NUM_PLAYERS];

// How many scans a controller may be missing before it stops counting: long
// enough that a dropped report, a Nunchuk jogged in its socket or a GameCube
// pad's one bad transfer is not taken for somebody leaving, short enough that
// a controller really unplugged is let go of well inside CCoop's own wait.
// Scans are once per frame.
constexpr int kDeviceReleaseScans = 20;
// Per partner: consecutive scans the controller they were given has been missing.
int s_deviceAbsent[NUM_PLAYERS];
// How long player 1's controller may be gone before the game stops and waits
// for it.  Long enough that a dropped report, a remote that has gone to sleep
// and come back, or one that has just been switched on again is not a dead
// controller; short enough that the pause is not the player's problem for
// long.  Scans are once per frame.
constexpr int kLeadDeadScans = 180;
// Consecutive scans player 1's controller has been gone.
int s_leadAbsentScans;
// Per Wii Remote channel: when it first became playable, as a monotonic sequence
// number.  Player 1 is the earliest remote, not simply channel 0, so the remote
// connected first is the one that starts the game.  An order is kept through a
// bare-remote spell and dropped only when the remote has really gone.
u32 s_remoteOrder[WPAD_MAX_WIIMOTES];
u32 s_remoteOrderNext;
int s_remoteAbsent[WPAD_MAX_WIIMOTES];
bool s_leadChosen;
// Per GameCube port: the same, for the connection mask.
int s_gameCubeAbsent[4];
// Set from the Wii Remote power button's callback, which runs outside the game's
// thread, for WiiPadScan to act on.  See WiiPadPowerButtonQuits.
volatile bool s_remoteOff[WPAD_MAX_WIIMOTES];
// Per Wii Remote channel: how many scans it has been connected with nothing
// plugged into it, and whether whoever is pressing buttons on it has been told
// it needs something.  See noteBareRemote.
constexpr int kBareSettleScans = 60;
int s_bareScans[WPAD_MAX_WIIMOTES];
bool s_bareTold[WPAD_MAX_WIIMOTES];
// Per player: how much of the short buzz that says a controller has joined is
// left, in seconds.  See WiiPadJoinPulse.
constexpr float kJoinBuzzSeconds = 0.2f;
float s_joinBuzz[NUM_PLAYERS];

// Which player a pad slot belongs to: pad 0 is player 1, and the co-op slots
// follow in order -- PAD_COOP is the first partner, PAD_COOP2 the second.
// -1 for anything else (PAD2 is the engine's debug pad and is nobody's).
int
playerForPad(int padID)
{
	if(padID == 0)
		return PLAYER_ONE;
	if(padID >= PAD_COOP && padID < MAX_PADS)
		return PLAYER_TWO + (padID - PAD_COOP);
	return -1;
}

// The inverse, for the places that walk the players.
int
padForPlayer(int player)
{
	return player == PLAYER_ONE ? 0 : PAD_COOP + (player - PLAYER_TWO);
}

// --- Nunchuk flick-down jump -------------------------------------------------
// WiiPadScan measures the gesture and raises the player's pulse for exactly one
// frame; captureWiimote folds that into Square, the field JumpJustDown reads.
// A flick is a jolt in the Nunchuk's acceleration measured against the gravity
// it is already carrying, as a fraction of g.  Measuring the vector magnitude
// rather than one axis's per-frame delta is what makes it work in practice: a
// delta between two consecutive scans misses the peak whenever a scan lands
// between the flick and its return, which is why the old version felt janky and
// easy to miss.  The readings are libogc's calibrated g-forces (nunchuk.gforce)
// and not the raw counts beside them: those sit on a zero offset of about 512 an
// axis, and measured against that offset no flick can reach the threshold.  The
// settle window turns the rebound into "not armed yet" instead of a second,
// phantom jump.
//
// One detector per player, because each one is following the gravity its own
// Nunchuk is carrying: two remotes fed through one would read every sample as
// a jolt against the other hand's baseline.
struct FlickDetector
{
	bool  pulse;          // the one-frame result
	float gravity;        // slow |accel| at rest, about one g
	float gx, gy, gz;     // slow gravity vector: which way is down
	bool  settling;       // deaf while a flick rings down
	float settleT;
};
static FlickDetector s_flick[NUM_PLAYERS];
static const float kFlickGravityFollow = 0.04f;  // slow baseline follow, per scan
static const float kFlickFraction = 0.45f;       // a jolt must exceed ~45% of g: a firm flick, not a hard one
static const float kFlickRearmFraction = 0.30f;  // "settled" below ~30% of g, under the trigger so a rebound cannot re-fire
static const float kFlickSettleSec = 0.09f;      // stay deaf this long after a flick
static const float kFlickDownAlign = 0.55f;      // must still point into gravity: down-flick only
static const float kFlickMaxSaneG = 8.0f;        // past this the reading is not a reading

// The Nunchuk's lean is its gravity direction, not the acceleration a flick
// happens to add to it.  A low-pass keeps the lean steady through a flick and
// through ordinary hand shake, so a jump gesture cannot also yaw a helicopter
// or pitch the fire truck's hose.
struct LeanState
{
	bool seeded;
	float x, y, z;
};
static LeanState s_lean[NUM_PLAYERS];
static const float kLeanFollow = 0.10f;          // per scan; about a sixth of a second
static const float kLeanMinG = 0.70f;
static const float kLeanMaxG = 1.40f;

// --- the pointer as a crosshair ---------------------------------------------
// Standard aiming draws a crosshair at a fixed point and traces the shot through
// it, so aiming is steering the camera, and with the rate camera above that means
// pushing the pointer off centre and waiting for the view to get there.  With a
// gun out the pointer can do what it is best at: put the crosshair where it
// points.  The crosshair is two numbers on CCamera that the HUD draws at and the
// shot is traced through (CCamera::Find3rdPersonCrosshairRay), so setting them
// moves both, and the camera only has to turn when the player aims past the edge
// of a box around the middle of the screen, the way Metroid Prime 3 does it.
//
//   box         where the crosshair can go, as fractions of the screen.  Past it
//               the crosshair sits on the edge and the camera turns instead.  Three
//               sizes, picked on the controls page: a small one for players who
//               want the camera moving sooner, a large one for those who want to
//               aim with the pointer almost everywhere.
//   saturation  how far past the box, in half screen heights as above, the pointer
//               has to be for the full turn rate.
//   smoothing   the pointer jitters, and that would shake the crosshair, so it
//               follows through a low pass whose time constant shrinks with how
//               far it has to travel: heavy while the hand is nearly still,
//               almost none in a fast sweep.
//               tau = kAimSmoothTau/(1 + kAimSmoothGain*error)
constexpr float kAimDefaultX = 0.5f;	// CCamera::Init's resting crosshair
constexpr float kAimDefaultY = 0.5f;
// The field order matches the order the literals below are written in.  It used to
// be {left, right, top, bottom}, which is an easy trap: a box written as
// "top, bottom, left, right" and read as "left, right, top, bottom" still compiles,
// still looks centred, and silently swaps which axis gets the off-centre pair.
struct AimBox
{
	float top, bottom, left, right;
};
constexpr AimBox kAimBoxes[] = {
	// Both pairs are centred on 0.5, and that is the whole point of the box.  The
	// turn radius is the gap between a box edge and the screen edge, so a box that
	// sits off-centre gives one direction more room to reach full deflection than
	// the other: the roomier side saturates the rate curve and turns fast, the
	// other runs out of screen before it ever does and crawls.  Both axes have to
	// be centred or the same bug reappears on whichever one is not.
	//
	// THIS is the dead zone.  The box is how far the crosshair may roam before the
	// camera is asked to turn at all, so widening it pushes the turn onset towards
	// the screen edge and lets a swing of the wrist move the aim without moving the
	// view -- which is what "the dead zone feels too small" means.  kPointerDeadzone
	// below is a different, much smaller thing: how far past the box edge the
	// pointer has to be before the turn starts at all.  Every box is square, so
	// neither axis has an advantage over the other at any setting.
	{ 0.31f, 0.69f, 0.31f, 0.69f },	// small  (half-extent 0.19)
	{ 0.23f, 0.77f, 0.23f, 0.77f },	// medium (half-extent 0.27, the default)
	{ 0.14f, 0.86f, 0.14f, 0.86f },	// large  (half-extent 0.36)
};
// The box while the aim button is held.  One box cannot do both of its jobs: getting
// around wants the camera to start turning early, and lining up a shot wants it not to
// turn at all, because every small correction that crosses the edge drags the view
// along with it.  So holding Z opens the box out almost to the screen edge -- the view
// holds still and only the crosshair moves -- and letting go brings the player's own
// box back.  The view can still be turned with Z held, slowly, by pointing off the
// edge of the screen.
//
// Eased between the two rather than switched.  The pointer is often outside the small
// box and inside this one at the moment Z is released, and a switch would start the
// camera turning at whatever rate that distance asks for, all at once.
constexpr AimBox kAimBoxPrecise = { 0.06f, 0.94f, 0.06f, 0.94f };
constexpr float kAimPreciseTau = 0.12f;
// The smoothing below is the only response shaping the crosshair gets; the turn
// past the box edge is linear all the way to kPointerSaturation, shared with the
// plain rate camera so the two feel like the same instrument.
constexpr float kAimSmoothTau = 0.09f;
constexpr float kAimSmoothGain = 60.0f;

// --- what one scan leaves behind for the rest of the frame -------------------
// WiiPadScan fills these and everything below reads them, which is the whole
// reason it is a separate entry point; see WiiPad.h.
// The GameCube ports with a pad in them, a pad that stops answering counting as
// still there for kDeviceReleaseScans so one bad transfer does not move player 1.
uint32 s_connectedGameCubePads;
// The same ports as PAD_ScanPads last reported them, with no such grace: a pad
// that is not answering this scan has no buttons held, whatever the library kept
// of its last report.
uint32 s_gameCubeLive;
float s_pointerDt = 1.0f/60.0f;   // seeded so the first frame is not a special case
u64 s_pointerLastTime;

// The last rate the pointer asked for, kept so it can go on being applied while
// tracking is lost.  Stored per second rather than per frame: it outlives the
// frame it was measured in, and the frames it is replayed over are not the same
// length as that one.
float s_heldRateX;
float s_heldRateY;
float s_heldSeconds;

// Where the crosshair currently is, after smoothing, while the pointer owns it.
float s_aimX;
float s_aimY;
bool s_aimActive;
// Whether player 1 aims with the pointer at all.  Not on a Classic Controller:
// that hangs off a remote lying on the sofa, and its player aims with a stick.
bool s_leadPointerAims = true;

// The turn rate the camera is actually using, eased towards whatever the response
// curve asks for.  Shared by both pointer paths -- the aiming one and the plain
// rate camera -- because they are never active at the same time and because the
// two are meant to feel like the same instrument.  See applyTurnSpinUp.
float s_turnRate;

// How far the aim box has opened towards kAimBoxPrecise, 0 to 1.
float s_precise;

// --- carrying the reticle on past the edge of the sensor bar -----------------
// The remote stops being tracked the instant it leaves the bar's field, and the
// last known screen position says which edge it went through.  Replaying the last
// turn rate alone loses that: the camera keeps moving while the reticle sits
// still, so aiming dies silently and the player is told nothing.
//
// So the reticle is carried on in the direction it was already travelling and
// clamped to the edge it left through, which is both the physically honest guess
// and the legible one -- the dot visibly parks against the edge of the screen
// instead of vanishing.  Position is the raw target rather than the smoothed
// crosshair, so the velocity is the player's own and not the filter's.
static float s_lastTargetX;
static float s_lastTargetY;
// The reticle's own speed while it was still tracked, per second.  This is what
// the carry-on is seeded from, so it continues at exactly the rate the player was
// already seeing rather than at a rate invented from the hand.
static float s_ptrVelX;
static float s_ptrVelY;
// The carry-on itself: a velocity seeded from the above and left to bleed away,
// and the virtual position it has produced, clamped to the screen.
static float s_lostVelX;
static float s_lostVelY;
static float s_lostX;
static float s_lostY;
static bool s_lostActive;

// How fast that carried-on velocity bleeds away.  Per second, so a sweep coasts
// to a stop over a few frames instead of running at the edge forever.
static const float kLostCoastDecay = 0.35f;

int16
toAxis(float value, float sensitivity)
{
	if(value > 1.0f)
		value = 1.0f;
	if(value < -1.0f)
		value = -1.0f;
	return (int16)(value*kAxisFullScale*sensitivity);
}

void
setButton(int16 &field, bool down)
{
	if(down)
		field = 255;
}

float
clampDeadzone(float deadzone)
{
	// Written as a failed greater-than so a NaN out of the settings lands here
	// instead of propagating into every axis.
	if(!(deadzone > 0.0f))
		return 0.0f;
	if(deadzone > kMaximumDeadzone)
		return kMaximumDeadzone;
	return deadzone;
}

// Deadzone and rescale for a stick as a whole rather than for each of its axes
// on its own.  A per axis deadzone lets an axis through the moment it clears the
// threshold by itself, so a stick pushed nearly horizontally still leaks its
// small vertical component and the camera climbs while the player believes they
// are only panning.  Working from the magnitude also leaves the direction alone:
// only the length is rescaled, so a diagonal stays a diagonal instead of being
// bent towards the nearer axis.
void
applyDeadzone(float &x, float &y, float deadzone)
{
	const float magnitude = std::sqrt(x*x + y*y);
	if(magnitude <= deadzone || magnitude <= 0.0f){
		x = 0.0f;
		y = 0.0f;
		return;
	}

	// Movement starts at zero just outside the deadzone instead of jumping
	// straight to whatever fraction of full deflection the deadzone covers.
	float length = (magnitude - deadzone)/(1.0f - deadzone);
	if(length > 1.0f)
		length = 1.0f;
	const float scale = length/magnitude;
	x *= scale;
	y *= scale;
}

// Rescales a raw GameCube reading so that every point on the gate reaches full
// deflection, a diagonal notch as much as a cardinal one, with the direction
// left alone.  Dividing both axes by the cardinal reach instead treats the gate
// as a square: a diagonal notch only carries 55 counts per axis against the 87 a
// cardinal one carries, so the same physical travel reads about a fifth shorter
// once the stick is held off axis, and the camera turns visibly slower on the
// diagonals than it does straight up or sideways.
//
// The gate's radius in the direction being pushed needs no trigonometry.  The
// octagon's boundary, in the sector where one axis dominates, is
// corner*major + (range - corner)*minor = corner*range, so evaluating that left
// hand side against corner*range IS the deflection as a fraction of the gate.
void
normalizeGameCubeStick(float &x, float &y, float range, float corner)
{
	const float magnitude = std::sqrt(x*x + y*y);
	if(magnitude <= 0.0f)
		return;

	const float absX = std::fabs(x);
	const float absY = std::fabs(y);
	const float deflection = (corner*Max(absX, absY) +
		(range - corner)*Min(absX, absY))/(corner*range);

	const float scale = deflection/magnitude;
	x *= scale;
	y *= scale;
}

// libogc reports an expansion stick in polar form derived from a calibration
// block read during the expansion handshake, and that block is what goes wrong
// in practice: on a third party Classic Controller, or while the handshake is
// still in flight, centre/min/max come back as zeros and the polar pair is then
// either stuck at zero (the stick does nothing) or wildly out of range (the
// player walks in one direction forever).  So the polar values are used when
// they are sane and the raw position measured against the calibrated centre is
// the fallback.  The fallback also produces zero for a genuinely centred stick,
// which is why no "is the calibration broken" flag is needed anywhere.
void
readJoystick(const joystick_t &joystick, float &outX, float &outY)
{
	outX = 0.0f;
	outY = 0.0f;

	const float magnitude = joystick.mag > 1.0f ? 1.0f : joystick.mag;
	if(magnitude > 0.0f && std::isfinite(magnitude) && std::isfinite(joystick.ang)){
		const float radians = joystick.ang*kDegreesToRadians;
		outX = std::sin(radians)*magnitude;
		outY = std::cos(radians)*magnitude;
		return;
	}

	// A centre of zero means no calibration was ever read.  There is nothing to
	// measure against, so report centred rather than invent a direction.
	const int centerX = joystick.center.x;
	const int centerY = joystick.center.y;
	if(centerX == 0 && centerY == 0)
		return;

	// Half the calibrated travel, or the nominal counts when the calibration
	// block is obviously unusable.
	const float rangeX = joystick.max.x > joystick.min.x ?
		(joystick.max.x - joystick.min.x)*0.5f : 100.0f;
	const float rangeY = joystick.max.y > joystick.min.y ?
		(joystick.max.y - joystick.min.y)*0.5f : 100.0f;
	outX = ((float)joystick.pos.x - (float)centerX)/rangeX;
	outY = ((float)joystick.pos.y - (float)centerY)/rangeY;

	if(outX > 1.0f)
		outX = 1.0f;
	else if(outX < -1.0f)
		outX = -1.0f;
	if(outY > 1.0f)
		outY = 1.0f;
	else if(outY < -1.0f)
		outY = -1.0f;
}

struct StickAccumulator
{
	float leftX;
	float leftY;
	float rightX;
	float rightY;
};

// The joystick tuning the rest of the game already carries, read once per
// capture so every device merged into this pad is shaped the same way and the
// numbers live where the other backends already look for them.
struct StickSettings
{
	float leftDeadzone;
	float rightDeadzone;
	float leftSensitivityX;
	float leftSensitivityY;
	float rightSensitivityX;
	float rightSensitivityY;
};

StickSettings
currentStickSettings(void)
{
	StickSettings settings;
	settings.leftDeadzone = clampDeadzone(ControlsManager.m_lStickDeadzone);
	settings.rightDeadzone = clampDeadzone(ControlsManager.m_rStickDeadzone);
	settings.leftSensitivityX = ControlsManager.m_lStickSensX;
	settings.leftSensitivityY = ControlsManager.m_lStickSensY;
	settings.rightSensitivityX = ControlsManager.m_rStickSensX;
	settings.rightSensitivityY = ControlsManager.m_rStickSensY;
	return settings;
}

// The deadzone is applied per device, before the merge, because each one has its
// own idle noise: a Classic Controller resting off centre must not be able to
// push a GameCube pad that is genuinely centred past the threshold.
void
addStick(float x, float y, float deadzone, float &outX, float &outY)
{
	applyDeadzone(x, y, deadzone);
	outX += x;
	outY += y;
}

// PAD_ScanPads() returns the mask of channels whose status came back without
// error, so it is a real connected test.  Guessing presence from stick
// deflection instead lets an idle pad resting a couple of counts off centre
// claim every frame.
bool
playerInVehicle(void)
{
	CPlayerPed *ped = FindPlayerPed();
	return ped != nil && ped->bInVehicle;
}

// The ped a pad drives, which is not always the one in focus any more.
CPlayerPed *
padPlayer(int padID)
{
	const int player = playerForPad(padID);
	if(player < 0)
		return nil;
	return CCoop::GetPlayerPed(player);
}

bool
captureGameCube(int channel, uint32 connectedMask, CControllerState &state,
	StickAccumulator &sticks, const StickSettings &settings)
{
	if((connectedMask & (1 << channel)) == 0)
		return false;

	const u16 buttons = PAD_ButtonsHeld(channel);

	// Face buttons: A=Cross, B=Circle, X=Square, Y=Triangle.  In v3, A is the gas
	// (Cross, the "commit" button) and B the fire (Circle, the "shoot" button).
	// Same field layout the Wiimote gets, so the Mode 0 rebinds read the same
	// whichever pad is in hand.
	setButton(state.Circle, buttons & PAD_BUTTON_B);   // B: fire (foot) / fire+drive-by (car)
	setButton(state.Cross, buttons & PAD_BUTTON_A);    // A: enter+sprint (foot) / gas (car)
	setButton(state.Square, buttons & PAD_BUTTON_X);   // X: jump
	setButton(state.Triangle, buttons & PAD_BUTTON_Y); // Y: exit vehicle
	setButton(state.Start, buttons & PAD_BUTTON_START);

	// L is the brake (RightShoulder1), Z the horn (LeftShoulder1), R the radio --
	// and, on foot, crouch, which reads the same field (CPad::DuckJustDown).
	//
	// Not while Z and R are held together, which is the camera button below: the
	// chord would otherwise honk, change the station and crouch every time it was
	// pressed.  Only while the view is shared, as for the camera button itself.  The
	// first of the two to go down is still a horn or a crouch for the frame or two
	// before the other arrives; that cannot be told from a press of its own.
	const bool cameraChord = CCoop::PairActive() && (buttons & PAD_TRIGGER_Z) && (buttons & PAD_TRIGGER_R);
	setButton(state.RightShoulder1, buttons & PAD_TRIGGER_L);
	setButton(state.LeftShoulder1, (buttons & PAD_TRIGGER_Z) && !cameraChord);
	setButton(state.LeftShock, (buttons & PAD_TRIGGER_R) && !cameraChord);

	// The camera button, which is couch co-op's: the shared camera's framing and a
	// partner's claim on it both read Select (CycleCameraModeUpJustDown), and every
	// button on this pad already has a job.  So it is Z and R together.  L and R
	// would be the obvious pair, but L is the brake and the aim and is held for long
	// stretches, so every touch of the radio while braking would have cycled the
	// camera; Z is the horn, and on foot only picks things up and recentres the
	// camera, so it is the button least likely to be down at the time.  Only while
	// two players share the camera: for a lone player there has never been a camera
	// button on this pad, and a chord that is also horn and radio must not start
	// changing their view.
	setButton(state.Select, cameraChord);

	const bool dpadLeft = (buttons & PAD_BUTTON_LEFT) != 0;
	const bool dpadRight = (buttons & PAD_BUTTON_RIGHT) != 0;
	const bool dpadDown = (buttons & PAD_BUTTON_DOWN) != 0;
	const bool dpadUp = (buttons & PAD_BUTTON_UP) != 0;
	if(!FrontEndMenuManager.m_bMenuActive){
		// vehicle cluster
		setButton(state.LeftShoulder2, dpadLeft || dpadUp);
		setButton(state.RightShoulder2, dpadRight || dpadUp);
		setButton(state.DPadDown, dpadDown);
		setButton(state.RightShock, dpadUp);
	}else{
		setButton(state.DPadUp, dpadUp);
		setButton(state.DPadDown, dpadDown);
		setButton(state.DPadLeft, dpadLeft);
		setButton(state.DPadRight, dpadRight);
	}

	// PAD_Stick* report raw counts offset from the calibrated origin, so the gate
	// is normalised away before anything else looks at them.  Their Y grows
	// upwards while the game's grows down the screen; the octagon is symmetric
	// about both axes, so flipping it first costs nothing.
	float x = PAD_StickX(channel);
	float y = -PAD_StickY(channel);
	normalizeGameCubeStick(x, y, kGameCubeStickRange, kGameCubeStickCorner);
	addStick(x, y, settings.leftDeadzone, sticks.leftX, sticks.leftY);

	x = PAD_SubStickX(channel);
	y = -PAD_SubStickY(channel);
	normalizeGameCubeStick(x, y, kGameCubeSubStickRange, kGameCubeSubStickCorner);
	addStick(x, y, settings.rightDeadzone, sticks.rightX, sticks.rightY);
	return true;
}

// WPAD_Probe is the supported "what is plugged into this channel" query and is
// consulted in preference to exp.type, which only describes the last data report
// that arrived: around a hot plug, or while a handshake is still in flight, it
// can read NONE with an expansion very much attached.  Neither query gets to veto
// the other, so a probe that fails for a single frame cannot silence the pad.
u32
probeExpansion(int channel, const WPADData &data)
{
	u32 expansion = WPAD_EXP_NONE;
	if(WPAD_Probe(channel, &expansion) != WPAD_ERR_NONE)
		expansion = WPAD_EXP_NONE;
	if(expansion == WPAD_EXP_NONE)
		expansion = (u32)data.exp.type;
	return expansion;
}


void
captureClassic(const WPADData &data, CControllerState &state,
	StickAccumulator &sticks, const StickSettings &settings)
{
	const u32 buttons = data.btns_h;

	// Same v3 field layout as the Wiimote and the GameCube pad, so the Mode 0
	// rebinds read the same whichever pad is in hand.  Physical A is the gas
	// (Cross, the "commit" button) and B the fire (Circle, the "shoot" button),
	// L the brake (RightShoulder1), R the horn (LeftShoulder1), ZL the radio and,
	// on foot, crouch (both read LeftShock, as the GameCube pad's R does), and the
	// D-pad the vehicle cluster when it has two sticks of its own to walk with.
	setButton(state.Cross, buttons & WPAD_CLASSIC_BUTTON_A);    // A: enter+sprint (foot) / gas (car)
	setButton(state.Circle, buttons & WPAD_CLASSIC_BUTTON_B);   // B: fire (foot) / fire+drive-by (car)
	setButton(state.Square, buttons & WPAD_CLASSIC_BUTTON_Y);   // Y: jump
	setButton(state.Triangle, buttons & WPAD_CLASSIC_BUTTON_X); // X: exit vehicle
	setButton(state.RightShoulder1, buttons & WPAD_CLASSIC_BUTTON_FULL_L); // L: brake
	setButton(state.LeftShoulder1, buttons & WPAD_CLASSIC_BUTTON_FULL_R);  // R: horn
	setButton(state.LeftShock, buttons & WPAD_CLASSIC_BUTTON_ZL);          // ZL: radio (car) / crouch (foot)
	setButton(state.Start, buttons & WPAD_CLASSIC_BUTTON_PLUS);
	setButton(state.Select, buttons & WPAD_CLASSIC_BUTTON_MINUS);

	if(!FrontEndMenuManager.m_bMenuActive){
		// Two sticks of their own walk and steer, so the D-pad is free to be the
		// vehicle cluster whenever it is not driving a menu.
		const bool dpadLeft = (buttons & WPAD_CLASSIC_BUTTON_LEFT) != 0;
		const bool dpadRight = (buttons & WPAD_CLASSIC_BUTTON_RIGHT) != 0;
		const bool dpadDown = (buttons & WPAD_CLASSIC_BUTTON_DOWN) != 0;
		const bool dpadUp = (buttons & WPAD_CLASSIC_BUTTON_UP) != 0;
		setButton(state.LeftShoulder2, dpadLeft || dpadUp);
		setButton(state.RightShoulder2, dpadRight || dpadUp);
		setButton(state.DPadDown, dpadDown);
		setButton(state.RightShock, dpadUp);
	}else{
		setButton(state.DPadUp, buttons & WPAD_CLASSIC_BUTTON_UP);
		setButton(state.DPadDown, buttons & WPAD_CLASSIC_BUTTON_DOWN);
		setButton(state.DPadLeft, buttons & WPAD_CLASSIC_BUTTON_LEFT);
		setButton(state.DPadRight, buttons & WPAD_CLASSIC_BUTTON_RIGHT);
	}

	// readJoystick already normalises to -1..1 with +Y upwards, so only the sign
	// of Y has to be turned around to match the screen.
	const classic_ctrl_t &classic = data.exp.classic;
	float x, y;
	readJoystick(classic.ljs, x, y);
	addStick(x, -y, settings.leftDeadzone, sticks.leftX, sticks.leftY);
	readJoystick(classic.rjs, x, y);
	addStick(x, -y, settings.rightDeadzone, sticks.rightX, sticks.rightY);
}

// The Wiimote itself, and the Nunchuk when one is attached.  Only the forward
// grip is supported -- the remote pointed at the screen, D-pad under the thumb,
// B trigger under the index finger -- because that is the grip the pointer needs
// and the pointer is what stands in for the right stick.  Held sideways the
// D-pad would be rotated a quarter turn and the pointer unusable, which is a
// different mapping rather than the same one with a caveat.
void
captureWiimote(int padID, const WPADData &data, u32 expansion, CControllerState &state,
	StickAccumulator &sticks, const StickSettings &settings)
{
	const u32 buttons = data.btns_h;
	const bool hasNunchuk = expansion == WPAD_EXP_NUNCHUK;
	// This pad's own player: 1 is jump on foot and the radio in a car, and with
	// several players one can be in a car while another is not.
	CPlayerPed *player = padPlayer(padID);
	const bool inCar = player != nil && player->bInVehicle;
	const bool flickPulse = s_flick[playerForPad(padID)].pulse;

	const bool dpadLeft = (buttons & WPAD_BUTTON_LEFT) != 0;
	const bool dpadRight = (buttons & WPAD_BUTTON_RIGHT) != 0;
	const bool dpadDown = (buttons & WPAD_BUTTON_DOWN) != 0;
	const bool dpadUp = (buttons & WPAD_BUTTON_UP) != 0;

	// v3 layout, Wiimote + Nunchuk:
	//   A  enter vehicle / sprint (foot)   accelerate (car)      <- the "commit" button
	//   B  fire (foot)                    fire, drive-by, car gun (car)  <- "shoot"
	//   Z  -- (the pointer aims)         brake and reverse (car)
	//   1  jump (foot)                    radio (car)
	//   2  --                             exit vehicle (car)
	//   C  --                             horn (car)
	//   D-pad   cycle weapon / look behind / crouch (foot)
	//           handbrake / look L-R / look behind (car)
	//   +  pause (always)
	//   -  camera mode (foot)
	//   flick  jump; HOME is the system menu, not the game
	// The Nunchuk is required: the stick does all movement, so without one there is
	// nothing to walk or steer with.  Rather than pretend a bare Wiimote works, the
	// D-pad is always the cluster in-game and the boot screen blocks until a
	// Nunchuk is plugged in (or a Classic Controller or GameCube pad, which bring
	// sticks of their own, takes over).  In the menus the D-pad goes back to being
	// a D-pad.
	const bool dpadIsCluster = !FrontEndMenuManager.m_bMenuActive;

	setButton(state.Circle, buttons & WPAD_BUTTON_B);   // B: fire (foot) / fire+drive-by (car)
	setButton(state.Cross, buttons & WPAD_BUTTON_A);    // A: enter+sprint (foot) / gas (car)
	setButton(state.Triangle, buttons & WPAD_BUTTON_2); // 2: exit vehicle
	// Jump has two triggers: the Nunchuk flick (measured in WiiPadScan) or the 1
	// button on foot.  The flick alone proved janky and easy to miss in testing,
	// so 1 is the reliable way in -- on foot 1 is otherwise idle, and in a car 1 is
	// the radio and deliberately does not jump.  Both feed the one Square pulse
	// JumpJustDown reads, so a jump is a jump whichever you use.
	const bool jumpByOne = (buttons & WPAD_BUTTON_1) && !inCar;
	setButton(state.Square, flickPulse || jumpByOne);

	// The radio and crouch read the same field, LeftShock (ChangeStationJustDown
	// and DuckJustDown), so the field follows the context: 1 in a car, where it is
	// the radio, and D-pad down on foot, where it crouches.  D-pad down is the
	// handbrake in a car and nothing else on foot -- walking and the scope no
	// longer read it -- and 1 on foot is jump.  1 used to set this field on foot as
	// well, so it crouched whenever a jump could not start (a heavy weapon out,
	// mid-attack), and the Wiimote had no crouch of its own.  Sniper scope entry
	// already comes from the aim button (Z, which feeds RightShoulder1), so 1 is not
	// needed for that either.
	setButton(state.LeftShock, inCar ? (buttons & WPAD_BUTTON_1) != 0 : (dpadIsCluster && dpadDown));
	// - is the camera mode on foot (the engine only reads it for a pedestrian
	// camera, so it is simply dead in a car).  Pause is + (the Wii menu button)
	// and is unconditional; HOME is left alone so the console's own HOME opens
	// the system menu instead of fighting an in-game handler.
	setButton(state.Select, buttons & WPAD_BUTTON_MINUS);
	setButton(state.Start, buttons & WPAD_BUTTON_PLUS);

	if(dpadIsCluster){
		// Left/right: weapon cycle on foot (LeftShoulder2 / RightShoulder2), and
		// the same two fields are what the engine reads as look left / right in a
		// car. Up is look behind, which in a car is those same two fields held
		// together, so it sets both. Down is the handbrake on its own field.
		setButton(state.LeftShoulder2, dpadLeft || dpadUp);
		setButton(state.RightShoulder2, dpadRight || dpadUp);
		setButton(state.DPadDown, dpadDown);
		// Look behind on foot reads RightShock, which nothing else uses now.
		setButton(state.RightShock, dpadUp);
	}else{
		// Menus only: the D-pad navigates as a D-pad.
		setButton(state.DPadUp, dpadUp);
		setButton(state.DPadDown, dpadDown);
		setButton(state.DPadLeft, dpadLeft);
		setButton(state.DPadRight, dpadRight);
	}

	if(!hasNunchuk)
		return;

	// libogc reports the expansion's buttons twice: merged into the Wiimote mask
	// (WPAD_NUNCHUK_BUTTON_* are the low bits shifted up by 16) and in the
	// expansion struct's own byte.  Either is normally enough; taking both costs
	// one OR and removes a whole class of "works on my Wiimote" difference.
	const nunchuk_t &nunchuk = data.exp.nunchuk;
	setButton(state.RightShoulder1, (buttons & WPAD_NUNCHUK_BUTTON_Z) ||
		(nunchuk.btns_held & NUNCHUK_BUTTON_Z));   // Z: brake and reverse
	setButton(state.LeftShoulder1, (buttons & WPAD_NUNCHUK_BUTTON_C) ||
		(nunchuk.btns_held & NUNCHUK_BUTTON_C));    // C: horn

	float x, y;
	readJoystick(nunchuk.js, x, y);
	addStick(x, -y, settings.leftDeadzone, sticks.leftX, sticks.leftY);
}

// Shared turn-rate response.  `magnitude` is how far the pointer sits from the
// aim point (the screen centre, or the edge of the aim box), in the normalised
// half-height units the callers use.  The response is LINEAR in how far outside
// the dead zone that is, up to kPointerSaturation; the note in the body says why.
// Once the pointer is off the sensor the rate is capped at
// kPointerOffScreenMaxFrac of the maximum rather than running away, so a lost
// remote cannot spin the view.
// Returns the scalar turn rate (0 when inside the dead zone).
float
pointerTurnRate(float magnitude, bool offScreen)
{
	if(magnitude <= kPointerDeadzone)
		return 0.0f;
	float t = (magnitude - kPointerDeadzone)/(kPointerSaturation - kPointerDeadzone);
	if(t > 1.0f)
		t = 1.0f;
	if(offScreen && t > kPointerOffScreenMaxFrac)
		t = kPointerOffScreenMaxFrac;
	// Linear, and settled by measurement rather than by argument.  This was a
	// player-selectable curve for one build, offering linear, quadratic and a
	// blend; the answer on real hardware was that SMALL box with LINEAR is what
	// feels best, so the setting is gone and this is the curve.
	//
	// Which is the more interesting half of that answer.  SMALL wins because a
	// smaller box leaves more travel outside it for the ramp to use: half-extent
	// 0.19 instead of 0.27, so with the halved dead zone only 0.30 of the travel is
	// dead rather than 0.49.  LINEAR wins because a constant slope means an equal
	// move always turns the same amount, and that predictability is worth more
	// than the fine placement the curved ramps bought -- at least with a pointer,
	// where the reticle itself already provides the precision and the camera does
	// not need to.
	//
	// The curves are one expression away if that ever stops being true: t*t for
	// fine-at-the-edge, t*t*(2.0f - t) to keep the flat start and recover the
	// mid-range.
	return kPointerRatePerSec*t;
}

// How long the turn rate takes to catch up with what the ramp is asking for.
// Time based, not per frame, so it behaves the same if the frame rate moves.
constexpr float kTurnSpinUpTau = 0.06f;

// The rate the camera is actually turning at, as opposed to the rate the response
// curve is asking for.  Eased towards the target so that arriving at a speed is
// a movement rather than a step.
//
// The step it replaces was a real part of the coarseness, and not a small one: the
// camera used to go from stationary to the full rate the ramp allowed inside a
// single frame, so clearing the dead zone by one pixel was the difference between
// a still camera and a moving one.  With the whole speed range living in about 55
// pixels of travel, most of the time was spent slamming between two speeds.
//
// Eased on the way up and NOT on the way down, which is deliberate.  A spin-down
// would keep the camera drifting after the player had stopped asking for it, and
// a camera that will not stop where you told it to is a worse complaint than one
// that starts a touch softly.  Coming to a halt is instant; getting going is not.
float
applyTurnSpinUp(float targetRate)
{
	if(targetRate <= 0.0f){
		s_turnRate = 0.0f;
		return 0.0f;
	}
	if(targetRate <= s_turnRate){
		// Falling, or unchanged: track it directly so the camera can stop.
		s_turnRate = targetRate;
		return s_turnRate;
	}
	const float follow = 1.0f - std::exp(-s_pointerDt/kTurnSpinUpTau);
	s_turnRate += (targetRate - s_turnRate)*follow;
	return s_turnRate;
}

// Whether the pointer has left the sensor bar (its position is outside the
// screen).  Such a pointer is clamped to the edge for aiming but still steers,
// at a capped rate.
inline bool
pointerOffScreen(const WPADData &data)
{
	return data.ir.x < 0 || data.ir.y < 0 ||
		data.ir.x > RsGlobal.maximumWidth || data.ir.y > RsGlobal.maximumHeight;
}

// Offset from the centre of the screen turned into a turn rate, in the units
// CPad::GetMouseX and GetMouseY are read in, PER SECOND -- the caller decides
// how long to apply it for, which is what lets the rate outlive the frame it was
// measured in when tracking drops out.  Returns false when the pointer is inside
// the dead zone, which is what leaves the sticks in charge of the camera while
// the player is not aiming anywhere in particular.
bool
irPointerRate(const WPADData &data, float &outX, float &outY)
{
	const float width = (float)RsGlobal.maximumWidth;
	const float height = (float)RsGlobal.maximumHeight;
	if(width <= 0.0f || height <= 0.0f)
		return false;

	// Normalise BOTH axes by half the HEIGHT, not by each axis' own half extent.
	// Dividing x by w/2 and y by h/2 stretches the vector horizontally, so a
	// pointer 45 degrees up and right would not turn the camera 45 degrees up and
	// right, and matching the direction at every angle is the whole point.  The
	// cost is that the maximum yaw rate arrives about three quarters of the way
	// to the left and right edges rather than at the edge itself, which given
	// kPointerSaturation is no cost at all.
	const float half = height*0.5f;
	const float unitX = (data.ir.x - width*0.5f)/half;
	const float unitY = (data.ir.y - height*0.5f)/half;

	// Radial dead zone, not a per axis one.  A square dead zone lets a pointer
	// inside it on X but outside on Y turn the camera straight up, which is the
	// "near the middle it only moves vertically" complaint.
	const float magnitude = std::sqrt(unitX*unitX + unitY*unitY);
	const float rate = applyTurnSpinUp(pointerTurnRate(magnitude, pointerOffScreen(data)));
	if(rate <= 0.0f)
		return false;

	// The unit direction comes from the raw vector, so only the SPEED goes
	// through the response.  Curving each axis on its own would bend diagonals
	// towards the nearer axis, the same directional error the normalisation
	// above avoids.
	outX = (unitX/magnitude)*rate;
	outY = (unitY/magnitude)*rate*kPointerPitchScale;
	return true;
}

// Ends any hold in progress, so a rate that was being replayed while tracking
// was lost cannot survive into whatever the pointer does next.
void
stopPointerHold(void)
{
	s_heldRateX = 0.0f;
	s_heldRateY = 0.0f;
	s_heldSeconds = kPointerHoldSeconds;
}

// Whether the pointer should be moving the crosshair this frame: a gun out whose
// crosshair the HUD shows (the same test as Hud.cpp), in the Standard method, and
// the option on.  Everything else keeps the fixed crosshair and the rate camera.
bool
pointerAimWanted(void)
{
	if(!WiiPointerAimEnabled || !CCamera::m_bUseMouse3rdPerson)
		return false;
	CPlayerPed *player = FindPlayerPed();
	// Getting in or out of a car is excluded because the camera is mid-hand-over
	// there.  Driving sits behind its own switch, AIM IN CAR: with it on the camera
	// code gives vehicles the one car camera that reads the pointer (see
	// WiiPointerAimInCar and CCamera::UseFreeCarCam), and with it off the stock car
	// camera never looks at the pointer at all.
	if(player == nullptr ||
	   player->m_nPedState == PED_ENTER_CAR || player->m_nPedState == PED_CARJACK)
		return false;
	if(player->bInVehicle && !WiiAimInCar)
		return false;
	// No weapon required.  The crosshair follows the pointer whether or not a gun
	// is out, so the pointer position is always visible (the HUD draws a small dot
	// when unarmed) and the shot ray keeps tracing through the same point.  The
	// weapon used to gate this, which is why there was nothing to aim with until
	// you drew a gun.
	return true;
}

// Gives the crosshair back to the game.
void
releaseCrosshair(void)
{
	// So the next time the pointer takes the crosshair it starts from a standstill
	// and eases up, rather than inheriting whatever speed it was released at.  On
	// the hand-over only: this runs every frame the pointer is NOT aiming, which is
	// exactly when the plain rate camera is using s_turnRate, and zeroing it here
	// each frame held that camera to the first step of its spin-up for good.
	if(s_aimActive)
		s_turnRate = 0.0f;
	s_aimActive = false;
	s_precise = 0.0f;
	CCamera::m_f3rdPersonCHairMultX = kAimDefaultX;
	CCamera::m_f3rdPersonCHairMultY = kAimDefaultY;
}

// Moves a reticle toward a target position through the jitter filter.  It
// starts on the target when the pointer first takes it over, rather than gliding
// there from wherever it was left.
void
smoothReticle(float &aimX, float &aimY, bool &active, float targetX, float targetY)
{
	if(!active){
		aimX = targetX;
		aimY = targetY;
		active = true;
	}else{
		const float errorX = targetX - aimX;
		const float errorY = targetY - aimY;
		const float error = std::sqrt(errorX*errorX + errorY*errorY);
		const float tau = kAimSmoothTau/(1.0f + kAimSmoothGain*error);
		const float follow = 1.0f - std::exp(-s_pointerDt/tau);
		aimX += errorX*follow;
		aimY += errorY*follow;
	}
}

// Player 1's reticle is the camera's crosshair: the HUD draws at it and, out of
// couch co-op, the shot is traced through it.
void
steerCrosshair(float targetX, float targetY)
{
	smoothReticle(s_aimX, s_aimY, s_aimActive, targetX, targetY);
	CCamera::m_f3rdPersonCHairMultX = s_aimX;
	CCamera::m_f3rdPersonCHairMultY = s_aimY;
	// In couch co-op each player aims at their own reticle rather than along
	// the camera, and this is how CCoop learns where player 1's is.  Reported
	// only from here, so a pointer nobody is aiming with goes quiet and CCoop
	// lets that player's aim lapse.  Nor from the remote behind a Classic
	// Controller: a glimpse of the sensor bar from the sofa cushions would
	// outrank the stick its player is aiming with.
	if(s_leadPointerAims)
		CCoop::ReportPointer(PLAYER_ONE, s_aimX, s_aimY);
}

// Each partner's reticle.  There is no camera for it to turn and no crosshair
// of the engine's for it to be, so it is only ever this: where their remote is
// pointing, smoothed, handed to CCoop.
float s_partnerAimX[NUM_PLAYERS];
float s_partnerAimY[NUM_PLAYERS];
bool s_partnerAimActive[NUM_PLAYERS];
float s_partnerAimLost[NUM_PLAYERS];

void
capturePartnerPointer(int player, const WPADData &data, u32 expansion)
{
	const float width = (float)RsGlobal.maximumWidth;
	const float height = (float)RsGlobal.maximumHeight;
	// A Classic Controller hangs off a remote that is lying on the sofa; its
	// player aims with the right stick, which CCoop reads off the pad itself.
	if(!WiiPointerAimEnabled || !CCoop::PairActive() || FrontEndMenuManager.m_bMenuActive ||
	   expansion == WPAD_EXP_CLASSIC || width <= 0.0f || height <= 0.0f){
		s_partnerAimActive[player] = false;
		return;
	}
	if(!data.ir.valid){
		// Off the sensor bar.  Say nothing, and after a moment forget where it
		// was, so that coming back is a jump to the new place and not a glide
		// across the screen from the old one.
		s_partnerAimLost[player] += s_pointerDt;
		if(s_partnerAimLost[player] > 0.25f)
			s_partnerAimActive[player] = false;
		return;
	}
	s_partnerAimLost[player] = 0.0f;
	float x = data.ir.x/width;
	float y = data.ir.y/height;
	x = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
	y = y < 0.0f ? 0.0f : (y > 1.0f ? 1.0f : y);
	smoothReticle(s_partnerAimX[player], s_partnerAimY[player], s_partnerAimActive[player], x, y);
	CCoop::ReportPointer(player, s_partnerAimX[player], s_partnerAimY[player]);
}

// A Wii Remote that is connected and reporting.
bool
wiimoteReady(int channel, u32 &expansion)
{
	WPADData *data = WPAD_Data(channel);
	if(data == nullptr || data->err != WPAD_ERR_NONE)
		return false;
	expansion = probeExpansion(channel, *data);
	return true;
}

// Whether a controller that has been given to a partner is there and playable.
bool
devicePresent(const PadDevice &device)
{
	if(device.kind == PadDevice::GAMECUBE)
		return (s_connectedGameCubePads & (1 << device.channel)) != 0;
	if(device.kind == PadDevice::WIIMOTE){
		u32 expansion = WPAD_EXP_NONE;
		return wiimoteReady(device.channel, expansion) &&
		       (expansion == WPAD_EXP_NUNCHUK || expansion == WPAD_EXP_CLASSIC);
	}
	return false;
}

// Whether some partner already has this controller.
bool
partnerHas(PadDevice::Kind kind, int channel)
{
	for(int player = PLAYER_TWO; player < NUM_PLAYERS; player++){
		if(s_devices[player].kind == kind && s_devices[player].channel == channel)
			return true;
	}
	return false;
}

// Gives a controller to the first partner slot with nobody in it.
void
givePartnerDevice(PadDevice::Kind kind, int channel)
{
	for(int player = PLAYER_TWO; player < NUM_PLAYERS; player++){
		if(s_devices[player].kind != PadDevice::NONE)
			continue;
		s_devices[player].kind = kind;
		s_devices[player].channel = channel;
		s_deviceAbsent[player] = 0;
		return;
	}
}

// A Wii Remote with nothing plugged into it never becomes a player, and it said
// nothing about why: someone picks one up, presses A and nothing happens.  So the
// first time a button goes down on one -- once it has been connected for a second,
// since a Nunchuk is reported a few frames after its remote and a press in that
// gap is not a bare remote's -- the co-op layer puts a line on the screen.  Once
// per connection; it is told again if the remote goes away and comes back, or a
// Nunchuk is plugged in and pulled out.  Only with co-op switched on and a game
// running: out of it nobody is waiting to join.
void
noteBareRemote(int channel)
{
	if(s_bareScans[channel] < kBareSettleScans)
		s_bareScans[channel]++;
	if(s_bareTold[channel] || s_bareScans[channel] < kBareSettleScans)
		return;
	if(!CCamera::bWiiCoopCamera || FrontEndMenuManager.m_bGameNotLoaded || FrontEndMenuManager.m_bMenuActive)
		return;
	// HOME is the console's, not a press at the game.
	const u32 pressed = WPAD_ButtonsDown(channel) & (WPAD_BUTTON_A | WPAD_BUTTON_B |
		WPAD_BUTTON_1 | WPAD_BUTTON_2 | WPAD_BUTTON_PLUS | WPAD_BUTTON_MINUS |
		WPAD_BUTTON_UP | WPAD_BUTTON_DOWN | WPAD_BUTTON_LEFT | WPAD_BUTTON_RIGHT);
	if(pressed == 0)
		return;
	s_bareTold[channel] = true;
	CCoop::Notify("WII_NNK");
}

void
resolveDevices(void)
{
	// First note who has arrived and in what order.  A remote that is already
	// connected on the first scan is ordered there; one connected later goes
	// behind it.  This is what decides player 1, rather than WPAD channel 0: a
	// remote left on from the previous play used to own that channel and keep
	// the first slot even when somebody else connected first this time.
	bool playable[WPAD_MAX_WIIMOTES] = { false };
	bool anyRemote = false;
	for(int channel = 0; channel < WPAD_MAX_WIIMOTES; channel++){
		u32 expansion = WPAD_EXP_NONE;
		const bool ready = wiimoteReady(channel, expansion);
		if(ready)
			anyRemote = true;
		playable[channel] = ready &&
			(expansion == WPAD_EXP_NUNCHUK || expansion == WPAD_EXP_CLASSIC);
		if(playable[channel]){
			s_remoteAbsent[channel] = 0;
			if(s_remoteOrder[channel] == 0)
				s_remoteOrder[channel] = ++s_remoteOrderNext;
		}else if(ready){
			// A bare remote is still connected.  Its order is kept so that
			// plugging the Nunchuk back in does not make it a new arrival.
			s_remoteAbsent[channel] = 0;
		}else if(++s_remoteAbsent[channel] > kDeviceReleaseScans){
			s_remoteOrder[channel] = 0;
			s_remoteAbsent[channel] = 0;
		}
	}
	if(!anyRemote){
		// Everybody has gone.  The next remote to connect is player 1 again,
		// which is what makes a fresh play start with the controller picked up
		// first rather than the one that led the last one.
		for(int channel = 0; channel < WPAD_MAX_WIIMOTES; channel++){
			s_remoteOrder[channel] = 0;
			s_remoteAbsent[channel] = 0;
		}
		s_remoteOrderNext = 0;
		s_leadChosen = false;
	}

	// Debug aid (coop-debug worktree only): what each WPAD channel reports,
	// at most every two seconds.
	{
		static u64 s_dbgNext;
		const u64 now = gettime();
		if(ticks_to_millisecs(now - s_dbgNext) >= 2000){
			s_dbgNext = now;
			for(int channel = 0; channel < WPAD_MAX_WIIMOTES; channel++){
				u32 expansion = WPAD_EXP_NONE;
				const bool ready = wiimoteReady(channel, expansion);
				WiiTraceReport("WII pad dbg: ch%d ready=%d exp=%u playable=%d gc=0x%x\n",
				               channel, ready ? 1 : 0, expansion,
				               playable[channel] ? 1 : 0, s_connectedGameCubePads);
			}
		}
	}

	// Player 1: the GameCube pad in port 1, or the first playable Wii Remote to
	// arrive.  Once a remote is chosen, player 1 keeps that channel while it is
	// around, so a partner joining later cannot take their character.
	if(s_connectedGameCubePads & 1){
		s_devices[PLAYER_ONE].kind = PadDevice::GAMECUBE;
		s_devices[PLAYER_ONE].channel = 0;
		s_leadChosen = false;
	}else{
		if(!s_leadChosen || s_devices[PLAYER_ONE].kind != PadDevice::WIIMOTE){
			int first = -1;
			u32 firstOrder = 0;
			for(int channel = 0; channel < WPAD_MAX_WIIMOTES; channel++){
				if(!playable[channel] || s_remoteOrder[channel] == 0)
					continue;
				if(first < 0 || s_remoteOrder[channel] < firstOrder){
					first = channel;
					firstOrder = s_remoteOrder[channel];
				}
			}
			s_devices[PLAYER_ONE].kind = PadDevice::WIIMOTE;
			s_devices[PLAYER_ONE].channel = first >= 0 ? first : WPAD_CHAN_0;
			s_leadChosen = first >= 0;
		}
	}
	const PadDevice lead = s_devices[PLAYER_ONE];

	// A partner keeps the controller they were given for as long as it is
	// there.  Slots used to be dealt out afresh every scan in connection order,
	// so one remote dropping out slid everyone behind it up a place: player 3's
	// hands were on player 2's character, and player 4 was removed for leaving
	// while still playing.  Now a controller that goes quiet leaves its slot
	// waiting, and gives it up only after kDeviceReleaseScans.  Whatever player
	// 1 has taken is not a partner's.
	for(int player = PLAYER_TWO; player < NUM_PLAYERS; player++){
		PadDevice &device = s_devices[player];
		if(device.kind == PadDevice::NONE)
			continue;
		bool release = false;
		if(device.kind == lead.kind && device.channel == lead.channel)
			release = true;
		else if(devicePresent(device))
			s_deviceAbsent[player] = 0;
		else if(++s_deviceAbsent[player] > kDeviceReleaseScans)
			release = true;
		if(release){
			device.kind = PadDevice::NONE;
			device.channel = 0;
			s_deviceAbsent[player] = 0;
		}
	}

	// Then whoever has turned up: the remaining GameCube pads in port order,
	// then the Wii Remotes player 1 is not holding, in the order they arrived,
	// each into the first free slot.  A remote only counts with something to
	// walk with plugged into it -- the same rule the boot screen holds player 1
	// to -- which also means a remote left on the table does not put a player in
	// the game.
	for(int port = 1; port < 4; port++){
		if((s_connectedGameCubePads & (1 << port)) && !partnerHas(PadDevice::GAMECUBE, port))
			givePartnerDevice(PadDevice::GAMECUBE, port);
	}
	bool claimed[WPAD_MAX_WIIMOTES] = { false };
	if(lead.kind == PadDevice::WIIMOTE && lead.channel >= 0 && lead.channel < WPAD_MAX_WIIMOTES)
		claimed[lead.channel] = true;
	for(int slot = 0; slot < WPAD_MAX_WIIMOTES; slot++){
		int next = -1;
		u32 nextOrder = 0;
		for(int channel = 0; channel < WPAD_MAX_WIIMOTES; channel++){
			if(!playable[channel] || claimed[channel] || s_remoteOrder[channel] == 0)
				continue;
			if(next < 0 || s_remoteOrder[channel] < nextOrder){
				next = channel;
				nextOrder = s_remoteOrder[channel];
			}
		}
		if(next < 0)
			break;
		claimed[next] = true;
		s_bareScans[next] = 0;
		s_bareTold[next] = false;
		if(!partnerHas(PadDevice::WIIMOTE, next))
			givePartnerDevice(PadDevice::WIIMOTE, next);
	}
	// Bare remotes still get their explanation, including one that is waiting
	// where player 1's remote would be.
	for(int channel = 0; channel < WPAD_MAX_WIIMOTES; channel++){
		u32 expansion = WPAD_EXP_NONE;
		const bool ready = wiimoteReady(channel, expansion);
		if(ready && !playable[channel]){
			if(lead.kind == PadDevice::WIIMOTE && channel == lead.channel){
				s_bareScans[channel] = 0;
				s_bareTold[channel] = false;
			}else
				noteBareRemote(channel);
		}else if(!ready){
			s_bareScans[channel] = 0;
			s_bareTold[channel] = false;
		}
	}
	// Player 1's own remote is nobody's to be told about.
	if(lead.kind == PadDevice::WIIMOTE){
		s_bareScans[lead.channel] = 0;
		s_bareTold[lead.channel] = false;
	}
}

// One player's flick, measured once per scan.  It fires on a jolt in the
// acceleration vector measured against the gravity the Nunchuk is already
// carrying -- see the constants above.  Three things keep it honest:
//   - it is a transient jolt above a live gravity baseline, not a tilt angle,
//     so holding the remote still never reads as a flick;
//   - the threshold is a fraction of g, so it does not care how the pad's raw
//     accel happens to be scaled or how the remote is held;
//   - a settle window makes the rebound at the end of a flick re-arm the
//     detector rather than fire a second, phantom jump.
// It is on foot only and idle while the stick is deflected, because steering
// and running shake the Nunchuk constantly.
void
updateFlick(FlickDetector &flick, const WPADData *wd, CPlayerPed *ped)
{
	flick.pulse = false;

	const bool nunchukReady = wd != nullptr && wd->err == WPAD_ERR_NONE &&
		wd->exp.type == WPAD_EXP_NUNCHUK;
	const bool onFoot = ped != nullptr && !ped->bInVehicle;
	// Walking and steering shake the Nunchuk.  The detector is deliberately
	// deaf unless the stick is at rest, as the comment below says it should be;
	// without this test a normal stick movement could read as a jump.
	const bool stickCentered = nunchukReady && wd->exp.nunchuk.js.mag < 0.20f;
	// Menus run with the player ped still alive on foot, so without this the
	// flick would pulse Square behind an open menu.  Gameplay input is paused
	// in menus anyway, so the pulse would go nowhere -- this just keeps the
	// gesture honest.
	const bool inMenu = FrontEndMenuManager.m_bMenuActive;

	// Calibrated g-forces, not the raw counts in nunchuk.accel: see the note on
	// the constants above.  A Nunchuk whose calibration never arrived reports
	// nonsense here instead (the conversion divides by it), so a reading no real
	// hand could produce is treated as no reading at all; the comparison is
	// written so that a NaN fails it too.
	float ax = 0.0f, ay = 0.0f, az = 0.0f, mag = 0.0f;
	bool readable = false;
	if(nunchukReady && onFoot && !inMenu && stickCentered){
		ax = wd->exp.nunchuk.gforce.x;
		ay = wd->exp.nunchuk.gforce.y;
		az = wd->exp.nunchuk.gforce.z;
		mag = std::sqrt(ax*ax + ay*ay + az*az);
		readable = mag < kFlickMaxSaneG;
	}
	if(!readable){
		flick.settling = false;
		flick.settleT = 0.0f;
		return;
	}

	if(flick.gravity <= 0.0f){
		flick.gravity = mag;                    // first sample seeds the baseline
		flick.gx = ax; flick.gy = ay; flick.gz = az;
	}else{
		flick.gravity += (mag - flick.gravity)*kFlickGravityFollow;
		flick.gx += (ax - flick.gx)*kFlickGravityFollow;
		flick.gy += (ay - flick.gy)*kFlickGravityFollow;
		flick.gz += (az - flick.gz)*kFlickGravityFollow;
	}
	// How far the current acceleration sits above the gravity baseline, as a
	// fraction of that baseline.  A deliberate flick spikes this; holding,
	// walking, or steering do not.
	const float dev = (mag - flick.gravity)/(flick.gravity > 0.1f ? flick.gravity : 1.0f);
	// Which way is "down" right now, from the slowly-followed gravity
	// vector (not the raw sample, which is what the jolt perturbs).  At rest
	// the accelerometer already reads the gravity vector, so this alignment
	// is about 1 however the remote is held.  A down-flick pushes further
	// along gravity and keeps it near 1; an up-flick opposes gravity and
	// drops it, so requiring real alignment rejects up-flicks.  A cosine over
	// all three axes, so it is the angle that is tested and not the size of
	// the jolt.
	const float glen = std::sqrt(flick.gx*flick.gx + flick.gy*flick.gy + flick.gz*flick.gz);
	const float align = (glen > 0.1f && mag > 0.1f) ?
		(ax*flick.gx + ay*flick.gy + az*flick.gz)/(glen*mag) : 1.0f;
	const bool wentDown = align > kFlickDownAlign;
	if(flick.settling){
		// Wait for the jolt and its rebound to fall away before arming again,
		// so one flick is exactly one pulse.
		if(dev > kFlickRearmFraction)
			flick.settleT = 0.0f;
		else
			flick.settleT += s_pointerDt;
		if(flick.settleT >= kFlickSettleSec)
			flick.settling = false;
	}else if(dev > kFlickFraction && wentDown){
		flick.pulse = true;
		flick.settling = true;
		flick.settleT = 0.0f;
	}
}

// The pointer's two jobs while it owns the crosshair.  The crosshair tracks the
// pointer across the WHOLE screen (so you can aim anywhere, not just a small
// centre box), and the camera turns only once the pointer is pushed past the
// screen edge.  The WII_BOX option now controls how far in from that edge the
// turn begins: a smaller box turns sooner, a larger one keeps the camera still
// nearer the edge.  Holding the aim button opens it out further still (see
// kAimBoxPrecise).  The turn is linear in how far outside the edge the pointer
// is and is capped at half the maximum once the pointer is off the sensor.
// Returns false when the pointer is inside the turn ring (pure aiming, camera
// still), which is what leaves the camera steady while the player aims.
bool
irAimRate(const WPADData &data, float &outCrosshairX, float &outCrosshairY,
	float &outX, float &outY, float pitchScale)
{
	const float width = (float)RsGlobal.maximumWidth;
	const float height = (float)RsGlobal.maximumHeight;
	if(width <= 0.0f || height <= 0.0f)
		return false;

	int size = WiiPointerBox;
	if(size < 0 || size >= (int)(sizeof(kAimBoxes)/sizeof(kAimBoxes[0])))
		size = 0;
	const AimBox &loose = kAimBoxes[size];

	// Only where the crosshair is the pointer.  The aim button also holds a scope up,
	// and through a scope the camera IS the aim: opening the box there would leave
	// nothing to turn it with.
	const bool steady = CPad::GetPad(0)->GetTarget() &&
		TheCamera.Cams[TheCamera.ActiveCam].Using3rdPersonMouseCam();
	s_precise += ((steady ? 1.0f : 0.0f) - s_precise)*(1.0f - std::exp(-s_pointerDt/kAimPreciseTau));
	const AimBox box = {
		loose.top + (kAimBoxPrecise.top - loose.top)*s_precise,
		loose.bottom + (kAimBoxPrecise.bottom - loose.bottom)*s_precise,
		loose.left + (kAimBoxPrecise.left - loose.left)*s_precise,
		loose.right + (kAimBoxPrecise.right - loose.right)*s_precise,
	};

	// Couch co-op: the crosshair is a reticle and nothing else.  The camera is
	// shared and takes no input from aiming (CCam::Process_WiiCoop), so there is
	// nothing for a turn to accomplish.  outCrosshair* is set below either way;
	// only the turn is dropped.
	//
	// CCoop::PairActive(), not the menu toggle: the toggle stays on through a
	// mission and while the session waits for a partner, and in both the
	// camera is the ordinary one, which does turn.
	const bool reticleOnly = CCoop::PairActive();

	const float pointerX = data.ir.x/width;
	const float pointerY = data.ir.y/height;
	// The crosshair gets the full screen so aiming is never boxed in.
	const float clampX = pointerX < 0.0f ? 0.0f : (pointerX > 1.0f ? 1.0f : pointerX);
	const float clampY = pointerY < 0.0f ? 0.0f : (pointerY > 1.0f ? 1.0f : pointerY);
	outCrosshairX = clampX;
	outCrosshairY = clampY;

	// The camera turns only past a margin in from the screen edge (the box, now
	// used as an edge ring).  Inside it, pointer == clamped position, no turn.
	const float turnL = box.left, turnR = box.right, turnT = box.top, turnB = box.bottom;
	const float heldX = pointerX < turnL ? turnL : (pointerX > turnR ? turnR : pointerX);
	const float heldY = pointerY < turnT ? turnT : (pointerY > turnB ? turnB : pointerY);
	const float half = height*0.5f;
	const float overX = (pointerX - heldX)*width/half;
	const float overY = (pointerY - heldY)*height/half;
	const float magnitude = std::sqrt(overX*overX + overY*overY);

	// Not returned early on zero.  The spin-up has to see the zero in order to
	// snap a falling rate to a stop.
	const float applied = applyTurnSpinUp(pointerTurnRate(magnitude, pointerOffScreen(data)));
	// Co-op: the shared camera is fixed and the pointer is an aim point only, so the
	// turn path is bypassed outright rather than fighting a camera that never turns
	// ("the pointer is a reticle only", Gate 0).  The single-player path above is
	// left intact -- it is what a lone player still gets.
	if(applied <= 0.0f || reticleOnly)
		return false;

	outX = (overX/magnitude)*applied;
	outY = (overY/magnitude)*applied*pitchScale;
	return true;
}

} // namespace

s32
WiiPadLeadChannel(void)
{
	const PadDevice &lead = s_devices[PLAYER_ONE];
	return lead.kind == PadDevice::WIIMOTE ? lead.channel : -1;
}

s32
WiiPadSpeakerChannel(void)
{
	const PadDevice &lead = s_devices[PLAYER_ONE];
	if(lead.kind == PadDevice::WIIMOTE)
		return lead.channel;
	// Player 1 on a GameCube pad: the only remote available may be a partner's,
	// and phone audio is allowed to use it.
	for(int player = PLAYER_TWO; player < NUM_PLAYERS; player++){
		if(s_devices[player].kind == PadDevice::WIIMOTE)
			return s_devices[player].channel;
	}
	return -1;
}

int8_t WiiPointerAimEnabled = 1;
int8_t WiiPointerBox = 0;
int8_t WiiAimInCar = 1;
int8_t WiiDriveByAnyWeapon = 0;
// The partner's model, as an index into the list on the co-op page.  0 is "same
// as player 1"; the rest are the special-character models a script will not
// reuse, which is what makes them safe to put on a player ped.
int8_t WiiCoopSkin[3] = { 0, 0, 0 };	// one per partner: players 2, 3 and 4

// Set by HOME, read by main() once the game has unwound.  See WiiPadScan.
static bool s_returnToMenu;

bool
WiiPadRemoteIsPartners(void)
{
	// The speaker drives player 1's remote, or the first partner remote when
	// player 1 is on a GameCube pad.  While that remote is in a partner's hands
	// clips are silent through it.  A partner counts while the co-op switch is
	// on even if they are out of the world, as they are for a mission: the
	// remote is still theirs, and it is mission calls that would otherwise come
	// out of it.
	const s32 speaker = WiiPadSpeakerChannel();
	if(speaker < 0)
		return false;
	for(int player = PLAYER_TWO; player < NUM_PLAYERS; player++){
		if((CCoop::GetPlayerPed(player) != nullptr || CCamera::bWiiCoopCamera) &&
		   s_devices[player].kind == PadDevice::WIIMOTE &&
		   s_devices[player].channel == speaker)
			return true;
	}
	return false;
}

bool
WiiPadPowerButtonQuits(s32 chan)
{
	// Player 1's remote is the console's way out, as it has always been, and so
	// is any remote while nobody has a controller of their own yet.  Anybody
	// else's POWER button is theirs: it switches that remote off and the game
	// goes on.
	const PadDevice &lead = s_devices[PLAYER_ONE];
	if(lead.kind == PadDevice::NONE || (lead.kind == PadDevice::WIIMOTE && lead.channel == chan))
		return true;
	if(chan >= 0 && chan < WPAD_MAX_WIIMOTES)
		s_remoteOff[chan] = true;
	return false;
}

const char *
WiiPadPromptButton(int player, WiiPadPrompt prompt)
{
	// One row per WiiPadPrompt: jump, duck, the nod, fire, enter.  The face
	// buttons agree everywhere except jump and the nod, which swap between the
	// GameCube pad and the Classic, and the remote's own names -- the remote's
	// jump is 1, because the Nunchuk flick raises the same pulse but 1 is the
	// one there to press and so the one to print.
	static const char *const kGameCube[WII_PROMPT_COUNT] = { "X", "R", "Y", "B", "A" };
	static const char *const kClassic[WII_PROMPT_COUNT] = { "Y", "ZL", "X", "B", "A" };
	static const char *const kWiimote[WII_PROMPT_COUNT] = { "1", "D-PAD DOWN", "2", "B", "A" };

	if(player < 0 || player >= NUM_PLAYERS || prompt < 0 || prompt >= WII_PROMPT_COUNT)
		return nullptr;

	const PadDevice &device = s_devices[player];
	if(device.kind == PadDevice::GAMECUBE)
		return kGameCube[prompt];
	if(device.kind != PadDevice::WIIMOTE)
		return nullptr;

	// A remote with a Classic plugged in answers with the Classic's buttons,
	// the same way captureClassic takes the controller over.
	WPADData *data = WPAD_Data(device.channel);
	u32 expansion = data != nullptr ? probeExpansion(device.channel, *data) : WPAD_EXP_NONE;
	return expansion == WPAD_EXP_CLASSIC ? kClassic[prompt] : kWiimote[prompt];
}

WiiConnectedPad
WiiPadQueryPlayer(int player)
{
	if(player < 0 || player >= NUM_PLAYERS)
		return WII_PAD_NONE;
	const PadDevice &device = s_devices[player];
	if(device.kind == PadDevice::GAMECUBE)
		return WII_PAD_GAMECUBE;
	if(device.kind != PadDevice::WIIMOTE)
		return WII_PAD_NONE;
	WPADData *data = WPAD_Data(device.channel);
	if(data == nullptr)
		return WII_PAD_NONE;
	const u32 expansion = probeExpansion(device.channel, *data);
	if(expansion == WPAD_EXP_CLASSIC)
		return WII_PAD_CLASSIC;
	return expansion == WPAD_EXP_NUNCHUK ? WII_PAD_WIIMOTE_NUNCHUK : WII_PAD_WIIMOTE;
}

bool
WiiPadBatteryLow(int player)
{
	if(player < 0 || player >= NUM_PLAYERS)
		return false;
	const PadDevice &device = s_devices[player];
	// A GameCube pad has no battery, and a WaveBird's is not reported.
	if(device.kind != PadDevice::WIIMOTE || device.channel < 0 || device.channel >= WPAD_MAX_WIIMOTES)
		return false;
	return WPAD_IsBatteryCritical(device.channel);
}

void
WiiPadJoinPulse(int player)
{
	if(player >= 0 && player < NUM_PLAYERS)
		s_joinBuzz[player] = kJoinBuzzSeconds;
}

// --- the Nunchuk's lean ------------------------------------------------------
// A Wiimote and Nunchuk have no right stick.  In a helicopter or a plane the
// right stick is the yaw, and in the Rhino it is the turret, so the Nunchuk's
// own lean stands in for it there and nowhere else: in a car the same axis is
// the camera's look, the drive-by aim and the hydraulics, and none of those are
// steered by leaning.  The fire truck is the other way round -- its stick
// drives the truck and the hose is what is left -- so there the lean drives
// both halves of the hose: left and right steers it, and leaning the Nunchuk
// away or towards the player raises and lowers it.  If the accelerometer is
// flat or not reporting, the D-pad's look-left/look-right fields are the
// fallback yaw in these vehicles; the shared co-op camera does not use them.
//
// The accelerometer carries gravity: leaning the Nunchuk over moves it between
// the down axis (Z, across the face) and the right axis (X, along the short
// side), and leaning it forward or back moves it between Z and Y.  The angle
// between the two is the lean -- the same roll every Nunchuk library derives
// from atan2(x, z) -- and it does not care how tightly the hand holds it.
const float kNunchukLeanDead = 0.14f;	// about 8 degrees: a hand at rest
const float kNunchukLeanFull = 0.61f;	// about 35 degrees: hard over

// Fed once per scan, away from the vehicle code, so a fast flick is not also a
// steering sample.  The current vector is ignored when its magnitude is far
// from one g; that is a jolt, not a new lean.
static void
updateLean(LeanState &lean, const WPADData *data)
{
	if(data == nullptr || data->err != WPAD_ERR_NONE ||
	   data->exp.type != WPAD_EXP_NUNCHUK){
		lean.seeded = false;
		return;
	}
	const float x = data->exp.nunchuk.gforce.x;
	const float y = data->exp.nunchuk.gforce.y;
	const float z = data->exp.nunchuk.gforce.z;
	const float mag = std::sqrt(x*x + y*y + z*z);
	if(mag < kLeanMinG || mag > kLeanMaxG)
		return;
	if(!lean.seeded){
		lean.x = x;
		lean.y = y;
		lean.z = z;
		lean.seeded = true;
		return;
	}
	lean.x += (x - lean.x)*kLeanFollow;
	lean.y += (y - lean.y)*kLeanFollow;
	lean.z += (z - lean.z)*kLeanFollow;
}

// axis 0 is left/right (X against Z), 1 is forward/back (Y against Z).
static s16
NunchukLean(int padID, int axis)
{
	const int player = playerForPad(padID);
	if(player < 0)
		return 0;
	const PadDevice &device = s_devices[player];
	if(device.kind != PadDevice::WIIMOTE)
		return 0;
	WPADData *data = WPAD_Data(device.channel);
	if(data == nullptr || data->err != WPAD_ERR_NONE || data->exp.type != WPAD_EXP_NUNCHUK)
		return 0;
	const LeanState &leanState = s_lean[player];
	if(!leanState.seeded)
		return 0;
	// A sample outside the gravity band is a flick/impact, not a lean.
	const float rawMag = std::sqrt(data->exp.nunchuk.gforce.x*data->exp.nunchuk.gforce.x +
	                               data->exp.nunchuk.gforce.y*data->exp.nunchuk.gforce.y +
	                               data->exp.nunchuk.gforce.z*data->exp.nunchuk.gforce.z);
	if(rawMag < kLeanMinG || rawMag > kLeanMaxG)
		return 0;

	const float g = axis == 0 ? leanState.x : leanState.y;
	const float lean = std::atan2(g, leanState.z);
	float amount = (std::fabs(lean) - kNunchukLeanDead)/(kNunchukLeanFull - kNunchukLeanDead);
	if(amount <= 0.0f)
		return 0;
	if(amount > 1.0f)
		amount = 1.0f;
	return (s16)(lean < 0.0f ? -amount*kAxisFullScale : amount*kAxisFullScale);
}

s16
WiiNunchukTiltSteering(int padID)
{
	CPlayerPed *ped = padPlayer(padID);
	if(ped == nullptr || !ped->bInVehicle || ped->m_pMyVehicle == nullptr)
		return 0;
	CVehicle *vehicle = ped->m_pMyVehicle;
	if(vehicle->GetModelIndex() != MI_RHINO && vehicle->GetModelIndex() != MI_FIRETRUCK &&
	   !vehicle->IsRealHeli() && !vehicle->IsRealPlane() && !CVehicle::bAllDodosCheat)
		return 0;
	const s16 lean = NunchukLean(padID, 0);
	if(lean != 0)
		return lean;
	CPad *pad = CPad::GetPad(padID);
	if(pad == nil)
		return 0;
	const s16 right = pad->NewState.RightShoulder2 != 0 ? (s16)kAxisFullScale : 0;
	const s16 left = pad->NewState.LeftShoulder2 != 0 ? (s16)kAxisFullScale : 0;
	return right - left;
}

s16
WiiNunchukTiltPitch(int padID)
{
	CPlayerPed *ped = padPlayer(padID);
	if(ped == nullptr || !ped->bInVehicle || ped->m_pMyVehicle == nullptr)
		return 0;
	if(ped->m_pMyVehicle->GetModelIndex() != MI_FIRETRUCK)
		return 0;
	return NunchukLean(padID, 1);
}

// Outside the anonymous namespace: the boot gate in wii_game.cpp calls these.
bool
WiiPadCanPlay(void)
{
	// A GameCube pad in port 1 owns player 1 outright, but the first Wii
	// Remote may be on any WPAD channel: the connection order decides it.
	if((s_connectedGameCubePads & (1 << PAD_CHAN0)) != 0)
		return true;
	for(int channel = 0; channel < WPAD_MAX_WIIMOTES; channel++){
		WPADData *data = WPAD_Data(channel);
		if(data == nullptr || data->err != WPAD_ERR_NONE)
			continue;
		const u32 expansion = probeExpansion(channel, *data);
		if(expansion == WPAD_EXP_NUNCHUK || expansion == WPAD_EXP_CLASSIC)
			return true;
	}
	return false;
}

bool
WiiPadReturnToMenuRequested(void)
{
	return s_returnToMenu;
}

// The switches pointerAimWanted reads for a vehicle, plus the one thing that stops
// WiiPadCaptureMouse feeding the camera at all: player 1 on a GameCube pad.  (A pad
// in another port is couch co-op's partner and leaves player 1's pointer alone.)
// Settings and a connection mask, so it cannot flicker from frame to frame and swap
// the car camera under the player.
bool
WiiPointerAimInCar(void)
{
	return WiiPointerAimEnabled && WiiAimInCar && CCamera::m_bUseMouse3rdPerson &&
		(s_connectedGameCubePads & (1 << PAD_CHAN0)) == 0;
}

void
WiiPadInitialise(int pointerWidth, int pointerHeight)
{
	PAD_Init();
	WPAD_Init();

	// wiiuse picks the report mode itself, from three state flags rather than
	// from the format asked for here: an attached expansion is what adds the
	// expansion bytes (report 0x34 without acceleration, 0x35 with it, 0x37 with
	// the pointer as well), so a Classic Controller would have reported its
	// sticks under any of these.  What this call does decide is the pointer,
	// which arrives only in the IR modes and which nothing else can turn on.
	WPAD_SetDataFormat(WPAD_CHAN_ALL, WPAD_FMT_BTNS_ACC_IR);

	// ir.x and ir.y are the only pair of the three coordinate spaces in ir_t
	// expressed in a resolution of our choosing, and this is where that
	// resolution is set.  Without it they stay in wiiuse's default space and
	// every offset measured against the centre of the screen is wrong.
	WPAD_SetVRes(WPAD_CHAN_ALL, (u32)pointerWidth, (u32)pointerHeight);
	WiiPadApplyControlDefaults();
}

void
WiiPadApplyControlDefaults(void)
{
	// Control method (Standard/Classic) is deliberately NOT forced here: it is
	// owned by the normal settings load/save so the player's choice persists.
	// This only re-asserts the Wii input tuning (called at boot and again after
	// the INI load so the tuned values win over generic ones).
	// PC gta_vc.set often stores a 0.3 deadzone for XInput.  Classic Zelda walk reads
	// stick magnitude directly; with our gate normalisation that deadzone leaves barely
	// any deflection and movement feels like a nudge of the stick.
	ControlsManager.m_lStickDeadzone = 0.12f;
	ControlsManager.m_lStickSensX = 1.15f;
	ControlsManager.m_lStickSensY = 1.15f;
	// Mouse steering stays off on this port, whatever a settings file says.  The row
	// that toggles it is not on the Wii's controls page, so a stored "on" could never
	// be turned back off -- and with it on the pointer steers the car (Automobile.cpp)
	// and the car camera refuses the pointer outright (Cam.cpp's FollowCar_SA).
	CVehicle::m_bDisableMouseSteering = true;
}

void
WiiPadScan(void)
{
	// A port that reports nothing for one scan -- PAD_ScanPads drops a port's bit
	// on any transfer error, not only on an unplug -- keeps its bit for a while,
	// so a glitch does not hand player 1's slot to a Wii Remote for a frame and
	// shift every partner along behind it.
	const uint32 gameCubeNow = (uint32)PAD_ScanPads();
	s_gameCubeLive = gameCubeNow;
	for(int port = 0; port < 4; port++){
		const uint32 bit = 1u << port;
		if(gameCubeNow & bit){
			s_gameCubeAbsent[port] = 0;
			s_connectedGameCubePads |= bit;
		}else if((s_connectedGameCubePads & bit) && ++s_gameCubeAbsent[port] > kDeviceReleaseScans){
			s_connectedGameCubePads &= ~bit;
			s_gameCubeAbsent[port] = 0;
		}
	}
	WPAD_ScanPads();

	// A remote whose POWER button was held, and which is not player 1's, is
	// switched off the way the button does it on the console -- from here, not
	// from the callback that noticed.
	for(int channel = 0; channel < WPAD_MAX_WIIMOTES; channel++){
		if(s_remoteOff[channel]){
			s_remoteOff[channel] = false;
			WPAD_Disconnect(channel);
		}
	}

	// Who is holding what, before the speaker and HOME read it.  Player 1's
	// remote may be on any channel, and one frame of the old assignment would
	// point the speaker at the wrong hands.
	resolveDevices();

	// Player 1's controller going quiet stops the game.
	//
	// There is no other way back in: the pause button is on that controller,
	// the HOME button is on it, and the Quit in the pause menu needs a
	// controller to open the menu at all.  A game that carries on without it
	// is a game somebody has to stop at the wall -- and the world keeps
	// going while they find the remote: a car runs on, a partner bleeds
	// out, a mission fails, and there is nobody who can do anything about
	// any of it.
	//
	// The pause is the recovery, not a punishment: the remote comes back
	// and Start opens the menu again, and the game goes on where it was.  A
	// partner's controller can open the menu too, so a party of two can pick
	// up a player of one.
	if(s_devices[PLAYER_ONE].kind == PadDevice::NONE){
		if(++s_leadAbsentScans > kLeadDeadScans &&
		   !FrontEndMenuManager.GetIsMenuActive() &&
		   !FrontEndMenuManager.m_bGameNotLoaded &&
		   !s_returnToMenu){
			s_leadAbsentScans = 0;
			WiiTraceReport("WII pad: player 1's controller is gone, pausing the game\n");
			FrontEndMenuManager.RequestFrontEndStartUp();
		}
	}else
		s_leadAbsentScans = 0;

	WiiSpeakerService();
	WiiTraceService();

	// HOME returns to the Wii system menu (the native "home"), the way a console
	// title does.  A homebrew cannot just let the system take HOME -- that is why
	// it did nothing here -- so this asks SYS_ResetSystem to load the Wii Channels
	// menu directly.  It is worth warning first: returning resets the app and
	// throws away everything since the last save, so from a running game it asks
	// through the frontend's own "quit game?" screen and quits outright from the
	// title screens (nothing at risk).
	//
	// The reset is not made from here.  This only asks for it and raises the same
	// RsGlobal.quit every other exit raises, so the frame finishes and the log is
	// closed before main() makes the call -- a reset from inside the scan cut the
	// frame in half and left debug.log ending mid-file, which is what a crash
	// looks like.  SYS_RETURNTOMENU needs the IOS to allow it; if it refuses,
	// main() simply returns to the loader, so HOME always gets you out.
	// Player 1's HOME only.  The launch remote is player 1's when they are on a
	// Wiimote, but when they are on a GameCube pad the remotes belong to the
	// partners, and a partner who can reset the console mid-mission is not a
	// thing.  With no remote of their own player 1 still has the pause menu's
	// Quit.
	const PadDevice &leadDevice = s_devices[PLAYER_ONE];
	if(leadDevice.kind == PadDevice::WIIMOTE &&
	   (WPAD_ButtonsDown(leadDevice.channel) & (WPAD_BUTTON_HOME | WPAD_CLASSIC_BUTTON_HOME))){
		const bool onQuitScreen = FrontEndMenuManager.m_bMenuActive &&
			FrontEndMenuManager.m_nCurrScreen == MENUPAGE_EXIT;
		if(FrontEndMenuManager.m_bGameNotLoaded || FrontEndMenuManager.m_bQuitPromptRequested || onQuitScreen){
			WiiTraceReport("WII pad: HOME pressed, returning to the Wii menu\n");
			s_returnToMenu = true;
			HandleExit();
		}else{
			WiiTraceReport("WII pad: HOME pressed, asking\n");
			FrontEndMenuManager.RequestQuitPrompt();
		}
	}

	// Nunchuk flick-down = jump (one of two triggers; 1 on foot is the other).
	// The gesture is read here, once per scan, and published as a one-frame Square
	// pulse that captureWiimote folds into the pad state (JumpJustDown reads
	// Square).  One detector per player, each reading its own player's remote: see
	// updateFlick.
	for(int player = 0; player < NUM_PLAYERS; player++){
		WPADData *data = s_devices[player].kind == PadDevice::WIIMOTE ?
			WPAD_Data(s_devices[player].channel) : nullptr;
		updateFlick(s_flick[player], data, padPlayer(padForPlayer(player)));
		updateLean(s_lean[player], data);
	}

	// Frame time for the pointer's rate camera.  gettime() is the timebase, which
	// is monotonic and always alive here, unlike CTimer, which stops with the
	// game and would freeze the pointer along with it in any paused state.
	const u64 now = gettime();
	if(s_pointerLastTime != 0){
		const float dt = (float)diff_usec(s_pointerLastTime, now)*1e-6f;
		s_pointerDt = dt < kMinPointerDt ? kMinPointerDt :
			(dt > kMaxPointerDt ? kMaxPointerDt : dt);
	}
	s_pointerLastTime = now;
}

void
WiiPadCapture(int padID, CControllerState &state)
{
	// Pad 0 is player 1 and the PAD_COOP block is couch co-op's partners.
	// Nothing is ever read into pad 1: it is the engine's debug pad, and a
	// controller on it would be pressing debug hotkeys.  See PAD_COOP in Pad.h.
	const int player = playerForPad(padID);
	if(player < 0)
		return;
	const PadDevice &device = s_devices[player];
	// This capture runs every frame whether or not anyone is playing these
	// slots, and it is how co-op learns that somebody could: a partner joins
	// when a controller turns up here and leaves when it has been gone a while.
	if(player != PLAYER_ONE)
		CCoop::ReportPartnerPad(player - PLAYER_TWO, device.kind != PadDevice::NONE);
	if(device.kind == PadDevice::NONE)
		return;

	const StickSettings settings = currentStickSettings();

	StickAccumulator sticks = { 0.0f, 0.0f, 0.0f, 0.0f };
	// A live GameCube pad owns its slot alone.  Merging Wiimote / Classic on
	// top of it was what made IR and remote buttons steal camera and actions
	// while a GC controller was already plugged in.
	if(device.kind == PadDevice::GAMECUBE){
		captureGameCube(device.channel, s_gameCubeLive, state, sticks, settings);
	}else{
		WPADData *data = WPAD_Data(device.channel);
		if(data != nullptr){
			const u32 expansion = probeExpansion(device.channel, *data);
			if(expansion == WPAD_EXP_CLASSIC)
				captureClassic(*data, state, sticks, settings);
			else
				captureWiimote(padID, *data, expansion, state, sticks, settings);
			// Player 1's pointer is read in WiiPadCaptureMouse, because for them
			// it is also the mouse.  A partner's is only ever a reticle.
			if(player != PLAYER_ONE)
				capturePartnerPointer(player, *data, expansion);
		}
	}

	state.LeftStickX = toAxis(sticks.leftX, settings.leftSensitivityX);
	state.LeftStickY = toAxis(sticks.leftY, settings.leftSensitivityY);
	state.RightStickX = toAxis(sticks.rightX, settings.rightSensitivityX);
	state.RightStickY = toAxis(sticks.rightY, settings.rightSensitivityY);
}

void
WiiPadCaptureMouse(CMouseControllerState &state)
{
	state.Clear();
	state.x = 0.0f;
	state.y = 0.0f;

	// Same exclusivity as WiiPadCapture: player 1 on a GameCube pad silences IR,
	// so a live remote cannot steer the camera while they drive with the pad.
	// (It used to be ANY GameCube pad, which was the same thing until a second
	// pad could mean a second player; now a partner plugging one in would have
	// taken player 1's pointer away.)
	if(s_devices[PLAYER_ONE].kind == PadDevice::GAMECUBE){
		stopPointerHold();
		releaseCrosshair();
		return;
	}

	const s32 leadChannel = s_devices[PLAYER_ONE].channel;
	WPADData *data = WPAD_Data(leadChannel);
	if(data == nullptr){
		stopPointerHold();
		releaseCrosshair();
		return;
	}

	const bool tracked = data->ir.valid != 0;
	// The probe, as WiiPadCapture asks it: this decides whether player 1's stick is
	// the aim, and exp.type only describes the last data report, so it can disagree
	// with what capture is reading for a frame at a hot plug (see probeExpansion).
	s_leadPointerAims = probeExpansion(leadChannel, *data) != WPAD_EXP_CLASSIC;

	const bool aimWithPointer = !FrontEndMenuManager.m_bMenuActive && pointerAimWanted();
	if(!aimWithPointer)
		releaseCrosshair();

	// How long the pointer has been off the sensor bar.  Where the view is not
	// shared the reticle is carried along the screen edge for as long as that
	// lasts, because the camera is still being turned by it.  Where it is shared
	// nothing is being turned, and a reticle parked at the bottom of the screen
	// for a player who has put the remote in their lap would keep that player's
	// body facing down the screen -- so there it is carried only briefly, and
	// then left for CCoop to retire.
	static float untrackedSeconds = 0.0f;
	untrackedSeconds = tracked ? 0.0f : untrackedSeconds + s_pointerDt;
	const bool carryReticle = !CCoop::PairActive() || untrackedSeconds < 0.6f;

	if(FrontEndMenuManager.m_bMenuActive){
		// A cursor, absolutely: aiming at an option has to put the cursor on that
		// option.  The frontend clamps and re-reads these itself.  Nothing is held
		// here -- a cursor that carried on drifting after the pointer was lost
		// would walk off the option the player had just settled on.
		if(tracked){
			FrontEndMenuManager.m_nMouseTempPosX = (int32)data->ir.x;
			FrontEndMenuManager.m_nMouseTempPosY = (int32)data->ir.y;
		}

		// The click, and only in here.  In game these same two buttons are already
		// Circle and Cross on the pad state, and CControllerConfigManager::
		// AffectPadFromMouse would bind them a second time to whatever the mouse
		// is configured for -- one press firing two actions.  Read whether or not
		// the pointer is tracked, so a click still lands on wherever the cursor
		// was last left.
		state.LMB = (data->btns_h & WPAD_BUTTON_B) != 0;
		state.RMB = (data->btns_h & WPAD_BUTTON_A) != 0;
		stopPointerHold();
		return;
	}

	if(tracked){
		// Cleared here, not inside the aimWithPointer branch and not only when the
		// crosshair steers.  WiiPadCaptureMouse returns early while a menu is open, so
		// a pause taken while off the bar left this latched -- and the half speed cap
		// below is applied once on entry, so it was silently skipped for the rest of
		// the session after one pause.
		s_lostActive = false;
		float rateX, rateY;
		bool turning;
		if(aimWithPointer){
			float crosshairX, crosshairY;
			turning = irAimRate(*data, crosshairX, crosshairY, rateX, rateY,
				playerInVehicle() ? kPointerPitchScaleCar : kPointerPitchScale);
			// How fast the reticle was actually travelling, so that losing the bar
			// halfway through a sweep can carry on the same way instead of stopping
			// dead.  Divided by the frame time so it is per second and does not
			// depend on the frame rate, and taken before the smoothing filter so it
			// is the player's hand rather than the filter's lag.
			if(s_pointerDt > 0.0f){
				s_ptrVelX = (crosshairX - s_lastTargetX)/s_pointerDt;
				s_ptrVelY = (crosshairY - s_lastTargetY)/s_pointerDt;
			}
			s_lastTargetX = crosshairX;
			s_lastTargetY = crosshairY;
			steerCrosshair(crosshairX, crosshairY);
		}else
			turning = irPointerRate(*data, rateX, rateY);
		if(turning){
			s_heldRateX = rateX;
			s_heldRateY = rateY;
			s_heldSeconds = 0.0f;
		}else{
			// Aimed near the middle on purpose, which is a request to STOP rather
			// than a tracking dropout.  Nothing to hold.
			stopPointerHold();
		}
	}else{
		// Off the sensor bar.  The reticle is carried on the way it was already
		// travelling and clamped to the screen, so it parks against the edge it left
		// through: the player can see they have run out of sensor, instead of the
		// aim dying silently while the camera carries on.
		if(!s_lostActive){
			s_lostActive = true;
			s_lostX = s_lastTargetX;
			s_lostY = s_lastTargetY;
			// Seeded from the reticle's own last speed, so it carries on at the rate
			// the player was already seeing.
			s_lostVelX = s_ptrVelX;
			s_lostVelY = s_ptrVelY;
			// Half speed while the bar is out.  That cap used to be unreachable:
			// it only ever applied to out-of-range coordinates, and losing the bar
			// outright is the common case by far.
			s_heldRateX *= kPointerOffScreenMaxFrac;
			s_heldRateY *= kPointerOffScreenMaxFrac;
		}
		// Coast and bleed away, rather than sliding along the edge indefinitely.
		s_lostVelX -= s_lostVelX*kLostCoastDecay*s_pointerDt;
		s_lostVelY -= s_lostVelY*kLostCoastDecay*s_pointerDt;
		s_lostX += s_lostVelX*s_pointerDt;
		s_lostY += s_lostVelY*s_pointerDt;
		if(s_lostX < 0.0f) s_lostX = 0.0f; else if(s_lostX > 1.0f) s_lostX = 1.0f;
		if(s_lostY < 0.0f) s_lostY = 0.0f; else if(s_lostY > 1.0f) s_lostY = 1.0f;

		// The last turn rate is kept for a moment in case the bar is reacquired --
		// as often as not this is just the end of a long turn -- and then the
		// crosshair goes back to rest rather than sit in a corner for a remote
		// nobody is holding.
		s_heldSeconds += s_pointerDt;
		if(s_heldSeconds >= kPointerHoldSeconds){
			stopPointerHold();
			// (Not with the view shared, where the middle of the screen is no
			// resting place: it is roughly where the players are standing.)
			if(aimWithPointer && !CCoop::PairActive())
				steerCrosshair(kAimDefaultX, kAimDefaultY);
		}else if(aimWithPointer && carryReticle)
			steerCrosshair(s_lostX, s_lostY);
	}

	if(s_heldRateX == 0.0f && s_heldRateY == 0.0f)
		return;

	// Cam.cpp only reaches for the mouse when one of these is non-zero and
	// otherwise falls back to CPad::LookAroundLeftRight, so the dead zone above
	// is also what hands the camera back to the sticks.  The inversion flags are
	// the frontend's, applied the same way the DirectInput path applies them.
	const float deltaX = s_heldRateX*s_pointerDt;
	const float deltaY = s_heldRateY*s_pointerDt;
	state.x = MousePointerStateHelper.bInvertHorizontally ? -deltaX : deltaX;
	state.y = MousePointerStateHelper.bInvertVertically ? -deltaY : deltaY;
}

// A motor is a Wii Remote's by its WPAD channel or a GameCube pad's by its port, and
// those are two numberings of two different things: the remote on channel 1 and the
// pad in port 1 are not the same hands.  Each is only ever told about by its own
// call, or one player's write would land on another's controller -- a partner's
// remote on channel 0 stopping player 1's GameCube pad in port 0, last write wins.
static void
driveMotor(const PadDevice &device, bool on)
{
	if(device.kind == PadDevice::GAMECUBE)
		PAD_ControlMotor(device.channel, on ? PAD_MOTOR_RUMBLE : PAD_MOTOR_STOP);
	else if(device.kind == PadDevice::WIIMOTE)
		WPAD_Rumble(device.channel, on ? 1 : 0);
}

void
WiiPadUpdateRumble(void)
{
	// One motor per player, driven by that player's own pad: the engine queues
	// each shake on the pad it belongs to, and player 1's hands have no
	// business buzzing for a partner's.  The phase is per player too, so one
	// player's pulse pattern is not spent by another's.
	constexpr float kRumbleMinDuty = 0.35f;
	static float s_rumblePhase[NUM_PLAYERS];
	// The controller each player's motor was last told about.  A controller that
	// stops being theirs -- released after its Nunchuk was pulled, a pad in another
	// port -- is no longer written to, so whatever it was last told would run until
	// it was switched off: it is sent one last stop.
	static PadDevice s_driven[NUM_PLAYERS];

	for(int player = 0; player < NUM_PLAYERS; player++){
		const PadDevice &was = s_driven[player];
		const PadDevice &now = s_devices[player];
		if(was.kind != PadDevice::NONE && (was.kind != now.kind || was.channel != now.channel))
			driveMotor(was, false);
		s_driven[player] = now;
	}

	for(int player = 0; player < NUM_PLAYERS; player++){
		CPad *pad = CPad::GetPad(padForPlayer(player));

		// Spending the duration down is this backend's job, the same way it is the
		// XInput path's in Pad.cpp and glfw's in glfw.cpp.  Without it StartShake
		// only ever raises ShakeDur and the motors would never stop.
		if(pad->ShakeDur < CTimer::GetTimeStepInMilliseconds())
			pad->ShakeDur = 0;
		else
			pad->ShakeDur -= CTimer::GetTimeStepInMilliseconds();
		if(pad->ShakeDur == 0)
			pad->ShakeFreq = 0;

		// Both motors are on/off, with no speed to set, but the game asks for a strength
		// (ShakeFreq, 0-255, which the XInput path scales straight onto the motor).  The
		// way to get one out of an on/off motor is to pulse it: a running total of the
		// duty cycle asked for decides, frame by frame, whether the motor is on, and the
		// motor's own spin-up smooths the pulses into something weaker than full.  Never
		// below kRumbleMinDuty, or a light event would be too faint to feel at all.
		int running = 0;
		if(pad->ShakeFreq != 0){
			s_rumblePhase[player] += kRumbleMinDuty + (1.0f - kRumbleMinDuty)*((float)pad->ShakeFreq/255.0f);
			if(s_rumblePhase[player] >= 1.0f){
				s_rumblePhase[player] -= 1.0f;
				running = 1;
			}
		}else
			s_rumblePhase[player] = 0.0f;

		// A partner's controller buzzes only for a partner who is in the game.  The
		// engine queues shakes on every co-op pad whether or not anyone is playing
		// it (an explosion, thunder), and a remote with a Nunchuk plugged in is a
		// player's from the moment it is bound; one nobody has joined with is on a
		// table, or in the hands of someone about to press a button to join.  It is
		// still written to, with nothing, every frame: that is also what stops a
		// motor left running when its player went.
		if(player != PLAYER_ONE && CCoop::GetPlayerPed(player) == nullptr)
			running = 0;

		// The short buzz that says this controller has joined.  After the test
		// above on purpose: it is for a player whose character is not in the world
		// yet, and it is timed by the wall clock the pointer uses, since the game
		// clock may be stopped behind the pause menu.
		if(s_joinBuzz[player] > 0.0f){
			s_joinBuzz[player] -= s_pointerDt;
			running = 1;
		}

		driveMotor(s_devices[player], running != 0);
	}
}

WiiConnectedPad
WiiPadQueryPrimary(void)
{
	// Prefer whatever is already plugged into a GameCube port -- that is the
	// device that also silences Wiimote input in WiiPadCapture.
	if(s_connectedGameCubePads != 0)
		return WII_PAD_GAMECUBE;

	for(int channel = 0; channel < WPAD_MAX_WIIMOTES; channel++){
		WPADData *data = WPAD_Data(channel);
		if(data == nullptr || data->err != WPAD_ERR_NONE)
			continue;
		const u32 expansion = probeExpansion(channel, *data);
		if(expansion == WPAD_EXP_CLASSIC)
			return WII_PAD_CLASSIC;
		if(expansion == WPAD_EXP_NUNCHUK)
			return WII_PAD_WIIMOTE_NUNCHUK;
		return WII_PAD_WIIMOTE;
	}
	return WII_PAD_NONE;
}

const char *
WiiPadPrimaryName(WiiConnectedPad pad)
{
	switch(pad){
	case WII_PAD_GAMECUBE: return "GameCube Controller";
	case WII_PAD_CLASSIC: return "Classic Controller / Classic Pro";
	case WII_PAD_WIIMOTE_NUNCHUK: return "Wii Remote + Nunchuk";
	case WII_PAD_WIIMOTE: return "Wii Remote";
	default: return "No controller detected";
	}
}


// Debug-only scripted input for unattended runs (coop-debug worktree).
//
// The install directory holds input-script.txt, one line per step:
//
//   <start_ms> <duration_ms> <player> <buttons> [stickX stickY]
//   calibrate <start_ms> <player>
//   seek <start_ms> <player> <targetX> <targetY> [tolerance] [max_ms]
//   seekball <start_ms> <player> [max_ms]
//   seekrun <start_ms> <player> [max_ms]
//   seekcase <start_ms> <player> [max_ms] [catches]
//   taps <start_ms> <end_ms> <player> <period_ms> <on_ms> <buttons>
//   dancehit <start_ms> <end_ms> <player> <period_ms> <on_ms>
//   warp <start_ms> <player> <targetX> <targetY> [queryZ]
//   money <start_ms> <amount>
//
// The first form sets buttons and an optional stick (percent) for a time.
// The taps form (REVC-50) presses its buttons for on_ms out of every period_ms
// between start_ms and end_ms -- one line for a rhythm game's whole round.
// The dancehit form (REVC-50) is taps for the dance-off: every tap presses
// only the chip currently shown to that player (jump, duck or the nod), so an
// unattended run plays the chips the game actually asks for.
// calibrate measures, in a car, which raw stick direction drives forward and
// which turns the heading up, and logs the table once.  seek drives a player
// towards a world point every frame (gas plus steer towards it) and logs the
// distance once a second.  seekball is seek with the Caddy football as its
// target every frame: it never arrives and keeps pushing the ball wherever
// the mode has put it.  seekrun is seek with the smuggling run's target for
// that player: their crate, then the drop ring, at unloading speed.  seekcase
// is seek with the cop shift's open case as its target: the suspect's car (or
// the runner on foot), chased down to a takedown.  With [catches] (REVC-49)
// it stops driving -- and brakes -- once the shift's streak reaches that
// many caught cases, so an unattended run parks the cruiser instead of
// chasing case after case into the traffic.
// Player 1..4 is the lead and the partners, times start at the first frame
// the game is playing, and '#' starts a comment.  The warp form (REVC-52)
// moves a player, or the vehicle they are in, to a ground point once -- used
// to put a partner's car inside a Pay'n'Spray without a cross-city drive.
// The money form adds to the party's wallet (player 1's), so an unattended
// run can pay for a respray.  The down form (REVC-54) kills a player once
// through the engine's own SetDie, and the arrest form puts them in
// PED_ARRESTED once, so the co-op death/arrest flow can be exercised without
// waiting for the police or a crash.  The hurt form (REVC-56) lowers one
// player's health and armour (never below 1 health) and the cheat form calls
// HealthCheat or ArmourCheat, so the party-wide cheat targeting can be checked
// without typing a PS2 button sequence:
//   hurt <start_ms> <player> <amount>
//   cheat <start_ms> health|armour|weapons
//
// REVC-60 adds the speaker form, which calls the Wiimote speaker entry points
// directly so an unattended run can exercise the speaker state machine in the
// game (the same functions the weapon, music and phone code call):
//   speaker <start_ms> shot|static|ring|wake
//   speaker <start_ms> call <length_ms> <sample_rate>
//
// REVC-63 adds the replay form, which presses the replay key (F1, the
// CPad::TempKeyState.F[0] edge that CReplay::Update tests) so an unattended
// run can trigger and exit replay:
//   replay <start_ms> <seconds>   press F1 at start_ms, again <seconds> later
//   replay <start_ms> stop        press F1 once at start_ms
//
// (REVC-64) adds three debug-only steps to exercise the HD replay file and the
// co-op save/load path in an unattended run:
//   replaykey <start_ms> f1|f2|f3   press that replay function key for one frame
//                                   (F2 saves replay.rep, F3 loads and plays it)
//   save <start_ms>                 SaveGameForPause into the quicksave slot
//                                   while the whole party is present
//   load <start_ms>                 load that quicksave through the same flags
//                                   the pause-menu Load Game option sets
//
// (REVC-67) adds debug-only steps for the hideout garage rehearsal:
//   gset <start_ms> <garage> <type> [max_stored] [stored_cars]
//                                   turn an existing garage into a hideout type
//                                   in GS_FULLYCLOSED and seed its stored cars
//   glog <start_ms> <garage>        log the garage state, bounds, stored count
//                                   and each player's rectangle distance
//   hcar <start_ms> <player> <x> <y>
//                                   spawn a parked Cheetah and seat that player
//                                   as its driver (for the in-car boundary)

#define WII_SCRIPTED_INPUT 1

#ifdef WII_SCRIPTED_INPUT

namespace {

enum ScriptedKind { SCRIPT_INPUT, SCRIPT_CALIBRATE, SCRIPT_SEEK, SCRIPT_SEEKBALL, SCRIPT_SEEKRUN, SCRIPT_SEEKCASE, SCRIPT_TAPS, SCRIPT_DANCEHIT, SCRIPT_WARP, SCRIPT_MONEY, SCRIPT_DOWN, SCRIPT_ARREST, SCRIPT_ATTACKS, SCRIPT_HURT, SCRIPT_CHEAT, SCRIPT_SPEAKER, SCRIPT_REPLAY, SCRIPT_REPLAYKEY, SCRIPT_SAVE, SCRIPT_LOAD, SCRIPT_GSET, SCRIPT_GLOG, SCRIPT_HCAR };

struct ScriptedStep
{
	ScriptedKind kind;
	u32 start;
	u32 duration;
	int player;
	CControllerState state;
	// REVC-50: the taps step presses its buttons for onMs out of every period
	// while the script clock is below endMs.  A rhythm game needs a press
	// every beat for a minute; one line per press would not fit the script.
	u32 period;
	u32 onMs;
	u32 endMs;
	bool hasStick;
	int16 stickX;
	int16 stickY;
	bool applied;
	float targetX;
	float targetY;
	float targetZ;
	bool hasTargetZ;
	float tolerance;
	u32 maxMs;
	u32 logAt;
	bool finished;
	// REVC-49: seekcase stops chasing once the shift's streak reaches this
	// many caught cases (0: never stops early).
	int catches;
	// REVC-56: which cheat a SCRIPT_CHEAT step invokes (0 health, 1 armour,
	// REVC-60: 2 weapons).
	int cheatKind;
	// REVC-60: which speaker entry point a SCRIPT_SPEAKER step calls
	// (0 shot, 1 static, 2 ring, 3 wake, 4 call), and the call's line length
	// and sample rate.
	int speakerKind;
	u32 callLengthMs;
	u32 callRate;
	// REVC-63: whether the replay step's F1 press is held for this frame and
	// whether its second (exit) press has been made.
	bool replayKeyDown;
	bool replaySecond;
	// REVC-64: which CPad::TempKeyState.F[] index a replaykey step presses.
	int replayKeyIndex;
	// REVC-47: the seekrun step's last target, so a new crate or the drop
	// ring re-arms the arrival latch instead of holding the old brake.
	bool runHasTarget;
	float runTargetX;
	float runTargetY;
	// REVC-67: hideout garage rehearsal step fields.
	int garageIndex;
	int garageType;
	int maxStored;
	int storedCars;
};

constexpr int kMaxScriptSteps = 64;
ScriptedStep s_script[kMaxScriptSteps];
int s_scriptSteps = -1;	// -1: not read yet
u64 s_scriptBase;
u32 s_scriptNow;	// the script clock of the last frame

// REVC-40: what the last seek step for each player is doing, read by the
// pitch trace so one log line carries both the car and the seek state.
struct SeekStatus
{
	float targetX;
	float targetY;
	float distance;
	bool arrived;
	bool active;
};
SeekStatus s_seekStatus[4];

// Measured by calibrate: +1 when a positive stick value drives the car forward
// (drive) and when it raises the heading (turn).
//
// REVC-43: the turn default is -1, not +1.  The game takes the steering as
// `m_fSteerInput += (-LeftStickX/128.0f - ...)` (CAutomobile::ProcessControl)
// and turns the heading by +m_fSteerAngle, so a POSITIVE stick value lowers
// the heading.  A script without a calibrate step (all of them) used +1 and
// steered away from its target: run 10's log shows error -118 deg growing to
// -155 deg with steer -100.  calibrate still overrides this when it runs.
int s_driveSign = 1;
int s_turnSign = -1;

int
PadForPlayer(int player)
{
	return player <= 1 ? PAD1 : PAD_COOP + (player - 2);
}

float
WrapAngle(float angle)
{
	while(angle > PI)
		angle -= 2.0f*PI;
	while(angle < -PI)
		angle += 2.0f*PI;
	return angle;
}

// Where a player is and which way they face: the car they drive if any, so the
// heading is the car's own.
bool
PlayerPose(int player, CVector &pos, float &heading)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(player - 1);
	if(ped == nullptr)
		return false;
	if(ped->bInVehicle && ped->m_pMyVehicle != nullptr){
		pos = ped->m_pMyVehicle->GetPosition();
		heading = ped->m_pMyVehicle->GetForward().Heading();
	}else{
		pos = ped->GetPosition();
		heading = ped->GetForward().Heading();
	}
	return true;
}

// Four 1.2 s phases with gas held: Y+, Y-, X+, X-.  The displacement along the
// forward axis says which way Y drives, the heading change says which way X
// turns.
void
ApplyCalibration(int player, CControllerState &state, u32 t)
{
	static int phase = -1;
	static u32 phaseAt;
	static CVector from;
	static float headingFrom;
	constexpr u32 kPhaseMs = 1200;

	CVector pos;
	float heading;
	if(!PlayerPose(player, pos, heading))
		return;
	if(phase < 0){
		phase = 0;
		phaseAt = t;
		from = pos;
		headingFrom = heading;
		SYS_Report("WII cal: player %d from %.1f %.1f h=%.0f\n",
		           player, pos.x, pos.y, heading*180.0f/PI);
	}
	if(t - phaseAt >= kPhaseMs){
		const CVector moved = pos - from;
		const float along = moved.x*-Sin(headingFrom) + moved.y*Cos(headingFrom);
		const float turn = WrapAngle(heading - headingFrom)*180.0f/PI;
		switch(phase){
		case 0:
			SYS_Report("WII cal: Y+ along=%.1f\n", along);
			s_driveSign = along >= 0.0f ? 1 : -1;
			break;
		case 1: SYS_Report("WII cal: Y- along=%.1f\n", along); break;
		case 2:
			SYS_Report("WII cal: X+ turn=%.0f\n", turn);
			s_turnSign = turn >= 0.0f ? 1 : -1;
			break;
		case 3:
			SYS_Report("WII cal: X- turn=%.0f (drive sign %d, turn sign %d)\n",
			           turn, s_driveSign, s_turnSign);
			break;
		}
		phase++;
		phaseAt = t;
		from = pos;
		headingFrom = heading;
		if(phase > 3)
			phase = -1;
	}
	state.Cross = 255;
	switch(phase){
	case 0: state.LeftStickY = 327; break;
	case 1: state.LeftStickY = -327; break;
	case 2: state.LeftStickX = 327; break;
	case 3: state.LeftStickX = -327; break;
	default: break;
	}
}

// REVC-49: the cop shift's case, followed along the car path network while
// the suspect is far away, so the scripted cruiser goes round buildings
// instead of driving into a wall.  One cache per player, refreshed every
// half second or when the suspect has moved 40 m.
struct CasePathWaypoint
{
	CPathNode *nodes[32];
	int num;
	CVector target;
	u32 at;
};
CasePathWaypoint s_casePath[4];

bool
CasePathAim(int player, CVehicle *veh, const CVector &target, u32 t, CVector &out)
{
	CasePathWaypoint &p = s_casePath[player];
	if(p.num <= 0 || t < p.at || t - p.at >= 500 ||
	   (target - p.target).Magnitude2D() > 40.0f){
		p.at = t;
		p.target = target;
		p.num = 0;
		if(veh != nullptr){
			int16 num = 0;
			float dist = 0.0f;
			ThePaths.DoPathSearch(PATH_CAR, veh->GetPosition(), -1, target,
			                       p.nodes, &num, 32, veh, &dist, 999999.9f, -1);
			p.num = num;
		}
	}
	if(p.num <= 0 || veh == nullptr)
		return false;
	const CVector pos = veh->GetPosition();
	int pick = p.num - 1;
	for(int i = 0; i < p.num; i++){
		const CVector nodePos = p.nodes[i]->GetPosition();
		if((nodePos - pos).Magnitude2D() >= 12.0f){
			pick = i;
			break;
		}
	}
	out = p.nodes[pick]->GetPosition();
	return true;
}

void
ApplySeek(ScriptedStep &step, CControllerState &state, u32 t)
{
	CVector pos;
	float heading;
	if(!PlayerPose(step.player, pos, heading))
		return;
	CPlayerPed *ped = CCoop::GetPlayerPed(step.player - 1);
	CVehicle *veh = (ped != nullptr && ped->bInVehicle) ? ped->m_pMyVehicle : nullptr;
	const float speed = veh != nullptr ? veh->GetMoveSpeed().Magnitude() : 0.0f;
	// REVC-43: a ball-chasing seek targets the Caddy football wherever the
	// mode has put it (after a goal or a stuck reset), so the car keeps
	// pushing the ball instead of driving to one fixed point and stopping.
	float targetX = step.targetX;
	float targetY = step.targetY;
	float ballSpeed = 0.0f;
	bool seekBallLinedUp = false;
	// REVC-47: a run step follows the smuggling run's own target: the
	// player's crate, then the drop ring.  It re-arms whenever the target
	// moves (crate picked up, next leg laid out).
	bool runUnloading = false;
	float caseSpeed = 0.0f;
	float caseAhead = 0.0f;
	float caseDistance = 0.0f;
	float caseHealth = -1.0f;
	int caseStatus = -1;
	bool casePath = false;
	if(step.kind == SCRIPT_SEEKRUN){
		CVector target;
		if(!CCoopModes::GetRunTarget(step.player - 1, target, runUnloading))
			return;
		const float dx = target.x - step.runTargetX;
		const float dy = target.y - step.runTargetY;
		if(!step.runHasTarget || dx*dx + dy*dy > 25.0f*25.0f){
			step.runHasTarget = true;
			step.runTargetX = target.x;
			step.runTargetY = target.y;
			step.finished = false;
			step.logAt = t;
		}
		targetX = target.x;
		targetY = target.y;
	}else if(step.kind == SCRIPT_SEEKCASE){
		if(step.catches > 0 && !step.finished &&
		   CCoopModes::GetShiftStreak() >= (uint32)step.catches){
			step.finished = true;
			SYS_Report("WII seek: case p%d caught %u at t=%u\n", step.player,
			           (unsigned)CCoopModes::GetShiftStreak(), t);
		}
		if(step.catches > 0 && step.finished){
			if(veh != nullptr && speed > 0.02f)
				state.RightShoulder1 = 255;
			return;
		}
		CVector target, forward;
		if(!CCoopModes::GetShiftTarget(step.player - 1, target, &caseSpeed, &forward,
		                                &caseHealth, &caseStatus))
			return;
		const float rawDx = target.x - pos.x;
		const float rawDy = target.y - pos.y;
		const float rawDist = std::sqrt(rawDx*rawDx + rawDy*rawDy);
		// How far the cruiser is ahead of the suspect along its heading
		// (negative: behind it, positive: in front).
		caseAhead = -rawDx*forward.x - rawDy*forward.y;
		caseDistance = rawDist;
		float aimAhead, aimRight;
		ShiftCaseAimOffset(rawDist, caseAhead, aimAhead, aimRight);
		// Right = (forward.y, -forward.x).
		CVector aim(target.x + forward.x*aimAhead + forward.y*aimRight,
		             target.y + forward.y*aimAhead - forward.x*aimRight,
		             target.z);
		// Far away, follow the car path network to the suspect so the cruiser
		// goes round buildings instead of into a wall; close in, aim straight.
		if(ShiftCaseUsePath(rawDist) && CasePathAim(step.player - 1, veh, target, t, aim))
			casePath = true;
		targetX = aim.x;
		targetY = aim.y;
	}else if(step.kind == SCRIPT_SEEKBALL){
		CVector ball;
		if(!CCoopModes::GetPitchBallPosition(ball, &ballSpeed))
			return;
		// Push the ball towards goal 1: line up on the ball-to-goal line
		// behind the ball, then dribble it towards the goal centre.
		//
		// Targets and speeds came from the runs:
		//  - Aiming 4 m beyond the ball slid the car round its side (run 5).
		//  - Aiming at the ball with a fixed 0.22 cap let the car accelerate
		//    past the ball to the east (run 9: car 0.164, ball 0.129) and the
		//    ball rolled almost due north, stopping 4.6 m from the goal centre
		//    -- 0.1 m outside the 4.5 m radius.
		// So while lined up the target is the ball and the speed is matched to
		// the ball's own speed plus a small margin: the car stays behind it
		// and keeps pushing instead of overtaking it.  When the car has
		// drifted off the line it goes back to the approach point first.
		CVector push(0.0f, 1.0f, 0.0f);
		CVector goal;
		const bool haveGoal = CCoopModes::GetPitchGoalPosition(1, goal);
		if(haveGoal){
			push = goal - ball;
			push.z = 0.0f;
			if(push.Magnitude2D() > 0.1f)
				push.Normalise();
			else
				push = CVector(0.0f, 1.0f, 0.0f);
		}
		const CVector approach = ball - push*6.0f;
		const CVector toBall(ball.x - pos.x, ball.y - pos.y, 0.0f);
		const float toBallLength = toBall.Magnitude2D();
		const bool linedUp = (pos - approach).Magnitude2D() < 3.0f &&
			toBallLength > 0.1f &&
			DotProduct(toBall, push) > 0.6f*toBallLength;
		seekBallLinedUp = linedUp;
		if(linedUp){
			targetX = ball.x;
			targetY = ball.y;
		}else{
			targetX = approach.x;
			targetY = approach.y;
		}
	}
	const CVector delta(targetX - pos.x, targetY - pos.y, 0.0f);
	const float distance = delta.Magnitude2D();
	SeekStatus &seekStatus = s_seekStatus[step.player - 1];
	seekStatus.targetX = targetX;
	seekStatus.targetY = targetY;
	seekStatus.distance = distance;
	seekStatus.arrived = step.finished;
	seekStatus.active = true;
	if(step.kind != SCRIPT_SEEKBALL && distance <= step.tolerance){
		if(!step.finished){
			step.finished = true;
			SYS_Report("WII seek: p%d arrived d=%.1f at t=%u\n",
			           step.player, distance, t);
		}
		// Brake to a stop after arriving, so the next seek starts from rest
		// instead of from a 180 m coast.  A boat's foot brake is the Wii's
		// RightShoulder1 (CPad::GetBrake); Square is the handbrake.
		if(speed > 0.02f){
			if(step.kind == SCRIPT_SEEKRUN)
				state.RightShoulder1 = 255;
			else
				state.Square = 255;
		}
		return;
	}
	const SeekSolution solution = SolveSeek(pos.x, pos.y, heading, targetX, targetY);
	float steer = solution.steer;
	// Slow down near the target so a seek can line up and push a ball instead
	// of flying past it: full gas far away, a short stick inside 15 m.
	float speedCap = 1.0f;
	if(step.kind == SCRIPT_SEEKRUN){
		// See RunFormation.h: fetch the crate at speed, then sail to the
		// unload point at 6 m/s and brake to 1.5 m/s so the boat enters the
		// 35 m ring below the 3 m/s unloading speed.
		speedCap = RunSeekSpeedCap(runUnloading, distance);
	}else if(step.kind == SCRIPT_SEEKCASE){
		// Chase the suspect at full speed; once inside the 12 m cornering
		// range, come off the gas and brake so the crew stays on top of it
		// while it is held still for the 1.2 s the takedown needs.
		speedCap = ShiftCaseSeekSpeedCap(caseDistance, caseSpeed, caseAhead, casePath);
	}else if(step.kind == SCRIPT_SEEKBALL){
		// Lined up: match the ball's speed plus a small margin (dribble).
		// Not lined up: turn round at a moderate speed -- a fast car turns in
		// a huge circle (run 4 looped 100 m away and never came back).
		float error = Abs(solution.error);
		if(error > PI/2)
			error = PI/2;
		if(seekBallLinedUp)
			speedCap = Min(0.3f, Max(0.08f, ballSpeed + 0.05f));
		else
			speedCap = Max(0.1f, 0.2f*Cos(error));
		// Facing straight away from the target, the signed error straddles
		// +180 and -180, and the steer flips from lock to lock every frame
		// (run 5: err 168 -> -178 -> -180 -> 180 -> 179 at speed 0.08, the
		// car never turned round).  Hold the turn direction there.
		static int s_lastTurn[4] = { 1, 1, 1, 1 };
		int &lastTurn = s_lastTurn[step.player - 1];
		const float errorDeg = Abs(solution.error)*180.0f/PI;
		if(errorDeg > 160.0f)
			steer = (float)lastTurn*100.0f;
		else if(errorDeg > 1.0f)
			lastTurn = solution.steer >= 0.0f ? 1 : -1;
	}else if(distance < 15.0f)
		speedCap = Max(0.06f, distance*0.01f);
	state.LeftStickX = (int16)(s_turnSign * steer * 3.27f);
	if(speed < speedCap)
		state.Cross = 255;
	else if(speed > speedCap*1.3f){
		if(step.kind == SCRIPT_SEEKRUN || step.kind == SCRIPT_SEEKCASE){
			state.RightShoulder1 = 255;
			// The case chase also pulls the handbrake (Wii: D-pad down,
			// CPad::GetHandBrake) so a cruiser cutting in front stops dead
			// as a roadblock instead of rolling through.
			if(step.kind == SCRIPT_SEEKCASE)
				state.DPadDown = 255;
		}else
			state.Square = 255;
	}
	if(t >= step.logAt){
		step.logAt = t + 1000;
		// One line that tells the three hypotheses apart in a single run:
		//   acc 0                      -> the pad reports no gas (controls disabled)
		//   acc > 0 but gas 0          -> the car zeroed it itself (ped state, brake)
		//   gas > 0, upz < 0.7         -> the car is not on its wheels
		//   gas > 0, upz ~ 1, speed 0  -> thrust is not reaching the ground
		bool groundFound = false;
		const float groundZ = veh != nullptr ?
			CWorld::FindGroundZFor3DCoord(veh->GetPosition().x, veh->GetPosition().y, veh->GetPosition().z + 5.0f, &groundFound) : 0.0f;
		CAutomobile *auto_ = (veh != nullptr && veh->IsCar()) ? (CAutomobile*)veh : nullptr;
		SYS_Report("WII seek: p%d d=%.1f tx=%.1f ty=%.1f err=%.0f steer=%.0f cross=%d acc=%d gas=%.2f gear=%d eng=%d hb=%d speed=%.2f upz=%.2f z=%.2f ground=%.2f wheels=%d ratio0=%.2f status=%d pedstate=%d at t=%u\n",
		           step.player, distance, targetX, targetY, solution.error*180.0f/PI, solution.steer,
		           state.Cross, CPad::GetPad(0)->GetAccelerate(),
		           veh != nullptr ? veh->m_fGasPedal : -1.0f,
		           veh != nullptr ? (int)veh->m_nCurrentGear : -1,
		           veh != nullptr && veh->bEngineOn ? 1 : 0,
		           veh != nullptr && veh->bIsHandbrakeOn ? 1 : 0,
		           veh != nullptr ? veh->GetMoveSpeed().Magnitude() : -1.0f,
		           veh != nullptr ? veh->GetUp().z : 0.0f,
		           veh != nullptr ? veh->GetPosition().z : 0.0f,
		           groundFound ? groundZ : -999.0f,
		           auto_ != nullptr ? (int)auto_->m_nWheelsOnGround : -1,
		           auto_ != nullptr ? auto_->m_aSuspensionSpringRatio[0] : -1.0f,
		           veh != nullptr ? (int)veh->GetStatus() : -1,
		           ped != nullptr ? (int)ped->m_nPedState : -1, t);
		if(step.kind == SCRIPT_SEEKCASE)
			SYS_Report("WII seek: case p%d d=%.1f ahead=%.1f suspect=%.2f speed=%.2f health=%.0f status=%d car=%.0f fire=%d path=%d tx=%.1f ty=%.1f cap=%.2f at t=%u\n",
			           step.player, caseDistance, caseAhead, caseSpeed,
			           veh != nullptr ? veh->GetMoveSpeed().Magnitude() : -1.0f,
			           caseHealth, caseStatus,
			           veh != nullptr ? veh->m_fHealth : -1.0f,
			           veh != nullptr && veh->m_pCarFire != nil ? 1 : 0,
			           casePath ? 1 : 0, targetX, targetY, speedCap, t);
	}
}

void
applyButtonTokens(const char *buttons, CControllerState &state)
{
	char copy[128];
	std::strncpy(copy, buttons, sizeof(copy) - 1);
	copy[sizeof(copy) - 1] = '\0';
	for(char *token = std::strtok(copy, ","); token != nullptr; token = std::strtok(nullptr, ",")){
		if(std::strcmp(token, "a") == 0) state.Cross = 255;
		else if(std::strcmp(token, "b") == 0) state.Circle = 255;
		else if(std::strcmp(token, "x") == 0) state.Square = 255;
		else if(std::strcmp(token, "y") == 0) state.Triangle = 255;
		else if(std::strcmp(token, "z") == 0) state.RightShock = 255;
		else if(std::strcmp(token, "start") == 0) state.Start = 255;
		else if(std::strcmp(token, "select") == 0) state.Select = 255;
		else if(std::strcmp(token, "up") == 0) state.DPadUp = 255;
		else if(std::strcmp(token, "down") == 0) state.DPadDown = 255;
		else if(std::strcmp(token, "left") == 0) state.DPadLeft = 255;
		else if(std::strcmp(token, "right") == 0) state.DPadRight = 255;
		else if(std::strcmp(token, "l") == 0) state.RightShoulder1 = 255;
		else if(std::strcmp(token, "r") == 0) state.LeftShoulder1 = 255;
		else if(std::strcmp(token, "zl") == 0) state.LeftShock = 255;
		else if(std::strcmp(token, "l2") == 0) state.LeftShoulder2 = 255;
		else if(std::strcmp(token, "zr") == 0) state.RightShoulder2 = 255;
	}
}

void
loadInputScript(void)
{
	s_scriptSteps = 0;
	FILE *file = std::fopen("input-script.txt", "r");
	if(file == nullptr){
		SYS_Report("WII input: no input-script.txt\n");
		return;
	}
	char line[256];
	while(s_scriptSteps < kMaxScriptSteps && std::fgets(line, sizeof(line), file) != nullptr){
		if(char *hash = std::strchr(line, '#'))
			*hash = '\0';
		unsigned int start = 0, duration = 0, maxMs = 15000;
		int player = 0, stickX = 0, stickY = 0;
		float targetX = 0.0f, targetY = 0.0f, tolerance = 2.0f;
		char buttons[128] = {0};
		const int calFields = std::sscanf(line, "calibrate %u %d", &start, &player);
		int seekFields = 0;
		int seekBallFields = 0;
		int seekRunFields = 0;
		int seekCaseFields = 0;
		int catches = 0;
		int tapFields = 0;
		unsigned int tapEnd = 0, tapPeriod = 0, tapOn = 0;
		char tapButtons[128] = {0};
		int danceHitFields = 0;
		unsigned int danceEnd = 0, dancePeriod = 0, danceOn = 0;
		int warpFields = 0;
		float warpZ = 0.0f;
		int moneyFields = 0;
		unsigned int moneyAmount = 0;
		int downFields = 0;
		int arrestFields = 0;
		int attacksFields = 0;
		int hurtFields = 0;
		unsigned int hurtAmount = 0;
		int cheatFields = 0;
		char cheatName[32] = {0};
		int speakerFields = 0;
		char speakerName[32] = {0};
		unsigned int callLengthMs = 0, callRate = 0;
		int replayFields = 0;
		char replayArg[32] = {0};
		unsigned int replaySeconds = 0;
		// (REVC-64) debug steps for replaykey / save / load.
		int replayKeyFields = 0;
		char replayKeyName[32] = {0};
		int saveFields = 0;
		int loadFields = 0;
		// (REVC-67) hideout garage rehearsal steps.
		int gsetFields = 0;
		int glogFields = 0;
		int hcarFields = 0;
		int garageIndex = 0, garageType = 0, maxStored = 4, storedCars = 0;
		float carX = 0.0f, carY = 0.0f;
		if(calFields != 2){
			seekFields = std::sscanf(line, "seek %u %d %f %f %f %u",
			                         &start, &player, &targetX, &targetY,
			                         &tolerance, &maxMs);
			if(seekFields < 4){
				seekBallFields = std::sscanf(line, "seekball %u %d %u",
				                              &start, &player, &maxMs);
				if(seekBallFields < 2){
					seekRunFields = std::sscanf(line, "seekrun %u %d %u",
					                             &start, &player, &maxMs);
					if(seekRunFields < 2){
						seekCaseFields = std::sscanf(line, "seekcase %u %d %u %d",
						                              &start, &player, &maxMs, &catches);
						if(seekCaseFields < 2){
							tapFields = std::sscanf(line, "taps %u %u %d %u %u %127s",
							                         &start, &tapEnd, &player, &tapPeriod,
							                         &tapOn, tapButtons);
							if(tapFields < 6)
								danceHitFields = std::sscanf(line, "dancehit %u %u %d %u %u",
								                              &start, &danceEnd, &player,
								                              &dancePeriod, &danceOn);
						}
					}
				}
			}
		}
		if(calFields != 2 && seekFields < 4 && seekBallFields < 2 && seekRunFields < 2
		   && seekCaseFields < 2 && tapFields < 6 && danceHitFields < 5){
			warpFields = std::sscanf(line, "warp %u %d %f %f %f",
			                          &start, &player, &targetX, &targetY, &warpZ);
			if(warpFields < 4){
				moneyFields = std::sscanf(line, "money %u %u", &start, &moneyAmount);
				if(moneyFields < 2){
					downFields = std::sscanf(line, "down %u %d", &start, &player);
					if(downFields < 2){
						arrestFields = std::sscanf(line, "arrest %u %d", &start, &player);
						if(arrestFields < 2){
							attacksFields = std::sscanf(line, "attacks %u", &start);
							if(attacksFields != 1){
								hurtFields = std::sscanf(line, "hurt %u %d %u", &start, &player, &hurtAmount);
								if(hurtFields < 3){
									cheatFields = std::sscanf(line, "cheat %u %31s", &start, cheatName);
									if(cheatFields != 2){
										speakerFields = std::sscanf(line, "speaker %u %31s", &start, speakerName);
										if(speakerFields != 2){
											replayFields = std::sscanf(line, "replay %u %31s", &start, replayArg);
											if(replayFields != 2){
												// (REVC-64)
												replayKeyFields = std::sscanf(line, "replaykey %u %31s", &start, replayKeyName);
												if(replayKeyFields != 2){
													saveFields = std::sscanf(line, "save %u", &start);
													if(saveFields != 1){
														loadFields = std::sscanf(line, "load %u", &start);
														if(loadFields != 1){
															// (REVC-67)
															gsetFields = std::sscanf(line, "gset %u %d %d %d %d",
															                         &start, &garageIndex, &garageType,
															                         &maxStored, &storedCars);
															if(gsetFields < 3){
																glogFields = std::sscanf(line, "glog %u %d",
																                         &start, &garageIndex);
																if(glogFields != 2)
																	hcarFields = std::sscanf(line, "hcar %u %d %f %f",
																	                         &start, &player, &carX, &carY);
															}
														}
													}
												}
											}
										}
									}
								}
							}
						}
					}
				}
			}
		}
		ScriptedStep &step = s_script[s_scriptSteps];
		step = ScriptedStep();
		step.state.Clear();
		if(calFields == 2){
			if(player < 1 || player > 4)
				continue;
			step.kind = SCRIPT_CALIBRATE;
			step.start = start;
			step.player = player;
			step.duration = 4*1200 + 200;
		}else if(seekFields >= 4){
			if(player < 1 || player > 4)
				continue;
			step.kind = SCRIPT_SEEK;
			step.start = start;
			step.player = player;
			step.targetX = targetX;
			step.targetY = targetY;
			step.tolerance = tolerance;
			step.maxMs = maxMs;
			step.logAt = start;
		}else if(seekBallFields >= 2){
			if(player < 1 || player > 4)
				continue;
			step.kind = SCRIPT_SEEKBALL;
			step.start = start;
			step.player = player;
			step.tolerance = 0.0f;
			step.maxMs = maxMs;
			step.logAt = start;
		}else if(seekRunFields >= 2){
			if(player < 1 || player > 4)
				continue;
			step.kind = SCRIPT_SEEKRUN;
			step.start = start;
			step.player = player;
			step.tolerance = 6.0f;
			step.maxMs = maxMs;
			step.logAt = start;
		}else if(seekCaseFields >= 2){
			if(player < 1 || player > 4)
				continue;
			step.kind = SCRIPT_SEEKCASE;
			step.start = start;
			step.player = player;
			step.tolerance = 0.0f;
			step.maxMs = maxMs;
			step.logAt = start;
			step.catches = catches > 0 ? catches : 0;
		}else if(tapFields >= 6){
			if(player < 1 || player > 4 || tapPeriod == 0 || tapOn == 0 || tapEnd <= start)
				continue;
			step.kind = SCRIPT_TAPS;
			step.start = start;
			step.endMs = tapEnd;
			step.period = tapPeriod;
			step.onMs = tapOn;
			step.player = player;
			applyButtonTokens(tapButtons, step.state);
		}else if(danceHitFields >= 5){
			if(player < 1 || player > 4 || dancePeriod == 0 || danceOn == 0 || danceEnd <= start)
				continue;
			step.kind = SCRIPT_DANCEHIT;
			step.start = start;
			step.endMs = danceEnd;
			step.period = dancePeriod;
			step.onMs = danceOn;
			step.player = player;
		}else if(warpFields >= 4){
			if(player < 1 || player > 4)
				continue;
			step.kind = SCRIPT_WARP;
			step.start = start;
			step.player = player;
			step.targetX = targetX;
			step.targetY = targetY;
			step.targetZ = warpZ;
			step.hasTargetZ = warpFields >= 5;
		}else if(moneyFields == 2){
			step.kind = SCRIPT_MONEY;
			step.start = start;
			step.duration = moneyAmount;
		}else if(downFields == 2){
			if(player < 1 || player > 4)
				continue;
			step.kind = SCRIPT_DOWN;
			step.start = start;
			step.player = player;
		}else if(arrestFields == 2){
			if(player < 1 || player > 4)
				continue;
			step.kind = SCRIPT_ARREST;
			step.start = start;
			step.player = player;
		}else if(attacksFields == 1){
			step.kind = SCRIPT_ATTACKS;
			step.start = start;
		}else if(hurtFields == 3){
			if(player < 1 || player > 4 || hurtAmount == 0)
				continue;
			step.kind = SCRIPT_HURT;
			step.start = start;
			step.player = player;
			step.duration = hurtAmount;
		}else if(cheatFields == 2){
			if(std::strcmp(cheatName, "health") == 0)
				step.cheatKind = 0;
			else if(std::strcmp(cheatName, "armour") == 0)
				step.cheatKind = 1;
			else if(std::strcmp(cheatName, "weapons") == 0)
				step.cheatKind = 2;
			else
				continue;
			step.kind = SCRIPT_CHEAT;
			step.start = start;
			step.player = 1;
		}else if(speakerFields == 2){
			if(std::strcmp(speakerName, "shot") == 0)
				step.speakerKind = 0;
			else if(std::strcmp(speakerName, "static") == 0)
				step.speakerKind = 1;
			else if(std::strcmp(speakerName, "ring") == 0)
				step.speakerKind = 2;
			else if(std::strcmp(speakerName, "wake") == 0)
				step.speakerKind = 3;
			else if(std::strcmp(speakerName, "call") == 0)
				step.speakerKind = 4;
			else
				continue;
			if(step.speakerKind == 4){
				if(std::sscanf(line, "speaker %u %31s %u %u", &start, speakerName,
				                &callLengthMs, &callRate) != 4)
					continue;
				step.callLengthMs = callLengthMs;
				step.callRate = callRate;
			}
			step.kind = SCRIPT_SPEAKER;
			step.start = start;
			step.player = 1;
		}else if(replayFields == 2){
			if(std::strcmp(replayArg, "stop") == 0)
				replaySeconds = 0;
			else if(std::sscanf(replayArg, "%u", &replaySeconds) != 1)
				continue;
			step.kind = SCRIPT_REPLAY;
			step.start = start;
			step.player = 1;
			step.duration = replaySeconds * 1000;
		}else if(replayKeyFields == 2){
			// (REVC-64) F1/F2/F3 map directly to CPad::TempKeyState.F[0..2].
			if(std::strcmp(replayKeyName, "f1") == 0)
				step.replayKeyIndex = 0;
			else if(std::strcmp(replayKeyName, "f2") == 0)
				step.replayKeyIndex = 1;
			else if(std::strcmp(replayKeyName, "f3") == 0)
				step.replayKeyIndex = 2;
			else
				continue;
			step.kind = SCRIPT_REPLAYKEY;
			step.start = start;
			step.player = 1;
		}else if(saveFields == 1){
			// (REVC-64) quicksave with the whole party present.
			step.kind = SCRIPT_SAVE;
			step.start = start;
			step.player = 1;
		}else if(loadFields == 1){
			// (REVC-64) load that quicksave through the pause-menu route.
			step.kind = SCRIPT_LOAD;
			step.start = start;
			step.player = 1;
		}else if(gsetFields >= 3){
			// (REVC-67) convert a garage into a hideout type in GS_FULLYCLOSED
			// and seed its stored-car slots.  Without a gset line this table
			// is never touched.
			if(garageIndex < 0 || garageIndex >= NUM_GARAGES || garageType < 0 ||
			   garageType > 255 || maxStored < 0 || maxStored > 255 ||
			   storedCars < 0 || storedCars > NUM_GARAGE_STORED_CARS)
				continue;
			step.kind = SCRIPT_GSET;
			step.start = start;
			step.player = 1;
			step.garageIndex = garageIndex;
			step.garageType = garageType;
			step.maxStored = maxStored;
			step.storedCars = storedCars;
		}else if(glogFields == 2){
			if(garageIndex < 0 || garageIndex >= NUM_GARAGES)
				continue;
			step.kind = SCRIPT_GLOG;
			step.start = start;
			step.player = 1;
			step.garageIndex = garageIndex;
		}else if(hcarFields >= 4){
			if(player < 1 || player > 4)
				continue;
			step.kind = SCRIPT_HCAR;
			step.start = start;
			step.player = player;
			step.targetX = carX;
			step.targetY = carY;
		}else{
			const int fields = std::sscanf(line, "%u %u %d %127s %d %d",
			                               &start, &duration, &player, buttons, &stickX, &stickY);
			if(fields < 4 || player < 1 || player > 4 || duration == 0)
				continue;
			step.kind = SCRIPT_INPUT;
			step.start = start;
			step.duration = duration;
			step.player = player;
			step.hasStick = fields >= 6;
			step.stickX = (int16)(stickX * 327);
			step.stickY = (int16)(stickY * 327);
			applyButtonTokens(buttons, step.state);
		}
		s_scriptSteps++;
	}
	std::fclose(file);
	SYS_Report("WII input: script loaded, %d steps\n", s_scriptSteps);
}

void
applyScriptedStep(const ScriptedStep &step, CControllerState &state)
{
	state.Cross |= step.state.Cross;
	state.Circle |= step.state.Circle;
	state.Square |= step.state.Square;
	state.Triangle |= step.state.Triangle;
	state.Start |= step.state.Start;
	state.Select |= step.state.Select;
	state.DPadUp |= step.state.DPadUp;
	state.DPadDown |= step.state.DPadDown;
	state.DPadLeft |= step.state.DPadLeft;
	state.DPadRight |= step.state.DPadRight;
	state.LeftShoulder1 |= step.state.LeftShoulder1;
	state.LeftShoulder2 |= step.state.LeftShoulder2;
	state.RightShoulder1 |= step.state.RightShoulder1;
	state.RightShoulder2 |= step.state.RightShoulder2;
	state.LeftShock |= step.state.LeftShock;
	state.RightShock |= step.state.RightShock;
	if(step.hasStick){
		state.LeftStickX = step.stickX;
		state.LeftStickY = step.stickY;
	}
}

// Moves a player -- or the vehicle they are sitting in -- to a ground point
// once.  Used by the hidden Dolphin checks to put a partner's car inside a
// garage; the party leash is told this was a teleport.
void
ApplyWarp(const ScriptedStep &step)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(step.player - 1);
	if(ped == nullptr)
		return;
	CVector target(step.targetX, step.targetY, 0.0f);
	bool found = false;
	const float queryZ = step.hasTargetZ ? step.targetZ : ped->GetPosition().z + 2.0f;
	const float ground = CWorld::FindGroundZFor3DCoord(target.x, target.y, queryZ, &found);
	target.z = found ? ground : ped->GetPosition().z;
	CVehicle *veh = (ped->bInVehicle && ped->m_pMyVehicle != nullptr) ? ped->m_pMyVehicle : nullptr;
	if(veh != nullptr){
		target.z += veh->GetDistanceFromCentreOfMassToBaseOfModel() + 0.20f;
		veh->Teleport(target);
		veh->SetOrientation(0.0f, 0.0f, 0.0f);
		veh->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
		veh->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
		veh->AutoPilot.m_nCarMission = MISSION_NONE;
		veh->bIsHandbrakeOn = true;
	}else{
		target.z += 1.0f;
		ped->Teleport(target);
	}
	CCoop::ClearTeleportWatch();
}

// REVC-67: debug-only hideout garage setup for the Dolphin rehearsal.  Turns
// one of the free-roam script's garages into a hideout type, leaves it in
// GS_FULLYCLOSED and seeds (or clears) that hideout's four stored-car slots.
// Nothing here runs unless the input script has a `gset` step.
void
ApplyGarageSet(const ScriptedStep &step, int stepIndex, u32 t)
{
	if(step.garageIndex < 0 || step.garageIndex >= NUM_GARAGES)
		return;
	CGarage &garage = CGarages::aGarages[step.garageIndex];
	const uint8 type = (uint8)step.garageType;
	garage.m_eGarageType = type;
	garage.m_eGarageState = GS_FULLYCLOSED;
	garage.m_fDoorPos = 0.0f;
	garage.m_bDeactivated = false;
	garage.m_nMaxStoredCars = (uint8)step.maxStored;
	garage.UpdateDoorsHeight();
	const int safeIdx = CGarages::FindSafeHouseIndexForGarageType(type);
	if(safeIdx >= 0){
		for(int i = 0; i < NUM_GARAGE_STORED_CARS; i++){
			if(i < step.storedCars){
				CGarages::aCarsInSafeHouses[safeIdx][i].Init();
				CGarages::aCarsInSafeHouses[safeIdx][i].SetModelForDebug(MI_CHEETAH);
			}else{
				CGarages::aCarsInSafeHouses[safeIdx][i].Clear();
			}
		}
	}
	const int stored = safeIdx >= 0 ? CGarages::CountCarsInHideoutGarage(type) : -1;
	SYS_Report("WII input: step %d gset garage=%d type=%d state=%d max=%d stored=%d bounds=%.6f,%.6f..%.6f,%.6f door1=%d door2=%d at t=%u\n",
	           stepIndex, step.garageIndex, (int)type, (int)garage.m_eGarageState,
	           (int)garage.m_nMaxStoredCars, stored,
	           garage.m_fInfX, garage.m_fInfY, garage.m_fSupX, garage.m_fSupY,
	           garage.m_pDoor1 != nullptr ? 1 : 0, garage.m_pDoor2 != nullptr ? 1 : 0, t);
}

// REVC-67: one-shot observable snapshot of a garage and every player's
// rectangle distance.  It calls the same strict rule the hideout branch uses,
// so the log shows equality at the radius as strict=0.
void
ApplyGarageLog(const ScriptedStep &step, int stepIndex, u32 t)
{
	if(step.garageIndex < 0 || step.garageIndex >= NUM_GARAGES)
		return;
	CGarage &garage = CGarages::aGarages[step.garageIndex];
	const int stored = CGarages::IsThisGarageTypeSafehouse(garage.m_eGarageType) ?
		CGarages::CountCarsInHideoutGarage(garage.m_eGarageType) : -1;
	const float doorX = garage.m_pDoor1 ? garage.m_pDoor1->GetPosition().x : 0.0f;
	const float doorY = garage.m_pDoor1 ? garage.m_pDoor1->GetPosition().y : 0.0f;
	SYS_Report("WII input: step %d glog garage=%d type=%d state=%d max=%d stored=%d bounds=%.6f,%.6f..%.6f,%.6f door1=%d door2=%d doorpos=%.6f,%.6f at t=%u\n",
	           stepIndex, step.garageIndex, (int)garage.m_eGarageType,
	           (int)garage.m_eGarageState, (int)garage.m_nMaxStoredCars, stored,
	           garage.m_fInfX, garage.m_fInfY, garage.m_fSupX, garage.m_fSupY,
	           garage.m_pDoor1 != nullptr ? 1 : 0, garage.m_pDoor2 != nullptr ? 1 : 0,
	           doorX, doorY, t);
	GaragePartyMember members[NUMPLAYERS];
	for(int i = 0; i < NUMPLAYERS; i++){
		CPlayerPed *ped = CWorld::Players[i].m_pPed;
		members[i] = GaragePartyMember();
		members[i].present = ped != nullptr;
		CVector pos(0.0f, 0.0f, 0.0f);
		if(ped != nullptr){
			if(ped->InVehicle() && ped->m_pMyVehicle != nullptr){
				members[i].inVehicle = true;
				pos = ped->m_pMyVehicle->GetPosition();
			}else{
				pos = ped->GetPosition();
			}
			members[i].distanceSq = garage.CalcDistToGarageRectangleSquared(pos.x, pos.y);
		}
		SYS_Report("WII input:   glog p%d present=%d veh=%d pos=%.6f,%.6f distSq=%.9g\n",
		           i + 1, members[i].present ? 1 : 0, members[i].inVehicle ? 1 : 0,
		           pos.x, pos.y, members[i].distanceSq);
	}
	const float footSq = 2.8f * 2.8f;
	const float carSq = 10.0f * 10.0f;
	const bool strict = GaragePartyStrictlyWithin(members, NUMPLAYERS, footSq, carSq);
	const bool onFootDoor = GaragePartyStrictlyWithin(members, NUMPLAYERS, footSq, -1.0f);
	SYS_Report("WII input:   glog strict=%d onFootDoor=%d footRadiusSq=%.9g carRadiusSq=%.9g at t=%u\n",
	           strict ? 1 : 0, onFootDoor ? 1 : 0, footSq, carSq, t);
}

// REVC-67: spawn a parked test car at a ground point and seat a player at its
// wheel, mirroring the engine's own create-car + warp-player-into-car pair.
// Debug-only; only called from an `hcar` input-script step.
void
ApplyHcar(const ScriptedStep &step, int stepIndex, u32 t)
{
	CPlayerPed *ped = CCoop::GetPlayerPed(step.player - 1);
	if(ped == nullptr || ped->bInVehicle){
		SYS_Report("WII input: step %d hcar skipped player=%d present=%d veh=%d at t=%u\n",
		           stepIndex, step.player, ped != nullptr ? 1 : 0,
		           ped != nullptr && ped->bInVehicle ? 1 : 0, t);
		return;
	}
	if(!CStreaming::HasModelLoaded(MI_CHEETAH)){
		CStreaming::RequestModel(MI_CHEETAH, STREAMFLAGS_DEPENDENCY);
		CStreaming::LoadAllRequestedModels(false);
	}
	if(!CStreaming::HasModelLoaded(MI_CHEETAH)){
		SYS_Report("WII input: step %d hcar model not loaded at t=%u\n", stepIndex, t);
		return;
	}
	bool found = false;
	const float ground = CWorld::FindGroundZFor3DCoord(step.targetX, step.targetY,
	                                                   ped->GetPosition().z + 5.0f, &found);
	CVector pos(step.targetX, step.targetY, found ? ground : ped->GetPosition().z);
	CAutomobile *car = new CAutomobile(MI_CHEETAH, MISSION_VEHICLE);
	if(car == nullptr)
		return;
	pos.z += car->GetDistanceFromCentreOfMassToBaseOfModel() + 0.20f;
	car->SetPosition(pos);
	car->SetOrientation(0.0f, 0.0f, 0.0f);
	car->GetMatrix().UpdateRW();
	car->UpdateRwFrame();
	car->SetStatus(STATUS_ABANDONED);
	car->AutoPilot.m_nCarMission = MISSION_NONE;
	car->AutoPilot.m_nTempAction = TEMPACT_NONE;
	car->bEngineOn = false;
	car->bIsHandbrakeOn = true;
	car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	// Keep the test car exactly where it was put: a moving car settles on
	// its suspension and drifts a few millimetres, which would turn an exact
	// radius position into a point just inside it.
	car->SetIsStatic(true);
	CWorld::Add(car);
	ped->SetPedState(PED_IDLE);
	ped->SetMoveState(PEDMOVE_STILL);
	ped->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	ped->SetObjective(OBJECTIVE_ENTER_CAR_AS_DRIVER, car);
	bool seated = false;
	if(ped->m_objective == OBJECTIVE_ENTER_CAR_AS_DRIVER){
		ped->WarpPedIntoCar(car);
		ped->SetObjective(OBJECTIVE_NONE);
		seated = ped->bInVehicle && car->pDriver == ped;
	}
	car->SetIsStatic(true);
	car->bIsHandbrakeOn = true;
	car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
	SYS_Report("WII input: step %d (player %d) hcar model=%d pos=%.6f,%.6f seated=%d inVeh=%d at t=%u\n",
	           stepIndex, step.player, (int)MI_CHEETAH, pos.x, pos.y,
	           seated ? 1 : 0, ped->bInVehicle ? 1 : 0, t);
}

} // namespace

void
WiiPadScriptedInput(int padID, CControllerState &state)
{
	if(gGameState != GS_PLAYING_GAME)
		return;
	if(s_scriptSteps < 0)
		loadInputScript();
	if(s_scriptSteps == 0)
		return;
	if(s_scriptBase == 0){
		// Wall time: the script is the run's clock and the emulator's speed
		// varies, so the autotest duration (game time) has to be long enough
		// that the whole script fits at the fastest speed seen.
		s_scriptBase = gettime();
		SYS_Report("WII input: base set\n");
	}
	const u32 t = (u32)ticks_to_millisecs(gettime() - s_scriptBase);
	s_scriptNow = t;
	for(int i = 0; i < s_scriptSteps; i++){
		ScriptedStep &step = s_script[i];
		if(PadForPlayer(step.player) != padID)
			continue;
		if(t < step.start)
			continue;
		switch(step.kind){
		case SCRIPT_INPUT:
			if(t >= step.start + step.duration)
				break;
			applyScriptedStep(step, state);
			if(!step.applied){
				step.applied = true;
				SYS_Report("WII input: step %d (player %d) at t=%u\n", i, step.player, t);
			}
			break;
		case SCRIPT_TAPS:
			if(t >= step.endMs)
				break;
			if((t - step.start) % step.period >= step.onMs)
				break;
			applyScriptedStep(step, state);
			if(!step.applied){
				step.applied = true;
				SYS_Report("WII input: step %d (player %d) at t=%u\n", i, step.player, t);
			}
			break;
		case SCRIPT_DANCEHIT:
			if(t >= step.endMs)
				break;
			if((t - step.start) % step.period >= step.onMs)
				break;
			{
				const int prompt = CCoopModes::GetDancePrompt(step.player - 1);
				if(prompt == DANCE_JUMP)
					state.Square |= 255;
				else if(prompt == DANCE_DUCK)
					state.LeftShock |= 255;
				else if(prompt == DANCE_TWO)
					state.Triangle |= 255;
				else
					break;
			}
			if(!step.applied){
				step.applied = true;
				SYS_Report("WII input: step %d (player %d) at t=%u\n", i, step.player, t);
			}
			break;
		case SCRIPT_CALIBRATE:
			if(t < step.start + step.duration)
				ApplyCalibration(step.player, state, t);
			break;
		case SCRIPT_SEEK:
		case SCRIPT_SEEKBALL:
		case SCRIPT_SEEKRUN:
		case SCRIPT_SEEKCASE:
			// Kept running after it has arrived, so it can brake to a stop.
			if(t < step.start + step.maxMs)
				ApplySeek(step, state, t);
			break;
		case SCRIPT_WARP:
			if(!step.applied){
				step.applied = true;
				ApplyWarp(step);
				SYS_Report("WII input: step %d (player %d) warp to %.1f %.1f at t=%u\n",
				           i, step.player, step.targetX, step.targetY, t);
			}
			break;
		case SCRIPT_MONEY:
			if(!step.applied){
				step.applied = true;
				CWorld::Players[CWorld::PlayerInFocus].m_nMoney += (int)step.duration;
				SYS_Report("WII input: step %d money +%u = %d at t=%u\n",
				           i, step.duration, CWorld::Players[CWorld::PlayerInFocus].m_nMoney, t);
			}
			break;
		case SCRIPT_DOWN:
			if(!step.applied){
				step.applied = true;
				CPlayerPed *ped = CCoop::GetPlayerPed(step.player - 1);
				if(ped != nullptr)
					ped->SetDie();
				SYS_Report("WII input: step %d (player %d) down at t=%u\n",
				           i, step.player, t);
			}
			break;
		case SCRIPT_ARREST:
			if(!step.applied){
				step.applied = true;
				CPlayerPed *ped = CCoop::GetPlayerPed(step.player - 1);
				if(ped != nullptr)
					ped->SetPedState(PED_ARRESTED);
				SYS_Report("WII input: step %d (player %d) arrested at t=%u\n",
				           i, step.player, t);
			}
			break;
		case SCRIPT_ATTACKS:
			if(!step.applied){
				step.applied = true;
				EverybodyAttacksPlayerCheat();
				SYS_Report("WII input: step %d attacks at t=%u\n", i, t);
			}
			break;
		case SCRIPT_HURT:
			if(!step.applied){
				step.applied = true;
				CPlayerPed *ped = CCoop::GetPlayerPed(step.player - 1);
				if(ped != nullptr){
					ped->m_fHealth = ped->m_fHealth > (float)step.duration + 1.0f
						? ped->m_fHealth - (float)step.duration : 1.0f;
					ped->m_fArmour = ped->m_fArmour > (float)step.duration
						? ped->m_fArmour - (float)step.duration : 0.0f;
					SYS_Report("WII input: step %d (player %d) hurt %u -> health=%.0f armour=%.0f at t=%u\n",
					           i, step.player, step.duration, ped->m_fHealth, ped->m_fArmour, t);
				}
			}
			break;
		case SCRIPT_CHEAT:
			if(!step.applied){
				step.applied = true;
				if(step.cheatKind == 0)
					HealthCheat();
				else if(step.cheatKind == 1)
					ArmourCheat();
				else
					WeaponCheat1();
				SYS_Report("WII input: step %d cheat %s at t=%u\n",
				           i, step.cheatKind == 0 ? "health" :
				               (step.cheatKind == 1 ? "armour" : "weapons"), t);
			}
			break;
		case SCRIPT_SPEAKER:
			if(!step.applied){
				step.applied = true;
				const char *name = "?";
				u32 expansion = 0;
				const s32 channel = WiiPadSpeakerChannel();
				const s32 probe = channel >= 0 ? WPAD_Probe(channel, &expansion) : -999;
				switch(step.speakerKind){
				case 0: name = "shot"; WiiSpeakerPlayShot(); break;
				case 1: name = "static"; WiiSpeakerPlayTuneStatic(); break;
				case 2: name = "ring"; WiiSpeakerPlayRing(); break;
				case 3: name = "wake"; WiiSpeakerWake(); break;
				default:
					name = "call";
					if(WiiSpeakerBeginCall(step.callLengthMs, step.callRate)){
						// A short burst of a quiet tone, so the call path
						// encodes and starts its stream as a real line would.
						s16 samples[1024];
						for(int k = 0; k < 1024; k++)
							samples[k] = (s16)(4000.0f*std::sin(6.2831853f*440.0f*(float)k/(float)step.callRate));
						WiiSpeakerFeedCall(samples, 1024, 1);
						WiiSpeakerEndCall();
					}
					break;
				}
				SYS_Report("WII input: step %d speaker %s at t=%u chan=%d probe=%d\n",
				           i, name, t, (int)channel, (int)probe);
			}
			break;
		case SCRIPT_REPLAY:
			// REVC-63: press F1 for one frame (the edge CReplay::Update polls),
			// and if the step has a duration press it again that many ms later
			// to leave playback.  A frame with the key up in between keeps the
			// second press a fresh just-down edge.
			if(!step.applied){
				step.applied = true;
				CPad::TempKeyState.F[0] = 255;
				step.replayKeyDown = true;
				SYS_Report("WII input: step %d replay key F1 down at t=%u duration=%u\n",
				           i, t, step.duration);
			}else if(step.replayKeyDown){
				CPad::TempKeyState.F[0] = 0;
				step.replayKeyDown = false;
			}else if(step.duration > 0 && !step.replaySecond &&
			         t >= step.start + step.duration){
				step.replaySecond = true;
				step.replayKeyDown = true;
				CPad::TempKeyState.F[0] = 255;
				SYS_Report("WII input: step %d replay key F1 down (second) at t=%u\n",
				           i, t);
			}
			break;
		case SCRIPT_REPLAYKEY:
			// (REVC-64) one-frame edge on F1/F2/F3; releasing on the next
			// frame keeps each press a fresh just-down edge.
			if(!step.applied){
				step.applied = true;
				CPad::TempKeyState.F[step.replayKeyIndex] = 255;
				step.replayKeyDown = true;
				SYS_Report("WII input: step %d replay key F%d down at t=%u\n",
				           i, step.replayKeyIndex + 1, t);
			}else if(step.replayKeyDown){
				CPad::TempKeyState.F[step.replayKeyIndex] = 0;
				step.replayKeyDown = false;
			}
			break;
		case SCRIPT_SAVE:
			// (REVC-64) the engine's own quicksave entry point (the same one
			// the post-mission quicksave uses), with partners present.
			if(!step.applied){
				step.applied = true;
				const bool ok = SaveGameForPause(SAVE_TYPE_QUICKSAVE_FOR_SCRIPT);
				SYS_Report("WII input: step %d save quicksave ok=%d at t=%u\n",
				           i, ok ? 1 : 0, t);
			}
			break;
		case SCRIPT_LOAD:
			// (REVC-64) the same flags the pause-menu Load Game option sets,
			// followed by the slot validity check that fills LoadFileName.
			if(!step.applied){
				step.applied = true;
				const bool valid = CheckSlotDataValid(SLOT_COUNT);
				SYS_Report("WII input: step %d load quicksave valid=%d at t=%u\n",
				           i, valid ? 1 : 0, t);
				if(valid){
					FrontEndMenuManager.m_nCurrSaveSlot = SLOT_COUNT;
					FrontEndMenuManager.m_bWantToLoad = true;
					FrontEndMenuManager.DoSettingsBeforeStartingAGame();
				}
			}
			break;
		case SCRIPT_GSET:
			// (REVC-67) debug-only garage conversion/stored-car setup.
			if(!step.applied){
				step.applied = true;
				ApplyGarageSet(step, i, t);
			}
			break;
		case SCRIPT_GLOG:
			// (REVC-67) one-shot observable garage/party boundary snapshot.
			if(!step.applied){
				step.applied = true;
				ApplyGarageLog(step, i, t);
			}
			break;
		case SCRIPT_HCAR:
			// (REVC-67) debug-only test car spawn and driver seat.
			if(!step.applied){
				step.applied = true;
				ApplyHcar(step, i, t);
			}
			break;
		}
	}
	// Once every five seconds, where the game is, so the trace reads on its own.
	static u32 lastReport;
	static int lastMenu = -1, lastScreen = -1, lastOption = -1;
	const int menu = FrontEndMenuManager.m_bMenuActive ? 1 : 0;
	const int screen = FrontEndMenuManager.m_nCurrScreen;
	const int option = FrontEndMenuManager.m_nCurrOption;
	if(padID == PAD1 && (menu != lastMenu || screen != lastScreen || option != lastOption)){
		lastMenu = menu;
		lastScreen = screen;
		lastOption = option;
		SYS_Report("WII input: t=%u menu=%d screen=%d option=%d\n", t, menu, screen, option);
	}
	if(padID == PAD1 && t >= lastReport + 5000){
		lastReport = t;
		CPlayerPed *lead = FindPlayerPed();
		SYS_Report("WII input: t=%u menu=%d screen=%d option=%d wanted=%d\n",
		           t, FrontEndMenuManager.m_bMenuActive ? 1 : 0,
		           FrontEndMenuManager.m_nCurrScreen, FrontEndMenuManager.m_nCurrOption,
		           lead != nullptr && lead->m_pWanted != nullptr ? lead->m_pWanted->GetWantedLevel() : -1);
		for(int i = 0; i < NUMPLAYERS; i++){
			CPlayerPed *ped = CCoop::GetPlayerPed(i);
			SYS_Report("WII input:   p%d pos=%.0f,%.0f veh=%d\n", i + 1,
			           ped != nullptr ? ped->GetPosition().x : 0.0f,
			           ped != nullptr ? ped->GetPosition().y : 0.0f,
			           ped != nullptr && ped->InVehicle() ? 1 : 0);
		}
	}
}

// REVC-40: the seek state for the pitch trace.  A seek counts as active only
// while its own window holds the script clock -- a later step that has not
// started yet must not clear an earlier one that is still driving.  Player is
// 1..4 as in the script.
bool
WiiPadSeekStatus(int player, float &targetX, float &targetY,
                 float &distance, bool &arrived, bool &active)
{
	if(player < 1 || player > 4)
		return false;
	bool running = false;
	for(int i = 0; i < s_scriptSteps; i++){
		const ScriptedStep &step = s_script[i];
		if((step.kind == SCRIPT_SEEK || step.kind == SCRIPT_SEEKBALL) &&
		   step.player == player &&
		   s_scriptNow >= step.start && s_scriptNow < step.start + step.maxMs)
			running = true;
	}
	const SeekStatus &status = s_seekStatus[player - 1];
	targetX = status.targetX;
	targetY = status.targetY;
	distance = status.distance;
	arrived = status.arrived;
	active = running && status.active;
	return active;
}

#endif // WII_SCRIPTED_INPUT
