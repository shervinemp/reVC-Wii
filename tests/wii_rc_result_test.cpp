// Host-side test for the toy race's match-cap result rule (REVC-45).
// No Wii toolchain needed:
//
//   g++ -std=c++17 -I src/core tests/wii_rc_result_test.cpp -o rc_result_test
//   ./rc_result_test
//
// Progress is lap * kRcGates + nextGate (kRcGates = 4); -1 means the player
// is not racing.  The rule: unique best above zero wins; shared best above
// zero is a draw that pays the pot but wins no trophy; nobody past the first
// gate is nobody racing and pays nothing.

#include "RcResult.h"

int
main()
{
	int failures = 0;
	RcTimeCapResult r;

	// Four racers still at gate 0: the REVC-45 log had this pay player 1
	// $1000 and a trophy.
	{
		const int p[4] = { 0, 0, 0, 0 };
		r = RcResultAtTimeCap(p, 4);
		if(r.winner != -1 || r.bestProgress != 0 || r.tie || r.pay)
			failures++;
	}
	// Nobody racing at all.
	{
		const int p[4] = { -1, -1, -1, -1 };
		r = RcResultAtTimeCap(p, 4);
		if(r.winner != -1 || r.bestProgress != 0 || r.tie || r.pay)
			failures++;
	}
	// One racer past a gate takes it, wherever their seat is.
	{
		const int p[4] = { 0, 1, 0, 0 };
		r = RcResultAtTimeCap(p, 4);
		if(r.winner != 1 || r.bestProgress != 1 || r.tie || !r.pay)
			failures++;
	}
	{
		const int p[4] = { 0, 1, 2, 1 };
		r = RcResultAtTimeCap(p, 4);
		if(r.winner != 2 || r.bestProgress != 2 || r.tie || !r.pay)
			failures++;
	}
	// A shared best above zero is a draw: the pot is paid, no trophy.
	{
		const int p[4] = { 2, 2, 0, 0 };
		r = RcResultAtTimeCap(p, 4);
		if(r.winner != -1 || r.bestProgress != 2 || !r.tie || !r.pay)
			failures++;
	}
	{
		const int p[4] = { 1, 3, 3, 0 };
		r = RcResultAtTimeCap(p, 4);
		if(r.winner != -1 || r.bestProgress != 3 || !r.tie || !r.pay)
			failures++;
	}
	// Three-way tie at a lap boundary (progress counts past gate 3 too).
	{
		const int p[4] = { 4, 4, 4, 1 };
		r = RcResultAtTimeCap(p, 4);
		if(r.winner != -1 || r.bestProgress != 4 || !r.tie || !r.pay)
			failures++;
	}
	// Non-racers (-1) never win, tie or block.
	{
		const int p[4] = { -1, 2, -1, 1 };
		r = RcResultAtTimeCap(p, 4);
		if(r.winner != 1 || r.bestProgress != 2 || r.tie || !r.pay)
			failures++;
	}
	// Two-player party.
	{
		const int p[2] = { 0, 0 };
		r = RcResultAtTimeCap(p, 2);
		if(r.winner != -1 || r.bestProgress != 0 || r.tie || r.pay)
			failures++;
	}
	{
		const int p[2] = { 1, 1 };
		r = RcResultAtTimeCap(p, 2);
		if(r.winner != -1 || r.bestProgress != 1 || !r.tie || !r.pay)
			failures++;
	}

	return failures == 0 ? 0 : 1;
}
