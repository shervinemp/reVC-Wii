// Host-side test for the menu-seating spin guard (REVC-69).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra -I src/core tests/wii_seat_torque_test.cpp -o seat_torque_test
//   ./seat_torque_test
//
// CVehicle::SetDriver and CVehicle::AddPassenger apply a weight-transfer torque
// from the ped's position relative to the car.  In the cop shift menu start the
// passengers were still hundreds of metres from the freshly spawned cruiser,
// so that lever arm gave the parked car tens of radians per frame of spin; the
// suspension dampener then launched it on the first wheel contact.  The pure
// SeatTorqueOffset rule skips the torque when the ped cannot be stepping into
// the car, and the menu seating clears any residual speed after seating.
// Compile with -DVEHICLE_SOURCE=\"...\" / -DCOOPMODES_SOURCE=\"...\" to point at
// mutant copies.

#include "SeatTorque.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

#ifndef VEHICLE_SOURCE
#define VEHICLE_SOURCE "src/vehicles/Vehicle.cpp"
#endif

#ifndef COOPMODES_SOURCE
#define COOPMODES_SOURCE "src/core/CoopModes.cpp"
#endif

static int failures;

static void
Check(bool ok, const char *what)
{
	if(!ok){
		std::printf("FAIL: %s\n", what);
		failures++;
	}
}

static std::string
ReadAll(const char *path, const char *what)
{
	std::ifstream in(path, std::ios::binary);
	if(!in){
		std::printf("FAIL: cannot open %s (%s)\n", path, what);
		failures++;
		return std::string();
	}
	std::ostringstream ss;
	ss << in.rdbuf();
	return ss.str();
}

static std::string
Slice(const std::string &s, const std::string &from, const std::string &to,
      const char *what)
{
	const size_t a = s.find(from);
	if(a == std::string::npos){
		std::printf("FAIL: %s: start marker missing\n", what);
		failures++;
		return std::string();
	}
	const size_t b = s.find(to, a + from.size());
	if(b == std::string::npos){
		std::printf("FAIL: %s: end marker missing\n", what);
		failures++;
		return std::string();
	}
	return s.substr(a, b - a);
}

int
main()
{
	// --- the pure offset rule -------------------------------------------
	float dx = -99.0f, dy = -99.0f;

	Check(SeatTorqueOffset(0.0f, 0.0f, 0.0f, 0.0f, dx, dy),
	      "a ped already at the car's centre is accepted");
	Check(dx == 0.0f && dy == 0.0f, "zero offset stays zero");

	Check(SeatTorqueOffset(11.5f, 7.25f, 10.0f, 8.0f, dx, dy),
	      "a ped at the door (1.5 m away) is accepted");
	Check(std::fabs(dx - 1.5f) < 1e-6f && std::fabs(dy + 0.75f) < 1e-6f,
	      "near offset is passed through unchanged");

	Check(SeatTorqueOffset(4.0f, 0.0f, 0.0f, 0.0f, dx, dy),
	      "the 4 m boundary is accepted");
	Check(SeatTorqueOffset(3.0f, 4.0f, 0.0f, 0.0f, dx, dy) == false,
	      "5 m is rejected");
	Check(SeatTorqueOffset(2.5f, 2.5f, 0.0f, 0.0f, dx, dy),
	      "inside the 4 m radius is accepted");
	Check(SeatTorqueOffset(4.01f, 0.0f, 0.0f, 0.0f, dx, dy) == false,
	      "just past the 4 m radius is rejected");

	Check(SeatTorqueOffset(-1547.0f, -1138.0f, 540.0f, -1400.0f, dx, dy) == false,
	      "a menu-spawn passenger left at Ocean Beach is rejected");

	const float nan = std::numeric_limits<float>::quiet_NaN();
	const float inf = std::numeric_limits<float>::infinity();
	Check(SeatTorqueOffset(nan, 0.0f, 0.0f, 0.0f, dx, dy) == false,
	      "NaN x offset is rejected");
	Check(SeatTorqueOffset(0.0f, nan, 0.0f, 0.0f, dx, dy) == false,
	      "NaN y offset is rejected");
	Check(SeatTorqueOffset(inf, 0.0f, 0.0f, 0.0f, dx, dy) == false,
	      "infinite offset is rejected");

	// --- the engine call sites use the rule -----------------------------
	const std::string vehicle = ReadAll(VEHICLE_SOURCE, "Vehicle.cpp");
	Check(vehicle.find("#include \"SeatTorque.h\"") != std::string::npos,
	      "Vehicle.cpp includes SeatTorque.h");

	const std::string setDriver = Slice(vehicle, "CVehicle::SetDriver(CPed *driver)",
	                                    "bool\nCVehicle::AddPassenger(CPed *passenger)",
	                                    "CVehicle::SetDriver");
	Check(setDriver.find("SeatTorqueOffset(driver->GetPosition().x") != std::string::npos,
	      "SetDriver checks the driver's seat offset");
	Check(setDriver.find("driver->GetPosition().x - GetPosition().x") == std::string::npos,
	      "SetDriver no longer applies an unbounded driver lever arm");
	Check(setDriver.find("ApplyTurnForce(0.0f, 0.0f, -0.02f*driver->m_fMass, seatDx, seatDy, 0.0f)") !=
	      std::string::npos,
	      "SetDriver uses the bounded offsets in its torque call");

	const std::string addOne = Slice(vehicle, "CVehicle::AddPassenger(CPed *passenger)",
	                                 "CVehicle::AddPassenger(CPed *passenger, uint8 n)",
	                                 "CVehicle::AddPassenger(CPed*)");
	Check(addOne.find("SeatTorqueOffset(passenger->GetPosition().x") != std::string::npos,
	      "AddPassenger checks the passenger's seat offset");
	Check(addOne.find("passenger->GetPosition().x - GetPosition().x") == std::string::npos,
	      "AddPassenger no longer applies an unbounded passenger lever arm");

	const std::string addTwo = Slice(vehicle, "CVehicle::AddPassenger(CPed *passenger, uint8 n)",
	                                 "void\nCVehicle::RemoveDriver(void)",
	                                 "CVehicle::AddPassenger(CPed*,uint8)");
	Check(addTwo.find("SeatTorqueOffset(passenger->GetPosition().x") != std::string::npos,
	      "the indexed AddPassenger checks the passenger's seat offset");
	Check(addTwo.find("passenger->GetPosition().x - GetPosition().x") == std::string::npos,
	      "the indexed AddPassenger has no unbounded passenger lever arm");

	const std::string modes = ReadAll(COOPMODES_SOURCE, "CoopModes.cpp");
	const std::string seatDriver = Slice(modes, "SeatMenuDriver(CPlayerPed *ped, CVehicle *car)",
	                                     "CVector\nMenuGround", "SeatMenuDriver");
	Check(seatDriver.find("ped->WarpPedIntoCar(car)") != std::string::npos,
	      "SeatMenuDriver still warps the driver into the car");
	Check(seatDriver.find("car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f)") != std::string::npos,
	      "SeatMenuDriver clears residual car spin after seating");
	Check(seatDriver.find("car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f)") != std::string::npos,
	      "SeatMenuDriver clears residual car speed after seating");

	const std::string seatPassenger = Slice(modes, "MenuSeatPassenger(CPlayerPed *ped, CVehicle *car)",
	                                        "MenuPrepareFoot(const MenuVenue", "MenuSeatPassenger");
	Check(seatPassenger.find("ped->AddInCarAnims(car, false)") != std::string::npos,
	      "MenuSeatPassenger still seats the partner");
	Check(seatPassenger.find("car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f)") != std::string::npos,
	      "MenuSeatPassenger clears residual car spin after seating");
	Check(seatPassenger.find("car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f)") != std::string::npos,
	      "MenuSeatPassenger clears residual car speed after seating");

	if(failures == 0){
		std::printf("seat torque tests: all passed\n");
		return 0;
	}
	std::printf("seat torque tests: %d failure(s)\n", failures);
	return 1;
}
