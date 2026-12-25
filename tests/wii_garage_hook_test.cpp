// Host-side source test for the REVC-67 hideout garage rehearsal hooks.
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra tests/wii_garage_hook_test.cpp -o garage_hook_test
//   ./garage_hook_test
//
// The gset/glog/hcar steps and the stored-car debug setter live in engine
// translation units that cannot be linked into a host test.  This pins their
// presence and names so the rehearsal can keep driving the hideout branch:
//   - WiiPad.cpp parses gset/glog/hcar and dispatches SCRIPT_GSET/GLOG/HCAR;
//   - ApplyGarageSet resets the garage to GS_FULLYCLOSED, sets its type and
//     max stored cars, and fills/clears that hideout's stored-car slots;
//   - ApplyGarageLog calls GaragePartyStrictlyWithin and logs distanceSq;
//   - ApplyHcar seats the player as driver;
//   - Garages.h exposes SetModelForDebug for CStoredCar.
// Compile with -DWIIPAD_SOURCE=\"...\" / -DGARAGES_HEADER_SOURCE=\"...\" to
// point at mutant copies.

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#ifndef WIIPAD_SOURCE
#define WIIPAD_SOURCE "src/wii-port/WiiPad.cpp"
#endif

#ifndef GARAGES_HEADER_SOURCE
#define GARAGES_HEADER_SOURCE "src/control/Garages.h"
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
	const std::string pad = ReadAll(WIIPAD_SOURCE, "WiiPad.cpp");
	const std::string garages = ReadAll(GARAGES_HEADER_SOURCE, "Garages.h");

	Check(pad.find("gset %u %d %d %d %d") != std::string::npos,
	      "input script parses gset");
	Check(pad.find("glog %u %d") != std::string::npos,
	      "input script parses glog");
	Check(pad.find("hcar %u %d %f %f") != std::string::npos,
	      "input script parses hcar");
	Check(pad.find("SCRIPT_GSET") != std::string::npos &&
	      pad.find("SCRIPT_GLOG") != std::string::npos &&
	      pad.find("SCRIPT_HCAR") != std::string::npos,
	      "input script dispatches the three garage steps");

	const std::string gset = Slice(pad, "ApplyGarageSet(const ScriptedStep",
	                              "// REVC-67: one-shot observable snapshot",
	                              "ApplyGarageSet");
	Check(gset.find("garage.m_eGarageType = type") != std::string::npos,
	      "gset sets the garage type");
	Check(gset.find("garage.m_eGarageState = GS_FULLYCLOSED") != std::string::npos,
	      "gset resets the garage to GS_FULLYCLOSED");
	Check(gset.find("garage.m_nMaxStoredCars = (uint8)step.maxStored") !=
	      std::string::npos,
	      "gset sets the max stored-car override");
	Check(gset.find("aCarsInSafeHouses[safeIdx][i].SetModelForDebug(MI_CHEETAH)") !=
	      std::string::npos,
	      "gset seeds stored-car slots");
	Check(gset.find("aCarsInSafeHouses[safeIdx][i].Clear()") != std::string::npos,
	      "gset clears unseeded stored-car slots");
	Check(gset.find("WII input: step %d gset") != std::string::npos,
	      "gset logs the garage state after the setup");

	const std::string glog = Slice(pad, "ApplyGarageLog(const ScriptedStep",
	                              "// REVC-67: spawn a parked test car",
	                              "ApplyGarageLog");
	Check(glog.find("GaragePartyStrictlyWithin(members, NUMPLAYERS") !=
	      std::string::npos,
	      "glog uses the same strict rule as the hideout branch");
	Check(glog.find("CalcDistToGarageRectangleSquared(pos.x, pos.y)") !=
	      std::string::npos,
	      "glog reports the garage rectangle distance");
	Check(glog.find("WII input:   glog strict=%d") != std::string::npos,
	      "glog logs the strict boundary verdict");

	const std::string hcar = Slice(pad, "ApplyHcar(const ScriptedStep",
	                              "} // namespace",
	                              "ApplyHcar");
	Check(hcar.find("ped->WarpPedIntoCar(car)") != std::string::npos,
	      "hcar seats the player in the spawned car");
	Check(hcar.find("car->SetIsStatic(true)") != std::string::npos,
	      "hcar keeps the exact test position stationary");

	Check(garages.find("void SetModelForDebug(int32 model)") != std::string::npos,
	      "CStoredCar exposes the debug stored-car seeding setter");

	if(failures == 0){
		std::printf("garage hook tests: all passed\n");
		return 0;
	}
	std::printf("garage hook tests: %d failure(s)\n", failures);
	return 1;
}
