#ifndef __GTA_PARTYREPLAY_H__
#define __GTA_PARTYREPLAY_H__

// Replay of a recorded partner (REVC-62).
//
// CReplay records every ped's type in tPedHeaderPacket, but playback only
// built a CPlayerPed for PEDTYPE_PLAYER1 (value 0).  A recorded partner
// (PEDTYPE_PLAYER2..4, values 1..3) was built as a CCivilianPed -- an object
// without CPlayerPed's m_pWanted/m_bCanBeDamaged and the rest -- while
// CPed::IsPlayer() still answered true for its pedtype.  The move-anim refresh
// and the look-around visibility check also named only PEDTYPE_PLAYER1.
//
// The values repeat PEDTYPE_PLAYER1..PLAYER4 from src/peds/PedType.h so this
// header stays plain C++ for tests/wii_party_replay_test.cpp.

inline bool
PartyReplayPedTypeIsPlayer(int pedType)
{
	return pedType >= 0 && pedType < 4;
}

#endif
