// Host-side test for the ped type (DATA/PED.DAT) relationships of the co-op
// party (REVC-55).  No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_pedtype_test.cpp -o pedtype_test
//   ./pedtype_test
//
// What is checked:
//   * PLAYER1..PLAYER4 map to their own flag bits (1, 2, 4, 8), and the
//     shipped PED.DAT already names all four, so no fallback is applied to it;
//   * a PED.DAT that only names PLAYER1 still gives PLAYER2..4 their own flags,
//     and every Threat/Avoid mask that names PLAYER1 also names the missing
//     players (the original game only ever wrote PLAYER1);
//   * a mask that does not name PLAYER1 (e.g. GANG1's own Avoid) is untouched;
//   * the "everybody attacks player" cheat masks all four players, not just
//     player 1.

#include "PedTypeMask.h"

#include <cstdio>

static int failures;

static void
Check(bool ok, const char *name)
{
	if(!ok){
		std::printf("FAIL: %s\n", name);
		failures++;
	}
}

int
main()
{
	// --- the four player flag bits ----------------------------------------
	Check(PedTypePlayerFlag(0) == 0x1u, "player flag: slot 0 is PLAYER1 (0x1)");
	Check(PedTypePlayerFlag(1) == 0x2u, "player flag: slot 1 is PLAYER2 (0x2)");
	Check(PedTypePlayerFlag(2) == 0x4u, "player flag: slot 2 is PLAYER3 (0x4)");
	Check(PedTypePlayerFlag(3) == 0x8u, "player flag: slot 3 is PLAYER4 (0x8)");
	Check(PedTypePlayerFlag(-1) == 0x0u, "player flag: negative slot is no flag");
	Check(PedTypePlayerFlag(4) == 0x0u, "player flag: slot 4 is no flag");

	Check(PedTypeAllPlayerFlags() == 0xFu, "all player flags: PLAYER1..PLAYER4");
	Check(PedTypeAllPlayerFlags() ==
	      (PedTypePlayerFlag(0) | PedTypePlayerFlag(1) | PedTypePlayerFlag(2) | PedTypePlayerFlag(3)),
	      "all player flags: the OR of the four slots");

	// --- the shipped PED.DAT masks ----------------------------------------
	// CPedType::Initialise parses the real file into these values (the audit
	// record in COOP-REVIEW.md has the file's SHA256 and full content):
	//   PLAYER1..4 flags = 1, 2, 4, 8; threats = 0; avoid = 0
	//   CIVMALE  threats = 0x02900000 (GUN|EXPLOSION|DEADPEDS)
	//             avoid   = 0x000cffff (PLAYER1..4 CIVMALE CIVFEMALE COP
	//                                    GANG1..9 CRIMINAL SPECIAL)
	//   CIVFEMALE the same
	//   COP       threats = 0x02900000, avoid = 0x00000070
	//   GANG1     threats = 0x0090ff00, avoid = 0x00000080
	const uint32_t stockPlayerFlags[4] = { 0x1u, 0x2u, 0x4u, 0x8u };
	const uint32_t stockCivAvoid = 0x000cffffu;
	const uint32_t stockCivThreats = 0x02900000u;
	const uint32_t stockCopAvoid = 0x00000070u;
	const uint32_t stockGangAvoid = 0x00000080u;
	const uint32_t stockGangThreats = 0x0090ff00u;

	Check(PedTypeMissingPlayerFlags(stockPlayerFlags) == 0u,
	      "stock PED.DAT: PLAYER1..4 are all present, nothing to fill in");
	Check(PedTypeWidenPlayerMask(stockCivAvoid, 0u) == stockCivAvoid,
	      "stock PED.DAT: CIVMALE Avoid is unchanged");
	Check(PedTypeWidenPlayerMask(stockCopAvoid, 0u) == stockCopAvoid,
	      "stock PED.DAT: COP Avoid is unchanged");
	Check(PedTypeMaskNamesPlayer(stockCivAvoid, 0), "stock CIVMALE Avoid names PLAYER1");
	Check(PedTypeMaskNamesPlayer(stockCivAvoid, 1), "stock CIVMALE Avoid names PLAYER2");
	Check(PedTypeMaskNamesPlayer(stockCivAvoid, 2), "stock CIVMALE Avoid names PLAYER3");
	Check(PedTypeMaskNamesPlayer(stockCivAvoid, 3), "stock CIVMALE Avoid names PLAYER4");
	Check(!PedTypeMaskNamesPlayer(stockCopAvoid, 1), "stock COP Avoid does not name PLAYER2");
	Check(!PedTypeMaskNamesPlayer(stockGangAvoid, 1), "stock GANG1 Avoid does not name PLAYER2");

	// --- a PED.DAT that only names PLAYER1 ---------------------------------
	// CPedType::Initialise gives every type PLAYER1's flag; a file without
	// PLAYER2..4 lines leaves all three on 0x1, which is exactly the case the
	// fallback must recognise.
	const uint32_t onlyPlayer1Flags[4] = { 0x1u, 0x1u, 0x1u, 0x1u };
	const uint32_t missingThree = PedTypeMissingPlayerFlags(onlyPlayer1Flags);
	Check(missingThree == 0xEu,
	      "only PLAYER1: PLAYER2..4 are missing (0xE)");
	const uint32_t player12Flags[4] = { 0x1u, 0x2u, 0x1u, 0x1u };
	const uint32_t player123Flags[4] = { 0x1u, 0x2u, 0x4u, 0x1u };
	const uint32_t allFourFlags[4] = { 0x1u, 0x2u, 0x4u, 0x8u };
	Check(PedTypeMissingPlayerFlags(player12Flags) == 0xCu,
	      "PLAYER2 only: PLAYER3 and PLAYER4 are missing (0xC)");
	Check(PedTypeMissingPlayerFlags(player123Flags) == 0x8u,
	      "PLAYER2 and PLAYER3: PLAYER4 is missing (0x8)");
	Check(PedTypeMissingPlayerFlags(allFourFlags) == 0u,
	      "all four lines present: nothing missing");

	// A CIVMALE Avoid that names only PLAYER1 (plus the usual non-players)
	// must gain PLAYER2..4.
	Check(PedTypeWidenPlayerMask(0x000cfff1u, missingThree) == 0x000cffffu,
	      "only PLAYER1: CIVMALE Avoid gains PLAYER2..4");
	// A Threat that names PLAYER1 gains PLAYER2..4 too.
	Check(PedTypeWidenPlayerMask(0x00100001u, missingThree) == 0x0010000fu,
	      "only PLAYER1: a Threat naming PLAYER1 gains PLAYER2..4");
	// Masks that do not name PLAYER1 are left alone: GANG1 avoids itself only,
	// and COP Avoid has no player bits.
	Check(PedTypeWidenPlayerMask(stockGangAvoid, missingThree) == stockGangAvoid,
	      "only PLAYER1: GANG1 Avoid is untouched");
	Check(PedTypeWidenPlayerMask(stockGangThreats, missingThree) == stockGangThreats,
	      "only PLAYER1: GANG1 Threat is untouched");
	Check(PedTypeWidenPlayerMask(stockCopAvoid, missingThree) == stockCopAvoid,
	      "only PLAYER1: COP Avoid is untouched");
	// An empty mask stays empty.
	Check(PedTypeWidenPlayerMask(0u, missingThree) == 0u,
	      "only PLAYER1: an empty mask stays empty");

	// A PED.DAT with PLAYER2 present but PLAYER3/4 missing widens only 3 and 4.
	const uint32_t missingTwo = PedTypeMissingPlayerFlags(player12Flags);
	Check(PedTypeWidenPlayerMask(0x000c0003u, missingTwo) == 0x000c000fu,
	      "PLAYER3 and PLAYER4 missing: mask gains only PLAYER3 and PLAYER4");
	Check(PedTypeWidenPlayerMask(0x000c0003u, missingTwo) & 0x2u,
	      "PLAYER3 and PLAYER4 missing: PLAYER2's own bit is kept");

	// --- the everybody-attacks-player cheat --------------------------------
	// It has to add all four player flags, so the mask OR'd into CIVMALE's
	// stock threat mask covers player 1 as well as the partners.
	const uint32_t attackAll = PedTypeEverybodyAttacksMask();
	Check(attackAll == 0xFu, "everybody attacks: the mask is PLAYER1..PLAYER4");
	Check((stockCivThreats | attackAll) == 0x0290000fu,
	      "everybody attacks: CIVMALE Threat after the cheat is 0x0290000f");
	Check((stockCivThreats | attackAll) == (stockCivThreats | PedTypePlayerFlag(0) |
	                                          PedTypePlayerFlag(1) | PedTypePlayerFlag(2) |
	                                          PedTypePlayerFlag(3)),
	      "everybody attacks: every player flag is covered");
	for (int slot = 0; slot < 4; slot++) {
		Check(PedTypeMaskNamesPlayer(stockCivThreats | attackAll, slot),
		      "everybody attacks: CIVMALE Threat names each player");
	}

	if(failures != 0){
		std::printf("pedtype tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("pedtype tests: all passed\n");
	return 0;
}
