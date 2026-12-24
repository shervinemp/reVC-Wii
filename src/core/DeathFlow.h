#ifndef __GTA_DEATHFLOW_H__
#define __GTA_DEATHFLOW_H__

// Co-op death and arrest rules (REVC-54).
//
// The engine's wasted/busted flow is written for one player: CGameLogic
// watches CWorld::Players[0]'s ped, and a partner's down state is handled by
// the co-op session instead.  These are the rules that decide who owns a
// player's down time, kept as plain functions so
// tests/wii_death_arrest_test.cpp checks the same answers the game uses.

enum eDeathFlowTick
{
	DEATHFLOW_WAIT,
	DEATHFLOW_BLEED_OUT
};

// Player 1 is down while King of the Hill is on.  The hill owns the four
// second revive, so CGameLogic must not start the wasted/busted sequence and
// the co-op session must not shut down for it.  Once the round is finished,
// the normal engine flow is back.
inline bool
DeathFlowKothLeadDown(bool kothActive, bool kothFinished, bool leadPresent,
                       bool dyingOrDead, bool arrested)
{
	if(!kothActive || kothFinished || !leadPresent)
		return false;
	return dyingOrDead || arrested;
}

// The clock a downed partner is on: the hill's own four-second clock while it
// is running, the ordinary ten-second bleed-out otherwise.
inline unsigned int
DeathFlowDownedPartnerBleedMs(unsigned int normalMs, unsigned int modeMs,
                                bool modeActive, bool modeFinished)
{
	if(modeActive && !modeFinished)
		return modeMs;
	return normalMs;
}

// What CCoop::Update should do with a downed partner this frame.  While a mode
// owns the revive, the generic bleed-out must leave the body alone so the
// mode's own revive can bring them back where they fell.
inline eDeathFlowTick
DeathFlowDownedPartnerTick(unsigned int now, unsigned int downSince,
                            unsigned int bleedMs, bool modeOwnsRevive)
{
	if(downSince == 0)
		return DEATHFLOW_WAIT;
	if(modeOwnsRevive)
		return DEATHFLOW_WAIT;
	if(now - downSince > bleedMs)
		return DEATHFLOW_BLEED_OUT;
	return DEATHFLOW_WAIT;
}

// Whether a player can bring somebody else back: they have to be up and not
// in a cop's hands themselves.
inline bool
DeathFlowCanReviveOther(bool down, bool arrested)
{
	return !down && !arrested;
}

// Whether a player still competes in a mode: present, not dying or dead, and
// not arrested.
inline bool
DeathFlowPlayerCompetes(bool present, bool dyingOrDead, bool arrested)
{
	return present && !dyingOrDead && !arrested;
}

// A vehicle an arrested partner was sitting in is frozen by CCopPed::
// SetArrestPlayer (handbrake on, STATUS_PLAYER_DISABLED).  If another player
// is driving it and is not down or in a cop's hands themselves, the car is
// theirs again while the arrested passenger waits for revive.
inline bool
DeathFlowReleaseArrestedPassengerCar(bool partnerInVehicle, bool vehicleDisabled,
                                      bool driverIsPartner, bool driverIsPlayer,
                                      bool driverDown, bool driverHasArrestingCop)
{
	return partnerInVehicle && vehicleDisabled && !driverIsPartner &&
	       driverIsPlayer && !driverDown && !driverHasArrestingCop;
}

#endif
