#pragma once

#include <cmath>

// The steering half of the scripted seek (WiiPad.cpp), kept free of any Wii or
// game dependency so a host test can pin down the sign and wrap conventions.
//
// The game's heading convention: for a heading h the forward vector is
// (-sin h, cos h).  So heading 0 faces +y, +90 degrees faces -x, and the
// heading that points from the car at a target is atan2(-dx, dy).
struct SeekSolution
{
	float desiredHeading;	// radians, atan2(-dx, dy)
	float error;		// desiredHeading - heading, wrapped to [-pi, pi]
	float steer;		// percent, -100..100, proportional to the error
};

inline float
SeekWrapAngle(float angle)
{
	constexpr float kPi = 3.14159265358979f;
	while(angle > kPi)
		angle -= 2.0f*kPi;
	while(angle < -kPi)
		angle += 2.0f*kPi;
	return angle;
}

inline SeekSolution
SolveSeek(float carX, float carY, float heading, float targetX, float targetY)
{
	constexpr float kPi = 3.14159265358979f;
	constexpr float kSteerPerDegree = 1.2f;
	SeekSolution out;
	const float dx = targetX - carX;
	const float dy = targetY - carY;
	out.desiredHeading = std::atan2(-dx, dy);
	out.error = SeekWrapAngle(out.desiredHeading - heading);
	out.steer = out.error*(180.0f/kPi)*kSteerPerDegree;
	if(out.steer > 100.0f)
		out.steer = 100.0f;
	if(out.steer < -100.0f)
		out.steer = -100.0f;
	return out;
}
