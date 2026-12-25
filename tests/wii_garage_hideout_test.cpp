// Host-side test for the hideout garage's strict opening radius (REVC-65).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_garage_hideout_test.cpp -o garage_hideout_test
//   ./garage_hideout_test
//
// The stock hideout garage opens when the player's distance is strictly less
// than the radius (`distance < SQR(radius)`), while its closing checks use
// `distance > SQR(radius)` and map to the inclusive GaragePartyWithin.  REVC-61
// routed both through the inclusive rule, so at exactly the opening radius
// the garage opened when the stock code did not.  GaragePartyStrictlyWithin
// keeps the open boundary exact; these checks pin it, its per-seat radius
// selection and its array/boundary guards.

#include "GarageParty.h"

#include <climits>
#include <cstdio>
#include <limits>

static int failures;
static const char *caseName;

static void
Check(bool ok, const char *what)
{
	if (!ok) {
		std::printf("FAIL: %s: %s\n", caseName, what);
		failures++;
	}
}

static GaragePartyMember
Member(bool present, bool inVehicle, float distanceSq)
{
	GaragePartyMember m;
	m.present = present;
	m.inVehicle = inVehicle;
	m.distanceSq = distanceSq;
	return m;
}

int
main()
{
	// --- strict vs inclusive at the exact boundary ----------------------
	caseName = "hideout strict open boundary";
	{
		GaragePartyMember onFoot[1] = { Member(true, false, 100.0f) };
		Check(GaragePartyWithin(onFoot, 1, 100.0f, 0.0f),
			"inclusive rule still matches the on-foot boundary");
		Check(!GaragePartyStrictlyWithin(onFoot, 1, 100.0f, 0.0f),
			"strict rule does not open at the on-foot boundary");
		Check(GaragePartyStrictlyWithin(onFoot, 1, 100.1f, 0.0f),
			"strict rule opens just inside the on-foot radius");
		Check(!GaragePartyStrictlyWithin(onFoot, 1, 99.9f, 1000.0f),
			"strict on-foot test is not rescued by the in-car radius");
	}
	{
		GaragePartyMember inCar[1] = { Member(true, true, 225.0f) };
		Check(GaragePartyWithin(inCar, 1, 0.0f, 225.0f),
			"inclusive rule still matches the in-car boundary");
		Check(!GaragePartyStrictlyWithin(inCar, 1, 0.0f, 225.0f),
			"strict rule does not open at the in-car boundary");
		Check(GaragePartyStrictlyWithin(inCar, 1, 0.0f, 225.1f),
			"strict rule opens just inside the in-car radius");
		Check(!GaragePartyStrictlyWithin(inCar, 1, 1000.0f, 224.9f),
			"strict in-car test is not rescued by the on-foot radius");
	}
	{
		GaragePartyMember atOrigin[1] = { Member(true, false, 0.0f) };
		Check(GaragePartyWithin(atOrigin, 1, 0.0f, 0.0f),
			"inclusive zero radius matches zero distance");
		Check(!GaragePartyStrictlyWithin(atOrigin, 1, 0.0f, 0.0f),
			"strict zero radius matches nobody even at zero distance");
		Check(GaragePartyStrictlyWithin(atOrigin, 1, 0.001f, 0.0f),
			"strict positive radius matches zero distance");
	}

	// --- per-seat radius selection --------------------------------------
	caseName = "hideout strict radius selection";
	{
		GaragePartyMember m[1] = { Member(true, true, 225.0f) };
		Check(!GaragePartyStrictlyWithin(m, 1, 400.0f, 100.0f),
			"in a vehicle uses the in-car radius, not the on-foot one");
		Check(GaragePartyStrictlyWithin(m, 1, 1.0f, 400.0f),
			"in a vehicle uses the in-car radius");
	}
	{
		GaragePartyMember m[1] = { Member(true, false, 225.0f) };
		Check(!GaragePartyStrictlyWithin(m, 1, 100.0f, 400.0f),
			"on foot uses the on-foot radius, not the in-car one");
		Check(GaragePartyStrictlyWithin(m, 1, 400.0f, 1.0f),
			"on foot uses the on-foot radius");
	}

	// --- absent players, multiple slots ---------------------------------
	caseName = "hideout strict party slots";
	{
		GaragePartyMember m[2] = {
			Member(false, false, 0.0f),
			Member(true, true, 50.0f),
		};
		Check(GaragePartyStrictlyWithin(m, 2, 1.0f, 100.0f),
			"player 1 absent, partner 2 near");
		Check(!GaragePartyStrictlyWithin(m, 2, 1.0f, 50.0f),
			"partner 2 at the boundary does not open");
	}
	{
		GaragePartyMember m[3] = {
			Member(true, false, 900.0f),
			Member(false, false, 0.0f),
			Member(true, false, 4.0f),
		};
		Check(GaragePartyStrictlyWithin(m, 3, 100.0f, 100.0f),
			"player 3 near opens for the party");
	}
	{
		GaragePartyMember none[2] = {
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
		};
		Check(!GaragePartyStrictlyWithin(none, 2, 100.0f, 400.0f),
			"nobody present matches nobody");
	}

	// --- invalid distances and radii ------------------------------------
	caseName = "hideout strict invalid values";
	{
		GaragePartyMember m[3] = {
			Member(true, false, -1.0f),
			Member(true, true, std::numeric_limits<float>::quiet_NaN()),
			Member(true, false, 4.0f),
		};
		Check(!GaragePartyStrictlyWithin(m, 3, 1.0f, 1.0f),
			"negative and NaN distances are ignored");
		Check(GaragePartyStrictlyWithin(m, 3, 5.0f, 1.0f),
			"valid member still matches after invalid ones");
	}
	{
		GaragePartyMember onFoot[1] = { Member(true, false, 0.0f) };
		GaragePartyMember inCar[1] = { Member(true, true, 0.0f) };
		Check(!GaragePartyStrictlyWithin(onFoot, 1, -1.0f, 1.0f),
			"negative on-foot radius matches nobody");
		Check(!GaragePartyStrictlyWithin(inCar, 1, 1.0f, -1.0f),
			"negative in-car radius matches nobody");
		Check(!GaragePartyStrictlyWithin(onFoot, 1,
			std::numeric_limits<float>::quiet_NaN(), 1.0f),
			"NaN on-foot radius matches nobody");
		Check(!GaragePartyStrictlyWithin(inCar, 1, 1.0f,
			std::numeric_limits<float>::quiet_NaN()),
			"NaN in-car radius matches nobody");
		Check(GaragePartyStrictlyWithin(inCar, 1,
			std::numeric_limits<float>::quiet_NaN(), 1.0f),
			"NaN on-foot radius does not affect an in-car member");
	}

	// --- array guards and count clamping --------------------------------
	caseName = "hideout strict array guards";
	Check(!GaragePartyStrictlyWithin(nullptr, 4, 100.0f, 400.0f),
		"null members");
	Check(!GaragePartyStrictlyWithin(nullptr, 0, 100.0f, 400.0f),
		"null members with zero count");
	Check(!GaragePartyStrictlyWithin(nullptr, INT_MAX, 100.0f, 400.0f),
		"null members with INT_MAX count");
	{
		GaragePartyMember m[1] = { Member(true, false, 0.0f) };
		Check(!GaragePartyStrictlyWithin(m, 0, 100.0f, 100.0f),
			"zero count adds no players");
		Check(!GaragePartyStrictlyWithin(m, -1, 100.0f, 100.0f),
			"negative count adds no players");
		Check(!GaragePartyStrictlyWithin(m, INT_MIN, 100.0f, 100.0f),
			"INT_MIN count adds no players");
		Check(GaragePartyStrictlyWithin(m, INT_MAX, 100.0f, 100.0f),
			"INT_MAX count still sees the valid slot");
	}
	{
		GaragePartyMember m[5] = {
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
			Member(true, false, 0.0f),
		};
		Check(!GaragePartyStrictlyWithin(m, 5, 100.0f, 400.0f),
			"count clamps to the four player slots");
		Check(!GaragePartyStrictlyWithin(m, INT_MAX, 100.0f, 400.0f),
			"INT_MAX count clamps to the four player slots");
	}
	{
		GaragePartyMember m[4] = {
			Member(false, false, 0.0f),
			Member(true, false, 4.0f),
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
		};
		Check(GaragePartyStrictlyWithin(m, INT_MAX, 5.0f, 5.0f),
			"INT_MAX count still sees partner 2's strict match");
	}
	{
		// REVC-66 sweep: slot 4 (index 3) must survive the count clamp too;
		// clamping to 3 instead of 4 would drop player 4.
		GaragePartyMember m[5] = {
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
			Member(false, false, 0.0f),
			Member(true, false, 4.0f),
			Member(false, false, 0.0f),
		};
		Check(GaragePartyStrictlyWithin(m, 5, 5.0f, 5.0f),
			"count clamps to four and still sees partner 4");
		Check(GaragePartyStrictlyWithin(m, INT_MAX, 5.0f, 5.0f),
			"INT_MAX count clamps to four and still sees partner 4");
	}

	if (failures != 0) {
		std::printf("garage hideout tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("garage hideout tests: all passed\n");
	return 0;
}
