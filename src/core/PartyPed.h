#ifndef __GTA_PARTYPED_H__
#define __GTA_PARTYPED_H__

// The party in ped AI and combat (REVC-61).
//
// A partner is a CPlayerPed with PEDTYPE_PLAYER2..4 and answers IsPlayer(),
// but several places in CPed still asked FindPlayerPed() -- player 1 -- to
// decide whether a ped's leader or attacker is a human.  These are the pure
// decisions behind the REVC-61 fixes, kept free of engine headers so
// tests/wii_party_ped_test.cpp can check them on the host.
//
// CWorld::Players slots: 0 is player 1, 1..3 are PLAYER2..PLAYER4.

// Whether a leader slot is one of the human players (0..3).  -1 is no
// leader, and anything outside 0..3 is an NPC (or invalid).
inline bool
PartyLeaderIsPlayer(int leaderSlot)
{
	return leaderSlot >= 0 && leaderSlot < 4;
}

// CPed::RegisterThreatWithGangPeds: whether a ped should ignore this
// attacker instead of spreading fear / ramming with their gang.
//
//   attackerIsLeader     the ped already follows this attacker
//   missionChar/playerFriend  a script friend of the players
//   gang7                 the player-aligned gang (GANG7)
//   attackerPlayerSlot   0..3 for any player's ped, or a vehicle with a
//                         player in it (driver or passenger); -1 otherwise
//   attackerIsPlayerPed  attacker is a player's ped specifically
//
// The stock early-outs were `attacker == FindPlayerPed()` and
// `attacker == FindPlayerVehicle()`, so only player 1 counted; a partner
// attacking a script friend or gang7 ped did not get the exemption.
inline bool
PartyThreatIgnored(bool missionChar, bool playerFriend, bool gang7,
                     int attackerPlayerSlot, bool attackerIsPlayerPed,
                     bool attackerIsLeader)
{
	if (attackerIsLeader)
		return true;
	if (missionChar && playerFriend && PartyLeaderIsPlayer(attackerPlayerSlot))
		return true;
	if (gang7 && attackerIsPlayerPed && PartyLeaderIsPlayer(attackerPlayerSlot))
		return true;
	return false;
}

#endif
