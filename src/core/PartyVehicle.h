#ifndef __GTA_PARTYVEHICLE_H__
#define __GTA_PARTYVEHICLE_H__

// Vehicle rules for the party (REVC-62).
//
// Two vehicle checks still named FindPlayerVehicle() -- player 1's vehicle --
// instead of the driver's own:
//   * CPlayerInfo::Process counted a car on its roof to set the engine on fire,
//     and it is called only for slot 0; a partner's upside-down car was skipped
//     (the flipped-car tick in CAutomobile::VehicleDamage already skips all
//     party vehicles, so the partner's car got neither).
//   * CAutomobile::VehicleDamage raised the wanted level when player 1's car
//     rammed a law-enforcement vehicle, but ignored a partner's car.
//
// CWorld::Players slots: 0 is player 1, 1..3 are PLAYER2..4; -1 is not a
// player.  Plain C++ so tests/wii_party_vehicle_test.cpp can check them.

// CPlayerInfo::Process's upside-down counter, run every 32nd frame:
// +2 when the car is more than 60 degrees past vertical, +1 when it is on its
// side/roof past the threshold, reset to 0 otherwise.  Only slots 0..3 are
// updated; a non-player slot keeps whatever it had.  Saturates at INT_MAX
// rather than overflowing.
inline int
PartyUpsideDownCounterStep(int playerSlot, int previous,
                             bool upsideDown, bool deeplyUpsideDown)
{
	if(playerSlot < 0 || playerSlot >= 4)
		return previous;
	if(!upsideDown)
		return 0;
	const int step = deeplyUpsideDown ? 2 : 1;
	// Saturate instead of overflowing a signed int (undefined behaviour).
	// previous is always non-negative in the game, so the threshold is safe.
	if(previous > 0x7fffffff - step)
		return 0x7fffffff;
	return previous + step;
}

// The stock threshold for setting the engine alight is `counter > 6`.
inline bool
PartyUpsideDownIgnites(int counter)
{
	return counter > 6;
}

// CAutomobile::VehicleDamage: ramming a law-enforcement vehicle at speed raises
// the party's wanted level for any player's vehicle, not only player 1's.
inline bool
PartyLawRamRaisesWanted(bool isLawEnforcer, int attackerPlayerSlot,
                          bool lawVehicleNotAbandoned,
                          bool attackerFasterThanVictim,
                          bool attackerMoving)
{
	if(attackerPlayerSlot < 0 || attackerPlayerSlot >= 4)
		return false;
	return isLawEnforcer && lawVehicleNotAbandoned &&
	       attackerFasterThanVictim && attackerMoving;
}

// CAutomobile::ScanForCrimes and CCopPed::ScanForCrimes: a player's car with
// its alarm going within 20 m of a cop / police car raises the party's wanted
// level.  The old check looked only at FindPlayerVehicle() -- player 1's car.
// Negative or NaN squared distances are invalid and never count as near.
inline bool
PartyVehicleAlarmNear(int playerSlot, bool isCar, bool alarmOn,
                        float distanceSq, float radius)
{
	if(playerSlot < 0 || playerSlot >= 4)
		return false;
	// A squared distance below zero (or NaN) is invalid, not "within 20 m".
	if(!(distanceSq >= 0.0f))
		return false;
	return isCar && alarmOn && radius > 0.0f && distanceSq < radius*radius;
}

#endif
