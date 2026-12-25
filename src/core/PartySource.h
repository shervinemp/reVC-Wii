#ifndef __GTA_PARTYSOURCE_H__
#define __GTA_PARTYSOURCE_H__

// The party as the source and target of gameplay actions (REVC-56).
//
// The engine was written for one player, so gameplay code often asks
// FindPlayerPed(), FindPlayerVehicle() or CPad::GetPad(0) about "the player"
// even when it is acting for one of the couch co-op partners.  These are the
// pure decisions behind the REVC-56 audit fixes: which players a cheat
// affects, which profile values a partner shares with player 1, whose vehicle
// counts as the party's, whose ped is the operator/culprit of a vehicle, who
// catches a script fire or tear gas, and who kicks the beachball.
//
// Plain C++ (no engine headers) so tests/wii_party_source_test.cpp can check
// them on the host.

// CWorld::Players slots: 0 is player 1, 1..3 are PLAYER2..PLAYER4.
// Party-wide actions reach every present player, not only player 1.
inline bool
PartyCheatApplies(int slot, bool present)
{
	return slot >= 0 && slot < 4 && present;
}

// The per-player profile values the engine reads from CWorld::Players[slot].
struct PartyProfile
{
	int maxHealth;
	int maxArmour;
	bool fireproof;
	bool fastReload;
	bool infiniteSprint;
	bool driveByAllowed;
};

// A partner's profile is player 1's: the profile and every upgrade in it
// belong to the party, the same way the weapons, ammo, wallet and wanted
// level do.  A non-player slot keeps whatever it had.
inline PartyProfile
PartyPartnerProfile(int slot, const PartyProfile &lead, const PartyProfile &own)
{
	if(slot < 0 || slot >= 4)
		return own;
	return lead;
}

// The vehicles the engine's allowances for "the player's car/bike/boat" were
// written for: player 1's, in whichever seat they are in, and in couch co-op
// one a partner is at the wheel of.  With one player this is exactly
// FindPlayerVehicle().
inline bool
PartyVehicleIsParty(bool isPlayer1Vehicle, bool driverIsPlayer, bool driverIsPlayer1)
{
	if(isPlayer1Vehicle)
		return true;
	return driverIsPlayer && !driverIsPlayer1;
}

// Whether destroying this vehicle must hand back the focused player's remote
// control (REVC-78).  Only the active remote vehicle qualifies, and only
// while it is not already wrecked: BlowUpCar can run again on a wreck, and
// resetting the lost-remote timer/doorstep flags a second time would delay
// the cleanup CRemote already started.
inline bool
PartyRemoteVehicleDropsOnBlowUp(bool isFocusRemoteVehicle, bool alreadyWrecked)
{
	return isFocusRemoteVehicle && !alreadyWrecked;
}

// The player slot operating an entity (a helicopter pilot, a driver):
// the driver if they are a player, else the fallback player slot (player 1).
inline int
PartyVehicleOperatorSlot(int driverSlot, bool driverIsPlayer, int fallbackSlot)
{
	if(driverIsPlayer && driverSlot >= 0 && driverSlot < 4)
		return driverSlot;
	if(fallbackSlot >= 0 && fallbackSlot < 4)
		return fallbackSlot;
	return 0;
}

// Who gets the credit/blame for a car bomb: the player at the wheel when it
// was armed, else the player who rigged it at the shop, else player 1.
inline int
PartyBombCulpritSlot(int driverSlot, bool driverIsPlayer,
                       int riggerSlot, bool riggerIsPlayer, int fallbackSlot)
{
	if(driverIsPlayer && driverSlot >= 0 && driverSlot < 4)
		return driverSlot;
	if(riggerIsPlayer && riggerSlot >= 0 && riggerSlot < 4)
		return riggerSlot;
	if(fallbackSlot >= 0 && fallbackSlot < 4)
		return fallbackSlot;
	return 0;
}

// CWorld::SetPedsChoking used to skip every MISSION_CHAR.  Partners are
// MISSION_CHAR (so the population manager keeps them), but they are still
// players and must breathe tear gas like player 1.
inline bool
PartyTearGasAffects(bool isPlayer, bool isMissionChar)
{
	return isPlayer || !isMissionChar;
}

// A script fire attached to a ped: player 1 stayed in control ("a player on
// fire stays in the player's hands"), but the old test was `target !=
// FindPlayerPed()`, so a partner got the NPC fire state and was taken out of
// their own control.  Any player stays in control.
inline bool
PartyScriptFireFlees(bool isAnyPlayer)
{
	return !isAnyPlayer;
}

// The beachball's kick test, verbatim from CObject::Process: the player is
// ahead of the ball by 0..1.5 m and within a metre horizontally.
inline bool
PartyBeachballInReach(float dx, float dy, float dz)
{
	return dz > 0.0f && dz < 1.5f && dx*dx + dy*dy < 1.0f;
}

// The ball landing on a player's head: a falling ball, the player 0.6..1.05 m
// below the ball and within 0.9 m horizontally.
inline bool
PartyBeachballCanBounce(float dx, float dy, float dz, bool movingDown)
{
	return movingDown && dz > -1.05f && dz < -0.6f && dx*dx + dy*dy < 0.9f*0.9f;
}

// The present, on-foot player nearest to the ball (2D), or -1.
inline int
PartyNearestOnFootPlayer(const bool present[4], const bool inVehicle[4],
                          const float dx[4], const float dy[4])
{
	int best = -1;
	float bestDist = 0.0f;
	for(int slot = 0; slot < 4; slot++){
		if(!present[slot] || inVehicle[slot])
			continue;
		const float dist = dx[slot]*dx[slot] + dy[slot]*dy[slot];
		if(best < 0 || dist < bestDist){
			best = slot;
			bestDist = dist;
		}
	}
	return best;
}

// CPhysical::ProcessCollision clears a player ped's stale m_pCollidingEntity
// when no collisions were found; the engine only did that for
// FindPlayerPed(), leaving the stale pointer (and the skipped collision it
// causes) on a partner.
inline bool
PartyCollisionStateApplies(bool isAnyPlayer, bool collidingEntityMatches)
{
	return isAnyPlayer && collidingEntityMatches;
}

#endif
