#ifndef WII_SPEAKER_TEST_WPAD_H
#define WII_SPEAKER_TEST_WPAD_H

#include <gccore.h>

typedef struct _wpad_encstatus
{
	u8 data[32];
} WPADEncStatus;

/* Error codes and encoder flags copied from libogc's wiiuse/wpad.h. */
#define WPAD_ERR_NONE 0
#define WPAD_ERR_NO_CONTROLLER -1
#define WPAD_ERR_NOT_READY -2
#define WPAD_ERR_TRANSFER -3
#define WPAD_ERR_NONEREGISTERED -4
#define WPAD_ERR_UNKNOWN -5
#define WPAD_ERR_BAD_CHANNEL -6
#define WPAD_ERR_QUEUE_EMPTY -7
#define WPAD_ERR_BADVALUE -8
#define WPAD_ERR_BADCONF -9

#define WPAD_ENC_FIRST 0x00
#define WPAD_ENC_CONT 0x01

s32 WPAD_ControlSpeaker(s32 chan, s32 enable);
s32 WPAD_IsSpeakerEnabled(s32 chan);
s32 WPAD_SendStreamData(s32 chan, void *buf, u32 len);
s32 WPAD_Probe(s32 chan, u32 *type);
void WPAD_EncodeData(WPADEncStatus *info, u32 flag, const s16 *pcmSamples,
                      s32 numSamples, u8 *encData);

#endif
