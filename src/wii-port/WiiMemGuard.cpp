#include "common.h"
#include "WiiMemGuard.h"
#include "WiiTrace.h"

// REVC-41/42: name the caller of the near-NULL accesses seen at shutdown.
//
// REVC-40 recorded the first invalid writes: a memset destination of NULL
// (memset+0x118, the word-fill store) and a dtoa/quorem site, both the last
// event of the shutdown sequence.  Dolphin reports the faulting PC but not who
// called it, so the debug build wraps the suspicious entries at the linker and
// reports a near-NULL pointer with the return address, the thread and a short
// stack scan, then does the real work.
//
// REVC-41 mapped the next recurrence with exact symbols and found the base of
// the whole cluster: __getreent() returned 0x2E8, so _REENT itself was the
// near-NULL pointer -- 0x318 is 0x2E8+offsetof(_locale), and _sbrk_r wrote
// errno through the same pointer.  REVC-42 wraps _sbrk_r and _malloc_r, the
// allocator entries that actually fault, and keeps the memset wrap.
//
// A first attempt wrapped _svfprintf_r/_vfprintf_r instead; that hung the boot
// (no console output at all, a locale read loop) before the log existed, so it
// was dropped.  The probes below only report once the game is up (MarkLive),
// which keeps a libc-startup oddity from turning into a hang.
//
// A release build does not compile this file at all (REVC_WII_MEMSET_GUARD is
// off by default and the source is only added when it is on).

#ifdef WII_MEMSET_GUARD

#include <ogc/lwp.h>
#include <ogc/system.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/reent.h>

extern "C" void *__real_memset(void *dst, int value, size_t size);
extern "C" void *__real__sbrk_r(struct _reent *ptr, ptrdiff_t incr);
extern "C" void *__real__malloc_r(struct _reent *ptr, size_t size);

// Linker-provided text bounds, for filtering the stack scan.
extern "C" char __app_start[];
extern "C" char __fini[];

// Set once the game is up: a probe during libc's own startup can hang, and the
// fault this hunts is at shutdown anyway.
static bool s_live;

void
WiiMemGuardMarkLive(void)
{
	if(s_live)
		return;
	s_live = true;
	WiiTraceReport("WII memguard: live (memset, _sbrk_r, _malloc_r wrapped)\n");
}

static inline uintptr_t
CurrentStackPointer(void)
{
	uintptr_t sp;
	asm volatile("mr %0, 1" : "=r"(sp));
	return sp;
}

// Reports one suspicious access.  ra and sp come from the wrapper itself:
// inside this helper __builtin_return_address would name the wrapper, and the
// stack pointer would already be this frame's.
static void
ReportProbe(const char *what, const void *dst, const void *nearNull,
            const char *fmt, uintptr_t ra, uintptr_t sp,
            uintptr_t extra1 = 0, uintptr_t extra2 = 0)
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

	WiiTraceReport("WII memguard: %s dst=%p near=%p ra=%p thread=%d x1=%p x2=%p chain",
	               what, dst, nearNull, (void*)ra, (int)LWP_GetSelf(),
	               (void*)extra1, (void*)extra2);
	for(int i = 0; i < found; i++)
		WiiTraceReport(" %p", (void*)chain[i]);
	if(fmt != nullptr && (uintptr_t)fmt >= kWiiMemGuardNearNull)
		WiiTraceReport(" fmt=%.40s", fmt);
	WiiTraceReport("\n");

	inReport = false;
}

extern "C" void *
__wrap_memset(void *dst, int value, size_t size)
{
	if(s_live && WiiMemGuardNearNull((uintptr_t)dst))
		ReportProbe("memset", dst, dst, nullptr,
		            (uintptr_t)__builtin_return_address(0), CurrentStackPointer());
	return __real_memset(dst, value, size);
}

// The reent is what the teardown zeroes: check it, and the locale it points at
// when that is set (a NULL locale is the normal fallback, a near-NULL one is
// the fault).
static bool
ReentIsNearNull(struct _reent *ptr)
{
	if(ptr == nullptr || WiiMemGuardNearNull((uintptr_t)ptr))
		return true;
	return ptr->_locale != nullptr &&
	       WiiMemGuardNearNull((uintptr_t)ptr->_locale);
}

extern "C" void *
__wrap__sbrk_r(struct _reent *ptr, ptrdiff_t incr)
{
	if(s_live && ReentIsNearNull(ptr))
		ReportProbe("_sbrk_r", (const void*)incr, ptr, nullptr,
		            (uintptr_t)__builtin_return_address(0), CurrentStackPointer(),
		            (uintptr_t)SYS_GetArena1Lo(), (uintptr_t)SYS_GetArena1Hi());
	return __real__sbrk_r(ptr, incr);
}

extern "C" void *
__wrap__malloc_r(struct _reent *ptr, size_t size)
{
	if(s_live && ReentIsNearNull(ptr))
		ReportProbe("_malloc_r", (const void*)size, ptr, nullptr,
		            (uintptr_t)__builtin_return_address(0), CurrentStackPointer(),
		            (uintptr_t)SYS_GetArena1Lo(), (uintptr_t)SYS_GetArena1Hi());
	return __real__malloc_r(ptr, size);
}

#endif // WII_MEMSET_GUARD
