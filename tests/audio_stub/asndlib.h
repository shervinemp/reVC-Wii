#ifndef WII_AUDIO_TEST_ASNDLIB_H
#define WII_AUDIO_TEST_ASNDLIB_H

/* Minimal libogc ASND surface for the WiiAudioStream host test. */
#include <stdint.h>

#define MAX_SND_VOICES 16

#define SND_OK               0
#define SND_INVALID         -1
#define SND_ISNOTASONGVOICE -2
#define SND_BUSY             1

#define SND_UNUSED   0
#define SND_WORKING  1
#define SND_WAITING  2

#define VOICE_MONO_8BIT        0
#define VOICE_MONO_16BIT       1
#define VOICE_MONO_16BIT_BE    1
#define VOICE_STEREO_8BIT      2
#define VOICE_STEREO_16BIT     3
#define VOICE_STEREO_16BIT_BE  3
#define VOICE_MONO_8BIT_U      4
#define VOICE_MONO_16BIT_LE    5
#define VOICE_STEREO_8BIT_U    6
#define VOICE_STEREO_16BIT_LE  7

typedef void (*ASNDVoiceCallback)(int32_t voice);

#ifdef __cplusplus
extern "C" {
#endif

int32_t ASND_SetVoice(int32_t voice, int32_t format, int32_t pitch,
                      int32_t delay, void *snd, int32_t size_snd,
                      int32_t volume_l, int32_t volume_r,
                      ASNDVoiceCallback callback);
int32_t ASND_AddVoice(int32_t voice, void *snd, int32_t size_snd);
int32_t ASND_StopVoice(int32_t voice);
int32_t ASND_PauseVoice(int32_t voice, int32_t pause);
int32_t ASND_StatusVoice(int32_t voice);
int32_t ASND_ChangeVolumeVoice(int32_t voice, int32_t volume_l,
                               int32_t volume_r);
int32_t ASND_TestPointer(int32_t voice, void *pointer);
int32_t ASND_TestVoiceBufferReady(int32_t voice);
uint32_t ASND_GetTimerVoice(int32_t voice);

#ifdef __cplusplus
}
#endif

#endif
