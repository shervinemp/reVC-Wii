#ifndef WII_SPEAKER_TEST_WATCHDOG_H
#define WII_SPEAKER_TEST_WATCHDOG_H

#include <gccore.h>

u64 gettime(void);
u64 microsecs_to_ticks(u64 us);
u64 millisecs_to_ticks(u64 ms);

#endif
