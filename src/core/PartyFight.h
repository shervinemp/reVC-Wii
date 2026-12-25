#ifndef __GTA_PARTYFIGHT_H__
#define __GTA_PARTYFIGHT_H__

// The party in melee and combat targeting (REVC-62).
//
// CPed::FightStrike and CPed::CollideWithPed compared the attacking ped's
// m_pedInObjective with FindPlayerPed() -- player 1 -- to decide whether the
// target was a human.  A partner is a CPlayerPed with PEDTYPE_PLAYER2..4 and
// CWorld::Players slot 1..3, so an NPC whose objective was a partner was
// treated like one whose objective was an NPC: FightStrike let it hit any
// near ped, and CollideWithPed took the ordinary branch and failed to drop it
// from the partner's melee list.
//
// CWorld::Players slots: 0 is player 1, 1..3 are PLAYER2..4; -1 is not a
// player.  Plain C++ so tests/wii_party_fight_test.cpp can check them.

// CPed::FightStrike: when the attacker's objective is a human player, only
// that player may be hit; an NPC (or no) objective leaves every near ped
// eligible, exactly as the stock code did.  The old test was
// `m_pedInObjective != FindPlayerPed() || nearPed == FindPlayerPed()`.
inline bool
PartyFightObjectiveMatches(int objectivePlayerSlot, int candidatePlayerSlot)
{
	if(objectivePlayerSlot < 0 || objectivePlayerSlot >= 4)
		return true;
	return candidatePlayerSlot == objectivePlayerSlot;
}

// CPed::CollideWithPed: in the melee-list cleanup for a player objective, the
// collider must be targetting that same player, not FindPlayerPed().
inline bool
PartyFightSamePlayerTarget(int objectivePlayerSlot, int colliderObjectiveSlot)
{
	return objectivePlayerSlot >= 0 && objectivePlayerSlot < 4 &&
	       colliderObjectiveSlot == objectivePlayerSlot;
}

#endif
