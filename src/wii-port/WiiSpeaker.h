#ifndef WIISPEAKER_H
#define WIISPEAKER_H

#include <stdint.h>

// Short sounds carried through the Wiimote's own speaker as well as the TV, the
// way Wii games do it: the radio-tuning static (SOUND_RADIO_CHANGE), the player's
// gunshots and a ringing payphone.
//
// Free of libogc headers on purpose: the frontend, the music manager and the game
// code include this, and none of them can take gccore.h.

// The "Remote Speaker" row on the sound page, persisted to the INI.  0 mutes all of it.
extern int8_t WiiRemoteSpeakerEnabled;

// Each asks for one clip on the speaker's remote (player 1's, or the first
// partner remote when player 1 is on a GameCube pad).  Safe to call whenever;
// they are no-ops with the option off or no remote connected.  A request that
// waits too long behind another clip is dropped rather than played late; a
// request made while the speaker is powering up starts its wait clock when the
// speaker is ready, so it still plays.
void WiiSpeakerPlayTuneStatic(void);
void WiiSpeakerPlayShot(void);
void WiiSpeakerPlayRing(void);

// Phone calls: a line of mission speech played through the remote, as if it were held
// to the ear.  The game's streamed-audio code drives these.
//
// How the TV treats the line while it is on the remote: 0 off (the TV plays it as
// always), 1 remote only (the TV is muted), 2 both (the TV stays at full volume, so
// nothing is lost if the remote cannot be heard).  The "Phone Calls" row on the sound
// page; persisted to the INI.
extern int8_t WiiPhoneRemoteMode;

// Brings the speaker up ahead of a call (when the phone is picked up) so the
// speaker is ready when the first line arrives.  A line that starts sooner is
// still accepted and buffered while the speaker finishes powering up.
void WiiSpeakerWake(void);

// Starts routing a line of the given length and sample rate.  False means the TV plays
// it as usual: the option is off, there is no remote, the sample rate is too low, a
// previous line is still active, or the buffer could not be allocated.
bool WiiSpeakerBeginCall(uint32_t lengthMs, uint32_t sampleRate);

// Interleaved 16-bit samples in native byte order, as they are queued to the TV.
void WiiSpeakerFeedCall(const int16_t *pcm, uint32_t frames, uint32_t channels);

// The line finished or was stopped.
void WiiSpeakerEndCall(void);

// The TV stream was paused: the remote cannot follow, so the line goes back to the TV.
void WiiSpeakerAbortCall(void);

// True while the line is on the remote.  The stream checks it every frame, so a remote
// that is switched off or lost hands the line back to the TV.
bool WiiSpeakerCallActive(void);

// The share of normal volume the TV should play a routed line at.
uint32_t WiiSpeakerCallTvPercent(void);

// Advances the speaker's power/stream state.  Called once per frame from
// WiiPadScan, after WPAD_ScanPads.
void WiiSpeakerService(void);

#endif
