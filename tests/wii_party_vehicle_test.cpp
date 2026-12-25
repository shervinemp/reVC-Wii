// Host-side test for the party's vehicle damage rules (REVC-62).  No Wii
// toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_party_vehicle_test.cpp -o party_vehicle_test
//   ./party_vehicle_test
//
// CPlayerInfo::Process only counted player 1's upsidedown car (it is run only
// for slot 0 and used FindPlayerVehicle()), and CAutomobile::VehicleDamage only
// raised the wanted level when player 1's car rammed a law-enforcement vehicle.
// These checks pin the party rules and the stock thresholds.

#include "PartyVehicle.h"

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

int
main()
{
	// --- PartyUpsideDownCounterStep: stock counter for every player slot ---
	caseName = "upside-down counter";
	Check(PartyUpsideDownCounterStep(0, 0, false, false) == 0,
		"player 1 upright resets to zero");
	Check(PartyUpsideDownCounterStep(0, 0, true, false) == 1,
		"player 1 on its side adds one");
	Check(PartyUpsideDownCounterStep(0, 0, true, true) == 2,
		"player 1 deeply upside down adds two");
	Check(PartyUpsideDownCounterStep(0, 5, true, true) == 7,
		"player 1 accumulates");
	Check(PartyUpsideDownCounterStep(0, 5, false, false) == 0,
		"player 1 resets from any value");

	Check(PartyUpsideDownCounterStep(1, 0, true, false) == 1,
		"partner 2 on its side counts");
	Check(PartyUpsideDownCounterStep(1, 0, true, true) == 2,
		"partner 2 deeply upside down counts");
	Check(PartyUpsideDownCounterStep(2, 4, true, true) == 6,
		"partner 3 accumulates");
	Check(PartyUpsideDownCounterStep(3, 3, true, false) == 4,
		"partner 4 counts");
	Check(PartyUpsideDownCounterStep(2, 4, false, false) == 0,
		"partner 3 resets when upright");

	Check(PartyUpsideDownCounterStep(-1, 5, true, true) == 5,
		"non-player slot is left alone");
	Check(PartyUpsideDownCounterStep(4, 5, true, true) == 5,
		"out-of-range slot is left alone");
	Check(PartyUpsideDownCounterStep(INT_MIN, 5, true, true) == 5,
		"INT_MIN slot is left alone");
	Check(PartyUpsideDownCounterStep(INT_MAX, 5, true, true) == 5,
		"INT_MAX slot is left alone");
	Check(PartyUpsideDownCounterStep(0, INT_MIN, true, true) == INT_MIN + 2,
		"INT_MIN previous grows by two without overflow");
	Check(PartyUpsideDownCounterStep(0, INT_MIN, true, false) == INT_MIN + 1,
		"INT_MIN previous grows by one without overflow");
	Check(PartyUpsideDownCounterStep(0, INT_MAX, true, true) == INT_MAX,
		"INT_MAX previous saturates instead of overflowing");
	Check(PartyUpsideDownCounterStep(3, INT_MAX, true, false) == INT_MAX,
		"INT_MAX previous saturates by one instead of overflowing");
	Check(PartyUpsideDownCounterStep(0, INT_MAX, false, true) == 0,
		"upright resets INT_MAX to zero");
	Check(PartyUpsideDownCounterStep(0, INT_MIN, false, true) == 0,
		"upright resets INT_MIN to zero");
	Check(PartyUpsideDownCounterStep(0, 5, false, true) == 0,
		"deeply flag without upside-down still resets");

	caseName = "upside-down ignition threshold";
	Check(!PartyUpsideDownIgnites(-1), "negative counter does not ignite");
	Check(!PartyUpsideDownIgnites(0), "zero does not ignite");
	Check(!PartyUpsideDownIgnites(6), "six is the last non-igniting value");
	Check(PartyUpsideDownIgnites(7), "seven ignites");
	Check(PartyUpsideDownIgnites(8), "eight ignites");
	Check(!PartyUpsideDownIgnites(INT_MIN), "INT_MIN does not ignite");
	Check(PartyUpsideDownIgnites(INT_MAX), "INT_MAX ignites");

	// A partner enters a car upside down for a few frames: 4 side frames then
	// 2 deep frames reaches 8 > 6 and ignites the engine.
	caseName = "partner upside-down accumulation";
	{
		int counter = 0;
		for (int i = 0; i < 4; i++)
			counter = PartyUpsideDownCounterStep(1, counter, true, false);
		Check(counter == 4, "four side frames give four");
		Check(!PartyUpsideDownIgnites(counter), "four does not ignite");
		counter = PartyUpsideDownCounterStep(1, counter, true, true);
		Check(counter == 6, "one deep frame gives six");
		Check(!PartyUpsideDownIgnites(counter), "six does not ignite");
		counter = PartyUpsideDownCounterStep(1, counter, true, true);
		Check(counter == 8, "second deep frame gives eight");
		Check(PartyUpsideDownIgnites(counter), "eight ignites partner 2's car");
	}

	// --- PartyLawRamRaisesWanted: any party vehicle counts -----------------
	caseName = "law ram wanted";
	Check(PartyLawRamRaisesWanted(true, 0, true, true, true),
		"player 1 ramming a police car raises wanted");
	Check(PartyLawRamRaisesWanted(true, 1, true, true, true),
		"partner 2 ramming a police car raises wanted");
	Check(PartyLawRamRaisesWanted(true, 2, true, true, true),
		"partner 3 ramming a police car raises wanted");
	Check(PartyLawRamRaisesWanted(true, 3, true, true, true),
		"partner 4 ramming a police car raises wanted");
	Check(!PartyLawRamRaisesWanted(false, 1, true, true, true),
		"no wanted when the victim is not law enforcement");
	Check(!PartyLawRamRaisesWanted(true, -1, true, true, true),
		"no wanted for a vehicle with no player driver");
	Check(!PartyLawRamRaisesWanted(true, 4, true, true, true),
		"no wanted for an out-of-range player slot");
	Check(!PartyLawRamRaisesWanted(true, INT_MIN, true, true, true),
		"no wanted for an INT_MIN player slot");
	Check(!PartyLawRamRaisesWanted(true, INT_MAX, true, true, true),
		"no wanted for an INT_MAX player slot");
	Check(!PartyLawRamRaisesWanted(true, 1, false, true, true),
		"no wanted when the law car is abandoned");
	Check(!PartyLawRamRaisesWanted(true, 1, true, false, true),
		"no wanted when the attacker is slower than the law car");
	Check(!PartyLawRamRaisesWanted(true, 1, true, true, false),
		"no wanted when the attacker is barely moving");

	// --- PartyVehicleAlarmNear: any party vehicle's alarm near a cop -------
	caseName = "vehicle alarm near cop";
	Check(PartyVehicleAlarmNear(0, true, true, 4.0f, 20.0f),
		"player 1's alarm within 20 m");
	Check(PartyVehicleAlarmNear(1, true, true, 4.0f, 20.0f),
		"partner 2's alarm within 20 m");
	Check(PartyVehicleAlarmNear(2, true, true, 100.0f, 20.0f),
		"partner 3's alarm at 10 m");
	Check(PartyVehicleAlarmNear(3, true, true, 399.0f, 20.0f),
		"partner 4's alarm just inside 20 m");
	Check(!PartyVehicleAlarmNear(1, true, true, 400.0f, 20.0f),
		"exactly 20 m does not count");
	Check(!PartyVehicleAlarmNear(1, true, false, 4.0f, 20.0f),
		"alarm off does not count");
	Check(!PartyVehicleAlarmNear(1, false, true, 4.0f, 20.0f),
		"a non-car does not count");
	Check(!PartyVehicleAlarmNear(-1, true, true, 4.0f, 20.0f),
		"a non-player vehicle does not count");
	Check(!PartyVehicleAlarmNear(1, true, true, 4.0f, 0.0f),
		"a non-positive radius does not count");
	Check(!PartyVehicleAlarmNear(1, true, true, 0.0f, 0.0f),
		"a zero radius does not count even at zero distance");
	Check(!PartyVehicleAlarmNear(1, true, true, 4.0f, -1.0f),
		"a negative radius does not count");
	Check(!PartyVehicleAlarmNear(1, true, true, 4.0f,
		std::numeric_limits<float>::quiet_NaN()),
		"a NaN radius does not count");
	Check(!PartyVehicleAlarmNear(1, true, true, -1.0f, 20.0f),
		"a negative squared distance does not count");
	Check(!PartyVehicleAlarmNear(1, true, true,
		std::numeric_limits<float>::quiet_NaN(), 20.0f),
		"a NaN squared distance does not count");
	Check(PartyVehicleAlarmNear(1, true, true, 0.0f, 20.0f),
		"zero distance within a positive radius counts");
	Check(!PartyVehicleAlarmNear(INT_MIN, true, true, 4.0f, 20.0f),
		"INT_MIN player slot does not count");
	Check(!PartyVehicleAlarmNear(INT_MAX, true, true, 4.0f, 20.0f),
		"INT_MAX player slot does not count");
	Check(!PartyVehicleAlarmNear(4, true, true, 4.0f, 20.0f),
		"slot 4 does not count");

	if (failures != 0) {
		std::printf("party vehicle tests: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("party vehicle tests: all passed\n");
	return 0;
}
