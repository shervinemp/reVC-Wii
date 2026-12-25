# REVC-70: post-unit sweep of the REVC-69 seat-torque fix, remaining regression gaps covered

Scope: mutation-audit `SeatTorqueOffset` (`src/core/SeatTorque.h`) and every seating
call site (`Vehicle.cpp`, `CoopModes.cpp`, `Automobile.cpp`, `Bike.cpp`), close any host
test gap, fix real defects found, rebuild the release from the committed tree, and
cover the remaining documented regression gaps on the release in hidden muted Dolphin.

**Result: two real source defects and two test gaps found and fixed; release rebuilt;
all 23 host tests pass; Bloodring derby, Smuggling Run drop 3/cache payout and a
scripted Cop Shift takedown were all reached on the new final release; zero fault
markers; SD restored and verified.** Source fix commit
`78418affea10203d5cb9c67054882c4b559ce931` (3 files, +216/-21).

## 1. Call-site review and fixes

| Area | Finding | Action |
|---|---|---|
| `CVehicle::SetDriver`, both `AddPassenger` overloads | All three non-bike lever-arm paths call `SeatTorqueOffset` and pass its bounded `seatDx,seatDy` to `ApplyTurnForce`; no unbounded `ped->GetPosition().x - GetPosition().x` remains. Bikes use the lever-free `GetUp()`/`GetForward()` form. `CTrain::AddPassenger` applies no torque. No override or other `SetDriver`/`AddPassenger` path can feed a far lever arm. | No source change; call-site pins tightened (exact normalized gated block, exactly three guarded sites). |
| `CoopModes.cpp` `SeatMenuDriver` | Clears move and turn speed after `WarpPedIntoCar`/`SetObjective`; covers Cop Shift, Smuggling Run and derby menu loaners, boats and fallback cruisers. | Test slice fixed: the old start marker matched the forward declaration at line 925 and pinned the whole 925-3200 region, so a clear-before-warp mutant survived. Now anchored on the definition. |
| `CoopModes.cpp` `MenuSeatPassenger` | Clears both speeds after `AddInCarAnims`. | Pins add ordering (clears after seating). |
| `CoopModes.cpp` `SeatRcRacer` | **Defect:** the RC toy is spawned 2.5 m ahead (`RcSlot`) or 4 m beside (`RespawnRcCar`), inside the 4 m guard, so `SetDriver` still applied a small seat torque and the toy was never cleared. REVC-69 toy-race log first drive frame read `turn=0.1311` at t=10684. | **Fixed** (`78418aff`): clear `m_vecMoveSpeed` and `m_vecTurnSpeed` after `WarpPedIntoCar`/`SetObjective`. New final-release toy-race first frame reads `turn=0.0000`. |
| `CAutomobile` constructor | Initialises all four `m_aWheelColPoints` (point, normal z=1, pads, surfaces/pieces, depth) before suspension setup. No clone/copy path exists; only constructor. | No source change; added source pins (all nine fields, four slots, before `SetupSuspensionLines`). |
| `CBike` constructor | **Defect:** `CBike` derives from `CVehicle`, not `CAutomobile`, and has its own separate `m_aWheelColPoints[4]` that was never initialised, leaving garbage/NaN for the first pre-collision frame. | **Fixed** (`78418aff`): same initialisation in `CBike::CBike`. Source pins added. |
| `SeatTorqueOffset` rule | 4 m radius (`dx^2+dy^2 <= 16`), inclusive boundary, sign-preserving component outputs, all quadrants symmetric, NaN/Inf rejected by the comparison; 4 m covers stock 1-2.5 m doors unchanged. No defect. | Added negative-axis boundaries, diagonal circle-vs-square witnesses, both-component preservation, car-NaN and infinities. |

## 2. Mutation audit

Driver: `C:\Users\sherv\AppData\Local\Temp\opencode\revc70_mutate.py`;
results: `revc70-mut\results.json`; console log: `revc70-mut.log` (10,540 B,
SHA256 `d5a4a65d7c14bed283096b45eba433588055f984f7e672a3ba60a27463b76a31`).
Header mutants compiled against a mutant `SeatTorque.h` placed first in `-I`;
call-site mutants run against mutated work copies of the four engine files read by
`tests/wii_seat_torque_test.cpp`.

**Totals: 74 single-condition mutants, 69 KILLED, 5 EQUIVALENT (proved), 0 survivors.**
Header: 29 mutants, 24 KILLED, 5 EQUIVALENT. Call sites: 45 mutants, 45 KILLED.

All five equivalents are NaN-guard rewrites: in IEEE float arithmetic any NaN
operand propagates through `dx*dx + dy*dy` to NaN and `NaN <= limit` is false, so
the early `return false` guard is defensively explicit but not observable; for
non-NaN inputs the guard is false in both forms. The threshold, inclusive 4 m
boundary, squared-radius formula, both components, sign/quadrant handling,
non-square metrics and call-site guards are all killed.

### 2.1 `SeatTorqueOffset` header mutants (29)

| # | Mutant | File (scope) | Change | Result | Failing assertion / proof |
|---:|---|---|---|---|---|
| 1 | `H01_threshold_3` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `const float kMaxSeatOffset = 4.0f;` -> `const float kMaxSeatOffset = 3.0f;` | KILLED | FAIL: the 4 m boundary is accepted; FAIL: the negative 4 m boundary is accepted; FAIL: the 4 m boundary on the y axis is accepted; FAIL: the negative 4 m boundary on the y axis is accepted; FAIL: inside the 4 m radius is accepted; FAIL: a diagonal point jus... |
| 2 | `H02_threshold_3_5` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `const float kMaxSeatOffset = 4.0f;` -> `const float kMaxSeatOffset = 3.5f;` | KILLED | FAIL: the 4 m boundary is accepted; FAIL: the negative 4 m boundary is accepted; FAIL: the 4 m boundary on the y axis is accepted; FAIL: the negative 4 m boundary on the y axis is accepted; FAIL: inside the 4 m radius is accepted; FAIL: a diagonal point jus... |
| 3 | `H03_threshold_3_9` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `const float kMaxSeatOffset = 4.0f;` -> `const float kMaxSeatOffset = 3.9f;` | KILLED | FAIL: the 4 m boundary is accepted; FAIL: the negative 4 m boundary is accepted; FAIL: the 4 m boundary on the y axis is accepted; FAIL: the negative 4 m boundary on the y axis is accepted; FAIL: a diagonal point just inside the circle is accepted |
| 4 | `H04_threshold_5` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `const float kMaxSeatOffset = 4.0f;` -> `const float kMaxSeatOffset = 5.0f;` | KILLED | FAIL: just past the 4 m boundary on x is rejected; FAIL: just past the 4 m boundary on y is rejected; FAIL: 5 m is rejected; FAIL: a diagonal point outside the circle is rejected (not a square); FAIL: a diagonal point outside both the circle and the 4 m squ... |
| 5 | `H05_threshold_4_01` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `const float kMaxSeatOffset = 4.0f;` -> `const float kMaxSeatOffset = 4.01f;` | KILLED | FAIL: just past the 4 m boundary on x is rejected; FAIL: just past the 4 m boundary on y is rejected; FAIL: a diagonal point outside the circle is rejected (not a square); FAIL: just past the 4 m radius is rejected |
| 6 | `H06_threshold_zero` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `const float kMaxSeatOffset = 4.0f;` -> `const float kMaxSeatOffset = 0.0f;` | KILLED | FAIL: a ped at the door (1.5 m away) is accepted; FAIL: a ped at the opposite door is accepted; FAIL: a one-centimetre offset is accepted; FAIL: the 4 m boundary is accepted; FAIL: the negative 4 m boundary is accepted; FAIL: the 4 m boundary on the y axis ... |
| 7 | `H07_boundary_lt` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return dx*dx + dy*dy < kMaxSeatOffset*kMaxSeatOffset;` | KILLED | FAIL: the 4 m boundary is accepted; FAIL: the negative 4 m boundary is accepted; FAIL: the 4 m boundary on the y axis is accepted; FAIL: the negative 4 m boundary on the y axis is accepted |
| 8 | `H08_rhs_linear` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return dx*dx + dy*dy <= kMaxSeatOffset;` | KILLED | FAIL: the 4 m boundary is accepted; FAIL: the negative 4 m boundary is accepted; FAIL: the 4 m boundary on the y axis is accepted; FAIL: the negative 4 m boundary on the y axis is accepted; FAIL: inside the 4 m radius is accepted; FAIL: a diagonal point jus... |
| 9 | `H09_rhs_twice` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return dx*dx + dy*dy <= kMaxSeatOffset*2.0f;` | KILLED | FAIL: the 4 m boundary is accepted; FAIL: the negative 4 m boundary is accepted; FAIL: the 4 m boundary on the y axis is accepted; FAIL: the negative 4 m boundary on the y axis is accepted; FAIL: inside the 4 m radius is accepted; FAIL: a diagonal point jus... |
| 10 | `H10_drop_dy` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return dx*dx <= kMaxSeatOffset*kMaxSeatOffset;` | KILLED | FAIL: just past the 4 m boundary on x is rejected; FAIL: just past the 4 m boundary on y is rejected; FAIL: 5 m is rejected; FAIL: a diagonal point outside the circle is rejected (not a square); FAIL: a diagonal point outside both the circle and the 4 m squ... |
| 11 | `H11_drop_dx` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` | KILLED | FAIL: just past the 4 m boundary on x is rejected; FAIL: 5 m is rejected; FAIL: a diagonal point outside the circle is rejected (not a square); FAIL: a diagonal point outside both the circle and the 4 m square is rejected; FAIL: just past the 4 m radius is ... |
| 12 | `H12_l1_diamond` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return (dx < 0.0f ? -dx : dx) + (dy < 0.0f ? -dy : dy) <= kMaxSeatOffset;` | KILLED | FAIL: inside the 4 m radius is accepted; FAIL: a diagonal point just inside the circle is accepted |
| 13 | `H13_chebyshev` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return (dx < 0.0f ? -dx : dx) <= kMaxSeatOffset && (dy < 0.0f ? -dy : dy) <= kMaxSeatOffset;` | KILLED | FAIL: just past the 4 m boundary on x is rejected; FAIL: 5 m is rejected; FAIL: a diagonal point outside the circle is rejected (not a square); FAIL: a diagonal point outside both the circle and the 4 m square is rejected |
| 14 | `H14_component_squares` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return dx*dx <= kMaxSeatOffset*kMaxSeatOffset && dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` | KILLED | FAIL: just past the 4 m boundary on x is rejected; FAIL: 5 m is rejected; FAIL: a diagonal point outside the circle is rejected (not a square); FAIL: a diagonal point outside both the circle and the 4 m square is rejected |
| 15 | `H15_no_abs_square` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return dx <= kMaxSeatOffset && dy <= kMaxSeatOffset;` | KILLED | FAIL: just past the 4 m boundary on x is rejected; FAIL: 5 m is rejected; FAIL: a diagonal point outside the circle is rejected (not a square); FAIL: a diagonal point outside both the circle and the 4 m square is rejected; FAIL: negative infinite offset is ... |
| 16 | `H16_ge_instead_of_le` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return dx*dx + dy*dy >= kMaxSeatOffset*kMaxSeatOffset;` | KILLED | FAIL: a ped already at the car's centre is accepted; FAIL: a ped at the door (1.5 m away) is accepted; FAIL: a ped at the opposite door is accepted; FAIL: a one-centimetre offset is accepted; FAIL: just past the 4 m boundary on x is rejected; FAIL: just pas... |
| 17 | `H17_negate_result` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return !(dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset);` | KILLED | FAIL: a ped already at the car's centre is accepted; FAIL: a ped at the door (1.5 m away) is accepted; FAIL: a ped at the opposite door is accepted; FAIL: a one-centimetre offset is accepted; FAIL: the 4 m boundary is accepted; FAIL: the negative 4 m bounda... |
| 18 | `H18_huge_bound` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return dx*dx + dy*dy <= 1.0e9f;` | KILLED | FAIL: just past the 4 m boundary on x is rejected; FAIL: just past the 4 m boundary on y is rejected; FAIL: 5 m is rejected; FAIL: a diagonal point outside the circle is rejected (not a square); FAIL: a diagonal point outside both the circle and the 4 m squ... |
| 19 | `H19_always_true` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return true;` | KILLED | FAIL: just past the 4 m boundary on x is rejected; FAIL: just past the 4 m boundary on y is rejected; FAIL: 5 m is rejected; FAIL: a diagonal point outside the circle is rejected (not a square); FAIL: a diagonal point outside both the circle and the 4 m squ... |
| 20 | `H20_epsilon_slack` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;` -> `return dx*dx + dy*dy < kMaxSeatOffset*kMaxSeatOffset + 0.0001f;` | KILLED | FAIL: just past the 4 m boundary on x is rejected |
| 21 | `H21_sign_dx` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `dx = pedX - carX;` -> `dx = carX - pedX;` | KILLED | FAIL: near offset is passed through unchanged; FAIL: opposite-quadrant offset keeps its signs |
| 22 | `H22_sign_dy` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `dy = pedY - carY;` -> `dy = carY - pedY;` | KILLED | FAIL: near offset is passed through unchanged; FAIL: opposite-quadrant offset keeps its signs; FAIL: both components are computed |
| 23 | `H23_swap_components` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `dx = pedX - carX; dy = pedY - carY;` -> `dx = pedY - carY; dy = pedX - carX;` | KILLED | FAIL: near offset is passed through unchanged; FAIL: opposite-quadrant offset keeps its signs; FAIL: both components are computed |
| 24 | `H24_drop_dx_nan_guard` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `if(!(dx == dx) \|\| !(dy == dy))` -> `if(!(dy == dy))` | EQUIVALENT (proved) | Equivalent: any NaN operand makes `dx*dx + dy*dy` NaN, and `NaN <= limit` is false for every limit, so the guard's early false return is unobservable; non-NaN operands never take the guard. |
| 25 | `H25_drop_dy_nan_guard` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `if(!(dx == dx) \|\| !(dy == dy))` -> `if(!(dx == dx))` | EQUIVALENT (proved) | Equivalent: any NaN operand makes `dx*dx + dy*dy` NaN, and `NaN <= limit` is false for every limit, so the guard's early false return is unobservable; non-NaN operands never take the guard. |
| 26 | `H26_drop_all_nan_guard` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `if(!(dx == dx) \|\| !(dy == dy))` -> `if(false)` | EQUIVALENT (proved) | Equivalent: any NaN operand makes `dx*dx + dy*dy` NaN, and `NaN <= limit` is false for every limit; dropping the guard changes no return value for any finite/infinite/NaN input. |
| 27 | `H27_or_to_and_nan_guard` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `if(!(dx == dx) \|\| !(dy == dy))` -> `if(!(dx == dx) && !(dy == dy))` | EQUIVALENT (proved) | Equivalent: with one NaN the `&&` guard is skipped but the squared sum is still NaN and `<= limit` is false; with two NaNs same; for non-NaN inputs both guards are false. Same result for every input. |
| 28 | `H28_neq_nan_guard` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `if(!(dx == dx) \|\| !(dy == dy))` -> `if((dx != dx) \|\| (dy != dy))` | EQUIVALENT (proved) | Equivalent: `dx != dx` is true exactly when `dx == dx` is false, so the rewritten guard rejects the identical NaN inputs and still defers to the false NaN comparison for every operand. |
| 29 | `H29_guard_returns_true` | `src/core/SeatTorque.h` (SeatTorqueOffset) | `if(!(dx == dx) \|\| !(dy == dy)) return false;` -> `if(!(dx == dx) \|\| !(dy == dy)) return true;` | KILLED | FAIL: NaN x offset is rejected; FAIL: NaN y offset is rejected; FAIL: NaN in both offsets is rejected; FAIL: NaN car x is rejected; FAIL: NaN car y is rejected; FAIL: infinite minus infinite is rejected |

### 2.2 Call-site mutants (45)

| # | Mutant | File (scope) | Change | Result | Failing assertion |
|---:|---|---|---|---|---|
| 30 | `V01_drop_include` | `src/vehicles/Vehicle.cpp` (whole file) | `#include "SeatTorque.h"` -> `` | KILLED | FAIL: Vehicle.cpp includes SeatTorque.h |
| 31 | `V02_setdriver_raw_lever` | `src/vehicles/Vehicle.cpp` (SetDriver) | `if(SeatTorqueOffset(driver->GetPosition().x, driver->GetPosition().y, GetPosition().x, GetPosition().y, seatDx, seatD...` -> `ApplyTurnForce(0.0f, 0.0f, -0.02f*driver->m_fMass, driver->GetPosition().x - GetPosition().x, driver->GetPosition().y...` | KILLED | FAIL: Vehicle.cpp has exactly the three guarded seating call sites; FAIL: all three seating call sites gate on SeatTorqueOffset; FAIL: Vehicle.cpp no longer applies an unbounded driver lever arm; FAIL: SetDriver checks the driver's seat offset; FAIL: SetDri... |
| 32 | `V03_setdriver_negated_guard` | `src/vehicles/Vehicle.cpp` (SetDriver) | `if(SeatTorqueOffset(driver->GetPosition().x, driver->GetPosition().y,` -> `if(!SeatTorqueOffset(driver->GetPosition().x, driver->GetPosition().y,` | KILLED | FAIL: all three seating call sites gate on SeatTorqueOffset; FAIL: SetDriver gates its torque on the bounded offset |
| 33 | `V04_setdriver_swapped_offsets` | `src/vehicles/Vehicle.cpp` (SetDriver) | `ApplyTurnForce(0.0f, 0.0f, -0.02f*driver->m_fMass, seatDx, seatDy, 0.0f);` -> `ApplyTurnForce(0.0f, 0.0f, -0.02f*driver->m_fMass, seatDy, seatDx, 0.0f);` | KILLED | FAIL: SetDriver gates its torque on the bounded offset |
| 34 | `V05_setdriver_no_guard_no_torque` | `src/vehicles/Vehicle.cpp` (SetDriver) | `if(SeatTorqueOffset(driver->GetPosition().x, driver->GetPosition().y, GetPosition().x, GetPosition().y, seatDx, seatD...` -> `ApplyMoveForce(0.0f, 0.0f, 0.0f);` | KILLED | FAIL: Vehicle.cpp has exactly the three guarded seating call sites; FAIL: all three seating call sites gate on SeatTorqueOffset; FAIL: SetDriver checks the driver's seat offset; FAIL: SetDriver gates its torque on the bounded offset |
| 35 | `V06_addone_raw_lever` | `src/vehicles/Vehicle.cpp` (AddOne) | `if(SeatTorqueOffset(passenger->GetPosition().x, passenger->GetPosition().y, GetPosition().x, GetPosition().y, seatDx,...` -> `ApplyTurnForce(0.0f, 0.0f, -0.2f*passenger->m_fMass, passenger->GetPosition().x - GetPosition().x, passenger->GetPosi...` | KILLED | FAIL: Vehicle.cpp has exactly the three guarded seating call sites; FAIL: all three seating call sites gate on SeatTorqueOffset; FAIL: Vehicle.cpp no longer applies an unbounded passenger lever arm; FAIL: AddPassenger checks the passenger's seat offset; FAI... |
| 36 | `V07_addone_negated_guard` | `src/vehicles/Vehicle.cpp` (AddOne) | `if(SeatTorqueOffset(passenger->GetPosition().x, passenger->GetPosition().y,` -> `if(!SeatTorqueOffset(passenger->GetPosition().x, passenger->GetPosition().y,` | KILLED | FAIL: all three seating call sites gate on SeatTorqueOffset; FAIL: AddPassenger gates its torque on the bounded offset |
| 37 | `V08_addone_swapped_offsets` | `src/vehicles/Vehicle.cpp` (AddOne) | `ApplyTurnForce(0.0f, 0.0f, -0.2f*passenger->m_fMass, seatDx, seatDy, 0.0f);` -> `ApplyTurnForce(0.0f, 0.0f, -0.2f*passenger->m_fMass, seatDy, seatDx, 0.0f);` | KILLED | FAIL: AddPassenger gates its torque on the bounded offset |
| 38 | `V09_addtwo_raw_lever` | `src/vehicles/Vehicle.cpp` (AddTwo) | `if(SeatTorqueOffset(passenger->GetPosition().x, passenger->GetPosition().y, GetPosition().x, GetPosition().y, seatDx,...` -> `ApplyTurnForce(0.0f, 0.0f, -0.2f*passenger->m_fMass, passenger->GetPosition().x - GetPosition().x, passenger->GetPosi...` | KILLED | FAIL: Vehicle.cpp has exactly the three guarded seating call sites; FAIL: all three seating call sites gate on SeatTorqueOffset; FAIL: Vehicle.cpp no longer applies an unbounded passenger lever arm; FAIL: the indexed AddPassenger checks the passenger's seat... |
| 39 | `V10_addtwo_negated_guard` | `src/vehicles/Vehicle.cpp` (AddTwo) | `if(SeatTorqueOffset(passenger->GetPosition().x, passenger->GetPosition().y,` -> `if(!SeatTorqueOffset(passenger->GetPosition().x, passenger->GetPosition().y,` | KILLED | FAIL: all three seating call sites gate on SeatTorqueOffset; FAIL: the indexed AddPassenger gates its torque on the bounded offset |
| 40 | `V11_addtwo_swapped_offsets` | `src/vehicles/Vehicle.cpp` (AddTwo) | `ApplyTurnForce(0.0f, 0.0f, -0.2f*passenger->m_fMass, seatDx, seatDy, 0.0f);` -> `ApplyTurnForce(0.0f, 0.0f, -0.2f*passenger->m_fMass, seatDy, seatDx, 0.0f);` | KILLED | FAIL: the indexed AddPassenger gates its torque on the bounded offset |
| 41 | `C01_seatmenu_driver_drop_move_clear` | `src/core/CoopModes.cpp` (SeatMenuDriver) | `car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);` -> `` | KILLED | FAIL: SeatMenuDriver clears residual car speed and spin |
| 42 | `C02_seatmenu_driver_drop_turn_clear` | `src/core/CoopModes.cpp` (SeatMenuDriver) | `car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);` -> `` | KILLED | FAIL: SeatMenuDriver clears residual car speed and spin |
| 43 | `C03_seatmenu_driver_clear_before_warp` | `src/core/CoopModes.cpp` (SeatMenuDriver) | `ped->WarpPedIntoCar(car); ped->SetObjective(OBJECTIVE_NONE); // REVC-69: the car is parked for the menu start. CVehic...` -> `car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f); car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f); ped->WarpPedIntoCar...` | KILLED | FAIL: SeatMenuDriver clears residual car speed and spin after seating |
| 44 | `C04_menu_seat_passenger_drop_move_clear` | `src/core/CoopModes.cpp` (MenuSeatPassenger) | `car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);` -> `` | KILLED | FAIL: MenuSeatPassenger clears residual car speed and spin |
| 45 | `C05_menu_seat_passenger_drop_turn_clear` | `src/core/CoopModes.cpp` (MenuSeatPassenger) | `car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);` -> `` | KILLED | FAIL: MenuSeatPassenger clears residual car speed and spin |
| 46 | `C06_menu_seat_passenger_clear_before_anims` | `src/core/CoopModes.cpp` (MenuSeatPassenger) | `ped->AddInCarAnims(car, false); // REVC-69: AddPassenger's weight-transfer torque uses the passenger's // pre-seat po...` -> `car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f); car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f); ped->AddInCarAnims(...` | KILLED | FAIL: MenuSeatPassenger clears residual car speed and spin after seating |
| 47 | `C07_rc_drop_both_clears` | `src/core/CoopModes.cpp` (SeatRcRacer) | `// REVC-70: the toy is parked for the grid. WarpPedIntoCar's SetDriver // applies the same weight-transfer torque fro...` -> `` | KILLED | FAIL: SeatRcRacer clears residual toy speed and spin |
| 48 | `C08_rc_drop_move_clear` | `src/core/CoopModes.cpp` (SeatRcRacer) | `car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);` -> `` | KILLED | FAIL: SeatRcRacer clears residual toy speed and spin |
| 49 | `C09_rc_drop_turn_clear` | `src/core/CoopModes.cpp` (SeatRcRacer) | `car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);` -> `` | KILLED | FAIL: SeatRcRacer clears residual toy speed and spin |
| 50 | `C10_rc_clear_before_warp` | `src/core/CoopModes.cpp` (SeatRcRacer) | `ped->WarpPedIntoCar(car); ped->SetObjective(OBJECTIVE_NONE); // REVC-70: the toy is parked for the grid. WarpPedIntoC...` -> `car->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f); car->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f); ped->WarpPedIntoCar...` | KILLED | FAIL: SeatRcRacer clears residual toy speed and spin after seating |
| 51 | `A01_drop_point_init` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].point = CVector(0.0f, 0.0f, 0.0f);` -> `` | KILLED | FAIL: CAutomobile: initialises wheel point; FAIL: CAutomobile: covers all four wheel points |
| 52 | `A02_drop_normal_init` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].normal = CVector(0.0f, 0.0f, 1.0f);` -> `` | KILLED | FAIL: CAutomobile: initialises wheel normal; FAIL: CAutomobile: covers all four wheel points |
| 53 | `A03_normal_z_zero` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].normal = CVector(0.0f, 0.0f, 1.0f);` -> `m_aWheelColPoints[i].normal = CVector(0.0f, 0.0f, 0.0f);` | KILLED | FAIL: CAutomobile: initialises wheel normal |
| 54 | `A04_drop_depth_init` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].depth = 0.0f;` -> `` | KILLED | FAIL: CAutomobile: zeroes depth; FAIL: CAutomobile: covers all four wheel points; FAIL: CAutomobile initialises wheel contact points before setting up suspension |
| 55 | `A05_drop_surfaceA_init` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].surfaceA = SURFACE_DEFAULT;` -> `` | KILLED | FAIL: CAutomobile: sets surfaceA; FAIL: CAutomobile: covers all four wheel points |
| 56 | `A06_drop_surfaceB_init` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].surfaceB = SURFACE_DEFAULT;` -> `` | KILLED | FAIL: CAutomobile: sets surfaceB; FAIL: CAutomobile: covers all four wheel points |
| 57 | `A07_drop_pad1_init` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].pad1 = 0;` -> `` | KILLED | FAIL: CAutomobile: zeroes pad1; FAIL: CAutomobile: covers all four wheel points |
| 58 | `A08_drop_pad2_init` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].pad2 = 0;` -> `` | KILLED | FAIL: CAutomobile: zeroes pad2; FAIL: CAutomobile: covers all four wheel points |
| 59 | `A09_drop_pieceA_init` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].pieceA = 0;` -> `` | KILLED | FAIL: CAutomobile: zeroes pieceA; FAIL: CAutomobile: covers all four wheel points |
| 60 | `A10_drop_pieceB_init` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].pieceB = 0;` -> `` | KILLED | FAIL: CAutomobile: zeroes pieceB; FAIL: CAutomobile: covers all four wheel points |
| 61 | `A11_only_slot0_init` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].` -> `m_aWheelColPoints[0].` | KILLED | FAIL: CAutomobile: initialises wheel point; FAIL: CAutomobile: initialises wheel normal; FAIL: CAutomobile: zeroes pad1; FAIL: CAutomobile: zeroes pad2; FAIL: CAutomobile: sets surfaceA; FAIL: CAutomobile: zeroes pieceA |
| 62 | `A12_depth_nonzero` | `src/vehicles/Automobile.cpp` (AutomobileCtor) | `m_aWheelColPoints[i].depth = 0.0f;` -> `m_aWheelColPoints[i].depth = 0.5f;` | KILLED | FAIL: CAutomobile: zeroes depth; FAIL: CAutomobile initialises wheel contact points before setting up suspension |
| 63 | `B01_drop_point_init` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].point = CVector(0.0f, 0.0f, 0.0f);` -> `` | KILLED | FAIL: CBike: initialises wheel point; FAIL: CBike: covers all four wheel points |
| 64 | `B02_drop_normal_init` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].normal = CVector(0.0f, 0.0f, 1.0f);` -> `` | KILLED | FAIL: CBike: initialises wheel normal; FAIL: CBike: covers all four wheel points |
| 65 | `B03_normal_z_zero` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].normal = CVector(0.0f, 0.0f, 1.0f);` -> `m_aWheelColPoints[i].normal = CVector(0.0f, 0.0f, 0.0f);` | KILLED | FAIL: CBike: initialises wheel normal |
| 66 | `B04_drop_depth_init` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].depth = 0.0f;` -> `` | KILLED | FAIL: CBike: zeroes depth; FAIL: CBike: covers all four wheel points; FAIL: CBike initialises wheel contact points before setting up suspension |
| 67 | `B05_drop_surfaceA_init` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].surfaceA = SURFACE_DEFAULT;` -> `` | KILLED | FAIL: CBike: sets surfaceA; FAIL: CBike: covers all four wheel points |
| 68 | `B06_drop_surfaceB_init` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].surfaceB = SURFACE_DEFAULT;` -> `` | KILLED | FAIL: CBike: sets surfaceB; FAIL: CBike: covers all four wheel points |
| 69 | `B07_drop_pad1_init` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].pad1 = 0;` -> `` | KILLED | FAIL: CBike: zeroes pad1; FAIL: CBike: covers all four wheel points |
| 70 | `B08_drop_pad2_init` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].pad2 = 0;` -> `` | KILLED | FAIL: CBike: zeroes pad2; FAIL: CBike: covers all four wheel points |
| 71 | `B09_drop_pieceA_init` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].pieceA = 0;` -> `` | KILLED | FAIL: CBike: zeroes pieceA; FAIL: CBike: covers all four wheel points |
| 72 | `B10_drop_pieceB_init` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].pieceB = 0;` -> `` | KILLED | FAIL: CBike: zeroes pieceB; FAIL: CBike: covers all four wheel points |
| 73 | `B11_only_slot0_init` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].` -> `m_aWheelColPoints[0].` | KILLED | FAIL: CBike: initialises wheel point; FAIL: CBike: initialises wheel normal; FAIL: CBike: zeroes pad1; FAIL: CBike: zeroes pad2; FAIL: CBike: sets surfaceA; FAIL: CBike: zeroes pieceA |
| 74 | `B12_depth_nonzero` | `src/vehicles/Bike.cpp` (BikeCtor) | `m_aWheelColPoints[i].depth = 0.0f;` -> `m_aWheelColPoints[i].depth = 0.5f;` | KILLED | FAIL: CBike: zeroes depth; FAIL: CBike initialises wheel contact points before setting up suspension |

The new `SeatRcRacer` and `CBike` mutants are killed only by the tests added in
this unit; the `CBike` constructor had no host pin at REVC-69 despite the REVC-69
doc claiming the constructor initialisation was pinned (the old test never opened
`Automobile.cpp` or `Bike.cpp`).

## 3. Release identity (rebuilt from committed tree `78418aff`)

Build log `revc70-build-final.log` (1,269 B, SHA256
`62885ecc99fcd742d9c6fe8d9d5869004fc481052f6bc2dfc962cf8ded99ce01`): CMake re-ran with
git SHA `78418affea10203d5cb9c67054882c4b559ce931`, `REVC_WII_MEMSET_GUARD=OFF`,
`WII_GAME_BOOT=ON`, built `Bike.o`, `CoopModes.o`, `GitSHA1.o`, `wii_game.o` and linked
`src/reVC.elf`.

- ELF `build-wii-release/src/reVC.elf`: **37,516,480 B**, MD5
  `BEE9B044FFE311C4765163331398829D`, SHA256
  `a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e`.
- DOL `build-wii-release/src/reVC.dol`: **5,452,880 B**, MD5
  `30FEA44335B64D1960B8C84B5C9267F9`, SHA256
  `dc2861188bfbbc8979ccac0796229f5ff9b16525165172d0cb5465bf129aaa6b`.

Release gate (`revc70-release-gate-final.txt`, SHA256
`97ab46c11a8f2900fdda64023de811c22581529f79c891190737acc051a5cb19`):

```
file C:/Users/sherv/AppData/Local/Temp/opencode/reVC-coop/build-wii-release/src/reVC.elf bytes 37516480
raw sha256 a4aa6356ed3fd9014c41a3198e47ec3bba30ce3f58a5114ecd090616c556060e
PT_LOAD[0] off=180 vaddr=0x00000000 filesz=0 memsz=0 flags=5
PT_LOAD[1] off=16128 vaddr=0x80003f00 filesz=4688304 memsz=4688304 flags=5
PT_LOAD[2] off=4704448 vaddr=0x8047c8c0 filesz=764304 memsz=764304 flags=6
PT_LOAD[3] off=29264 vaddr=0x80537250 filesz=0 memsz=3950816 flags=6
loadable bytes 5452608
raw loadable sha256 f2c0debc3d71a3c5882364afaefbe0b1009594cda6c149b09838c9f22ff2a299
stamp 'Dec 25 2026 08:51:32 UTC' git sha '78418affea10203d5cb9c67054882c4b559ce931'
normalizing stamp: 1 occurrence(s) of 'Dec 25 2026 08:51:32 UTC' -> NUL bytes
normalizing git sha: 1 occurrence(s) of '78418affea10203d5cb9c67054882c4b559ce931' -> NUL bytes
normalized loadable sha256 1d0465722cd99cac81e5fa70b7e3b0c6cd22226d99587b017de4b4d5b250f50a
__wrap_ symbols: 0
contains "WII memguard": False
contains "WII memguard guard" etc: []
```

## 4. Host tests

Command `C:/devkitPro/msys2/usr/bin/bash.exe -lc /c/Users/sherv/AppData/Local/Temp/opencode/revc67-tests.sh`
(output `revc70-tests-output.txt`, SHA256
`2350c44d1e2c96bb8aacfd23f2fcaaf18933cf96c56bb18a331f17efdd120b0f`); all 23 exit 0,
tail:

```
wii_pitch_spot_test : exit=0 : 
wii_rc_result_test : exit=0 : 
wii_run_target_test : exit=0 : 
wii_seat_torque_test : exit=0 : seat torque tests: all passed
wii_shift_chase_test : exit=0 : shift chase tests: all passed
wii_speaker_test : exit=0 : scenario clip_lifecycle         checks=18 failures=0 | scenario warmup_pending_plays   checks=5 failures=0 | scenario priority               checks=5 failures=0 | scenario warmup_timeout         checks=4 failures=0 | scenario call_basic             checks=17 failures=0 | scenario call_resampling        checks=12 failures=0 | scenario call_waits_for_ring    checks=7 failures=0 | scenario call_consecutive       checks=7 failures=0 | scenario ownership              checks=11 failures=0 | scenario channel_switch         checks=6 failures=0 | scenario state_loss_recovery    checks=7 failures=0 | scenario pending_age            checks=5 failures=0 | scenario protocol_constants     checks=20 failures=0 | scenario warmup_deadline        checks=5 failures=0 | scenario powerdown_and_abort    checks=14 failures=0 | scenario call_guards            checks=28 failures=0 | scenario call_encoding          checks=9 failures=0 | scenario call_buffers           checks=13 failures=0 | scenario wake_and_modes         checks=6 failures=0 | scenario partner_handoff        checks=3 failures=0 | scenario priority_refresh       checks=4 failures=0 | scenario pending_age_bounds     checks=6 failures=0 | scenario state_loss_pending     checks=6 failures=0 | scenario linger_after_stream    checks=9 failures=0 | wii_speaker: 227 checks, 0 failures - all tests passed
wii_venue_search_test : exit=0 : 
count 23 failed 0
```

## 5. Dolphin rehearsals on the new final release

Hidden muted Dolphin, profile `dolphin-profile-revc27`, SD
`F:/opencode_tmp/reVC-sd-39.img`, release ELF
`build-wii-release/src/reVC.elf`, runner `revc67-run.ps1` (prints PID, hidden/muted,
kills only its own process on timeout/fault). Logs in
`C:/Users/sherv/AppData/Local/Temp/opencode/dolphin-profile-revc27/Logs/`.
Every run `killed=False`, `exitCode=0`, 0 fault markers (`Invalid read`, `Invalid
write`, `VK_ERROR_DEVICE_LOST`, `HLE_OS.cpp.*PANIC`, `PANIC`, `CoreTiming.*assert`).

| Rehearsal | Inputs (SHA256) | PID / elapsed | Log (bytes, lines, SHA256) |
|---|---|---|---|
| Toy race, fixed release (mode 3) | `input-script-rc-race.txt` `82dc9ac17c7b6ef22a13d6faea6626bd02f135e4434b9454e1d4e6641b548e27` / `revc46-autotest-200.txt` `4 200` `3659e0a6d8b265213310636a80a70ad613ff37fc3341b2d52c6ceac6d069918e` | 34148, 73.4 s | `dolphin-revc56-revc70-fixed-toyrace.log` 1,933,631, 20,973, `e84e5999b21aa3c8baaef17132488d4eebceb25a55c1c86bcbd90d781ae5b70f` |
| Cop Shift, fixed release (mode 0) | `input-script-cop-shift-takedown.txt` `ac8e559bf0dd9496ddaf4228587143de7860f30ecb395d57e41b4d7d5533d52f` / `revc46-autotest-200.txt` `4 200` same | 21908, 84.8 s | `dolphin-revc56-revc70-fixed-copshift.log` 2,620,864, 28,132, `1f2e0fe023ac78e3f0879c3a5bdef7881e916d50c126fcfad351a4f4ea05fff8` |
| Bloodring derby menu start, full match (mode 2) | `revc70-derby-menu.txt` 1088 B `d98464cc623e9257a89fc5274b5d48fb2e2e1b28f8b0fdfd61facf1dbb715439` / `revc46-autotest-360.txt` `4 360` `2d3bd875f09d25f9fa01b390918415c85e452bf0dd269e034ff0778e3212d4f1` | 25136, 118.2 s | `dolphin-revc56-revc70-derby-menu-360.log` 2,528,927, 27,688, `0fc8db1d525c12daab885a4eac0b9e6bc34cb7dccea4395ac04c68527d60edda` |
| Bloodring derby menu start, 120 s probe (mode 2) | `revc70-derby-menu.txt` same / `revc70-autotest-120.txt` `4 120` `e1535c1a203faa34b7b22bdc93ff4e27687c16ed9b8ee32823cc8279d81992ac` | 11684, 44.6 s | `dolphin-revc56-revc70-derby-menu.log` 1,636,578, 17,547, `1c350cd056906517571795a1616874e200f0ac5a84e70214bc1ddc90da75c391` |
| Smuggling Run, longer clock 900 s (mode 1) | `input-script-smuggling-run-sail.txt` `c5c92572ec8cbf3dd095768285155d3c7b718be5d9ecb03158458cc34d0c2fdb` / `revc70-autotest-900.txt` `4 900` `9b7fdb881affb993befe1f21e969d4d5914aef69967726f50cb93e866a8e17e1` | 31944, 295.6 s | `dolphin-revc56-revc70-smuggling-900.log` 4,708,478, 53,171, `e97670b90b7943ad39fba367766df54a26d56e42dadf1cac26d7cd01c869cd21` |

### 5.1 Key outcome lines

Toy race: first drive frame after seating now reads
`WII drive geo: base=0.175 z=7.872 colz=-7.87,-7.87,-7.87,-7.87 nz=1.00,1.00,1.00,1.00`
and `WII drive after: speed=0.0068 ... turn=0.0000` (REVC-69 fixed-release log had
`turn=0.1311` on the same frame). Sequence: four `seated in rc car`, `rc race on`,
`rc race over on time, nobody raced`, four `left rc car`, `rc race off (over)`,
`the party wall is back`, 200 s quit, shutdown complete.

Cop Shift: clean first frames `WII drive geo: base=0.870 z=15.448 colz=-15.45,... nz=1.00,...`,
then z=14.675 (no `-nan`, no `player 1 was moved`), and this run completed a takedown:
`WII seek: case p1 d=8.9 ahead=-7.8 suspect=0.01 ... at t=95660` (suspect speed 0.01
game units = 0.5 m/s, under 5 m/s, distance 8.9 m under 12 m),
`WII seek: case p1 caught 1 at t=96478`,
`WII coop: case closed (cornered), streak 1, pay +$100, money $100`, followed by
`case open`, `case lost (leash)` cycles, `cop shift off (siren off)`,
`the party wall is back`, shutdown complete.

Bloodring derby (360 s): `menu minigame 2 armed`, `AIRPORT APRON venue at -1524 -1135`,
`lobby armed for mode 2`, `derby on`, arena clear 0/0 with four Bloodring Bangers
and party untouched (`before clear cars=14 peds=18`, `cleared cars=0 peds=0`),
`derby round 1`, `derby round 2`, `derby round 3`, `derby, nobody won a round`,
`derby off (over)`, `arena at mode end cars=8 peds=4`, `arena refilled cars=8 peds=4`,
360 s quit, shutdown complete. (No driving input; all four parked so the match ran
to its 300 s cap.)

Smuggling Run (900 s): all three legs paid: drop 1 four pays $100-$400;
`player 3 sank a police boat, +$100` and `player 1 sank a police boat, +$100`;
drop 2 four pays $500-$800; drop 3 four pays $900/$1100/$1200/$1300 plus boat
pays, then **`WII coop: drop 3 of 3`**, **`WII coop: smuggling cache +$300, money $1700`**,
`WII coop: smuggling run off (delivered)`, 900 s quit, shutdown complete. The 900 s
clock is the documented longer attempt that let the remaining drop-3 boats finish;
360 s/480 s had stopped after two of four drop-3 payouts.

## 6. SD restore and verification

Restored from `revc67-sd-orig-input-script.bin` / `revc67-sd-orig-autotest.bin` with
`revc45-sd.py put`, then `revc58-check-sd.py`:

```
autotest.txt 5 ba4d818237eceee8cbd43d241f7a97617e1c142961627296c42816885aee2ce1
input-script.txt 1088 37f041c29074efd60587b289a39157720307101d1909a59156598f86a8864f49
```

No Dolphin process remained (`Get-Process Dolphin` returned none). Worktree leaves
only the pre-existing untracked `build-log.txt` and `build-wii-release/`.

## 7. Not covered

- Hardware-only checks remain blocked: real Wii frame cost, Wiimote speaker,
  VRes/remote reconnection, four physical controllers.
- `CBike` wheel-point initialisation is fixed and host-pinned but not rehearsed in
  Dolphin: no scripted bike-spawn route exists (the available scripts only reach
  modes/menus and cannot deterministically put a player on a bike).
- The toy race still logs `nobody raced` (no driving input); the derby had no
  driving input and so ended on the match cap as `nobody won a round`; both still
  exercised the full menu-seat/on/off lifecycle with 0 fault markers.
- Cop Shift takedown was reached once on the new final release; its timing is
  traffic/corner dependent, as recorded in REVC-69.
