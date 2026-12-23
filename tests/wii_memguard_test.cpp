// Host-side test for the near-NULL predicate the Wii memset guard uses
// (REVC-41).  No Wii toolchain needed:
//
//   g++ -std=c++17 -I src/wii-port tests/wii_memguard_test.cpp -o memguard_test
//   ./memguard_test
//
// The boundary is the point: one byte below the limit is a NULL-plus-field
// destination and must be caught, the limit itself is the first address the
// guard treats as real.  The recorded faults (0x4, 0x10, and REVC-41's 0x2e8
// and 0x318 cluster) have to be on the caught side for the guard to log them
// at all.

#include "WiiMemGuard.h"

int
main()
{
	int failures = 0;
	struct { uintptr_t address; bool nearNull; } cases[] = {
		{ 0x00000000u, true },	// NULL itself
		{ 0x00000004u, true },	// REVC-40's first invalid write
		{ 0x00000010u, true },	// REVC-40's second invalid write
		{ 0x000002C8u, true },	// REVC-41: mutex word in the teardown
		{ 0x000002E8u, true },	// REVC-41: _sbrk_r's invalid write
		{ 0x00000318u, true },	// REVC-41: locale read in the printf path
		{ 0x00000FFFu, true },	// last caught address
		{ 0x00001000u, false },	// first real address
		{ 0x80004000u, false },	// the Wii text base
		{ 0xFFFFFFFFu, false },
	};
	for(unsigned i = 0; i < sizeof(cases)/sizeof(cases[0]); i++){
		if(WiiMemGuardNearNull(cases[i].address) != cases[i].nearNull){
			failures++;
		}
	}
	return failures == 0 ? 0 : 1;
}
