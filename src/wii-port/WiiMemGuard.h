#ifndef WIIMEMGUARD_H
#define WIIMEMGUARD_H

#include <stdint.h>

// A destination below this is not a real object: it is a NULL pointer plus a
// field offset, the fault REVC-40 recorded at shutdown.  The predicate lives in
// a header of its own so it can be tested on the host, without the Wii
// toolchain (tests/wii_memguard_test.cpp).
//
// REVC-41 saw the next occurrence land at 0x2e8 (in _sbrk_r, not memset), so
// the first threshold of 64 was too tight: one page is still no real object on
// this platform (the exception vectors are the only thing down there) and it
// covers the whole low-address cluster the teardown showed (0x2c8-0x318).
constexpr uintptr_t kWiiMemGuardNearNull = 0x1000;

inline bool
WiiMemGuardNearNull(uintptr_t address)
{
	return address < kWiiMemGuardNearNull;
}

// Tells the debug probes the game is up.  Called once from the boot path after
// the trace log opens; does nothing in a build without the probes.
void WiiMemGuardMarkLive(void);

#endif // WIIMEMGUARD_H
