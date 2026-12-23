#include "common.h"
#include "WiiMemGuard.h"
#include "WiiTrace.h"

// REVC-41: name the caller of the near-NULL writes REVC-40 recorded.
//
// The two invalid writes in the archived logs were a memset destination of
// NULL (memset+0x118, the word-fill store) and a dtoa/quorem site, both the
// last event of the shutdown sequence.  Dolphin reports the faulting PC but
// not who called it, so the debug build wraps memset at the linker: every call
// goes through __wrap_memset, which reports a destination below 64 with the
// return address, the thread and a short stack scan, then does the real work.
// A release build does not compile this file at all (REVC_WII_MEMSET_GUARD is
// off by default and the source is only added when it is on).

#ifdef WII_MEMSET_GUARD

#include <ogc/lwp.h>
#include <stddef.h>

extern "C" void *__real_memset(void *dst, int value, size_t size);

// Linker-provided text bounds, for filtering the stack scan.
extern "C" char __app_start[];
extern "C" char __fini[];

static inline uintptr_t
CurrentStackPointer(void)
{
	uintptr_t sp;
	asm volatile("mr %0, 1" : "=r"(sp));
	return sp;
}

// Reports one near-NULL destination.  ra and sp come from the wrapper itself:
// inside this helper __builtin_return_address would name the wrapper, and the
// stack pointer would already be this frame's.
static void
ReportNearNull(const void *dst, size_t size, uintptr_t ra, uintptr_t sp)
{
	static int reports;
	static bool inReport;
	if(inReport || reports >= 8)
		return;
	inReport = true;
	reports++;

	const uintptr_t low = (uintptr_t)__app_start;
	const uintptr_t high = (uintptr_t)__fini;

	// Six return-looking words from the first 96 on the stack: without frame
	// pointers this is the only cheap chain, and the map file resolves them.
	uintptr_t chain[6];
	int found = 0;
	const uintptr_t *word = (const uintptr_t *)sp;
	for(int i = 0; i < 96 && found < 6; i++){
		const uintptr_t value = word[i];
		if(value >= low && value < high)
			chain[found++] = value;
	}

	WiiTraceReport("WII memguard: memset dst=%p size=%u ra=%p thread=%d chain",
	               dst, (unsigned)size, (void*)ra, (int)LWP_GetSelf());
	for(int i = 0; i < found; i++)
		WiiTraceReport(" %p", (void*)chain[i]);
	WiiTraceReport("\n");

	inReport = false;
}

extern "C" void *
__wrap_memset(void *dst, int value, size_t size)
{
	// One line per boot, so a run proves the wrapper is actually in the link
	// even when no near-NULL write happens.
	static bool armed;
	if(!armed){
		armed = true;
		WiiTraceReport("WII memguard: armed, first memset dst=%p size=%u ra=%p\n",
		               dst, (unsigned)size, __builtin_return_address(0));
	}
	if(WiiMemGuardNearNull((uintptr_t)dst))
		ReportNearNull(dst, size, (uintptr_t)__builtin_return_address(0),
		               CurrentStackPointer());
	return __real_memset(dst, value, size);
}

#endif // WII_MEMSET_GUARD
