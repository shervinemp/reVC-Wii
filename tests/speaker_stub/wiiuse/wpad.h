#ifndef WII_SPEAKER_TEST_WPAD_H
#define WII_SPEAKER_TEST_WPAD_H

#include <gccore.h>

typedef struct _wpad_encstatus
{
	u8 data[32];
} WPADEncStatus;

#define WPAD_ERR_NONE 0

s32 WPAD_ControlSpeaker(s32 chan, s32 enable);
s32 WPAD_IsSpeakerEnabled(s32 chan);
s32 WPAD_SendStreamData(s32 chan, void *buf, u32 len);
s32 WPAD_Probe(s32 chan, u32 *type);
void WPAD_EncodeData(WPADEncStatus *info, u32 flag, const s16 *pcmSamples,
                      s32 numSamples, u8 *encData);

#endif
