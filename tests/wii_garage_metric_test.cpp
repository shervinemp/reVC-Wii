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

#ifndef BIKE_SOURCE
#define BIKE_SOURCE "src/vehicles/Bike.cpp"
#endif

#ifndef AUTOMOBILE_SOURCE
#define AUTOMOBILE_SOURCE "src/vehicles/Automobile.cpp"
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
	      restore.find("if (m_nCarBombType != CARBOMB_NONE) {") !=
	      std::string::npos &&
	      restore.find("const int riggerSlot = GarageStoredCarRiggerSlot(m_nFlags);") !=
	      std::string::npos &&
	      restore.find("CPlayerPed *rigger = riggerSlot >= 0 ? CCoop::GetPlayerPed(riggerSlot) : nil;") !=
	      std::string::npos &&
	      restore.find("((CAutomobile*)pVehicle)->m_pBombRigger = rigger != nil ? rigger : FindPlayerPed();") !=
	      std::string::npos,
	      "CStoredCar::RestoreCar writes the bomb type and restores the stored rigger slot");
	Check(restore.find("((CAutomobile*)pVehicle)->m_pBombRigger = FindPlayerPed();") ==
	      std::string::npos,
	      "CStoredCar::RestoreCar no longer discards the stored rigger for player 1");
	// REVC-78: StoreCar records the rigger's player slot in m_nFlags only when
	// a bomb is stored, through the shared encode rule.
	Check(store.find("if (m_nCarBombType != CARBOMB_NONE) {") != std::string::npos &&
	      store.find("pVehicle->m_pBombRigger != nil && pVehicle->m_pBombRigger->IsPed() &&") !=
	      std::string::npos &&
	      store.find("((CPed*)pVehicle->m_pBombRigger)->IsPlayer();") != std::string::npos &&
	      store.find("const int riggerSlot = riggerIsPlayer ? CCoop::GetPlayerIndex(pVehicle->m_pBombRigger) : -1;") !=
	      std::string::npos &&
	      store.find("m_nFlags |= GarageStoredCarRiggerCode(riggerIsPlayer, riggerSlot) <<") !=
	      std::string::npos &&
	      store.find("GARAGE_STORED_CAR_RIGGER_SHIFT;") != std::string::npos,
	      "CStoredCar::StoreCar records the player rigger slot in m_nFlags");
	Check(src.find("#include \"Coop.h\"") != std::string::npos,
	      "Garages.cpp includes Coop.h for the rigger lookup");
	// REVC-79: the store/restore path also preserves an armed timed fuse's
	// remaining countdown in the free m_nFlags bits, and rebuilds the blast's
	// culprit reference on restore.
	Check(store.find("GarageStoredCarBombTimerCode(m_nCarBombType == CARBOMB_TIMEDACTIVE,") !=
	      std::string::npos &&
	      store.find("((CAutomobile*)pVehicle)->m_nBombTimer) <<") != std::string::npos &&
	      store.find("GARAGE_STORED_CAR_BOMB_TIMER_SHIFT;") != std::string::npos,
	      "CStoredCar::StoreCar records an armed timed fuse's countdown in m_nFlags");
	Check(store.find("m_nCarBombType != CARBOMB_NONE") != std::string::npos &&
	      store.find("GarageStoredCarBombTimerCode(") != std::string::npos &&
	      store.find("m_nCarBombType != CARBOMB_NONE") <
	      store.find("GarageStoredCarBombTimerCode("),
	      "CStoredCar::StoreCar stores the countdown inside the bomb branch");
	Check(store.find("m_nCarBombType == CARBOMB_TIMEDACTIVE,") != std::string::npos,
	      "CStoredCar::StoreCar stores the countdown only for a timed-active bomb");
	Check(store.find("m_nFlags |= GarageStoredCarRiggerCode(") != std::string::npos &&
	      store.find("m_nFlags |= GarageStoredCarBombTimerCode(") != std::string::npos &&
	      store.find("m_nFlags |= GarageStoredCarRiggerCode(") <
	      store.find("m_nFlags |= GarageStoredCarBombTimerCode("),
	      "CStoredCar::StoreCar ORs the countdown into m_nFlags after the rigger flags");
	Check(restore.find("if (m_nCarBombType == CARBOMB_TIMEDACTIVE) {") != std::string::npos &&
	      restore.find("const int16 bombTimer = (int16)GarageStoredCarBombTimer(m_nFlags);") !=
	      std::string::npos &&
	      restore.find("((CAutomobile*)pVehicle)->m_nBombTimer = bombTimer;") != std::string::npos,
	      "CStoredCar::RestoreCar restores the stored timed fuse countdown");
	Check(restore.find("if (bombTimer > 0) {") != std::string::npos &&
	      restore.find("((CAutomobile*)pVehicle)->m_pBlowUpEntity = culprit;") != std::string::npos &&
	      restore.find("culprit->RegisterReference((CEntity**)&((CAutomobile*)pVehicle)->m_pBlowUpEntity);") !=
	      std::string::npos,
	      "CStoredCar::RestoreCar rebuilds and registers the blast culprit for a restored fused bomb");
	Check(restore.find("CEntity *culprit = ((CAutomobile*)pVehicle)->m_pBombRigger;") !=
	      std::string::npos &&
	      restore.find("if (culprit == nil)") != std::string::npos &&
	      restore.find("if (culprit == nil)") < restore.find("culprit = FindPlayerPed();") &&
	      restore.find("culprit = FindPlayerPed();") <
	      restore.find("((CAutomobile*)pVehicle)->m_pBlowUpEntity = culprit;"),
	      "CStoredCar::RestoreCar uses the restored rigger as blast culprit and falls back to player 1");
	Check(restore.find("((CAutomobile*)pVehicle)->m_pBombRigger = rigger != nil ? rigger : FindPlayerPed();") <
	      restore.find("if (m_nCarBombType == CARBOMB_TIMEDACTIVE) {") &&
	      restore.find("if (m_nCarBombType == CARBOMB_TIMEDACTIVE) {") <
	      restore.find("pVehicle->bHasBeenOwnedByPlayer = true;"),
	      "CStoredCar::RestoreCar restores the timer after the rigger and before the car is returned");

	// REVC-78: destroying a vehicle drops its bomb type and rigger, so a wreck
	// stored in a hideout cannot be restored as a fresh rigged vehicle.
	const std::string bikeSrc = ReadAll(BIKE_SOURCE, "Bike.cpp");
	const std::string bikeBlow = Slice(bikeSrc, "CBike::BlowUpCar(CEntity *culprit)",
	                                   "CBike::SetUpWheelColModel", "CBike::BlowUpCar");
	Check(bikeBlow.find("m_bombType = CARBOMB_NONE;") != std::string::npos &&
	      bikeBlow.find("m_pBombRigger = nil;") != std::string::npos,
	      "CBike::BlowUpCar clears the bomb type and rigger");
	const std::string boatBlow = Slice(boatSrc, "CBoat::BlowUpCar(CEntity *culprit)",
	                                   "CBoat::PreRender(void)", "CBoat::BlowUpCar");
	Check(boatBlow.find("m_bombType = CARBOMB_NONE;") != std::string::npos &&
	      boatBlow.find("m_pBombRigger = nil;") != std::string::npos,
	      "CBoat::BlowUpCar clears the bomb type and rigger");
	const std::string autoSrc = ReadAll(AUTOMOBILE_SOURCE, "Automobile.cpp");
	const std::string carBlow = Slice(autoSrc, "CAutomobile::BlowUpCar(CEntity *culprit)",
	                                  "CAutomobile::SetUpWheelColModel", "CAutomobile::BlowUpCar");
	Check(carBlow.find("m_bombType = CARBOMB_NONE;") != std::string::npos &&
	      carBlow.find("m_pBombRigger = nil;") != std::string::npos,
	      "CAutomobile::BlowUpCar clears the bomb type and rigger");

	// REVC-78: a remote-controlled RC vehicle destroyed through BlowUpCar hands
	// remote control back through the shared rule and CRemote.
	Check(carBlow.find("PartyRemoteVehicleDropsOnBlowUp(CWorld::Players[CWorld::PlayerInFocus].m_pRemoteVehicle == this,") !=
	      std::string::npos &&
	      carBlow.find("GetStatus() == STATUS_WRECKED))") != std::string::npos &&
	      carBlow.find("CRemote::TakeRemoteControlledCarFromPlayer();") != std::string::npos,
	      "CAutomobile::BlowUpCar releases the focused player's remote vehicle");
	Check(carBlow.find("PartyRemoteVehicleDropsOnBlowUp") <
	      carBlow.find("m_bombType = CARBOMB_NONE;"),
	      "CAutomobile::BlowUpCar releases remote control before clearing the bomb");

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
