#ifndef WII_AUDIO_TEST_WIISPEAKER_H
#define WII_AUDIO_TEST_WIISPEAKER_H

#include <stdint.h>

bool WiiSpeakerBeginCall(uint32_t lengthMs, uint32_t sampleRate);
void WiiSpeakerFeedCall(const int16_t *pcm, uint32_t frames, uint32_t channels);
void WiiSpeakerEndCall(void);
void WiiSpeakerAbortCall(void);
bool WiiSpeakerCallActive(void);
uint32_t WiiSpeakerCallTvPercent(void);

#endif
