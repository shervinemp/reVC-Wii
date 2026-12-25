#ifndef __GTA_PARTYWORLD_H__
#define __GTA_PARTYWORLD_H__

// The world and the party (REVC-62).
//
// CWorld::RemoveEntityInsteadOfProcessingIt only protected player 1's ped
// (FindPlayerPed() == ent).  A ped flagged for removal -- a vehicle destructor
// flags its driver and passengers, a script or a plane can flag its occupants
// -- was therefore deleted outright for a partner, while
// CWorld::Players[slot].m_pPed still pointed at the freed ped.  Any of the
// four player slots is a player ped and must only be detached from the world.
//
// CWorld::Players slots: 0 is player 1, 1..3 are PLAYER2..4; -1 is not a
// player.  Plain C++ so tests/wii_party_fight_test.cpp can check it.

inline bool
PartyWorldPedIsKept(int playerSlot)
{
	return playerSlot >= 0 && playerSlot < 4;
}

// CStreaming::DeleteRwObjectsBehindCameraInSectorList protects the entity a
// player is standing on from having its RwObject streamed out, but it asked
// only FindPlayerPed()->m_pCurSurface.  A partner standing on an object got its
// model deleted underneath them.  One flag per present player slot.
inline bool
PartyWorldAnyPlayerOnSurface(const bool *onSurface, int count)
{
	if(onSurface == 0 || count <= 0)
		return false;
	if(count > 4)
		count = 4;
	for(int i = 0; i < count; i++){
		if(onSurface[i])
			return true;
	}
	return false;
}

#endif
