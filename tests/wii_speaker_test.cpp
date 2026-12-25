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
 *  11. REVC-59 additions: the libogc model constants, the warm-up deadline
 *      boundary, keeping the stream end across powerDown, aborting a call,
 *      call sizing/guards/encoding, retired call buffers, wake and phone
 *      modes, partner handoff, equal-priority refresh, pending max-age
 *      boundaries, state loss with a pending clip, and the 4 s linger.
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
static void *g_send_ptr = nullptr;
static u64 g_send_time = 0;
static std::vector<u8> g_send_copy;
static std::vector<std::vector<u8> > g_sends;

static int g_encode_calls = 0;
static std::vector<int> g_encode_flags;
static std::vector<s16> g_encode_first;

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
	g_send_ptr = buf;
	g_send_time = g_now;
	g_send_copy.assign((const u8*)buf, (const u8*)buf + len);
	g_sends.push_back(g_send_copy);
	return WPAD_ERR_NONE;
}

void WPAD_EncodeData(WPADEncStatus *info, u32 flag, const s16 *pcmSamples,
                      s32 numSamples, u8 *encData)
{
	g_encode_calls++;
	g_encode_flags.push_back((int)flag);
	g_encode_first.push_back(numSamples > 0 ? pcmSamples[0] : 0);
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
	g_send_ptr = nullptr;
	g_send_time = 0;
	g_send_copy.clear();
	g_sends.clear();
	g_encode_calls = 0;
	g_encode_flags.clear();
	g_encode_first.clear();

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

/* The libogc model and all the tuning constants the scheduler is built on. */
static void scenario_protocol_constants(void)
{
	reset_state();
	CHECK(kPacketBytes == 20, "20-byte packets: %u", kPacketBytes);
	CHECK(kPacketMicros == 6667, "6667 us per packet (150 Hz): %u", kPacketMicros);
	CHECK(kSampleRate == 6000, "6 kHz sample rate: %u", kSampleRate);
	CHECK(kGuardPackets == 2, "2 guard packets: %u", kGuardPackets);
	CHECK(kLingerMs == 4000, "4000 ms clip linger: %u", kLingerMs);
	CHECK(kWarmupTimeoutMs == 2000, "2000 ms warm-up timeout: %u", kWarmupTimeoutMs);
	CHECK(kWakeLingerMs == 8000, "8000 ms wake linger: %u", kWakeLingerMs);
	CHECK(kCallBytesPerMs == 3, "3000 bytes/s = 3 bytes/ms: %u", kCallBytesPerMs);
	CHECK(kCallSlackBytes == 400, "400 bytes slack: %u", kCallSlackBytes);
	CHECK(kCallMaxBytes == 360000, "120 s call max = 360000 bytes: %u", kCallMaxBytes);
	CHECK(kCallTvDuckPercent == 100, "both mode TV percent 100: %u", kCallTvDuckPercent);
	CHECK(kRetiredCallBuffers == 4, "4 retired call buffers: %d", kRetiredCallBuffers);
	CHECK(kClipMaxAgeMs[CLIP_SHOT] == 100 && kClipMaxAgeMs[CLIP_STATIC] == 400 &&
	      kClipMaxAgeMs[CLIP_RING] == 900,
	      "clip max ages 100/400/900: %u/%u/%u", kClipMaxAgeMs[CLIP_SHOT],
	      kClipMaxAgeMs[CLIP_STATIC], kClipMaxAgeMs[CLIP_RING]);

	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayShot();
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_time == 0,
	      "shot sent on the first service tick: sends=%d at=%llu",
	      g_send_calls, (unsigned long long)g_send_time);
	CHECK(s_clipEnd - g_send_time == 17ULL*6667ULL,
	      "shot stream end = (15+2)*6667 us = 113339: %llu",
	      (unsigned long long)(s_clipEnd - g_send_time));
	CHECK(g_encode_calls == 1,
	      "shot ADPCM built once: encode calls=%d", g_encode_calls);

	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayShot();
	service_for(20000);
	const int encodeAfterFirst = g_encode_calls;
	service_for(200000);
	WiiSpeakerPlayShot();
	service_for(20000);
	CHECK(g_send_calls == 2 && g_encode_calls == encodeAfterFirst,
	      "second shot reuses the cached ADPCM: sends=%d encodes=%d",
	      g_send_calls, g_encode_calls);

	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(1000, 48000) == true, "line accepted for timing check");
	service_for(20000);
	CHECK(feed_call(48000, 1), "fed 48000 frames");
	CHECK(g_send_calls == 1 &&
	      s_clipEnd - g_send_time == (170ULL + 2ULL)*6667ULL,
	      "call stream end = (170+2)*6667 us = 1146724: %llu",
	      (unsigned long long)(s_clipEnd - g_send_time));
}

/* The warm-up timeout is strict and is checked before the 750 ms retry. */
static void scenario_warmup_deadline(void)
{
	reset_state();
	WiiSpeakerPlayRing();
	CHECK(s_deadline == millisecs_to_ticks(2000),
	      "warm-up deadline is 2000 ms: %llu",
	      (unsigned long long)s_deadline);
	g_now = s_deadline;
	WiiSpeakerService();
	CHECK(s_state == STATE_WARMING,
	      "not timed out exactly at the deadline: %d", (int)s_state);
	CHECK(g_control_calls == 2 && g_control_last == 1,
	      "retry still runs at the deadline: calls=%d last=%d",
	      g_control_calls, g_control_last);
	g_now = s_deadline + 1;
	WiiSpeakerService();
	CHECK(s_state == STATE_OFF && g_control_last == 0,
	      "times out just past the deadline: state=%d last=%d",
	      (int)s_state, g_control_last);
	CHECK(g_control_calls == 3,
	      "enable, one retry, then disable: calls=%d", g_control_calls);
}

static void scenario_powerdown_and_abort(void)
{
	/* powerDown keeps s_clipEnd: a new clip waits for the old alarm to drain. */
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 1 && g_send_chan == 0 && g_send_len == kRingBytes,
	      "ring playing before probe loss: calls=%d chan=%d len=%u",
	      g_send_calls, g_send_chan, g_send_len);
	const u64 ringEnd = s_clipEnd;
	g_probe = WPAD_ERR_NO_CONTROLLER;
	service_for(20000);
	CHECK(s_state == STATE_OFF && g_send_calls == 1,
	      "probe loss powers down: state=%d sends=%d",
	      (int)s_state, g_send_calls);
	CHECK(s_clipEnd == ringEnd,
	      "powerDown keeps s_clipEnd: %llu == %llu",
	      (unsigned long long)s_clipEnd, (unsigned long long)ringEnd);
	g_probe = WPAD_ERR_NONE;
	g_speaker = 0;
	g_now = ringEnd - millisecs_to_ticks(500);
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 1,
	      "new clip waits for the old stream end: %d", g_send_calls);
	service_for(ringEnd - g_now + 20000);
	CHECK(g_send_calls == 2 && g_send_chan == 0 && g_send_len == kRingBytes,
	      "new clip plays once the old stream end passes: calls=%d len=%u",
	      g_send_calls, g_send_len);

	/* AbortCall ends the call and powers down; repeating it does nothing. */
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(100, 48000) == true, "call accepted");
	service_for(20000);
	CHECK(feed_call(800, 1), "fed call");
	CHECK(s_call.active && s_call.started && g_send_calls == 1,
	      "call streaming: active=%d started=%d sends=%d",
	      s_call.active ? 1 : 0, s_call.started ? 1 : 0, g_send_calls);
	const int controlBeforeAbort = g_control_calls;
	WiiSpeakerAbortCall();
	CHECK(!WiiSpeakerCallActive(), "abort clears active");
	CHECK(s_state == STATE_OFF && g_control_calls == controlBeforeAbort + 1 &&
	      g_control_last == 0,
	      "abort powers down: state=%d calls=%d last=%d",
	      (int)s_state, g_control_calls, g_control_last);
	CHECK(s_call.buffer != nullptr,
	      "aborted call buffer waits for its free time");
	const int controlAfterAbort = g_control_calls;
	WiiSpeakerAbortCall();
	CHECK(g_control_calls == controlAfterAbort && !WiiSpeakerCallActive(),
	      "abort when inactive is a no-op: calls=%d", g_control_calls);

	/* releaseCallBuffer frees only after s_callFreeTime (strictly greater). */
	g_now = s_callFreeTime;
	WiiSpeakerService();
	CHECK(s_call.buffer != nullptr,
	      "call buffer kept at exactly s_callFreeTime");
	g_now = s_callFreeTime + 1;
	WiiSpeakerService();
	CHECK(s_call.buffer == nullptr,
	      "call buffer freed just past s_callFreeTime");
}

static void scenario_call_guards(void)
{
	/* Buffer sizing: rounded up to 20-byte packets, capped at 120 s. */
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(101, 48000) == true, "101 ms line accepted");
	CHECK(s_call.capacity == 720,
	      "101 ms rounds up: 101*3+400=703 -> 720: %u", s_call.capacity);
	WiiSpeakerEndCall();

	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(200000, 48000) == true, "long line accepted");
	CHECK(s_call.capacity == kCallMaxBytes && s_call.capacity == 360000,
	      "capacity capped at 120 s = 360000: %u", s_call.capacity);
	WiiSpeakerEndCall();

	/* The exact 6000 Hz remote rate is accepted. */
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(100, 6000) == true, "6000 Hz line accepted");
	CHECK(feed_call(600, 1), "fed 600 frames at 6000 Hz");
	CHECK(s_call.written == 300,
	      "100 ms at 6000 Hz = 300 ADPCM bytes: %u", s_call.written);
	WiiSpeakerEndCall();

	/* Mode 0 refuses calls; modes 1 and 2 accept them. */
	reset_state();
	g_speaker = 0;
	WiiPhoneRemoteMode = 0;
	CHECK(WiiSpeakerBeginCall(100, 48000) == false,
	      "phone mode off refuses a call");
	CHECK(g_control_calls == 0 && !s_call.active,
	      "refused call does not wake: calls=%d", g_control_calls);
	WiiPhoneRemoteMode = 1;
	CHECK(WiiSpeakerBeginCall(100, 48000) == true,
	      "remote-only accepts a call");
	CHECK(WiiSpeakerCallTvPercent() == 0,
	      "remote-only TV percent 0: %u", WiiSpeakerCallTvPercent());
	WiiSpeakerEndCall();
	WiiPhoneRemoteMode = 2;
	CHECK(WiiSpeakerBeginCall(100, 48000) == true,
	      "both accepts a call");
	CHECK(WiiSpeakerCallTvPercent() == 100,
	      "both TV percent 100: %u", WiiSpeakerCallTvPercent());
	WiiSpeakerEndCall();

	/* Probe failure refuses request, wake and call without touching the speaker. */
	reset_state();
	g_probe = WPAD_ERR_NO_CONTROLLER;
	WiiSpeakerPlayShot();
	CHECK(g_control_calls == 0 && s_state == STATE_OFF &&
	      s_pending == CLIP_NONE,
	      "probe failure: request is ignored");
	WiiSpeakerWake();
	CHECK(g_control_calls == 0 && s_state == STATE_OFF &&
	      s_wakeUntil == 0,
	      "probe failure: wake is ignored");
	CHECK(WiiSpeakerBeginCall(100, 48000) == false,
	      "probe failure: call is refused");
	CHECK(g_control_calls == 0 && !s_call.active,
	      "probe failure: call leaves no state");

	/* A line drops a pending clip at BeginCall. */
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	WiiSpeakerPlayShot();
	CHECK(s_pending == CLIP_SHOT,
	      "shot pending behind the ring: %d", (int)s_pending);
	CHECK(WiiSpeakerBeginCall(100, 48000) == true,
	      "line accepted behind the ring");
	CHECK(s_pending == CLIP_NONE,
	      "BeginCall drops a pending clip: %d", (int)s_pending);
	WiiSpeakerEndCall();

	/* Feed guards: inactive, null pcm, zero channels. */
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(100, 48000) == true, "call accepted");
	service_for(20000);
	s16 pcm[128];
	for(int i = 0; i < 128; i++)
		pcm[i] = 1000;
	WiiSpeakerFeedCall(nullptr, 128, 1);
	CHECK(s_call.written == 0,
	      "null pcm is ignored: written=%u", s_call.written);
	WiiSpeakerFeedCall(pcm, 128, 0);
	CHECK(s_call.written == 0,
	      "zero channels is ignored: written=%u", s_call.written);
	WiiSpeakerEndCall();
	WiiSpeakerFeedCall(pcm, 128, 1);
	CHECK(s_call.written == 0 && !s_call.active,
	      "feed after EndCall is ignored: written=%u", s_call.written);

	/* A channel change ends an active call. */
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(100, 48000) == true, "call accepted");
	CHECK(s_call.active, "call active before channel change");
	g_channel = 1;
	WiiSpeakerService();
	CHECK(!s_call.active,
	      "syncChannel ends the call: active=%d", s_call.active ? 1 : 0);
	CHECK(s_channel == 1 && g_control_last == 0,
	      "old channel disabled and new channel selected: chan=%d last=%d",
	      (int)s_channel, g_control_last);
}

static void scenario_call_encoding(void)
{
	/* Encoder flags: WPAD_ENC_FIRST (0) on the first chunk, WPAD_ENC_CONT (1) after. */
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(100, 48000) == true, "call accepted");
	service_for(20000);
	g_encode_flags.clear();
	g_encode_first.clear();
	CHECK(feed_call(2048, 1), "fed 2048 frames");
	CHECK(g_encode_flags.size() == 2 && g_encode_flags[0] == 0 &&
	      g_encode_flags[1] == 1,
	      "first encode flag 0 then 1: n=%d", (int)g_encode_flags.size());

	/* Stereo is averaged to mono before resampling. */
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(100, 48000) == true, "stereo call accepted");
	service_for(20000);
	g_encode_flags.clear();
	g_encode_first.clear();
	s16 stereo[32];
	for(int i = 0; i < 16; i++){
		stereo[2*i] = 1000;
		stereo[2*i + 1] = 3000;
	}
	WiiSpeakerFeedCall(stereo, 16, 2);
	CHECK(g_encode_first.size() == 1 && g_encode_first[0] == 2000,
	      "stereo averages to 2000: n=%d first=%d",
	      (int)g_encode_first.size(),
	      g_encode_first.empty() ? 0 : (int)g_encode_first[0]);

	/* The write position stops at capacity - slack/2. */
	reset_state();
	g_speaker = 0;
	CHECK(WiiSpeakerBeginCall(1000, 48000) == true, "1 s call accepted");
	service_for(20000);
	CHECK(feed_call(96000, 1), "fed 2 s into a 1 s buffer");
	CHECK(s_call.written == 3200,
	      "write stops at capacity - slack/2 = 3200: %u", s_call.written);
	CHECK(s_call.written <= s_call.capacity - kCallSlackBytes/2,
	      "never writes past the reserved tail: written=%u capacity=%u",
	      s_call.written, s_call.capacity);
}

static void scenario_call_buffers(void)
{
	reset_state();
	g_speaker = 0;
	static void *ptrs[3];
	u64 firstFreeAt = 0;
	for(int i = 0; i < 3; i++){
		CHECK(WiiSpeakerBeginCall(0, 48000) == true,
		      "line %d accepted", i);
		service_for(20000);
		CHECK(feed_call(800, 1), "fed line %d", i);
		CHECK(g_send_calls == i + 1,
		      "line %d streams: calls=%d", i, g_send_calls);
		ptrs[i] = g_send_ptr;
		if(i == 0)
			firstFreeAt = s_callFreeTime;
		if(i == 1){
			bool found = false;
			for(int k = 0; k < kRetiredCallBuffers; k++){
				if(s_retiredCall[k].buffer == ptrs[0]){
					found = true;
					CHECK(s_retiredCall[k].freeAt == firstFreeAt,
					      "retired buffer keeps call free time: %llu == %llu",
					      (unsigned long long)s_retiredCall[k].freeAt,
					      (unsigned long long)firstFreeAt);
				}
			}
			CHECK(found, "started line buffer is retired, not freed");
		}
		WiiSpeakerEndCall();
		g_now = s_clipEnd;
	}
	bool hasFirst = false, hasSecond = false;
	for(int k = 0; k < kRetiredCallBuffers; k++){
		if(s_retiredCall[k].buffer == ptrs[0]) hasFirst = true;
		if(s_retiredCall[k].buffer == ptrs[1]) hasSecond = true;
	}
	CHECK(hasFirst && hasSecond,
	      "two earlier buffers retired at once: first=%d second=%d",
	      hasFirst ? 1 : 0, hasSecond ? 1 : 0);

	g_now = firstFreeAt;
	WiiSpeakerService();
	hasFirst = false;
	for(int k = 0; k < kRetiredCallBuffers; k++)
		if(s_retiredCall[k].buffer == ptrs[0]) hasFirst = true;
	CHECK(!hasFirst, "retired buffer is freed at exactly freeAt");
}

static void scenario_wake_and_modes(void)
{
	reset_state();
	g_partner = true;
	g_speaker = 0;
	WiiSpeakerWake();
	CHECK(g_control_calls == 1 && g_control_last == 1 &&
	      s_state == STATE_WARMING,
	      "wake powers a partner-held remote: calls=%d last=%d state=%d",
	      g_control_calls, g_control_last, (int)s_state);
	CHECK(s_wakeUntil == 8000000,
	      "wake linger is 8000 ms: %llu", (unsigned long long)s_wakeUntil);
	service_for(20000);
	CHECK(s_state == STATE_ON && g_control_calls == 1,
	      "partner-held remote stays on while phoning: state=%d calls=%d",
	      (int)s_state, g_control_calls);
	service_for(5000000);
	CHECK(s_state == STATE_ON && g_control_calls == 1 &&
	      g_send_calls == 0,
	      "wake keeps the speaker on past the clip linger: state=%d calls=%d",
	      (int)s_state, g_control_calls);
	service_for(3200000);
	CHECK(s_state == STATE_OFF && g_control_calls == 2 &&
	      g_control_last == 0,
	      "wake linger ends and powers down: state=%d calls=%d last=%d",
	      (int)s_state, g_control_calls, g_control_last);

	reset_state();
	g_speaker = 0;
	WiiPhoneRemoteMode = 0;
	WiiSpeakerWake();
	CHECK(g_control_calls == 0 && s_state == STATE_OFF &&
	      s_wakeUntil == 0,
	      "phone mode off: wake does nothing: calls=%d wakeUntil=%llu",
	      g_control_calls, (unsigned long long)s_wakeUntil);
}

static void scenario_partner_handoff(void)
{
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 1 && s_state == STATE_ON,
	      "ring playing on player 1's remote: sends=%d state=%d",
	      g_send_calls, (int)s_state);
	g_partner = true;
	service_for(20000);
	CHECK(s_state == STATE_OFF && g_control_last == 0 &&
	      g_send_calls == 1,
	      "handing the remote to a partner powers down: state=%d last=%d sends=%d",
	      (int)s_state, g_control_last, g_send_calls);
	CHECK(g_control_calls == 2,
	      "one enable then one disable: calls=%d", g_control_calls);
}

static void scenario_priority_refresh(void)
{
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 1,
	      "first ring playing: %d", g_send_calls);
	WiiSpeakerPlayRing();
	CHECK(s_pending == CLIP_RING,
	      "second ring pending: %d", (int)s_pending);
	service_for(500000);
	CHECK(s_pending == CLIP_RING,
	      "ring still pending before the first ends: %d", (int)s_pending);
	WiiSpeakerPlayRing();
	service_for(700000);
	CHECK(g_send_calls == 2 && g_send_len == kRingBytes,
	      "refreshed equal-priority ring plays: calls=%d len=%u",
	      g_send_calls, g_send_len);
}

static void scenario_pending_age_bounds(void)
{
	/* Shot: kept at exactly 100 ms, dropped 1 us later. */
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	WiiSpeakerPlayShot();
	const u64 shotAt = s_pendingTime;
	g_now = shotAt + millisecs_to_ticks(100);
	WiiSpeakerService();
	CHECK(s_pending == CLIP_SHOT,
	      "shot kept at exactly 100 ms: pending=%d", (int)s_pending);
	g_now = shotAt + millisecs_to_ticks(100) + 1;
	WiiSpeakerService();
	CHECK(s_pending == CLIP_NONE,
	      "shot dropped past 100 ms: pending=%d", (int)s_pending);

	/* Static: kept at exactly 400 ms, dropped 1 us later. */
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	WiiSpeakerPlayTuneStatic();
	const u64 staticAt = s_pendingTime;
	g_now = staticAt + millisecs_to_ticks(400);
	WiiSpeakerService();
	CHECK(s_pending == CLIP_STATIC,
	      "static kept at exactly 400 ms: pending=%d", (int)s_pending);
	g_now = staticAt + millisecs_to_ticks(400) + 1;
	WiiSpeakerService();
	CHECK(s_pending == CLIP_NONE,
	      "static dropped past 400 ms: pending=%d", (int)s_pending);

	/* Ring: kept at exactly 900 ms, dropped 1 us later. */
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	WiiSpeakerPlayRing();
	const u64 ringAt = s_pendingTime;
	g_now = ringAt + millisecs_to_ticks(900);
	WiiSpeakerService();
	CHECK(s_pending == CLIP_RING,
	      "ring kept at exactly 900 ms: pending=%d", (int)s_pending);
	g_now = ringAt + millisecs_to_ticks(900) + 1;
	WiiSpeakerService();
	CHECK(s_pending == CLIP_NONE,
	      "ring dropped past 900 ms: pending=%d", (int)s_pending);
}

static void scenario_state_loss_pending(void)
{
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayRing();
	service_for(20000);
	CHECK(g_send_calls == 1 && s_state == STATE_ON,
	      "ring playing and speaker on: sends=%d state=%d",
	      g_send_calls, (int)s_state);
	g_now = s_clipEnd - millisecs_to_ticks(50);
	WiiSpeakerPlayShot();
	CHECK(s_pending == CLIP_SHOT,
	      "shot pending behind the ring: %d", (int)s_pending);
	g_now = s_clipEnd;
	g_speaker = -2;
	WiiSpeakerService();
	CHECK(s_state == STATE_WARMING && g_control_last == 1,
	      "state loss re-enters warm-up: state=%d last=%d",
	      (int)s_state, g_control_last);
	CHECK(g_send_calls == 1,
	      "nothing is sent on the tick the state is found missing: %d",
	      g_send_calls);
	CHECK(s_pending == CLIP_SHOT,
	      "pending clip is kept through the state loss: %d", (int)s_pending);
	g_speaker = 0;
	service_for(20000);
	CHECK(g_send_calls == 2 && g_send_len == kShotBytes,
	      "pending shot plays after recovery: calls=%d len=%u",
	      g_send_calls, g_send_len);
}

static void scenario_linger_after_stream(void)
{
	/* Clip: stays on for the 4 s linger after the stream ends. */
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayShot();
	service_for(20000);
	CHECK(g_send_calls == 1, "shot playing: %d", g_send_calls);
	const u64 clipEnd = s_clipEnd;
	g_now = clipEnd + millisecs_to_ticks(3900);
	WiiSpeakerService();
	CHECK(s_state == STATE_ON && g_control_calls == 1,
	      "clip linger holds the speaker on at 3.9 s: state=%d calls=%d",
	      (int)s_state, g_control_calls);
	g_now = clipEnd + millisecs_to_ticks(4000) + 1;
	WiiSpeakerService();
	CHECK(s_state == STATE_OFF && g_control_calls == 2 &&
	      g_control_last == 0,
	      "clip linger powers down past 4 s: state=%d calls=%d last=%d",
	      (int)s_state, g_control_calls, g_control_last);

	/* Call: the same 4 s linger after the call stream ends (speaker already on,
	 * so no wake-linger pushes the deadline out). */
	reset_state();
	g_speaker = 0;
	WiiSpeakerPlayShot();
	service_for(20000);
	CHECK(g_send_calls == 1 && s_state == STATE_ON && s_wakeUntil == 0,
	      "primer shot leaves speaker on: sends=%d state=%d",
	      g_send_calls, (int)s_state);
	g_now = s_clipEnd;
	CHECK(WiiSpeakerBeginCall(100, 48000) == true, "call accepted");
	CHECK(feed_call(800, 1), "fed call");
	CHECK(g_send_calls == 2 && s_call.started,
	      "call streaming: sends=%d started=%d",
	      g_send_calls, s_call.started ? 1 : 0);
	WiiSpeakerEndCall();
	const u64 callEnd = s_clipEnd;
	g_now = callEnd + millisecs_to_ticks(3900);
	WiiSpeakerService();
	CHECK(s_state == STATE_ON && g_control_calls == 1,
	      "call linger holds the speaker on at 3.9 s: state=%d calls=%d",
	      (int)s_state, g_control_calls);
	g_now = callEnd + millisecs_to_ticks(4000) + 1;
	WiiSpeakerService();
	CHECK(s_state == STATE_OFF && g_control_calls == 2 &&
	      g_control_last == 0,
	      "call linger powers down past 4 s: state=%d calls=%d last=%d",
	      (int)s_state, g_control_calls, g_control_last);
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
		{ "protocol_constants", scenario_protocol_constants },
		{ "warmup_deadline", scenario_warmup_deadline },
		{ "powerdown_and_abort", scenario_powerdown_and_abort },
		{ "call_guards", scenario_call_guards },
		{ "call_encoding", scenario_call_encoding },
		{ "call_buffers", scenario_call_buffers },
		{ "wake_and_modes", scenario_wake_and_modes },
		{ "partner_handoff", scenario_partner_handoff },
		{ "priority_refresh", scenario_priority_refresh },
		{ "pending_age_bounds", scenario_pending_age_bounds },
		{ "state_loss_pending", scenario_state_loss_pending },
		{ "linger_after_stream", scenario_linger_after_stream },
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
