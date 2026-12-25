#ifndef __GTA_PEDTYPEMASK_H__
#define __GTA_PEDTYPEMASK_H__

// Ped type (DATA/PED.DAT) relationships for the co-op party (REVC-55).
//
// PED.DAT names ped types and attaches Threat/Avoid masks to them.  The
// shipped Vice City file names PLAYER1..PLAYER4 (flags 1, 2, 4, 8) and the
// CIVMALE/CIVFEMALE Avoid lines list all four, but a file that names only
// PLAYER1 (the way the original single-player engine was written) leaves
// PLAYER2..PLAYER4 on CPedType::Initialise's default PED_FLAG_PLAYER1 and
// with no mask bit of their own: nothing avoids them and no threat mask can
// match them.  These rules fill in only what the data leaves out, and give
// the "everybody attacks player" cheat every player flag.
//
// The flag values repeat PED_FLAG_PLAYER1..PLAYER4 from src/peds/PedType.h so
// this header stays plain C++ for tests/wii_pedtype_test.cpp.

#include <cstdint>

const uint32_t PEDTYPE_MASK_PLAYER1 = 1u << 0;
const uint32_t PEDTYPE_MASK_PLAYER2 = 1u << 1;
const uint32_t PEDTYPE_MASK_PLAYER3 = 1u << 2;
const uint32_t PEDTYPE_MASK_PLAYER4 = 1u << 3;

// The flag for one player slot (0 = player 1 .. 3 = player 4), or 0.
inline uint32_t
PedTypePlayerFlag(int slot)
{
	if(slot < 0 || slot >= 4)
		return 0;
	return 1u << slot;
}

// Every player's flag: PLAYER1 | PLAYER2 | PLAYER3 | PLAYER4.
inline uint32_t
PedTypeAllPlayerFlags()
{
	return PEDTYPE_MASK_PLAYER1 | PEDTYPE_MASK_PLAYER2 |
	       PEDTYPE_MASK_PLAYER3 | PEDTYPE_MASK_PLAYER4;
}

// Which player slots PED.DAT did not define.  PLAYER1 is the default flag
// CPedType::Initialise starts every type with, so slots 1..3 whose loaded
// flag is not their own bit are the ones missing from the data.
inline uint32_t
PedTypeMissingPlayerFlags(const uint32_t playerFlags[4])
{
	uint32_t missing = 0;
	for(int slot = 1; slot < 4; slot++){
		if(playerFlags[slot] != PedTypePlayerFlag(slot))
			missing |= PedTypePlayerFlag(slot);
	}
	return missing;
}

// Widen one Threat or Avoid mask for the player slots PED.DAT left out.  Only
// a mask that names PLAYER1 is widened: the original game wrote PLAYER1 where
// it meant "the player", and masks that do not mention a player (a gang's own
// Avoid, COP's CIVMALE/CIVFEMALE/COP) are left exactly as the data has them.
inline uint32_t
PedTypeWidenPlayerMask(uint32_t mask, uint32_t missingPlayerFlags)
{
	if((mask & PEDTYPE_MASK_PLAYER1) == 0)
		return mask;
	return mask | missingPlayerFlags;
}

// Whether a mask names one player slot.
inline bool
PedTypeMaskNamesPlayer(uint32_t mask, int slot)
{
	const uint32_t flag = PedTypePlayerFlag(slot);
	return flag != 0 && (mask & flag) != 0;
}

// What the "everybody attacks player" cheat adds to every ped type's Threat
// mask: every player, not only player 1.
inline uint32_t
PedTypeEverybodyAttacksMask()
{
	return PedTypeAllPlayerFlags();
}

#endif
