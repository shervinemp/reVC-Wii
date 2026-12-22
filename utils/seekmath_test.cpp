// Host test for the seek math in src/wii-port/SeekMath.h.  No Wii, no game:
// plain C++ that pins the sign and wrap conventions the scripted steering
// depends on.  Build and run:
//
//   g++ -std=c++17 -I src/wii-port utils/seekmath_test.cpp -o seekmath_test
//   ./seekmath_test
//
// The convention under test: forward for heading h is (-sin h, cos h), and the
// desired heading to a target is atan2(-dx, dy).  A positive error means the
// heading has to increase; the steer is 1.2 percent per degree, capped at 100.

#include <cmath>
#include <cstdio>

#include "SeekMath.h"

struct Case
{
	const char *name;
	float carX, carY;
	float headingDeg;
	float targetX, targetY;
	float expectErrorDeg;	// NaN: only check |error|
	float expectSteer;
	bool sameAsPrevious;	// compare with the previous case's solution
};

static const Case kCases[] = {
	{ "target straight ahead", 0, 0, 0, 0, 10, 0, 0, false },
	{ "target directly behind", 0, 0, 0, 0, -10, NAN, 100, false },
	{ "target to the right (90 deg)", 0, 0, 0, 10, 0, -90, -100, false },
	{ "target to the left (90 deg)", 0, 0, 0, -10, 0, 90, 100, false },
	{ "wrap: heading 179, target -179", 0, 0, 179, 0.1745f, -9.9985f, 2, 2.4f, false },
	{ "wrap: heading -179, target 179", 0, 0, -179, -0.1745f, -9.9985f, -2, -2.4f, false },
	{ "near target", 0, 0, 0, 0, 10, 0, 0, false },
	{ "far target (same answer)", 0, 0, 0, 0, 100, 0, 0, true },
	{ "small error is proportional", 0, 0, -10, 0, 10, 10, 12, false },
	{ "fifty degrees", 0, 0, -50, 0, 10, 50, 60, false },
	{ "steer is capped", 0, 0, -100, 0, 10, 100, 100, false },
};

int main()
{
	int failures = 0;
	SeekSolution previous{};
	for(unsigned i = 0; i < sizeof(kCases)/sizeof(kCases[0]); i++){
		const Case &c = kCases[i];
		const SeekSolution got = SolveSeek(c.carX, c.carY, c.headingDeg*(3.14159265358979f/180.0f),
		                                   c.targetX, c.targetY);
		const float gotErrorDeg = got.error*(180.0f/3.14159265358979f);
		bool ok;
		if(c.sameAsPrevious)
			ok = gotErrorDeg == previous.error*(180.0f/3.14159265358979f) &&
			     got.steer == previous.steer;
		else if(std::isnan(c.expectErrorDeg))
			ok = std::fabs(std::fabs(gotErrorDeg) - 180.0f) < 0.5f &&
			     std::fabs(std::fabs(got.steer) - c.expectSteer) < 0.5f;
		else
			ok = std::fabs(gotErrorDeg - c.expectErrorDeg) < 0.5f &&
			     std::fabs(got.steer - c.expectSteer) < 0.5f;
		std::printf("%-32s expected err %7.1f steer %6.1f | actual err %7.1f steer %6.1f : %s\n",
		            c.name,
		            std::isnan(c.expectErrorDeg) ? 180.0f : c.expectErrorDeg, c.expectSteer,
		            gotErrorDeg, got.steer, ok ? "PASS" : "FAIL");
		if(!ok)
			failures++;
		previous = got;
	}
	std::printf("%d cases, %d failed\n", (int)(sizeof(kCases)/sizeof(kCases[0])), failures);
	return failures == 0 ? 0 : 1;
}
