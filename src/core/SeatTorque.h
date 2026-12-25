#ifndef __GTA_SEATTORQUE_H__
#define __GTA_SEATTORQUE_H__

// CVehicle::SetDriver and CVehicle::AddPassenger apply a small weight-transfer
// torque from where the ped is standing relative to the car.  Stock entry puts
// the ped at the door, a metre or two away.  Warping or menu seating can have
// the ped hundreds of metres away; the lever arm then spins the car at tens of
// radians per frame, and a wheel touching the ground turns that spin into a
// suspension-dampening launch (REVC-69 cop shift menu start).
//
// A ped farther from the car than any door could be is not stepping into it, so
// the torque is skipped rather than applied with an impossible lever arm.  The
// offset is also rejected if either component is NaN.  Plain C++ so
// tests/wii_seat_torque_test.cpp checks the same answers the game uses.

inline bool
SeatTorqueOffset(float pedX, float pedY, float carX, float carY,
                 float &dx, float &dy)
{
	const float kMaxSeatOffset = 4.0f;
	dx = pedX - carX;
	dy = pedY - carY;
	if(!(dx == dx) || !(dy == dy))
		return false;
	return dx*dx + dy*dy <= kMaxSeatOffset*kMaxSeatOffset;
}

#endif // __GTA_SEATTORQUE_H__
