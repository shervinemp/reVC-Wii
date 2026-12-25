// Host-side test for the party source/target rules (REVC-56).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_party_source_test.cpp -o party_source_test
//   ./party_source_test
//
// Each rule is something the stock game asked of player 1 alone while a
// partner could be the actor or the target: health/armour cheats, the shared
// player profile, a party vehicle as an attacker, a vehicle's operator and
// bomb culprit, script fire, tear gas and the beachball.

#include "PartySource.h"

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
	// --- health/armour cheats: every present player -----------------------
	Check(PartyCheatApplies(0, true), "cheat: slot 0 present applies");
	Check(PartyCheatApplies(1, true), "cheat: partner 2 present applies");
	Check(PartyCheatApplies(2, true), "cheat: partner 3 present applies");
	Check(PartyCheatApplies(3, true), "cheat: partner 4 present applies");
	Check(!PartyCheatApplies(1, false), "cheat: absent partner does not apply");
	Check(!PartyCheatApplies(-1, true), "cheat: slot -1 does not apply");
	Check(!PartyCheatApplies(4, true), "cheat: slot 4 does not apply");

	bool present[4] = { true, true, false, false };
	bool targets[4] = { false, false, false, false };
	for(int slot = 0; slot < 4; slot++)
		targets[slot] = PartyCheatApplies(slot, present[slot]);
	Check(targets[0] && targets[1] && !targets[2] && !targets[3],
	      "cheat: targets are exactly the players present");

	// --- profile values shared with the party -----------------------------
	PartyProfile lead = { 150, 150, true, true, true, false };
	PartyProfile own  = { 100, 100, false, false, false, true };
	PartyProfile p0 = PartyPartnerProfile(0, lead, own);
	PartyProfile p1 = PartyPartnerProfile(1, lead, own);
	PartyProfile p2 = PartyPartnerProfile(2, lead, own);
	PartyProfile p3 = PartyPartnerProfile(3, lead, own);
	PartyProfile bad = PartyPartnerProfile(4, lead, own);
	Check(p0.maxHealth == 150 && p0.maxArmour == 150,
	      "profile: player 1 keeps the lead's max health and armour");
	Check(p1.maxHealth == 150 && p1.maxArmour == 150,
	      "profile: partner 2 shares max health and armour");
	Check(p2.maxHealth == 150 && p2.maxArmour == 150,
	      "profile: partner 3 shares max health and armour");
	Check(p3.maxHealth == 150 && p3.maxArmour == 150,
	      "profile: partner 4 shares max health and armour");
	Check(p1.fireproof && p1.fastReload && p1.infiniteSprint && !p1.driveByAllowed,
	      "profile: partner 2 shares fireproof, fast reload, sprint and drive-by");
	Check(bad.maxHealth == 100 && bad.maxArmour == 100 && bad.driveByAllowed,
	      "profile: a non-player slot keeps its own values");
	PartyProfile neg = PartyPartnerProfile(-1, lead, own);
	Check(neg.maxHealth == 100 && neg.maxArmour == 100 && !neg.fireproof &&
	      !neg.fastReload && !neg.infiniteSprint && neg.driveByAllowed,
	      "profile: a negative slot keeps its own values");

	// --- a vehicle of the party -------------------------------------------
	Check(PartyVehicleIsParty(true, false, false),
	      "vehicle: player 1's vehicle is the party's");
	Check(PartyVehicleIsParty(true, true, true),
	      "vehicle: player 1's vehicle is the party's with player 1 driving");
	Check(PartyVehicleIsParty(false, true, false),
	      "vehicle: a partner's vehicle is the party's");
	Check(!PartyVehicleIsParty(false, true, true),
	      "vehicle: a player-1-driven vehicle not in focus is not a partner vehicle");
	Check(!PartyVehicleIsParty(false, false, false),
	      "vehicle: an NPC or driverless vehicle is not the party's");
	Check(!PartyVehicleIsParty(false, false, true),
	      "vehicle: a non-party vehicle with player 1 flagged is not the party's");

	// --- destroying the remote-controlled vehicle releases remote control ---
	Check(PartyRemoteVehicleDropsOnBlowUp(true, false),
	      "remote: blowing up the active remote vehicle drops remote control");
	Check(!PartyRemoteVehicleDropsOnBlowUp(false, false),
	      "remote: blowing up an ordinary vehicle leaves remote control alone");
	Check(!PartyRemoteVehicleDropsOnBlowUp(true, true),
	      "remote: an already-wrecked remote vehicle is not released twice");
	Check(!PartyRemoteVehicleDropsOnBlowUp(false, true),
	      "remote: an ordinary wreck does not touch remote control");

	// --- whose pad/ped is operating a vehicle -----------------------------
	Check(PartyVehicleOperatorSlot(1, true, 0) == 1,
	      "operator: partner 2 driving is the operator");
	Check(PartyVehicleOperatorSlot(2, true, 0) == 2,
	      "operator: partner 3 driving is the operator");
	Check(PartyVehicleOperatorSlot(0, true, 0) == 0,
	      "operator: player 1 driving is the operator");
	Check(PartyVehicleOperatorSlot(-1, false, 0) == 0,
	      "operator: an NPC driver falls back to player 1");
	Check(PartyVehicleOperatorSlot(3, true, -1) == 3,
	      "operator: a valid driver wins over a bad fallback");
	Check(PartyVehicleOperatorSlot(-1, true, 0) == 0,
	      "operator: an invalid player driver falls back to player 1");
	Check(PartyVehicleOperatorSlot(4, true, 2) == 2,
	      "operator: a driver slot above the party uses the fallback");
	Check(PartyVehicleOperatorSlot(-1, false, 2) == 2,
	      "operator: an absent driver uses a valid fallback slot");
	Check(PartyVehicleOperatorSlot(-1, false, 4) == 0,
	      "operator: a fallback slot above the party defaults to player 1");
	Check(PartyVehicleOperatorSlot(-1, false, -1) == 0,
	      "operator: invalid driver and fallback default to player 1");

	// --- who is the culprit of a car bomb blast ---------------------------
	Check(PartyBombCulpritSlot(1, true, 1, true, 0) == 1,
	      "bomb: the partner who armed it is the culprit");
	Check(PartyBombCulpritSlot(-1, false, 2, true, 0) == 2,
	      "bomb: a remote bomb credits the partner rigger");
	Check(PartyBombCulpritSlot(0, true, 1, true, 0) == 0,
	      "bomb: a player 1 driver is the culprit");
	Check(PartyBombCulpritSlot(-1, false, -1, false, 0) == 0,
	      "bomb: no player driver or rigger falls back to player 1");
	Check(PartyBombCulpritSlot(-1, false, 4, true, 0) == 0,
	      "bomb: an invalid rigger falls back to player 1");
	Check(PartyBombCulpritSlot(-1, true, 2, true, 0) == 2,
	      "bomb: an invalid player driver falls through to the rigger");
	Check(PartyBombCulpritSlot(4, true, 1, true, 0) == 1,
	      "bomb: a driver slot above the party falls through to the rigger");
	Check(PartyBombCulpritSlot(-1, false, -1, true, 2) == 2,
	      "bomb: an invalid player rigger falls through to the fallback");
	Check(PartyBombCulpritSlot(-1, false, -1, false, 3) == 3,
	      "bomb: no player driver or rigger uses the fallback slot");
	Check(PartyBombCulpritSlot(-1, false, -1, false, 4) == 0,
	      "bomb: a fallback slot above the party defaults to player 1");

	// --- script fire: any player keeps control ----------------------------
	Check(!PartyScriptFireFlees(true),
	      "script fire: any player stays in control");
	Check(PartyScriptFireFlees(false),
	      "script fire: an NPC gets the AI fire state");

	// --- tear gas: a partner is a player, not just a mission char ---------
	Check(PartyTearGasAffects(true, true),
	      "tear gas: a partner (player + mission char) is affected");
	Check(PartyTearGasAffects(true, false),
	      "tear gas: player 1 is affected");
	Check(!PartyTearGasAffects(false, true),
	      "tear gas: a mission ped is not affected");
	Check(PartyTearGasAffects(false, false),
	      "tear gas: an ordinary ped is affected");

	// --- beachball --------------------------------------------------------
	Check(PartyBeachballInReach(0.5f, 0.5f, 0.5f),
	      "beachball: a player within a metre ahead kicks it");
	Check(!PartyBeachballInReach(0.5f, 0.5f, 0.0f),
	      "beachball: a player level with the ball does not kick it");
	Check(!PartyBeachballInReach(0.5f, 0.5f, 1.5f),
	      "beachball: a player above the kick height does not kick it");
	Check(!PartyBeachballInReach(1.0f, 0.0f, 0.5f),
	      "beachball: a player exactly a metre away is out of reach");
	Check(!PartyBeachballInReach(0.5f, 0.5f, -0.1f),
	      "beachball: a player behind the ball does not kick it");
	Check(PartyBeachballCanBounce(0.5f, 0.0f, -0.8f, true),
	      "beachball: a falling ball bounces off a player under it");
	Check(!PartyBeachballCanBounce(0.5f, 0.0f, -0.8f, false),
	      "beachball: a rising ball does not bounce off a player");
	Check(!PartyBeachballCanBounce(0.5f, 0.0f, -0.5f, true),
	      "beachball: a ball too low does not bounce");
	Check(!PartyBeachballCanBounce(0.95f, 0.0f, -0.8f, true),
	      "beachball: a ball too far to the side does not bounce");
	Check(!PartyBeachballCanBounce(0.0f, 0.0f, -1.05f, true),
	      "beachball: a ball at the bottom bounce limit does not bounce");
	Check(!PartyBeachballCanBounce(0.0f, 0.0f, -0.6f, true),
	      "beachball: a ball at the top bounce limit does not bounce");
	Check(!PartyBeachballCanBounce(0.0f, 0.0f, -1.2f, true),
	      "beachball: a ball below the bounce range does not bounce");

	bool onFoot[4] = { true, true, false, false };
	bool inVehicle[4] = { false, false, false, false };
	float dx[4] = { 5.0f, 0.5f, 0.0f, 0.0f };
	float dy[4] = { 0.0f, 0.5f, 0.0f, 0.0f };
	Check(PartyNearestOnFootPlayer(onFoot, inVehicle, dx, dy) == 1,
	      "beachball: the nearest on-foot player is chosen (partner 2)");
	inVehicle[1] = true;
	Check(PartyNearestOnFootPlayer(onFoot, inVehicle, dx, dy) == 0,
	      "beachball: a partner in a vehicle is skipped");
	inVehicle[1] = false;
	onFoot[1] = false;
	Check(PartyNearestOnFootPlayer(onFoot, inVehicle, dx, dy) == 0,
	      "beachball: an absent partner is skipped");
	onFoot[0] = false;
	Check(PartyNearestOnFootPlayer(onFoot, inVehicle, dx, dy) == -1,
	      "beachball: no on-foot player means no kicker");
	bool noVehicle[4] = { false, false, false, false };
	bool onlySlot3[4] = { false, false, false, true };
	float dx3[4] = { 0.0f, 0.0f, 0.0f, 0.5f };
	float dy3[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	Check(PartyNearestOnFootPlayer(onlySlot3, noVehicle, dx3, dy3) == 3,
	      "beachball: partner 4 can be the nearest on-foot player");
	bool tiePresent[4] = { true, true, false, false };
	float tieDx[4] = { 1.0f, 1.0f, 0.0f, 0.0f };
	float tieDy[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	Check(PartyNearestOnFootPlayer(tiePresent, noVehicle, tieDx, tieDy) == 0,
	      "beachball: a tie keeps the lower player slot");

	// --- collision bookkeeping is for every player --------------------------
	Check(PartyCollisionStateApplies(true, true),
	      "collision: a partner's stale colliding entity is cleared");
	Check(!PartyCollisionStateApplies(false, true),
	      "collision: an NPC is not treated as a player ped");
	Check(!PartyCollisionStateApplies(true, false),
	      "collision: an unrelated colliding entity is not cleared");
	Check(!PartyCollisionStateApplies(false, false),
	      "collision: an NPC with no matching entity is not cleared");

	if(failures == 0){
		std::printf("party source tests: all passed\n");
		return 0;
	}
	std::printf("party source tests: %d failure(s)\n", failures);
	return 1;
}
