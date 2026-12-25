// Host-side call-site test for the hideout garage distance metrics (REVC-66).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -Wall -Wextra tests/wii_garage_metric_test.cpp -o garage_metric_test
//   ./garage_metric_test
//
// GarageParty.h is pure and covered by wii_garage_hideout_test.cpp, but the
// REVC-65 call-site defects lived in src/control/Garages.cpp: PartyGarageVehicles
// used the collector's door distance while PartyGarageMembers used the garage
// rectangle, and the hideout GS_FULLYCLOSED opening tests used the inclusive
// rule where stock is strict.  The engine translation unit cannot be linked
// into a host test, so this test pins the exact source invariants instead:
//   - PartyGarageVehicles has no toDoor switch and always measures the
//     rectangle (the same metric as PartyGarageMembers);
//   - the hideout GS_FULLYCLOSED opening test and onFootAtDoor use the strict
//     GaragePartyStrictlyWithin rule;
//   - CarAtTheDoor still uses the collector's door distance.
// Compile with -DGARAGES_SOURCE=\"...\" to point it at a mutant copy.

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#ifndef GARAGES_SOURCE
#define GARAGES_SOURCE "src/control/Garages.cpp"
#endif

#ifndef VEHICLE_SOURCE
#define VEHICLE_SOURCE "src/vehicles/Vehicle.cpp"
#endif

#ifndef BOAT_SOURCE
#define BOAT_SOURCE "src/vehicles/Boat.cpp"
#endif

static int failures;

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

static void
Check(bool ok, const char *what)
{
	if(!ok){
		std::printf("FAIL: %s\n", what);
		failures++;
	}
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
	std::ifstream in(GARAGES_SOURCE, std::ios::binary);
	if(!in){
		std::printf("FAIL: cannot open %s\n", GARAGES_SOURCE);
		return 1;
	}
	std::ostringstream ss;
	ss << in.rdbuf();
	const std::string src = ss.str();

	// PartyGarageVehicles: rectangle metric only, no toDoor switch.
	const std::string vehicles = Slice(src, "PartyGarageVehicles(CGarage *garage",
	                                   "// Whether any present player needs this rotating garage door",
	                                   "PartyGarageVehicles");
	Check(vehicles.find("CalcDistToGarageRectangleSquared") != std::string::npos,
	      "PartyGarageVehicles uses the garage rectangle metric");
	Check(vehicles.find("CalcSmallestDistToGarageDoorSquared") == std::string::npos,
	      "PartyGarageVehicles does not use the collector door metric");
	Check(vehicles.find("toDoor") == std::string::npos,
	      "PartyGarageVehicles has no toDoor switch");

	// Hideout GS_FULLYCLOSED: strict opening test and strict onFootAtDoor.
	const std::string fullyclosed = Slice(src, "// The stock opening test is",
	                                      "if (RestoreCarsForThisHideout",
	                                      "hideout GS_FULLYCLOSED");
	Check(fullyclosed.find("GaragePartyStrictlyWithin(hideoutMembers, NUMPLAYERS") !=
	      std::string::npos,
	      "GS_FULLYCLOSED opens with the strict rule");
	Check(fullyclosed.find("bool onFootAtDoor = GaragePartyStrictlyWithin") !=
	      std::string::npos,
	      "GS_FULLYCLOSED onFootAtDoor uses the strict rule");
	Check(fullyclosed.find("GaragePartyWithin") == std::string::npos,
	      "GS_FULLYCLOSED opening has no inclusive rule left");
	Check(fullyclosed.find("PartyGarageVehicles(this, hideoutVehicles)") !=
	      std::string::npos,
	      "GS_FULLYCLOSED reads party vehicles with the shared metric");
	Check(fullyclosed.find("PartyGarageVehicles(this, hideoutVehicles,") ==
	      std::string::npos,
	      "GS_FULLYCLOSED passes no extra metric flag");

	// REVC-67: the hideout open/full-message branches stay observable.
	Check(fullyclosed.find("full branch stored=%d max=%d") != std::string::npos,
	      "GS_FULLYCLOSED logs the full-garage branch");
	Check(fullyclosed.find("full message GA_21") != std::string::npos,
	      "GS_FULLYCLOSED logs the full-garage GA_21 message branch");
	Check(src.find("WII hideout: garage type=%d open") != std::string::npos,
	      "GS_FULLYCLOSED logs the hideout open branch");

	// REVC-75: respray GS_CLOSING clears the fire blow-up timer for both cars
	// and bikes through the pure GarageFireTimerOwnerFor rule.
	const std::string respray = Slice(src, "case GARAGE_RESPRAY:",
	                                  "case GARAGE_BOMBSHOP1:",
	                                  "respray state machine");
	Check(respray.find("GarageFireTimerOwnerFor") != std::string::npos,
	      "respray GS_CLOSING selects the fire timer owner with the shared rule");
	Check(respray.find("((CAutomobile*)working)->m_fFireBlowUpTimer = 0.0f;") !=
	      std::string::npos,
	      "respray GS_CLOSING clears the car fire timer");
	Check(respray.find("((CBike*)working)->m_fFireBlowUpTimer = 0.0f;") !=
	      std::string::npos,
	      "respray GS_CLOSING clears the bike fire timer");
	// REVC-76: the shared rule is called with both vehicle flags, and the
	// GS_FULLYCLOSED repair path clears both timers before Fix().
	Check(respray.find("GarageFireTimerOwnerFor(working != nil && working->IsCar(),") !=
	      std::string::npos &&
	      respray.find("working != nil && working->IsBike()))") != std::string::npos,
	      "respray GS_CLOSING passes the car and bike flags to the shared rule");
	Check(respray.find("((CAutomobile*)(car))->m_fFireBlowUpTimer = 0.0f;") !=
	      std::string::npos &&
	      respray.find("((CBike*)(car))->m_fFireBlowUpTimer = 0.0f;") != std::string::npos &&
	      respray.find("((CAutomobile*)(car))->Fix();") != std::string::npos &&
	      respray.find("((CBike*)(car))->Fix();") != std::string::npos,
	      "respray GS_FULLYCLOSED clears and repairs both cars and bikes");

	// REVC-76: ExtinguishCarFire covers every class with a fire blow-up timer:
	// car engine status/timer, bike fire flag/timer and boat m_fDamage.
	const std::string vehicleSrc = ReadAll(VEHICLE_SOURCE, "Vehicle.cpp");
	const std::string ext = Slice(vehicleSrc, "CVehicle::ExtinguishCarFire(void)",
	                              "CVehicle::ShufflePassengersToMakeSpace(void)",
	                              "ExtinguishCarFire");
	Check(ext.find("car->m_fFireBlowUpTimer = 0.0f;") != std::string::npos,
	      "ExtinguishCarFire clears the car fire timer");
	Check(ext.find("else if(IsBike()){") != std::string::npos &&
	      ext.find("bike->bIsOnFire = false;") != std::string::npos &&
	      ext.find("bike->m_fFireBlowUpTimer = 0.0f;") != std::string::npos,
	      "ExtinguishCarFire clears the bike fire flag and timer");
	Check(ext.find("else if(IsBoat()){") != std::string::npos &&
	      ext.find("((CBoat*)this)->m_fDamage = 0.0f;") != std::string::npos,
	      "ExtinguishCarFire clears the boat fire timer");
	Check(vehicleSrc.find("#include \"Boat.h\"") != std::string::npos,
	      "Vehicle.cpp includes Boat.h for the boat extinguish cast");

	// REVC-76: CBoat resets its fire timer whenever it is not burning/wrecked,
	// matching the Automobile and Bike else branches.
	const std::string boatSrc = ReadAll(BOAT_SOURCE, "Boat.cpp");
	const std::string boatProc = Slice(boatSrc, "CBoat::ProcessControl(void)",
	                                   "CBoat::ProcessControlInputs(uint8",
	                                   "CBoat::ProcessControl");
	Check(boatProc.find("if(m_fHealth >= 250.0f || GetStatus() == STATUS_WRECKED)") !=
	      std::string::npos &&
	      boatProc.find("m_fDamage = 0.0f;") != std::string::npos,
	      "CBoat::ProcessControl resets m_fDamage outside the burning state");
	const size_t boatReset = boatProc.find("m_fDamage = 0.0f;");
	const size_t boatFire = boatProc.find("if(m_fHealth < 250.0f){");
	Check(boatReset != std::string::npos && boatFire != std::string::npos &&
	      boatReset < boatFire,
	      "CBoat::ProcessControl resets m_fDamage before the burning block");

	// REVC-77: CStoredCar saves the bomb for cars and bikes and restores it
	// through the shared rule for both, instead of restoring cars only.
	const std::string store = Slice(src, "void CStoredCar::StoreCar",
	                                "CVehicle* CStoredCar::RestoreCar()",
	                                "CStoredCar::StoreCar");
	Check(store.find("GarageStoredCarKeepsBomb(pVehicle->IsCar(), pVehicle->IsBike())") !=
	      std::string::npos,
	      "CStoredCar::StoreCar selects the saved bomb with the shared rule");
	Check(store.find("m_nCarBombType = ((CAutomobile*)pVehicle)->m_bombType;") !=
	      std::string::npos,
	      "CStoredCar::StoreCar still saves the bomb type");
	const std::string restore = Slice(src, "CVehicle* CStoredCar::RestoreCar()",
	                                  "void CGarage::StoreAndRemoveCarsForThisHideout",
	                                  "CStoredCar::RestoreCar");
	Check(restore.find("GarageStoredCarKeepsBomb(pVehicle->IsCar(), pVehicle->IsBike())") !=
	      std::string::npos,
	      "CStoredCar::RestoreCar selects the restored bomb with the shared rule");
	Check(restore.find("if (pVehicle->IsCar())") == std::string::npos,
	      "CStoredCar::RestoreCar no longer restores the bomb for cars only");
	Check(restore.find("((CAutomobile*)pVehicle)->m_bombType = m_nCarBombType;") !=
	      std::string::npos &&
	      restore.find("if (m_nCarBombType != CARBOMB_NONE)\n\t\t\t((CAutomobile*)pVehicle)->m_pBombRigger = FindPlayerPed();") !=
	      std::string::npos,
	      "CStoredCar::RestoreCar writes the bomb type and rigger for both classes");

	// CarAtTheDoor still looks at the collector's door, not the rectangle.
	const std::string atdoor = Slice(src, "CVehicle* CGarage::CarAtTheDoor()",
	                                 "bool CGarage::EveryoneOutsideGarage()",
	                                 "CarAtTheDoor");
	Check(atdoor.find("CalcSmallestDistToGarageDoorSquared") != std::string::npos,
	      "CarAtTheDoor uses the collector door metric");
	Check(atdoor.find("CalcDistToGarageRectangleSquared") == std::string::npos,
	      "CarAtTheDoor does not use the garage rectangle metric");

	if(failures == 0){
		std::printf("garage metric tests: all passed\n");
		return 0;
	}
	std::printf("garage metric tests: %d failure(s)\n", failures);
	return 1;
}
