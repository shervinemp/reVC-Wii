#ifndef __GTA_GARAGEPARTY_H__
#define __GTA_GARAGEPARTY_H__

// The garage and the party (REVC-52).
//
// The Pay'n'Spray and the bomb shop already choose which of the party's cars
// to work on (CGarage::CarToWorkOn), but the rest of the garage still asked
// player 1's position: GS_OPENEDCONTAINSCAR returned to GS_OPENED the moment
// player 1 was outside, even with a partner's car inside, so the respray (or
// the "no money" / "already fitted" message) started again and again, and the
// controls it froze were player 1's, not the driver's.
//
// These are the party rules, kept as plain functions so
// tests/wii_garage_party_test.cpp checks the same answers the game uses.

// One present player, relative to a garage rectangle:
//   inVehicle      the player is sitting in a vehicle (the vehicle counts)
//   vehicleOutside IsEntityEntirelyOutside(vehicle, 0.0f)
//   pedOutside     IsEntityEntirelyOutside(ped, 0.0f)
//   vehicleInside  IsEntityEntirelyInside3D(vehicle, 0.0f)
//   pedInside      IsEntityEntirelyInside3D(ped, 0.0f)
// Both predicates are kept because CGarage has both and they are not exact
// complements for an entity straddling the doorway.
struct GaragePlayerPlace
{
	bool inVehicle;
	bool vehicleOutside;
	bool pedOutside;
	bool vehicleInside;
	bool pedInside;
};

inline bool
GaragePlayerOutside(const GaragePlayerPlace &place)
{
	return place.inVehicle ? place.vehicleOutside : place.pedOutside;
}

inline bool
GaragePlayerInside(const GaragePlayerPlace &place)
{
	return place.inVehicle ? place.vehicleInside : place.pedInside;
}

// Whether the party counts as outside the garage: every present player's
// body, or their vehicle if they are in one, is outside.  With one player this
// is exactly the stock test (FindPlayerVehicle() ? it : FindPlayerPed()).
// A null array or non-positive count is vacuously outside (nobody present);
// count is clamped to the four player slots, like the other party rules.
inline bool
GaragePartyOutside(const GaragePlayerPlace *places, int count)
{
	if(places == 0 || count <= 0)
		return true;
	if(count > 4)
		count = 4;
	for(int i = 0; i < count; i++){
		if(!GaragePlayerOutside(places[i]))
			return false;
	}
	return true;
}

// Whether every present player is entirely inside the garage.  Nobody
// present (or a null array) is not "everybody inside"; count is clamped to
// the four player slots.
inline bool
GaragePartyInside(const GaragePlayerPlace *places, int count)
{
	if(places == 0 || count <= 0)
		return false;
	if(count > 4)
		count = 4;
	for(int i = 0; i < count; i++){
		if(!GaragePlayerInside(places[i]))
			return false;
	}
	return true;
}

// CenterCarInGarage asks whether another car/ped is touching the garage
// before it centres the car.  The entity to except is the car being worked on
// and that car's driver -- not player 1's car/ped, which was the REVC-52
// bug.  The working entity wins whenever there is one; the player-1 entity is
// only a fallback.
template<class T>
inline T
GarageCentreException(T working, T fallback)
{
	return working != 0 ? working : fallback;
}

// The pad whose controls the respray/bomb shop freezes: the working car's
// driver's own pad.  Player slots 0..3 map to pad 0 and PAD_COOP..PAD_COOP3
// (2..4), the same table as GetPadIndexFromPlayer in PlayerPed.cpp; anything
// else falls back to player 1's pad 0.  The old code always froze pad 0.
inline int
GarageFrozenPadSlot(int driverSlot)
{
	if(driverSlot == 0)
		return 0;
	if(driverSlot >= 1 && driverSlot <= 3)
		return 2 + (driverSlot - 1);
	return 0;
}

// One present player's place in the garage's working vehicle (REVC-61).
// `inVehicle` means this player is sitting in the vehicle being worked on;
// `isDriver` means they are the one at its wheel.
struct GaragePartyDriver
{
	bool present;
	bool inVehicle;
	bool isDriver;
};

// Which present player the garage is working for: the player driving the
// working vehicle, else the first present player riding in it, else -1 (the
// caller falls back to player 1).  The old PedInCarToWorkOn returned the first
// player in the car, so with a partner driving and player 1 beside them it
// froze player 1's controls and blamed player 1 for the car bomb.
inline int
GarageWorkingPlayerSlot(const GaragePartyDriver *drivers, int count)
{
	if(drivers == 0 || count <= 0)
		return -1;
	if(count > 4)
		count = 4;
	for(int i = 0; i < count; i++){
		if(drivers[i].present && drivers[i].inVehicle && drivers[i].isDriver)
			return i;
	}
	for(int i = 0; i < count; i++){
		if(drivers[i].present && drivers[i].inVehicle)
			return i;
	}
	return -1;
}

// One present player's vehicle, and how close it is to the garage.
struct GaragePartyVehicle
{
	bool present;
	bool inVehicle;
	float distanceSq;
};

// The present player's vehicle nearest to the garage, or -1 if nobody is in
// a vehicle.  CarAtTheDoor used to hand back player 1's vehicle first, even
// when it was across the city, so a partner's car at the collector's door
// was ignored.
inline int
GarageNearestVehicleSlot(const GaragePartyVehicle *vehicles, int count)
{
	if(vehicles == 0 || count <= 0)
		return -1;
	if(count > 4)
		count = 4;
	int best = -1;
	float bestDist = 0.0f;
	for(int i = 0; i < count; i++){
		if(!vehicles[i].present || !vehicles[i].inVehicle)
			continue;
		// Negative or NaN squared distances are invalid, not the nearest car.
		if(!(vehicles[i].distanceSq >= 0.0f))
			continue;
		if(best < 0 || vehicles[i].distanceSq < bestDist){
			best = i;
			bestDist = vehicles[i].distanceSq;
		}
	}
	return best;
}

// One present player's distance from a garage.
struct GaragePartyMember
{
	bool present;
	bool inVehicle;
	float distanceSq;
};

// Whether any present player is within the garage's radius: in a vehicle the
// in-car radius applies, on foot the on-foot radius.  Inclusive, matching the
// stock `distance > SQR(radius)` close tests.  Negative radii or negative
// squared distances are ignored rather than treated as a match.
inline bool
GaragePartyWithin(const GaragePartyMember *members, int count,
                   float onFootRadiusSq, float inCarRadiusSq)
{
	if(members == 0 || count <= 0)
		return false;
	if(count > 4)
		count = 4;
	for(int i = 0; i < count; i++){
		// Negative or NaN squared distances are invalid and never match.
		if(!members[i].present || !(members[i].distanceSq >= 0.0f))
			continue;
		const float radiusSq = members[i].inVehicle ? inCarRadiusSq : onFootRadiusSq;
		if(radiusSq >= 0.0f && members[i].distanceSq <= radiusSq)
			return true;
	}
	return false;
}

// Same party radius test with a strict upper bound (distanceSq < radiusSq).
// The stock hideout-garage "open" test used `distance < SQR(radius)`, whereas
// the close tests used `distance > SQR(radius)` and match GaragePartyWithin's
// inclusive bound.  Keeping the strict variant separate preserves the exact
// stock boundary at equality (REVC-65).
inline bool
GaragePartyStrictlyWithin(const GaragePartyMember *members, int count,
                           float onFootRadiusSq, float inCarRadiusSq)
{
	if(members == 0 || count <= 0)
		return false;
	if(count > 4)
		count = 4;
	for(int i = 0; i < count; i++){
		if(!members[i].present || !(members[i].distanceSq >= 0.0f))
			continue;
		const float radiusSq = members[i].inVehicle ? inCarRadiusSq : onFootRadiusSq;
		if(radiusSq >= 0.0f && members[i].distanceSq < radiusSq)
			return true;
	}
	return false;
}

// Whether a player needs the rotating garage door non-solid: standing on the
// door, jumping, falling, or not standing.
inline bool
GaragePlayerClearsDoor(bool onDoor, bool jumping, bool falling, bool standing)
{
	return onDoor || jumping || falling || !standing;
}

// Whether any present player needs the door non-solid.  The garage used to
// check only player 1, so a partner under the door was not let through; one
// entry per player slot, count clamped to the four slots.
inline bool
GaragePartyClearsDoor(const bool *clearance, int count)
{
	if(clearance == 0 || count <= 0)
		return false;
	if(count > 4)
		count = 4;
	for(int i = 0; i < count; i++){
		if(clearance[i])
			return true;
	}
	return false;
}

// Which vehicle's fire blow-up timer the respray garage clears while its door
// is closing (REVC-75).  Cars and bikes keep separate m_fFireBlowUpTimer
// fields; GS_CLOSING only cleared the car one (the original cast to
// CAutomobile was wrong for a CBike, and the FIX_BUGS narrowing skipped bikes
// entirely), so a burning bike exploded inside the garage while the door was
// closing, before GS_FULLYCLOSED could repair it.
enum GarageFireTimerOwner
{
	GARAGE_FIRE_TIMER_NONE = 0,
	GARAGE_FIRE_TIMER_CAR,
	GARAGE_FIRE_TIMER_BIKE
};

inline GarageFireTimerOwner
GarageFireTimerOwnerFor(bool isCar, bool isBike)
{
	if(isCar)
		return GARAGE_FIRE_TIMER_CAR;
	if(isBike)
		return GARAGE_FIRE_TIMER_BIKE;
	return GARAGE_FIRE_TIMER_NONE;
}

// Whether a hideout-stored vehicle keeps its bomb type across StoreCar() and
// RestoreCar() (REVC-77).  The bomb shop fits both cars and bikes, and
// CStoredCar saved m_bombType for both, but RestoreCar only wrote it back for
// IsCar(), so a rigged bike came back from the safehouse with its bomb gone.
inline bool
GarageStoredCarKeepsBomb(bool isCar, bool isBike)
{
	return isCar || isBike;
}

// Which player rigged a bomb that CStoredCar keeps across StoreCar() and
// RestoreCar() (REVC-78).  m_nFlags is a 32-bit save field whose low bits are
// the five proof flags; bits 8..10 hold the player slot + 1, 0 meaning no
// player rigger (RestoreCar falls back to player 1 like the stock code).
// This leaves the CStoredCar layout and save size unchanged.
enum {
	GARAGE_STORED_CAR_RIGGER_SHIFT = 8,
	GARAGE_STORED_CAR_RIGGER_MASK = 0x7
};

inline int
GarageStoredCarRiggerCode(bool riggerIsPlayer, int riggerSlot)
{
	if(!riggerIsPlayer || riggerSlot < 0 || riggerSlot >= 4)
		return 0;
	return riggerSlot + 1;
}

inline int
GarageStoredCarRiggerSlot(int flags)
{
	const unsigned int uflags = (unsigned int)flags;
	const int code = (uflags >> GARAGE_STORED_CAR_RIGGER_SHIFT) &
	                 GARAGE_STORED_CAR_RIGGER_MASK;
	if(code < 1 || code > 4)
		return -1;
	return code - 1;
}

// Remaining fuse of a stored CARBOMB_TIMEDACTIVE vehicle (REVC-79).
// StoreCar/RestoreCar keep the bomb type and rigger, but the vehicle's
// m_nBombTimer had no save field, so a restored armed bomb came back with
// timer 0 and ProcessDelayedExplosion returned immediately forever: a dud.
// m_nFlags is a 32-bit save field; bits 0..4 are the proof flags, 8..10 the
// rigger slot.  Bits 11..23 hold the millisecond countdown (0 = none or not a
// timed-active bomb; armed timers are 7000 ms and fit in 13 bits).  Old saves
// decode 0, which keeps the previous behaviour, and the layout and save size
// do not change.
enum {
	GARAGE_STORED_CAR_BOMB_TIMER_SHIFT = 11,
	GARAGE_STORED_CAR_BOMB_TIMER_MASK = 0x1FFF,
	GARAGE_STORED_CAR_BOMB_TIMER_MAX = 0x1FFF
};

inline int
GarageStoredCarBombTimerCode(bool isTimedActiveBomb, int timerMs)
{
	if(!isTimedActiveBomb || timerMs <= 0)
		return 0;
	if(timerMs > GARAGE_STORED_CAR_BOMB_TIMER_MAX)
		return GARAGE_STORED_CAR_BOMB_TIMER_MAX;
	return timerMs;
}

inline int
GarageStoredCarBombTimer(int flags)
{
	const unsigned int uflags = (unsigned int)flags;
	return (int)((uflags >> GARAGE_STORED_CAR_BOMB_TIMER_SHIFT) &
	             GARAGE_STORED_CAR_BOMB_TIMER_MASK);
}

#endif
