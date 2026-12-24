// Host-side test for the co-op death/arrest rules (REVC-54).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_death_arrest_test.cpp -o death_arrest_test
//   ./death_arrest_test
//
// Three rules are checked:
//   * King of the Hill owns player 1's four-second revive for a death as well
//     as for an arrest, until the round is finished;
//   * a downed partner's generic bleed-out must not remove the body before the
//     hill's own revive brings them back where they fell;
//   * a downed or arrested player is neither a reviver nor a competitor.

#include "DeathFlow.h"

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
	// --- player 1 down while the hill runs ---------------------------------
	Check(DeathFlowKothLeadDown(true, false, true, true, false),
	      "koth lead: dead player 1 is protected");
	Check(DeathFlowKothLeadDown(true, false, true, false, true),
	      "koth lead: arrested player 1 is protected");
	Check(!DeathFlowKothLeadDown(true, false, true, false, false),
	      "koth lead: living player 1 is not protected");
	Check(!DeathFlowKothLeadDown(false, false, true, true, false),
	      "koth lead: no hill, dead player 1 is not protected");
	Check(!DeathFlowKothLeadDown(true, true, true, true, false),
	      "koth lead: after the bell, dead player 1 is not protected");
	Check(!DeathFlowKothLeadDown(true, true, true, false, true),
	      "koth lead: after the bell, arrested player 1 is not protected");
	Check(!DeathFlowKothLeadDown(true, false, false, true, true),
	      "koth lead: no ped, nothing to protect");

	// --- the bleed-out clock ----------------------------------------------
	Check(DeathFlowDownedPartnerBleedMs(10000, 4000, false, false) == 10000,
	      "bleed clock: free roam is 10000 ms");
	Check(DeathFlowDownedPartnerBleedMs(10000, 4000, true, false) == 4000,
	      "bleed clock: hill is 4000 ms");
	Check(DeathFlowDownedPartnerBleedMs(10000, 4000, true, true) == 10000,
	      "bleed clock: finished hill is back to 10000 ms");

	Check(DeathFlowDownedPartnerTick(1000, 0, 10000, false) == DEATHFLOW_WAIT,
	      "downed partner: not down waits");
	Check(DeathFlowDownedPartnerTick(11000, 1000, 10000, false) == DEATHFLOW_WAIT,
	      "downed partner: exactly at the bleed-out waits");
	Check(DeathFlowDownedPartnerTick(11001, 1000, 10000, false) == DEATHFLOW_BLEED_OUT,
	      "downed partner: past the bleed-out bleeds out");
	Check(DeathFlowDownedPartnerTick(5000, 1000, 4000, true) == DEATHFLOW_WAIT,
	      "downed partner: the mode's revive owns the body at 4 s");
	Check(DeathFlowDownedPartnerTick(5001, 1000, 4000, true) == DEATHFLOW_WAIT,
	      "downed partner: past 4 s the mode's revive still owns the body");
	Check(DeathFlowDownedPartnerTick(90000, 1000, 4000, true) == DEATHFLOW_WAIT,
	      "downed partner: the mode's revive owns the body however late the frame is");
	Check(DeathFlowDownedPartnerTick(11001, 1000, 10000, false) == DEATHFLOW_BLEED_OUT,
	      "downed partner: without the mode the ordinary bleed-out still runs");

	// --- who can revive, who competes -------------------------------------
	Check(DeathFlowCanReviveOther(false, false),
	      "reviver: a player who is up and free revives");
	Check(!DeathFlowCanReviveOther(true, false),
	      "reviver: a dead player cannot revive");
	Check(!DeathFlowCanReviveOther(false, true),
	      "reviver: an arrested player cannot revive");
	Check(!DeathFlowCanReviveOther(true, true),
	      "reviver: a dead and arrested player cannot revive");

	Check(DeathFlowPlayerCompetes(true, false, false),
	      "competitor: a living, free player competes");
	Check(!DeathFlowPlayerCompetes(false, false, false),
	      "competitor: an absent player does not compete");
	Check(!DeathFlowPlayerCompetes(true, true, false),
	      "competitor: a dead player does not compete");
	Check(!DeathFlowPlayerCompetes(true, false, true),
	      "competitor: an arrested player does not compete");
	Check(!DeathFlowPlayerCompetes(true, true, true),
	      "competitor: a dead and arrested player does not compete");

	// --- a partner arrested as a passenger does not freeze the driver -----
	Check(DeathFlowReleaseArrestedPassengerCar(true, true, false, true, false, false),
	      "arrested passenger: the other player keeps the car");
	Check(!DeathFlowReleaseArrestedPassengerCar(false, true, false, true, false, false),
	      "arrested passenger: not in a vehicle");
	Check(!DeathFlowReleaseArrestedPassengerCar(true, false, false, true, false, false),
	      "arrested passenger: car was not frozen by the arrest");
	Check(!DeathFlowReleaseArrestedPassengerCar(true, true, true, true, false, false),
	      "arrested passenger: the arrested player is the driver, car stays held");
	Check(!DeathFlowReleaseArrestedPassengerCar(true, true, false, false, false, false),
	      "arrested passenger: driver is not a player");
	Check(!DeathFlowReleaseArrestedPassengerCar(true, true, false, true, true, false),
	      "arrested passenger: driver is down too");
	Check(!DeathFlowReleaseArrestedPassengerCar(true, true, false, true, false, true),
	      "arrested passenger: driver is being arrested too");

	if(failures != 0){
		std::printf("death/arrest tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("death/arrest tests: all passed\n");
	return 0;
}
