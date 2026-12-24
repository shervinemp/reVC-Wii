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
inline bool
GaragePartyOutside(const GaragePlayerPlace *places, int count)
{
	for(int i = 0; i < count; i++){
		if(!GaragePlayerOutside(places[i]))
			return false;
	}
	return true;
}

// Whether every present player is entirely inside the garage.  Nobody
// present is not "everybody inside".
inline bool
GaragePartyInside(const GaragePlayerPlace *places, int count)
{
	if(count <= 0)
		return false;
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

#endif
