#ifndef WII_AUDIO_TEST_GCCORE_H
#define WII_AUDIO_TEST_GCCORE_H

/* Minimal libogc cache call for the WiiAudioStream host test. */
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void DCFlushRange(void *start, uint32_t length);

#ifdef __cplusplus
}
#endif

#endif
