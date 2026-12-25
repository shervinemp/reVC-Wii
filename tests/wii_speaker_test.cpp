/* Host test for src/wii-port/WiiSpeaker.cpp with a mocked libogc WPAD.
 *
 * WiiSpeaker.cpp is included whole (the production clip queue, speaker
 * warm-up / linger state machine, phone-call resampler and ADPCM buffer
 * writer all run unmodified) and libogc is mocked.
 *
 * Build and run:
 *   g++ -std=c++17 -Wall -Wextra -I tests/speaker_stub -I src/wii-port \
 *       tests/wii_speaker_test.cpp -o tests/build/wii_speaker_test.exe
 *   tests/build/wii_speaker_test.exe
 *
 * Checks:
 *   1. Clip lifecycle: a request powers the speaker, waits for ready, sends
 *      the right clip length, holds the linger window and powers down.
 *   2. A request made while the speaker is still warming up starts its wait
 *      clock when the speaker is ready, so a lone ring is not discarded.
 *   3. Clip priority: a higher-priority pending clip replaces a lower one and
 *      a lower-priority clip never replaces a higher one.
 *   4. A speaker that never becomes ready times out and powers down.
 *   6. Phone calls: ADPCM buffer sizing and silence prefill, 48 kHz/32 kHz
 *      resampling, one stream at a time, calls waiting behind a clip,
 *      consecutive calls, TV volume percent.
 *   7. Remote ownership: clips are silent while the speaker remote belongs
 *      to a partner, calls are still allowed; the master option gates all.
 *   8. A channel change clears the old channel's stream end guard.
 *   9. Losing the speaker's enabled state while ON re-enters warm-up instead
 *      of streaming into a disabled speaker; a probe failure powers down.
 *  10. A pending clip that waits too long behind another is dropped.
 */
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <vector>

#include "gccore.h"
#include "wiiuse/wpad.h"
#include "WiiSpeaker.h"

/* ------------------------------------------------------------ mock WPAD --- */
static u64 g_now = 0;
static s32 g_channel = 0;
static bool g_partner = false;
static s32 g_probe = WPAD_ERR_NONE;
static s32 g_speaker = -2; /* WPAD_ERR_NOT_READY */

static int g_control_calls = 0;
static int g_control_last = -1;
static std::vector<int> g_control_chans;
static std::vector<int> g_control_values;

static int g_send_calls = 0;
static u32 g_send_len = 0;
static s32 g_send_chan = -1;
static std::vector<u8> g_send_copy;
static std::vector<std::vector<u8> > g_sends;

static int g_encode_calls = 0;

u64 gettime(void) { return g_now; }
u64 microsecs_to_ticks(u64 us) { return us; }
u64 millisecs_to_ticks(u64 ms) { return ms * 1000; }

s32 WiiPadSpeakerChannel(void) { return g_channel; }
bool WiiPadRemoteIsPartners(void) { return g_partner; }

void WiiTraceReport(const char *format, ...)
{
	(void)format;
}

s32 WPAD_ControlSpeaker(s32 chan, s32 enable)
{
	g_control_calls++;
	g_control_last = enable;
	g_control_chans.push_back(chan);
	g_control_values.push_back(enable);
	return WPAD_ERR_NONE;
}

s32 WPAD_IsSpeakerEnabled(s32 chan)
{
	(void)chan;
	return g_speaker;
}

s32 WPAD_Probe(s32 chan, u32 *type)
{
	(void)chan;
	if(type) *type = 0;
	return g_probe;
}

s32 WPAD_SendStreamData(s32 chan, void *buf, u32 len)
{
	g_send_calls++;
	g_send_len = len;
	g_send_chan = chan;
	g_send_copy.assign((const u8*)buf, (const u8*)buf + len);
	g_sends.push_back(g_send_copy);
	return WPAD_ERR_NONE;
}

void WPAD_EncodeData(WPADEncStatus *info, u32 flag, const s16 *pcmSamples,
                      s32 numSamples, u8 *encData)
{
	g_encode_calls++;
	if((flag & 1) == 0)
		std::memset(info->data, 0, sizeof(info->data));
	info->data[8] = 1;
	const int pairs = (numSamples + 1) / 2;
	for(int i = 0; i < pairs; i++)
		encData[i] = (u8)(0x30 + (pcmSamples[2*i] & 0x0F));
}

/* ------------------------------------------------------- production code --- */
#include "../src/wii-port/WiiSpeaker.cpp"

/* --------------------------------------------------------------- checks --- */
static int g_checks = 0;
static int g_fails = 0;

#define CHECK(cond, ...) do { \
	g_checks++; \
	if(!(cond)) { \
		printf("FAIL %s:%d: ", __FILE__, __LINE__); \
		printf(__VA_ARGS__); \
		printf("\n"); \
		g_fails++; \
	} \
} while(0)

static void reset_state(void)
{
	g_now = 0;
	g_channel = 0;
	g_partner = false;
	g_probe = WPAD_ERR_NONE;
	g_speaker = -2;
	g_control_calls = 0;
	g_control_last = -1;
	g_control_chans.clear();
	g_control_values.clear();
	g_send_calls = 0;
	g_send_len = 0;
	g_send_chan = -1;
	g_send_copy.clear();
	g_sends.clear();
	g_encode_calls = 0;

	s_channel = -1;
	s_state = STATE_OFF;
	s_pending = CLIP_NONE;
	s_pendingTime = 0;
	s_clipEnd = 0;
	s_deadline = 0;
	s_retryAt = 0;
	s_noise = 0x2545F491u;
	for(int i = 0; i < CLIP_COUNT; i++)
		s_built[i] = false;
	std::memset(&s_call, 0, sizeof(s_call));
	s_callFreeTime = 0;
	s_wakeUntil = 0;
	for(int i = 0; i < kRetiredCallBuffers; i++){
		s_retiredCall[i].buffer = nullptr;
		s_retiredCall[i].freeAt = 0;
	}
	WiiRemoteSpeakerEnabled = 1;
	WiiPhoneRemoteMode = 2;
}

static void service_for(u64 us, u64 step = 16667)
{
	const u64 end = g_now + us;
	while(g_now <= end){
		WiiSpeakerService();
		g_now += step;
	}
}

static void feed_ramp(u32 frames, u32 channels, s16 *pcm)
{
	for(u32 i = 0; i < frames*channels; i++)
		pcm[i] = (s16)((i * 37) & 0x7FFF);
}

static int feed_call(u32 frames, u32 channels)
{
	static s16 pcm[131072];
	if(frames*channels > (u32)(sizeof(pcm)/sizeof(pcm[0])))
		return 0;
	feed_ramp(frames, channels, pcm);
	u32 done = 0;
	while(done < frames){
		u32 n = frames - done;
		if(n > 1024) n = 1024;
		WiiSpeakerFeedCall(pcm + done*channels, n, channels);
		done += n;
	}
	return 1;
}

/* ------------------------------------------------------------ scenarios --- */
static void scenario_clip_lifecycle(void)
{
	reset_state();
	WiiSpeakerPlayShot();
	CHECK(g_control_calls == 1 && g_control_last == 1 && g_control_chans[0] == 0,
	      "request powers speaker: calls=%d last=%d chan=%d",
	      g_control_calls, g_control_last, g_control_chans[0]);
	CHECK(s_state == STATE_WARMING, "state warming after request: %d", (int)s_state);

	service_for(400000);
	CHECK(g_send_calls == 0, "no stream before speaker ready: %d", g_send_calls);
	CHECK(s_state == STATE_WARMING, "still warming at 400 ms: %d", (int)s_state);

	g_speaker = 0;
	service_for(20000);
	CHECK(g_send_calls == 1, "shot streamed once ready: %d", g_send_calls);
	CHECK(g_send_len == kShotBytes && g_send_len == 300,
	      "shot length 300: %u", g_send_len);
	CHECK(g_send_chan == 0, "stream goes to player 1's channel: %d", g_send_chan);
	CHECK(s_state == STATE_ON && s_clipEnd > g_now,
	      "state on with clip end in the future: state=%d", (int)s_state);
	CHECK(s_pending == CLIP_NONE, "pending cleared after send: %d", (int)s_pending);

	const u64 shotEnd = s_clipEnd;
	CHECK(shotEnd - g_now > 0 && shotEnd - g_now <= microsecs_to_ticks(
	          (kShotBytes/kPacketBytes + kGuardPackets)*kPacketMicros),
	      "clip end is at most the alarm estimate ahead: %llu",
	      (unsigned long long)(shotEnd - g_now));

	/* A static requested while the shot plays waits for the stream. */
	WiiSpeakerPlayTuneStatic();
	service_for(50000);
	CHECK(g_send_calls == 1, "static does not pre-empt a playing shot: %d", g_send_calls);
	service_for(100000);
	CHECK(g_send_calls == 2 && g_send_len == kStaticBytes,
	      "static streamed after the shot: calls=%d len=%u", g_send_calls, g_send_len);
	CHECK(g_send_len == 1200, "static length 1200: %u", g_send_len);

	/* A shot requested behind the static expires (100 ms max age). */
	WiiSpeakerPlayShot();
	service_for(500000);
	CHECK(g_send_calls == 2, "expired shot is dropped: %d", g_send_calls);
	CHECK(s_pending == CLIP_NONE, "pending cleared after expiry: %d", (int)s_pending);

	service_for(4200000);
	CHECK(g_control_calls == 2 && g_control_last == 0,
	      "speaker powered down after linger: calls=%d last=%d",
	      g_control_calls, g_control_last);
	CHECK(s_state == STATE_OFF, "state off after linger: %d", (int)s_state);
	service_for(100000);
	CHECK(g_control_calls == 2 && g_send_calls == 2,
	      "nothing happens while powered down: control=%d sends=%d",
	      g_control_calls, g_send_calls);
}

static void scenario_warmup_pending_plays(void)
{
	reset_state();
	WiiSpeakerPlayRing();
	service_for(1500000);
	CHECK(g_send_calls == 0, "ring waits for warm-up: %d", g_send_calls);
	CHECK(g_control_calls == 3, "control retried at 0/500/1250 ms: %d",
	      g_control_calls);
	CHECK(s_pending == CLIP_RING, "ring still pending after 1.5 s: %d",
	      (int)s_pending);
	g_speaker = 0;
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_len == kRingBytes,
	      "ring plays after a 1.5 s warm-up: calls=%d len=%u",
	      g_send_calls, g_send_len);
	CHECK(g_send_len == 3000, "ring length 3000: %u", g_send_len);
}

static void scenario_priority(void)
{
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayShot();
	WiiSpeakerPlayTuneStatic();
	WiiSpeakerPlayShot();
	CHECK(s_pending == CLIP_STATIC, "static replaces a pending shot: %d",
	      (int)s_pending);
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_len == kStaticBytes,
	      "the static is what plays: calls=%d len=%u", g_send_calls, g_send_len);

	reset_state();
	g_speaker = -2;
	WiiSpeakerPlayShot();
	WiiSpeakerPlayTuneStatic();
	WiiSpeakerPlayRing();
	WiiSpeakerPlayShot();
	CHECK(s_pending == CLIP_RING, "ring wins among pending clips: %d",
	      (int)s_pending);
	g_speaker = 0;
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_len == kRingBytes,
	      "ring plays: calls=%d len=%u", g_send_calls, g_send_len);

	reset_state();
	g_speaker = -2;
	WiiSpeakerPlayRing();
	WiiSpeakerPlayShot();
	CHECK(s_pending == CLIP_RING, "a shot does not replace a pending ring: %d",
	      (int)s_pending);
}

static void scenario_warmup_timeout(void)
{
	reset_state();
	WiiSpeakerPlayRing();
	service_for(2100000);
	CHECK(g_send_calls == 0, "nothing streamed while never ready: %d",
	      g_send_calls);
	/* Enable at 0 ms, retries at 500 and 1250 ms, then the timeout disables it
	 * at 2000 ms without one more enable. */
	CHECK(g_control_calls == 4 && g_control_last == 0,
	      "warm-up timed out and powered down: calls=%d last=%d",
	      g_control_calls, g_control_last);
	CHECK(s_state == STATE_OFF && s_pending == CLIP_NONE,
	      "state off and pending dropped: state=%d pending=%d",
	      (int)s_state, (int)s_pending);
	service_for(200000);
	CHECK(g_control_calls == 4, "no more control calls after timeout: %d",
	      g_control_calls);
}

static void scenario_call_basic(void)
{
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(1000, 48000) == true,
	      "a 48 kHz line is accepted");
	CHECK(s_state == STATE_WARMING && g_control_calls == 1,
	      "a line wakes a powered-down speaker: state=%d calls=%d",
	      (int)s_state, g_control_calls);
	CHECK(s_call.active && !s_call.started && s_call.written == 0,
	      "call active, not started, nothing written");
	CHECK(s_call.capacity == 3400,
	      "1000 ms line capacity = 1000*3 + 400 = 3400: %u", s_call.capacity);
	CHECK(WiiSpeakerCallActive(), "WiiSpeakerCallActive true");
	{
		bool allSilence = true;
		for(u32 i = 0; i < s_call.capacity; i++)
			if(s_call.buffer[i] != kAdpcmSilence) allSilence = false;
		CHECK(allSilence, "the call buffer is prefilled with ADPCM silence");
	}

	service_for(20000);
	CHECK(s_state == STATE_ON && g_send_calls == 0,
	      "ready but not started before audio: sends=%d", g_send_calls);

	CHECK(feed_call(48000, 1), "fed 48000 mono frames");
	CHECK(s_call.written == 3000,
	      "1 s at 48 kHz encodes to 3000 ADPCM bytes: %u", s_call.written);
	CHECK(s_call.started && g_send_calls == 1,
	      "the first audio starts the one stream: started=%d sends=%d",
	      s_call.started ? 1 : 0, g_send_calls);
	CHECK(g_send_len == 3400 && g_send_chan == 0,
	      "whole prefilled buffer sent: len=%u chan=%d", g_send_len, g_send_chan);
	CHECK(!g_sends.empty() && g_sends[0][0] != kAdpcmSilence &&
	      g_sends[0][2999] != 0 &&
	      g_sends[0][3399] == kAdpcmSilence,
	      "written bytes at the front, silence at the tail");

	WiiPhoneRemoteMode = 1;
	CHECK(WiiSpeakerCallTvPercent() == 0, "remote-only mutes the TV");
	WiiPhoneRemoteMode = 2;
	CHECK(WiiSpeakerCallTvPercent() == 100, "both keeps the TV at 100%%");
	WiiPhoneRemoteMode = 0;
	CHECK(WiiSpeakerCallTvPercent() == 100, "off keeps the TV at 100%%");
	WiiPhoneRemoteMode = 2;

	WiiSpeakerEndCall();
	CHECK(!WiiSpeakerCallActive(), "ending the call clears active");
	service_for(1500000);
	CHECK(g_send_calls == 1, "no extra stream after the line ended: %d",
	      g_send_calls);
}

static void scenario_call_resampling(void)
{
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(1000, 32000) == true, "32 kHz line accepted");
	CHECK(WiiSpeakerBeginCall(1000, 32000) == false,
	      "a second line while one is active is refused");
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(100, 5999) == false,
	      "below 6000 Hz is refused");
	CHECK(!s_call.active, "a refused line leaves no call active");

	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(1000, 32000) == true, "32 kHz line accepted");
	CHECK(feed_call(32000, 1), "fed 32000 mono frames");
	CHECK(s_call.written == 3000,
	      "1 s at 32 kHz resamples to 6000 6 kHz samples = 3000 bytes: %u",
	      s_call.written);
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_len == 3400,
	      "32 kHz line streams: calls=%d len=%u", g_send_calls, g_send_len);

	/* Stereo averages both channels. */
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(1000, 48000) == true, "stereo line accepted");
	CHECK(feed_call(48000, 2), "fed 48000 stereo frames");
	CHECK(s_call.written == 3000,
	      "stereo 1 s at 48 kHz encodes to 3000 bytes: %u", s_call.written);
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_len == 3400,
	      "stereo line streams: calls=%d len=%u", g_send_calls, g_send_len);
}

static void scenario_call_waits_for_ring(void)
{
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_len == kRingBytes,
	      "ring occupies the stream: calls=%d len=%u",
	      g_send_calls, g_send_len);
	const u64 ringEnd = s_clipEnd;

	g_now = ringEnd - 900000;
	CHECK(g_now > 0, "moved back inside the ring window");
	CHECK(WiiSpeakerBeginCall(200, 32000) == true, "line accepted behind ring");
	CHECK(feed_call(6400, 1), "fed 6400 frames");
	service_for(20000);
	CHECK(g_send_calls == 1 && !s_call.started,
	      "line waits for the ring: sends=%d started=%d",
	      g_send_calls, s_call.started ? 1 : 0);
	service_for(920000);
	CHECK(g_send_calls == 2 && g_send_len == 1000,
	      "line streams after the ring: calls=%d len=%u",
	      g_send_calls, g_send_len);
	CHECK(s_call.started && s_call.written == 600,
	      "line buffered while waiting: written=%u", s_call.written);
}

static void scenario_call_consecutive(void)
{
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(200, 32000) == true, "first line accepted");
	CHECK(feed_call(6400, 1), "fed first line");
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_len == 1000,
	      "first line streams: calls=%d len=%u", g_send_calls, g_send_len);
	const u64 firstEnd = s_clipEnd;

	WiiSpeakerEndCall();
	CHECK(WiiSpeakerBeginCall(200, 32000) == true,
	      "second line accepted right after the first");
	CHECK(feed_call(6400, 1), "fed second line");
	service_for(20000);
	CHECK(g_send_calls == 1,
	      "second line waits for the first stream: %d", g_send_calls);
	service_for((firstEnd - g_now) + 20000);
	CHECK(g_send_calls == 2 && g_send_len == 1000,
	      "second line streams once the first ends: calls=%d len=%u",
	      g_send_calls, g_send_len);
}

static void scenario_ownership(void)
{
	reset_state();
	WiiRemoteSpeakerEnabled = 0;
	g_speaker = 0;
	WiiSpeakerPlayRing();
	CHECK(g_control_calls == 0, "option off: no control call");
	WiiSpeakerWake();
	CHECK(g_control_calls == 0, "option off: wake does nothing");
	CHECK(WiiSpeakerBeginCall(200, 32000) == false,
	      "option off: no call routing");
	service_for(100000);
	CHECK(g_control_calls == 0 && g_send_calls == 0,
	      "option off: silent: control=%d sends=%d",
	      g_control_calls, g_send_calls);

	reset_state();
	g_partner = true;
	g_speaker = 0;
	WiiSpeakerPlayRing();
	CHECK(g_control_calls == 0, "partner holds remote: clips do not power it");
	service_for(100000);
	CHECK(g_send_calls == 0, "partner holds remote: no clip send: %d",
	      g_send_calls);
	CHECK(WiiSpeakerBeginCall(200, 32000) == true,
	      "partner holds remote: a call is still allowed");
	CHECK(feed_call(6400, 1), "fed call");
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_len == 1000,
	      "partner holds remote: call streams: calls=%d len=%u",
	      g_send_calls, g_send_len);
	WiiSpeakerEndCall();

	/* A remote that goes away powers the speaker down. */
	g_partner = false;
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 1, "ring sent before the remote goes away");
	g_probe = -1;
	service_for(20000);
	CHECK(s_state == STATE_OFF && g_control_last == 0,
	      "probe failure powers down: state=%d last=%d",
	      (int)s_state, g_control_last);
}

static void scenario_channel_switch(void)
{
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_chan == 0 && g_send_len == 3000,
	      "ring on channel 0: calls=%d chan=%d len=%u",
	      g_send_calls, g_send_chan, g_send_len);
	CHECK(g_control_calls == 1, "one control call so far: %d", g_control_calls);

	g_channel = 1;
	WiiSpeakerPlayShot();
	service_for(20000);
	CHECK(g_control_calls == 3,
	      "old channel disabled and new channel enabled: calls=%d",
	      g_control_calls);
	CHECK(g_control_chans[1] == 0 && g_control_values[1] == 0 &&
	      g_control_chans[2] == 1 && g_control_values[2] == 1,
	      "disable chan 0 then enable chan 1");
	CHECK(g_send_calls == 2 && g_send_chan == 1 && g_send_len == kShotBytes,
	      "new channel plays immediately, not behind the old ring: calls=%d chan=%d len=%u",
	      g_send_calls, g_send_chan, g_send_len);
	CHECK(s_channel == 1, "speaker channel is 1: %d", (int)s_channel);
}

static void scenario_state_loss_recovery(void)
{
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 1 && s_state == STATE_ON,
	      "ring sent and speaker on: sends=%d state=%d",
	      g_send_calls, (int)s_state);
	const int before = g_control_calls;

	g_speaker = -2;
	service_for(20000);
	CHECK(g_control_calls == before + 1 && g_control_last == 1,
	      "lost speaker state re-enables it: control=%d last=%d",
	      g_control_calls, g_control_last);
	CHECK(s_state == STATE_WARMING,
	      "lost speaker state re-enters warm-up: %d", (int)s_state);
	CHECK(g_send_calls == 1, "nothing sent while the state is missing: %d",
	      g_send_calls);

	service_for(600000);
	CHECK(g_send_calls == 1,
	      "still nothing sent while not ready: %d", g_send_calls);

	g_speaker = 0;
	service_for(20000);
	CHECK(s_state == STATE_ON, "speaker is back on: %d", (int)s_state);
	/* Let the old ring's alarm estimate pass before asking for a new clip. */
	service_for(500000);
	WiiSpeakerPlayShot();
	service_for(20000);
	CHECK(g_send_calls == 2 && g_send_len == kShotBytes,
	      "clips play again after recovery: calls=%d len=%u",
	      g_send_calls, g_send_len);
}

static void scenario_pending_age(void)
{
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 1, "ring playing: %d", g_send_calls);

	/* Shot requested 100 ms into a 1 s ring expires before the ring ends. */
	service_for(100000);
	WiiSpeakerPlayShot();
	CHECK(s_pending == CLIP_SHOT, "shot pending: %d", (int)s_pending);
	service_for(950000);
	CHECK(g_send_calls == 1 && s_pending == CLIP_NONE,
	      "expired shot does not play: sends=%d pending=%d",
	      g_send_calls, (int)s_pending);

	/* Static requested 100 ms into a new ring expires too (400 ms age). */
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 2, "second ring playing: %d", g_send_calls);
	service_for(100000);
	WiiSpeakerPlayTuneStatic();
	service_for(950000);
	CHECK(g_send_calls == 2, "expired static does not play: %d", g_send_calls);
}

struct Scenario
{
	const char *name;
	void (*run)(void);
};

int main(void)
{
	const Scenario scenarios[] = {
		{ "clip_lifecycle", scenario_clip_lifecycle },
		{ "warmup_pending_plays", scenario_warmup_pending_plays },
		{ "priority", scenario_priority },
		{ "warmup_timeout", scenario_warmup_timeout },
		{ "call_basic", scenario_call_basic },
		{ "call_resampling", scenario_call_resampling },
		{ "call_waits_for_ring", scenario_call_waits_for_ring },
		{ "call_consecutive", scenario_call_consecutive },
		{ "ownership", scenario_ownership },
		{ "channel_switch", scenario_channel_switch },
		{ "state_loss_recovery", scenario_state_loss_recovery },
		{ "pending_age", scenario_pending_age },
	};
	const int count = (int)(sizeof(scenarios)/sizeof(scenarios[0]));
	for(int i = 0; i < count; i++){
		const int beforeChecks = g_checks;
		const int beforeFails = g_fails;
		scenarios[i].run();
		printf("scenario %-22s checks=%d failures=%d\n", scenarios[i].name,
		       g_checks - beforeChecks, g_fails - beforeFails);
	}
	if(g_fails == 0){
		printf("wii_speaker: %d checks, 0 failures - all tests passed\n",
		       g_checks);
		return 0;
	}
	printf("wii_speaker: %d checks, %d FAILED\n", g_checks, g_fails);
	return 1;
}
