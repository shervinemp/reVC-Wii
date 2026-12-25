// Host-side test for the menu-seating spin guards (REVC-69, REVC-70).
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
// Compile with -DVEHICLE_SOURCE=\"...\" / -DCOOPMODES_SOURCE=\"...\" /
// -DAUTOMOBILE_SOURCE=\"...\" / -DBIKE_SOURCE=\"...\" to point at mutant copies.

#include "SeatTorque.h"

#include <cmath>
#include <cstdio>
#include <cstring>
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

#ifndef AUTOMOBILE_SOURCE
#define AUTOMOBILE_SOURCE "src/vehicles/Automobile.cpp"
#endif

#ifndef BIKE_SOURCE
#define BIKE_SOURCE "src/vehicles/Bike.cpp"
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

// Collapse every run of whitespace to one space so a pinned statement can be
// matched regardless of line wrapping or tabs.
static std::string
Norm(const std::string &s)
{
	std::string out;
	bool space = false;
	for(size_t i = 0; i < s.size(); i++){
		const char c = s[i];
		if(c == ' ' || c == '\t' || c == '\r' || c == '\n'){
			space = true;
			continue;
		}
		if(space && !out.empty())
			out.push_back(' ');
		space = false;
		out.push_back(c);
	}
	return out;
}

static bool
Has(const std::string &s, const char *needle)
{
	return Norm(s).find(Norm(needle)) != std::string::npos;
}

static int
CountOf(const std::string &s, const char *needle)
{
	int n = 0;
	size_t at = 0;
	while((at = s.find(needle, at)) != std::string::npos){
		n++;
		at += strlen(needle);
	}
	return n;
}

static void
CheckWheelColPointInit(const std::string &ctor, const char *what)
{
	std::string label;
	label = std::string(what) + ": initialises wheel point";
	Check(Has(ctor, "m_aWheelColPoints[i].point = CVector(0.0f, 0.0f, 0.0f);"), label.c_str());
	label = std::string(what) + ": initialises wheel normal";
	Check(Has(ctor, "m_aWheelColPoints[i].normal = CVector(0.0f, 0.0f, 1.0f);"), label.c_str());
	label = std::string(what) + ": zeroes pad1";
	Check(Has(ctor, "m_aWheelColPoints[i].pad1 = 0;"), label.c_str());
	label = std::string(what) + ": zeroes pad2";
	Check(Has(ctor, "m_aWheelColPoints[i].pad2 = 0;"), label.c_str());
	label = std::string(what) + ": sets surfaceA";
	Check(Has(ctor, "m_aWheelColPoints[i].surfaceA = SURFACE_DEFAULT;"), label.c_str());
	label = std::string(what) + ": zeroes pieceA";
	Check(Has(ctor, "m_aWheelColPoints[i].pieceA = 0;"), label.c_str());
	label = std::string(what) + ": sets surfaceB";
	Check(Has(ctor, "m_aWheelColPoints[i].surfaceB = SURFACE_DEFAULT;"), label.c_str());
	label = std::string(what) + ": zeroes pieceB";
	Check(Has(ctor, "m_aWheelColPoints[i].pieceB = 0;"), label.c_str());
	label = std::string(what) + ": zeroes depth";
	Check(Has(ctor, "m_aWheelColPoints[i].depth = 0.0f;"), label.c_str());
	label = std::string(what) + ": covers all four wheel points";
	Check(CountOf(Norm(ctor), "m_aWheelColPoints[i].") == 9, label.c_str());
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

	Check(SeatTorqueOffset(-11.5f, -7.25f, -10.0f, -8.0f, dx, dy),
	      "a ped at the opposite door is accepted");
	Check(std::fabs(dx + 1.5f) < 1e-6f && std::fabs(dy - 0.75f) < 1e-6f,
	      "opposite-quadrant offset keeps its signs");

	Check(SeatTorqueOffset(10.0f, 8.01f, 10.0f, 8.0f, dx, dy),
	      "a one-centimetre offset is accepted");
	Check(std::fabs(dx) < 1e-6f && std::fabs(dy - 0.01f) < 1e-6f,
	      "both components are computed");

	Check(SeatTorqueOffset(4.0f, 0.0f, 0.0f, 0.0f, dx, dy),
	      "the 4 m boundary is accepted");
	Check(SeatTorqueOffset(-4.0f, 0.0f, 0.0f, 0.0f, dx, dy),
	      "the negative 4 m boundary is accepted");
	Check(SeatTorqueOffset(0.0f, 4.0f, 0.0f, 0.0f, dx, dy),
	      "the 4 m boundary on the y axis is accepted");
	Check(SeatTorqueOffset(0.0f, -4.0f, 0.0f, 0.0f, dx, dy),
	      "the negative 4 m boundary on the y axis is accepted");
	Check(SeatTorqueOffset(4.0f, 0.001f, 0.0f, 0.0f, dx, dy) == false,
	      "just past the 4 m boundary on x is rejected");
	Check(SeatTorqueOffset(0.0f, 4.001f, 0.0f, 0.0f, dx, dy) == false,
	      "just past the 4 m boundary on y is rejected");
	Check(SeatTorqueOffset(3.0f, 4.0f, 0.0f, 0.0f, dx, dy) == false,
	      "5 m is rejected");
	Check(SeatTorqueOffset(2.5f, 2.5f, 0.0f, 0.0f, dx, dy),
	      "inside the 4 m radius is accepted");
	Check(SeatTorqueOffset(2.82f, 2.82f, 0.0f, 0.0f, dx, dy),
	      "a diagonal point just inside the circle is accepted");
	Check(SeatTorqueOffset(2.83f, 2.83f, 0.0f, 0.0f, dx, dy) == false,
	      "a diagonal point outside the circle is rejected (not a square)");
	Check(SeatTorqueOffset(3.5f, 3.5f, 0.0f, 0.0f, dx, dy) == false,
	      "a diagonal point outside both the circle and the 4 m square is rejected");
	Check(SeatTorqueOffset(4.01f, 0.0f, 0.0f, 0.0f, dx, dy) == false,
	      "just past the 4 m radius is rejected");

	Check(SeatTorqueOffset(-1547.0f, -1138.0f, 540.0f, -1400.0f, dx, dy) == false,
	      "a menu-spawn passenger left at Ocean Beach is rejected");
	Check(SeatTorqueOffset(-1124.0f, 1233.0f, -1124.0f, 1228.0f, dx, dy) == false,
	      "a racer five metres behind the toy is rejected");

	const float nan = std::numeric_limits<float>::quiet_NaN();
	const float inf = std::numeric_limits<float>::infinity();
	Check(SeatTorqueOffset(nan, 0.0f, 0.0f, 0.0f, dx, dy) == false,
	      "NaN x offset is rejected");
	Check(SeatTorqueOffset(0.0f, nan, 0.0f, 0.0f, dx, dy) == false,
	      "NaN y offset is rejected");
	Check(SeatTorqueOffset(nan, nan, 0.0f, 0.0f, dx, dy) == false,
	      "NaN in both offsets is rejected");
	Check(SeatTorqueOffset(0.0f, 0.0f, nan, 0.0f, dx, dy) == false,
	      "NaN car x is rejected");
	Check(SeatTorqueOffset(0.0f, 0.0f, 0.0f, nan, dx, dy) == false,
	      "NaN car y is rejected");
	Check(SeatTorqueOffset(inf, 0.0f, 0.0f, 0.0f, dx, dy) == false,
	      "infinite offset is rejected");
	Check(SeatTorqueOffset(-inf, 0.0f, 0.0f, 0.0f, dx, dy) == false,
	      "negative infinite offset is rejected");
	Check(SeatTorqueOffset(0.0f, -inf, 0.0f, 0.0f, dx, dy) == false,
	      "negative infinite y offset is rejected");
	Check(SeatTorqueOffset(inf, inf, 0.0f, 0.0f, dx, dy) == false,
	      "two infinite offsets are rejected");
	Check(SeatTorqueOffset(inf, 0.0f, inf, 0.0f, dx, dy) == false,
	      "infinite minus infinite is rejected");

	// --- the engine call sites use the rule -----------------------------
	const std::string vehicle = ReadAll(VEHICLE_SOURCE, "Vehicle.cpp");
	Check(vehicle.find("#include \"SeatTorque.h\"") != std::string::npos,
	      "Vehicle.cpp includes SeatTorque.h");
	Check(CountOf(vehicle, "SeatTorqueOffset(") == 3,
	      "Vehicle.cpp has exactly the three guarded seating call sites");
	Check(CountOf(vehicle, "if(SeatTorqueOffset(") == 3,
	      "all three seating call sites gate on SeatTorqueOffset");
	Check(vehicle.find("driver->GetPosition().x - GetPosition().x") == std::string::npos,
	      "Vehicle.cpp no longer applies an unbounded driver lever arm");
	Check(vehicle.find("passenger->GetPosition().x - GetPosition().x") == std::string::npos,
	      "Vehicle.cpp no longer applies an unbounded passenger lever arm");

	const std::string setDriver = Slice(vehicle, "CVehicle::SetDriver(CPed *driver)",
	                                    "bool\nCVehicle::AddPassenger(CPed *passenger)",
	                                    "CVehicle::SetDriver");
	Check(setDriver.find("SeatTorqueOffset(driver->GetPosition().x") != std::string::npos,
	      "SetDriver checks the driver's seat offset");
	Check(Has(setDriver,
	          "if(SeatTorqueOffset(driver->GetPosition().x, driver->GetPosition().y, "
	          "GetPosition().x, GetPosition().y, seatDx, seatDy)) "
	          "ApplyTurnForce(0.0f, 0.0f, -0.02f*driver->m_fMass, seatDx, seatDy, 0.0f);"),
	      "SetDriver gates its torque on the bounded offset");

	const std::string addOne = Slice(vehicle, "CVehicle::AddPassenger(CPed *passenger)",
	                                 "CVehicle::AddPassenger(CPed *passenger, uint8 n)",
	                                 "CVehicle::AddPassenger(CPed*)");
	Check(addOne.find("SeatTorqueOffset(passenger->GetPosition().x") != std::string::npos,
	      "AddPassenger checks the passenger's seat offset");
	Check(Has(addOne,
	          "if(SeatTorqueOffset(passenger->GetPosition().x, passenger->GetPosition().y, "
	          "GetPosition().x, GetPosition().y, seatDx, seatDy)) "
	          "ApplyTurnForce(0.0f, 0.0f, -0.2f*passenger->m_fMass, seatDx, seatDy, 0.0f);"),
	      "AddPassenger gates its torque on the bounded offset");

	const std::string addTwo = Slice(vehicle, "CVehicle::AddPassenger(CPed *passenger, uint8 n)",
	                                 "void\nCVehicle::RemoveDriver(void)",
	                                 "CVehicle::AddPassenger(CPed*,uint8)");
	Check(addTwo.find("SeatTorqueOffset(passenger->GetPosition().x") != std::string::npos,
	      "the indexed AddPassenger checks the passenger's seat offset");
	Check(Has(addTwo,
	          "if(SeatTorqueOffset(passenger->GetPosition().x, passenger->GetPosition().y, "
	          "GetPosition().x, GetPosition().y, seatDx, seatDy)) "
	          "ApplyTurnForce(0.0f, 0.0f, -0.2f*passenger->m_fMass, seatDx, seatDy, 0.0f);"),
	      "the indexed AddPassenger gates its torque on the bounded offset");

	const std::string modes = ReadAll(COOPMODES_SOURCE, "CoopModes.cpp");
	const std::string seatDriver = Slice(modes, "bool\nSeatMenuDriver(CPlayerPed *ped, CVehicle *car)\n{",
	                                     "CVector\nMenuGround", "SeatMenuDriver");
	Check(seatDriver.find("ped->WarpPedIntoCar(car)") != std::string::npos,
	      "SeatMenuDriver still warps the driver into the car");
	{
		const std::string s = Norm(seatDriver);
		const size_t warp = s.find("ped->WarpPedIntoCar(car);");
		const size_t move = s.find("car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);");
		const size_t turn = s.find("car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);");
		Check(move != std::string::npos && turn != std::string::npos,
		      "SeatMenuDriver clears residual car speed and spin");
		Check(warp != std::string::npos && move > warp && turn > warp,
		      "SeatMenuDriver clears residual car speed and spin after seating");
	}

	const std::string seatPassenger = Slice(modes, "MenuSeatPassenger(CPlayerPed *ped, CVehicle *car)",
	                                        "MenuPrepareFoot(const MenuVenue", "MenuSeatPassenger");
	Check(seatPassenger.find("ped->AddInCarAnims(car, false)") != std::string::npos,
	      "MenuSeatPassenger still seats the partner");
	{
		const std::string s = Norm(seatPassenger);
		const size_t seated = s.find("ped->AddInCarAnims(car, false);");
		const size_t move = s.find("car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);");
		const size_t turn = s.find("car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);");
		Check(move != std::string::npos && turn != std::string::npos,
		      "MenuSeatPassenger clears residual car speed and spin");
		Check(seated != std::string::npos && move > seated && turn > seated,
		      "MenuSeatPassenger clears residual car speed and spin after seating");
	}

	const std::string seatRc = Slice(modes, "SeatRcRacer(int player)",
	                                 "ReleaseRcCars(void)", "SeatRcRacer");
	Check(seatRc.find("ped->WarpPedIntoCar(car)") != std::string::npos,
	      "SeatRcRacer still warps the racer into the toy");
	{
		const std::string s = Norm(seatRc);
		const size_t warp = s.find("ped->WarpPedIntoCar(car);");
		const size_t move = s.find("car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);");
		const size_t turn = s.find("car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);");
		Check(move != std::string::npos && turn != std::string::npos,
		      "SeatRcRacer clears residual toy speed and spin");
		Check(warp != std::string::npos && move > warp && turn > warp,
		      "SeatRcRacer clears residual toy speed and spin after seating");
	}

	// --- wheel contact points initialised in every constructor ----------
	const std::string automobile = ReadAll(AUTOMOBILE_SOURCE, "Automobile.cpp");
	const std::string autoCtor = Slice(automobile,
	                                   "CAutomobile::CAutomobile(int32 id, uint8 CreatedBy)",
	                                   "void\nCAutomobile::SetModelIndex(uint32 id)",
	                                   "CAutomobile constructor");
	CheckWheelColPointInit(autoCtor, "CAutomobile");
	Check(Norm(autoCtor).find("m_aWheelColPoints[i].depth = 0.0f;") <
	      Norm(autoCtor).find("SetupSuspensionLines();"),
	      "CAutomobile initialises wheel contact points before setting up suspension");

	const std::string bike = ReadAll(BIKE_SOURCE, "Bike.cpp");
	const std::string bikeCtor = Slice(bike,
	                                   "CBike::CBike(int32 id, uint8 CreatedBy)",
	                                   "void\nCBike::SetModelIndex(uint32 id)",
	                                   "CBike constructor");
	CheckWheelColPointInit(bikeCtor, "CBike");
	Check(Norm(bikeCtor).find("m_aWheelColPoints[i].depth = 0.0f;") <
	      Norm(bikeCtor).find("SetupSuspensionLines();"),
	      "CBike initialises wheel contact points before setting up suspension");

	if(failures == 0){
		std::printf("seat torque tests: all passed\n");
		return 0;
	}
	std::printf("seat torque tests: %d failure(s)\n", failures);
	return 1;
}
