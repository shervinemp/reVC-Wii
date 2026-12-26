/* Host test for src/audio/WiiAudioStream.cpp with mocked ASND, decoder and Wiimote
 * speaker calls.
 *
 * WiiAudioStream.cpp is included whole (the streaming buffer ring, loop/restart,
 * pause/start, voice lifecycle, position and remote-call routing run unmodified)
 * and the libogc/decoder/speaker surface is mocked.
 *
 * Build and run:
 *   g++ -std=c++17 -Wall -Wextra -DAUDIO_WII -I tests/audio_stub -I src/audio \
 *       -I src/wii-port tests/wii_audio_test.cpp -o tests/build/wii_audio_test.exe
 *   tests/build/wii_audio_test.exe
 *
 * Checks:
 *   1. Open/Prepare/StartPrepared: two decoded buffers are queued to ASND in
 *      order and Close stops the voice and deletes the decoder.
 *   2. SetLoop(true) on a stream that already finished restarts playback from
 *      the beginning and keeps looping; SetLoop(false) lets it end.
 *   3. SetLoop(true) while the decoder is at EOF but the last buffers are still
 *      playing must not restart/stop the active voice; the refilled buffers are
 *      appended behind the tail.
 *   4. SetLoop(true) on a prepared but never started short stream must not start
 *      playback on its own.
 *   5. A truncated (< frame) tail does not stop looping and an odd stream shorter
 *      than one frame is rejected even with loop enabled.
 *   6. Pause(true) before StartPrepared is remembered: the line starts paused,
 *      is not routed to the remote, and plays only after Pause(false).
 *   7. A failed ASND start while routed ends the speaker call and clears the
 *      route so a retry/Close does not leak a speaker call.
 *   8. Remote-call routing feeds native/byte-swapped PCM, scales TV volume and
 *      hands back to full TV volume when the call ends.
 *   9. Underrun restart preserves playback position, position clamps to length
 *      and wraps when looping.
 */
#define AUDIO_WII
#define WII_AUDIO_DEBUG

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "asndlib.h"
#include "gccore.h"
#include "wii-port/WiiLog.h"
#include "wii-port/WiiTrace.h"
#include "wii-port/WiiSpeaker.h"
#include "WiiAudioDecoder.h"

#ifndef WII_AUDIO_STREAM_SOURCE
#define WII_AUDIO_STREAM_SOURCE "../src/audio/WiiAudioStream.cpp"
#endif

#include WII_AUDIO_STREAM_SOURCE

/* ------------------------------------------------------------- test state --- */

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

static int g_finishLogCount = 0;

void wiiLog(const char *format, ...)
{
	char buffer[512];
	va_list args;
	va_start(args, format);
	vsnprintf(buffer, sizeof(buffer), format, args);
	va_end(args);
	if(strstr(buffer, "playback finished") != nullptr)
		g_finishLogCount++;
}

void WiiTraceReport(const char *format, ...)
{
	(void)format;
}

/* ----------------------------------------------------------- fake decoder --- */

struct FakeConfig
{
	uint32_t lengthBytes;
	uint32_t chunkLimit;
	uint32_t sampleRate;
	uint32_t channels;
	WiiPcmByteOrder byteOrder;
	uint8_t seed;
	bool failOpen;
	bool failSeek;
	int failSeeksRemaining;
	int failSeekOnCall;
	bool returnNull;
};

static FakeConfig g_config;
static int g_liveDecoders = 0;
static int g_decoderOpenCalls = 0;
static int g_decoderSeekCalls = 0;
static int g_decoderDecodeCalls = 0;

static void
resetConfig(void)
{
	g_config.lengthBytes = 4 * 4096;
	g_config.chunkLimit = 4096;
	g_config.sampleRate = 1000;
	g_config.channels = 2;
	g_config.byteOrder = WII_PCM_BIG_ENDIAN;
	g_config.seed = 0x11;
	g_config.failOpen = false;
	g_config.failSeek = false;
	g_config.failSeeksRemaining = 0;
	g_config.failSeekOnCall = 0;
	g_config.returnNull = false;
}

class FakeDecoder : public WiiAudioDecoder
{
public:
	explicit FakeDecoder(const FakeConfig &config)
	 : m_config(config), m_position(0), m_seekCalls(0), m_open(false)
	{
		g_liveDecoders++;
	}
	~FakeDecoder() { g_liveDecoders--; }

	bool Open(const char *path)
	{
		(void)path;
		g_decoderOpenCalls++;
		if(m_config.failOpen)
			return false;
		m_position = 0;
		m_seekCalls = 0;
		m_open = true;
		return true;
	}
	void Close() { m_open = false; }
	uint32_t Decode(void *buffer, uint32_t capacity)
	{
		g_decoderDecodeCalls++;
		if(!m_open || buffer == 0 || capacity == 0)
			return 0;
		uint32_t limit = capacity;
		if(m_config.chunkLimit != 0 && m_config.chunkLimit < limit)
			limit = m_config.chunkLimit;
		uint32_t remaining = m_position < m_config.lengthBytes ?
		                     m_config.lengthBytes - m_position : 0;
		if(limit > remaining)
			limit = remaining;
		if(limit == 0)
			return 0;
		uint8_t *bytes = (uint8_t*)buffer;
		for(uint32_t i = 0; i < limit; i++)
			bytes[i] = (uint8_t)(((m_position + i) * 7u + m_config.seed) & 0xFF);
		m_position += limit;
		return limit;
	}
	bool Seek(uint32_t milliseconds)
	{
		g_decoderSeekCalls++;
		m_seekCalls++;
		if(!m_open)
			return false;
		if(m_config.failSeek)
			return false;
		if(m_config.failSeeksRemaining > 0){
			m_config.failSeeksRemaining--;
			return false;
		}
		if(m_config.failSeekOnCall > 0 &&
		   m_seekCalls == m_config.failSeekOnCall)
			return false;
		uint32_t frameSize = m_config.channels * sizeof(uint16_t);
		uint64_t frames = (uint64_t)milliseconds * m_config.sampleRate / 1000u;
		uint64_t offset = frames * frameSize;
		if(offset > m_config.lengthBytes)
			offset = m_config.lengthBytes;
		offset -= offset % frameSize;
		m_position = (uint32_t)offset;
		return true;
	}
	uint32_t Tell() const
	{
		if(!m_open || m_config.sampleRate == 0)
			return 0;
		uint32_t frameSize = m_config.channels * sizeof(uint16_t);
		uint32_t frames = m_position / frameSize;
		return (uint32_t)((uint64_t)frames * 1000u / m_config.sampleRate);
	}
	uint32_t GetLength() const
	{
		if(m_config.sampleRate == 0 || m_config.channels == 0)
			return 0;
		uint32_t frameSize = m_config.channels * sizeof(uint16_t);
		uint32_t frames = m_config.lengthBytes / frameSize;
		return (uint32_t)((uint64_t)frames * 1000u / m_config.sampleRate);
	}
	uint32_t GetSampleRate() const { return m_config.sampleRate; }
	uint32_t GetChannels() const { return m_config.channels; }
	WiiPcmByteOrder GetByteOrder() const { return m_config.byteOrder; }

private:
	FakeConfig m_config;
	uint32_t m_position;
	int m_seekCalls;
	bool m_open;
};

WiiAudioDecoder*
CreateWiiAudioDecoder(const char *path, bool trace)
{
	(void)trace;
	if(path == 0 || g_config.returnNull)
		return 0;
	return new FakeDecoder(g_config);
}

/* ------------------------------------------------------------- ASND mock --- */

struct MockVoice
{
	int status;
	const void *buffers[2];
	uint32_t sizes[2];
	uint32_t timer;
	bool paused;
	int format;
	int pitch;
	int volumeLeft;
	int volumeRight;
	int setCalls;
	int setCount;
	int addCalls;
	int addCount;
	int stopCalls;
	int pauseCalls;
	int lastPause;
	int volumeChanges;
};

static MockVoice g_voices[MAX_SND_VOICES];
static bool g_failSetVoice = false;
static int g_flushCalls = 0;

static void
resetVoice(int index, MockVoice &voice)
{
	(void)index;
	memset(&voice, 0, sizeof(voice));
	voice.status = SND_UNUSED;
	voice.lastPause = -1;
}

static void
resetMocks(void)
{
	for(int i = 0; i < MAX_SND_VOICES; i++)
		resetVoice(i, g_voices[i]);
	g_failSetVoice = false;
	g_flushCalls = 0;
	g_finishLogCount = 0;
}

static void
mockAdvanceMs(int32_t voice, uint32_t milliseconds)
{
	MockVoice &v = g_voices[voice];
	if(v.status != SND_UNUSED && !v.paused)
		v.timer += milliseconds;
}

static void
mockFinishCurrentBuffer(int32_t voice)
{
	MockVoice &v = g_voices[voice];
	if(v.status == SND_UNUSED || v.buffers[0] == 0)
		return;
	v.buffers[0] = v.buffers[1];
	v.sizes[0] = v.sizes[1];
	v.buffers[1] = 0;
	v.sizes[1] = 0;
	if(v.buffers[0] == 0)
		v.status = SND_UNUSED;
}

static void
mockFinishVoice(int32_t voice)
{
	MockVoice &v = g_voices[voice];
	v.buffers[0] = v.buffers[1] = 0;
	v.sizes[0] = v.sizes[1] = 0;
	v.status = SND_UNUSED;
	v.paused = false;
}

static uint8_t
patternByte(uint32_t index)
{
	return (uint8_t)((index * 7u + g_config.seed) & 0xFF);
}

static int16_t
patternSample(uint32_t byteIndex)
{
	uint16_t value = (uint16_t)patternByte(byteIndex) |
	                 (uint16_t)((uint16_t)patternByte(byteIndex + 1) << 8);
	return (int16_t)value;
}

static int16_t
byteSwapped(int16_t sample)
{
	uint16_t value = (uint16_t)sample;
	return (int16_t)((uint16_t)(value << 8) | (uint16_t)(value >> 8));
}

extern "C" {

int32_t ASND_SetVoice(int32_t voice, int32_t format, int32_t pitch,
                      int32_t delay, void *snd, int32_t size_snd,
                      int32_t volume_l, int32_t volume_r,
                      ASNDVoiceCallback callback)
{
	(void)delay;
	(void)callback;
	MockVoice &v = g_voices[voice];
	v.setCalls++;
	if(g_failSetVoice)
		return SND_INVALID;
	v.status = SND_WORKING;
	v.buffers[0] = snd;
	v.sizes[0] = (uint32_t)size_snd;
	v.buffers[1] = 0;
	v.sizes[1] = 0;
	v.timer = 0;
	v.paused = false;
	v.format = format;
	v.pitch = pitch;
	v.volumeLeft = volume_l;
	v.volumeRight = volume_r;
	v.setCount++;
	return SND_OK;
}

int32_t ASND_AddVoice(int32_t voice, void *snd, int32_t size_snd)
{
	MockVoice &v = g_voices[voice];
	v.addCalls++;
	if(v.status == SND_UNUSED)
		return SND_INVALID;
	if(v.buffers[1] != 0)
		return SND_BUSY;
	v.buffers[1] = snd;
	v.sizes[1] = (uint32_t)size_snd;
	v.addCount++;
	return SND_OK;
}

int32_t ASND_StopVoice(int32_t voice)
{
	MockVoice &v = g_voices[voice];
	v.stopCalls++;
	v.buffers[0] = v.buffers[1] = 0;
	v.sizes[0] = v.sizes[1] = 0;
	v.status = SND_UNUSED;
	v.paused = false;
	return SND_OK;
}

int32_t ASND_PauseVoice(int32_t voice, int32_t pause)
{
	MockVoice &v = g_voices[voice];
	v.pauseCalls++;
	v.lastPause = pause ? 1 : 0;
	v.paused = pause != 0;
	return SND_OK;
}

int32_t ASND_StatusVoice(int32_t voice)
{
	return g_voices[voice].status;
}

int32_t ASND_ChangeVolumeVoice(int32_t voice, int32_t volume_l,
                               int32_t volume_r)
{
	MockVoice &v = g_voices[voice];
	v.volumeChanges++;
	v.volumeLeft = volume_l;
	v.volumeRight = volume_r;
	return SND_OK;
}

int32_t ASND_TestPointer(int32_t voice, void *pointer)
{
	MockVoice &v = g_voices[voice];
	if(v.status == SND_UNUSED)
		return 0;
	return pointer != 0 &&
	       (pointer == v.buffers[0] || pointer == v.buffers[1]) ? 1 : 0;
}

int32_t ASND_TestVoiceBufferReady(int32_t voice)
{
	MockVoice &v = g_voices[voice];
	if(v.status == SND_UNUSED)
		return 0;
	return v.buffers[1] == 0 ? 1 : 0;
}

uint32_t ASND_GetTimerVoice(int32_t voice)
{
	return g_voices[voice].timer;
}

void DCFlushRange(void *start, uint32_t length)
{
	(void)start;
	(void)length;
	g_flushCalls++;
}

} // extern "C"

/* ---------------------------------------------------------- speaker mock --- */

static bool g_speakerReachable = true;
static bool g_speakerActive = false;
static int g_beginCalls = 0;
static int g_endCalls = 0;
static int g_abortCalls = 0;
static int g_feedCalls = 0;
static uint32_t g_beginLength = 0;
static uint32_t g_beginRate = 0;
static uint32_t g_callTvPercent = 100;
static uint32_t g_lastFeedFrames = 0;
static uint32_t g_lastFeedChannels = 0;
static uint32_t g_maxFeedFrames = 0;
static std::vector<int16_t> g_feedAll;

static void
resetSpeaker(void)
{
	g_speakerReachable = true;
	g_speakerActive = false;
	g_beginCalls = 0;
	g_endCalls = 0;
	g_abortCalls = 0;
	g_feedCalls = 0;
	g_beginLength = 0;
	g_beginRate = 0;
	g_callTvPercent = 100;
	g_lastFeedFrames = 0;
	g_lastFeedChannels = 0;
	g_maxFeedFrames = 0;
	g_feedAll.clear();
}

bool WiiSpeakerBeginCall(uint32_t lengthMs, uint32_t sampleRate)
{
	g_beginCalls++;
	g_beginLength = lengthMs;
	g_beginRate = sampleRate;
	if(!g_speakerReachable)
		return false;
	g_speakerActive = true;
	return true;
}

void WiiSpeakerFeedCall(const int16_t *pcm, uint32_t frames, uint32_t channels)
{
	g_feedCalls++;
	g_lastFeedFrames = frames;
	g_lastFeedChannels = channels;
	if(frames > g_maxFeedFrames)
		g_maxFeedFrames = frames;
	for(uint32_t i = 0; i < frames * channels; i++)
		g_feedAll.push_back(pcm[i]);
}

void WiiSpeakerEndCall(void)
{
	g_endCalls++;
	g_speakerActive = false;
}

void WiiSpeakerAbortCall(void)
{
	g_abortCalls++;
	g_speakerActive = false;
}

bool WiiSpeakerCallActive(void)
{
	return g_speakerActive;
}

uint32_t WiiSpeakerCallTvPercent(void)
{
	return g_callTvPercent;
}

/* -------------------------------------------------------------- helpers --- */

struct StreamFixture
{
	WiiAudioStream stream;
	bool initialised;
	int initialLiveDecoders;

	StreamFixture()
	 : initialised(false), initialLiveDecoders(g_liveDecoders)
	{
		resetMocks();
		resetSpeaker();
		resetConfig();
		initialised = stream.Initialise(0);
	}
	~StreamFixture()
	{
		stream.Shutdown();
		int f = g_fails;
		CHECK(g_liveDecoders == initialLiveDecoders,
		      "decoder leaked live=%d baseline=%d", g_liveDecoders,
		      initialLiveDecoders);
		g_fails = f;
	}
};

static bool
openStream(WiiAudioStream &stream, const char *path = "fake.wav")
{
	return stream.Open(path);
}

/* -------------------------------------------------------------- scenario --- */

static void
scenario_open_prepare_start(void)
{
	StreamFixture f;
	CHECK(f.initialised, "Initialise failed");
	CHECK(f.stream.GetLength() == 0, "closed stream length not 0");
	CHECK(openStream(f.stream), "Open failed");
	CHECK(f.stream.IsOpen(), "stream not open after Open");
	CHECK(!f.stream.IsPlaying(), "Open must not play");
	CHECK(f.stream.GetLength() == 4096, "length expected 4096 got %u",
	      f.stream.GetLength());
	CHECK(f.stream.Prepare(0), "Prepare failed");
	CHECK(!f.stream.IsPlaying(), "Prepare must not play");
	CHECK(g_voices[0].setCalls == 0, "Prepare started voice calls=%d",
	      g_voices[0].setCalls);
	CHECK(f.stream.StartPrepared(), "StartPrepared failed");
	CHECK(f.stream.IsPlaying(), "not playing after StartPrepared");
	CHECK(g_voices[0].setCount == 1, "SetVoice count=%d", g_voices[0].setCount);
	CHECK(g_voices[0].addCount == 1, "AddVoice count=%d", g_voices[0].addCount);
	CHECK(g_voices[0].buffers[0] != 0 && g_voices[0].sizes[0] == 4096,
	      "first voice buffer size=%u", g_voices[0].sizes[0]);
	CHECK(g_voices[0].buffers[1] != 0 && g_voices[0].sizes[1] == 4096,
	      "second voice buffer size=%u", g_voices[0].sizes[1]);
	const uint8_t *first = (const uint8_t*)g_voices[0].buffers[0];
	const uint8_t *second = (const uint8_t*)g_voices[0].buffers[1];
	CHECK(first != 0 && first[0] == patternByte(0) && first[1] == patternByte(1) &&
	      first[4095] == patternByte(4095), "first buffer content wrong");
	CHECK(second != 0 && second[0] == patternByte(4096) && second[1] == patternByte(4097) &&
	      second[4095] == patternByte(8191), "second buffer content wrong");
	CHECK(g_voices[0].format == VOICE_STEREO_16BIT_BE, "format=%d",
	      g_voices[0].format);
	CHECK(g_voices[0].pitch == 1000, "pitch=%d", g_voices[0].pitch);
	f.stream.Close();
	CHECK(!f.stream.IsOpen(), "still open after Close");
	CHECK(!f.stream.IsPlaying(), "still playing after Close");
	CHECK(g_voices[0].stopCalls >= 1, "voice not stopped on Close");
	CHECK(g_liveDecoders == 0, "decoder alive after Close=%d", g_liveDecoders);
}

static void
scenario_finished_loop_restart(void)
{
	StreamFixture f;
	g_config.lengthBytes = 4096;
	g_config.chunkLimit = 4096;
	CHECK(openStream(f.stream), "Open failed");
	CHECK(f.stream.Prepare(0), "Prepare failed");
	CHECK(f.stream.StartPrepared(), "StartPrepared failed");
	CHECK(g_voices[0].setCount == 1, "initial SetVoice=%d", g_voices[0].setCount);
	CHECK(g_voices[0].addCount == 0, "unexpected second buffer=%d",
	      g_voices[0].addCount);
	mockAdvanceMs(0, 120);
	mockFinishCurrentBuffer(0);
	f.stream.Service();
	CHECK(!f.stream.IsPlaying(), "short stream should finish");
	CHECK(g_finishLogCount == 1, "finish log count=%d", g_finishLogCount);
	CHECK(f.stream.GetPosition() == 120, "finished position=%u",
	      f.stream.GetPosition());

	// Disabling loop on an already finished stream must not start it.
	f.stream.SetLoop(false);
	f.stream.Service();
	CHECK(!f.stream.IsPlaying(), "SetLoop(false) started a finished stream");
	CHECK(g_voices[0].setCalls == 1, "SetVoice after SetLoop(false)=%d",
	      g_voices[0].setCalls);

	// Enabling loop on the finished stream resumes it from the beginning.
	f.stream.SetLoop(true);
	CHECK(f.stream.IsPlaying(), "SetLoop(true) did not resume finished stream");
	CHECK(g_voices[0].setCalls == 1, "SetLoop restarted voice by itself=%d",
	      g_voices[0].setCalls);
	CHECK(f.stream.GetPosition() == 0, "pre-Service restarted position=%u",
	      f.stream.GetPosition());
	f.stream.Service();
	CHECK(f.stream.IsPlaying(), "stream ended after loop restart");
	CHECK(g_voices[0].setCount == 2, "loop restart SetVoice=%d",
	      g_voices[0].setCount);
	CHECK(g_voices[0].sizes[0] == 4096, "loop restart size=%u",
	      g_voices[0].sizes[0]);
	const uint8_t *restarted = (const uint8_t*)g_voices[0].buffers[0];
	CHECK(restarted != 0 && restarted[0] == patternByte(0) && restarted[1] == patternByte(1) &&
	      restarted[4095] == patternByte(4095),
	      "loop restart did not decode from start");
	CHECK(f.stream.GetPosition() == 0, "restarted position=%u",
	      f.stream.GetPosition());

	// Complete the second pass; it logs the finish once more after polling.
	f.stream.SetLoop(false);
	mockAdvanceMs(0, 50);
	mockFinishCurrentBuffer(0);
	f.stream.Service();
	CHECK(!f.stream.IsPlaying(), "loop disable did not end stream");
	CHECK(g_finishLogCount == 2, "second finish log count=%d",
	      g_finishLogCount);
	CHECK(f.stream.GetPosition() == 50, "final position=%u",
	      f.stream.GetPosition());
}

static void
scenario_loop_tail_not_restarted(void)
{
	StreamFixture f;
	g_config.lengthBytes = 2 * 4096;
	g_config.chunkLimit = 4096;
	CHECK(openStream(f.stream), "Open failed");
	CHECK(f.stream.Prepare(300), "Prepare(300) failed");
	CHECK(f.stream.StartPrepared(), "StartPrepared failed");
	CHECK(g_voices[0].setCount == 1 && g_voices[0].addCount == 1,
	      "prepared voice set=%d add=%d", g_voices[0].setCount,
	      g_voices[0].addCount);
	mockAdvanceMs(0, 100);
	// One Service consumes the decoder's EOF while both buffers are still played.
	f.stream.Service();
	CHECK(f.stream.IsPlaying(), "tail playback considered finished early");
	// Enabling loop now must keep the active voice and its tail untouched.
	CHECK(f.stream.GetPosition() == 400, "seeked tail position=%u",
	      f.stream.GetPosition());
	f.stream.SetLoop(true);
	CHECK(f.stream.IsPlaying(), "SetLoop mid-tail stopped stream");
	CHECK(f.stream.GetPosition() == 400, "SetLoop mid-tail reset position=%u",
	      f.stream.GetPosition());
	CHECK(g_voices[0].setCalls == 1,
	      "SetLoop mid-tail touched active voice setCalls=%d",
	      g_voices[0].setCalls);
	CHECK(g_voices[0].addCount == 1,
	      "SetLoop mid-tail added buffer immediately addCount=%d",
	      g_voices[0].addCount);

	// Finish the first buffer; the freed slot receives the looped start buffer.
	mockAdvanceMs(0, 25);
	mockFinishCurrentBuffer(0);
	f.stream.Service();
	CHECK(g_voices[0].setCalls == 1,
	      "tail voice was restarted setCalls=%d", g_voices[0].setCalls);
	CHECK(g_voices[0].addCount == 2,
	      "looped buffer was not appended addCount=%d", g_voices[0].addCount);
	CHECK(g_voices[0].buffers[1] != 0 && g_voices[0].sizes[1] == 4096,
	      "appended loop buffer missing size=%u", g_voices[0].sizes[1]);
	const uint8_t *appended = (const uint8_t*)g_voices[0].buffers[1];
	CHECK(appended != 0 && appended[0] == patternByte(0) && appended[1] == patternByte(1) &&
	      appended[4095] == patternByte(4095),
	      "appended buffer did not restart at byte 0");
	CHECK(f.stream.GetPosition() == 425,
	      "appending loop buffer reset position=%u", f.stream.GetPosition());
	CHECK(f.stream.IsPlaying(), "stream stopped while tail played");
}

static void
scenario_preloaded_short_loop_not_autostart(void)
{
	StreamFixture f;
	g_config.lengthBytes = 2048;
	CHECK(openStream(f.stream), "Open failed");
	CHECK(f.stream.Prepare(0), "Prepare failed for short stream");
	CHECK(!f.stream.IsPlaying(), "prepared short stream playing");
	const int setCallsBefore = g_voices[0].setCalls;
	f.stream.SetLoop(true);
	f.stream.Service();
	CHECK(!f.stream.IsPlaying(), "SetLoop started a prepared-only stream");
	CHECK(g_voices[0].setCalls == setCallsBefore,
	      "prepared-only stream started voice calls=%d",
	      g_voices[0].setCalls);
	CHECK(f.stream.StartPrepared(), "StartPrepared failed");
	CHECK(g_voices[0].setCount == 1, "short stream SetVoice=%d",
	      g_voices[0].setCount);
	mockFinishCurrentBuffer(0);
	f.stream.Service();
	CHECK(f.stream.IsPlaying(), "preloaded loop ended");
	CHECK(g_voices[0].setCount == 2, "preloaded loop restart=%d",
	      g_voices[0].setCount);
	const uint8_t *again = (const uint8_t*)g_voices[0].buffers[0];
	CHECK(again != 0 && again[0] == patternByte(0) && again[2047] == patternByte(2047),
	      "preloaded loop did not restart at byte 0");
}

static void
scenario_loop_position_reset_and_retry(void)
{
	// A seeked stream that finished restarts a loop from byte 0, so its reported
	// position restarts too.
	{
		StreamFixture f;
		g_config.lengthBytes = 2 * 4096;
		g_config.chunkLimit = 4096;
		CHECK(openStream(f.stream), "Open failed");
		CHECK(f.stream.Prepare(500), "Prepare(500) failed");
		CHECK(f.stream.StartPrepared(), "StartPrepared failed");
		mockAdvanceMs(0, 100);
		f.stream.Service();
		CHECK(f.stream.IsPlaying(), "seeked tail ended early");
		mockFinishVoice(0);
		f.stream.Service();
		CHECK(!f.stream.IsPlaying(), "seeked stream did not finish");
		CHECK(f.stream.GetPosition() == 600, "seeked finished position=%u",
		      f.stream.GetPosition());
		f.stream.SetLoop(true);
		CHECK(f.stream.IsPlaying(), "seeked stream did not resume loop");
		CHECK(f.stream.GetPosition() == 0,
		      "seeked loop restart kept old start position=%u",
		      f.stream.GetPosition());
		f.stream.Service();
		CHECK(g_voices[0].setCount == 2, "seeked loop SetVoice=%d",
		      g_voices[0].setCount);
		const uint8_t *restarted = (const uint8_t*)g_voices[0].buffers[0];
		CHECK(restarted != 0 && restarted[0] == patternByte(0) &&
		      restarted[4095] == patternByte(4095),
		      "seeked loop restart did not decode from byte 0");
		CHECK(f.stream.GetPosition() == 0, "seeked loop restarted position=%u",
		      f.stream.GetPosition());
	}
	// Enabling loop again on a stream already marked loop whose wrap seek failed
	// must not retry/start it on its own.
	{
		StreamFixture f;
		g_config.lengthBytes = 4096;
		g_config.chunkLimit = 4096;
		g_config.failSeekOnCall = 2;
		CHECK(openStream(f.stream), "Open failed");
		f.stream.SetLoop(true);
		CHECK(f.stream.Prepare(0), "Prepare failed");
		CHECK(f.stream.StartPrepared(), "StartPrepared failed");
		mockAdvanceMs(0, 50);
		mockFinishCurrentBuffer(0);
		f.stream.Service();
		CHECK(!f.stream.IsPlaying(), "failed loop wrap did not end stream");
		const int setCallsBefore = g_voices[0].setCalls;
		f.stream.SetLoop(true);
		CHECK(!f.stream.IsPlaying(), "re-enabling loop retried failed wrap");
		f.stream.Service();
		CHECK(!f.stream.IsPlaying(), "failed wrap loop played after retry");
		CHECK(g_voices[0].setCalls == setCallsBefore,
		      "re-enabling loop restarted voice calls=%d",
		      g_voices[0].setCalls);
	}
}

static void
scenario_truncated_and_zero_length(void)
{
	// A tail shorter than one frame must not end a looping stream.
	{
		StreamFixture f;
		g_config.lengthBytes = 2 * 4096 + 1;
		g_config.chunkLimit = 4096;
		CHECK(openStream(f.stream), "Open failed");
		f.stream.SetLoop(true);
		CHECK(f.stream.Prepare(0), "Prepare failed");
		CHECK(f.stream.StartPrepared(), "StartPrepared failed");
		CHECK(g_voices[0].setCount == 1 && g_voices[0].addCount == 1,
		      "initial queue set=%d add=%d", g_voices[0].setCount,
		      g_voices[0].addCount);
		mockFinishCurrentBuffer(0);
		f.stream.Service();
		CHECK(g_voices[0].addCount == 2,
		      "truncated tail prevented loop refill add=%d",
		      g_voices[0].addCount);
		CHECK(g_voices[0].sizes[1] == 4096,
		      "truncated loop buffer size=%u", g_voices[0].sizes[1]);
		const uint8_t *buffer = (const uint8_t*)g_voices[0].buffers[1];
		CHECK(buffer != 0 && buffer[0] == patternByte(0) && buffer[1] == patternByte(1),
		      "truncated loop buffer did not restart at byte 0");
	}
	// A stream shorter than one frame is invalid even when looping.
	{
		StreamFixture f;
		g_config.lengthBytes = 1;
		CHECK(openStream(f.stream), "Open failed");
		f.stream.SetLoop(true);
		CHECK(!f.stream.Prepare(0), "1-byte stream prepared");
		CHECK(!f.stream.IsPlaying(), "1-byte stream playing");
		f.stream.Service();
		CHECK(!f.stream.IsPlaying(), "1-byte stream started");
	}
	// A zero-length stream fails Prepare/loop cleanly.
	{
		StreamFixture f;
		g_config.lengthBytes = 0;
		CHECK(openStream(f.stream), "Open failed");
		CHECK(!f.stream.Prepare(0), "zero-length stream prepared");
		f.stream.SetLoop(true);
		f.stream.Service();
		CHECK(!f.stream.IsPlaying(), "zero-length stream playing");
		CHECK(f.stream.GetLength() == 0, "zero length=%u",
		      f.stream.GetLength());
	}
}

static void
scenario_pause_before_start(void)
{
	StreamFixture f;
	g_config.lengthBytes = 3 * 4096;
	g_config.chunkLimit = 4096;
	g_callTvPercent = 50;
	CHECK(openStream(f.stream), "Open failed");
	CHECK(f.stream.Prepare(0), "Prepare failed");
	f.stream.SetRemoteCall(true);
	f.stream.Pause(true);
	CHECK(g_voices[0].pauseCalls == 0,
	      "pause of unprepared-voice called ASND pause=%d",
	      g_voices[0].pauseCalls);
	CHECK(f.stream.StartPrepared(), "StartPrepared failed while paused");
	CHECK(f.stream.IsPlaying(), "paused line not marked playing");
	CHECK(g_voices[0].setCount == 1, "paused start SetVoice=%d",
	      g_voices[0].setCount);
	CHECK(g_voices[0].pauseCalls == 1 && g_voices[0].lastPause == 1,
	      "paused start ASND pause calls=%d last=%d", g_voices[0].pauseCalls,
	      g_voices[0].lastPause);
	CHECK(g_beginCalls == 0, "paused line armed remote call begin=%d",
	      g_beginCalls);
	CHECK(g_feedCalls == 0, "paused line fed remote feeds=%d", g_feedCalls);
	mockAdvanceMs(0, 100);
	CHECK(f.stream.GetPosition() == 0, "paused line advanced position=%u",
	      f.stream.GetPosition());
	const int adds = g_voices[0].addCount;
	f.stream.Service();
	CHECK(g_voices[0].addCount == adds, "Service queued while paused");
	CHECK(f.stream.GetPosition() == 0, "Service advanced paused position=%u",
	      f.stream.GetPosition());

	f.stream.Pause(false);
	CHECK(g_voices[0].pauseCalls == 2 && g_voices[0].lastPause == 0,
	      "resume ASND pause calls=%d last=%d", g_voices[0].pauseCalls,
	      g_voices[0].lastPause);
	mockAdvanceMs(0, 40);
	CHECK(f.stream.GetPosition() == 40, "resumed position=%u",
	      f.stream.GetPosition());
	mockAdvanceMs(0, 0);
	mockFinishCurrentBuffer(0);
	f.stream.Service();
	CHECK(f.stream.IsPlaying(), "resumed stream ended early");
	CHECK(g_voices[0].addCount == adds + 1,
	      "resumed Service did not append add=%d", g_voices[0].addCount);

	// Pausing then resuming before start cancels the pending pause.
	StreamFixture g;
	g_config.lengthBytes = 4096;
	CHECK(openStream(g.stream), "Open failed");
	CHECK(g.stream.Prepare(0), "Prepare failed");
	g.stream.Pause(true);
	g.stream.Pause(false);
	CHECK(g.stream.StartPrepared(), "StartPrepared failed");
	CHECK(g_voices[0].pauseCalls == 0, "cancelled pause called ASND=%d",
	      g_voices[0].pauseCalls);
	CHECK(g_voices[0].setCount == 1, "cancelled pause SetVoice=%d",
	      g_voices[0].setCount);
}

static void
scenario_start_failure_route_cleanup(void)
{
	StreamFixture f;
	g_config.lengthBytes = 4096;
	CHECK(openStream(f.stream), "Open failed");
	CHECK(f.stream.Prepare(0), "Prepare failed");
	f.stream.SetRemoteCall(true);
	g_speakerReachable = true;
	g_failSetVoice = true;
	CHECK(!f.stream.StartPrepared(), "StartPrepared succeeded with ASND fail");
	CHECK(!f.stream.IsPlaying(), "failed start still playing");
	CHECK(g_beginCalls == 1, "BeginCall calls=%d", g_beginCalls);
	CHECK(g_endCalls == 1, "EndCall calls after failed start=%d", g_endCalls);
	CHECK(!g_speakerActive, "speaker call still active after failed start");
	CHECK(g_abortCalls == 0, "failed start aborted instead of ending=%d",
	      g_abortCalls);
	f.stream.Close();
	CHECK(g_endCalls == 1, "Close ended an already-ended call again=%d",
	      g_endCalls);
	CHECK(g_voices[0].stopCalls >= 1, "Close did not stop voice");
}

static void
scenario_routing_volume_tap(void)
{
	StreamFixture f;
	g_config.lengthBytes = 2 * 4096;
	g_config.chunkLimit = 4096;
	g_config.byteOrder = WII_PCM_LITTLE_ENDIAN;
	g_config.seed = 0x11;
	g_callTvPercent = 50;
	CHECK(openStream(f.stream), "Open failed");
	CHECK(f.stream.Prepare(0), "Prepare failed");
	f.stream.SetRemoteCall(true);
	CHECK(f.stream.StartPrepared(), "StartPrepared failed");
	CHECK(g_beginCalls == 1 && g_speakerActive, "BeginCall not active");
	CHECK(g_beginLength == f.stream.GetLength(),
	      "BeginCall length=%u expected=%u", g_beginLength,
	      f.stream.GetLength());
	CHECK(g_beginRate == 1000, "BeginCall rate=%u", g_beginRate);
	CHECK(g_voices[0].volumeLeft == 100 && g_voices[0].volumeRight == 100,
	      "routed start volume=%d/%d", g_voices[0].volumeLeft,
	      g_voices[0].volumeRight);
	CHECK(g_feedCalls == 8, "stereo feed calls=%d", g_feedCalls);
	CHECK(g_maxFeedFrames == 256, "feed slice frames=%u", g_maxFeedFrames);
	CHECK(g_lastFeedChannels == 2, "feed channels=%u", g_lastFeedChannels);
	CHECK(g_feedAll.size() == 2048 * 2, "total fed samples=%u",
	      (unsigned)g_feedAll.size());
	CHECK(g_feedAll[0] == byteSwapped(patternSample(0)),
	      "first little-endian feed sample wrong");
	CHECK(g_feedAll[1] == byteSwapped(patternSample(2)),
	      "second little-endian feed sample wrong");
	CHECK(g_feedAll[1024 * 2] == byteSwapped(patternSample(4096)),
	      "second buffer feed sample wrong");

	f.stream.SetVolume(300, 40);
	CHECK(g_voices[0].volumeChanges == 1, "volume change count=%d",
	      g_voices[0].volumeChanges);
	CHECK(g_voices[0].volumeLeft == 127 && g_voices[0].volumeRight == 20,
	      "routed scaled volume=%d/%d", g_voices[0].volumeLeft,
	      g_voices[0].volumeRight);

	// Losing the remote call hands the line back to the TV at full volume.
	g_speakerActive = false;
	f.stream.Service();
	CHECK(g_voices[0].volumeChanges == 2, "unroute volume change count=%d",
	      g_voices[0].volumeChanges);
	CHECK(g_voices[0].volumeLeft == 255 && g_voices[0].volumeRight == 40,
	      "unrouted volume=%d/%d", g_voices[0].volumeLeft,
	      g_voices[0].volumeRight);
	CHECK(g_feedCalls == 8, "feeds after unroute=%d", g_feedCalls);

	// Big-endian decoded audio is fed without byte swapping.
	{
		StreamFixture g;
		resetConfig();
		g_config.lengthBytes = 4096;
		g_config.byteOrder = WII_PCM_BIG_ENDIAN;
		g_config.seed = 0x11;
		resetSpeaker();
		g_callTvPercent = 100;
		CHECK(openStream(g.stream), "Open failed");
		CHECK(g.stream.Prepare(0), "Prepare failed");
		g.stream.SetRemoteCall(true);
		CHECK(g.stream.StartPrepared(), "StartPrepared failed");
		CHECK(g_feedCalls == 4, "big-endian feed calls=%d", g_feedCalls);
		CHECK(g_feedAll.size() == 1024 * 2, "big-endian samples=%u",
		      (unsigned)g_feedAll.size());
		CHECK(g_feedAll[0] == patternSample(0),
		      "big-endian feed sample was swapped");
	}
}

static void
scenario_underrun_position(void)
{
	StreamFixture f;
	g_config.lengthBytes = 5 * 4096;
	g_config.chunkLimit = 4096;
	CHECK(openStream(f.stream), "Open failed");
	CHECK(f.stream.Prepare(0), "Prepare failed");
	CHECK(f.stream.StartPrepared(), "StartPrepared failed");
	CHECK(g_voices[0].setCount == 1 && g_voices[0].addCount == 1,
	      "initial queue set=%d add=%d", g_voices[0].setCount,
	      g_voices[0].addCount);
	mockAdvanceMs(0, 100);
	f.stream.Service();
	CHECK(f.stream.GetPosition() == 100, "position before underrun=%u",
	      f.stream.GetPosition());
	CHECK(g_voices[0].addCount == 1, "queued while voice full add=%d",
	      g_voices[0].addCount);
	// Voice ends after both queued buffers with a third buffer ready.
	mockFinishVoice(0);
	f.stream.Service();
	CHECK(f.stream.IsPlaying(), "underrun did not restart");
	CHECK(g_voices[0].setCount == 2, "underrun restart SetVoice=%d",
	      g_voices[0].setCount);
	CHECK(g_voices[0].addCount == 2, "underrun queue add=%d",
	      g_voices[0].addCount);
	CHECK(f.stream.GetPosition() == 100, "position after underrun=%u",
	      f.stream.GetPosition());
	const uint8_t *third = (const uint8_t*)g_voices[0].buffers[0];
	CHECK(third != 0 && third[0] == patternByte(2 * 4096) &&
	      third[4095] == patternByte(3 * 4096 - 1),
	      "underrun resumed at wrong buffer");
	mockAdvanceMs(0, 50);
	CHECK(f.stream.GetPosition() == 150, "position advanced=%u",
	      f.stream.GetPosition());
	mockAdvanceMs(0, 100000);
	CHECK(f.stream.GetPosition() == 5120, "position not clamped=%u",
	      f.stream.GetPosition());

	// Looping stream position wraps modulo the decoded length.
	{
		StreamFixture g;
		resetConfig();
		g_config.lengthBytes = 4096;
		resetSpeaker();
		CHECK(openStream(g.stream), "Open failed");
		g.stream.SetLoop(true);
		CHECK(g.stream.Prepare(0), "Prepare failed");
		CHECK(g.stream.StartPrepared(), "StartPrepared failed");
		mockAdvanceMs(0, 1500);
		CHECK(g.stream.GetPosition() == 1500 - 1024,
		      "loop position=%u", g.stream.GetPosition());
	}
}

static void
scenario_prepare_failure_cleanup(void)
{
	StreamFixture f;
	g_config.lengthBytes = 4096;
	g_config.failSeek = true;
	CHECK(openStream(f.stream), "Open failed");
	CHECK(!f.stream.Prepare(0), "Prepare succeeded with failing seek");
	CHECK(!f.stream.IsPlaying(), "failed Prepare playing");
	f.stream.Close();
	CHECK(g_liveDecoders == 0, "decoder live after Close=%d",
	      g_liveDecoders);
	CHECK(g_voices[0].stopCalls >= 2, "voice not stopped prepare+close=%d",
	      g_voices[0].stopCalls);
	// Opening a missing file fails and leaves no decoder behind.
	g_config.failOpen = true;
	CHECK(!openStream(f.stream, "bad.wav"), "Open succeeded on missing file");
	CHECK(!f.stream.IsOpen(), "stream open after failed Open");
	CHECK(g_liveDecoders == 0, "decoder live after failed Open=%d",
	      g_liveDecoders);
	// Null decoder path also fails cleanly.
	g_config.returnNull = true;
	CHECK(!openStream(f.stream, "none.wav"), "Open succeeded with null decoder");
	CHECK(!f.stream.IsOpen(), "stream open after null decoder");
}

int
main(void)
{
	scenario_open_prepare_start();
	scenario_finished_loop_restart();
	scenario_loop_tail_not_restarted();
	scenario_preloaded_short_loop_not_autostart();
	scenario_loop_position_reset_and_retry();
	scenario_truncated_and_zero_length();
	scenario_pause_before_start();
	scenario_start_failure_route_cleanup();
	scenario_routing_volume_tap();
	scenario_underrun_position();
	scenario_prepare_failure_cleanup();
	printf("wii_audio: %d checks, %d failures - %s\n", g_checks, g_fails,
	       g_fails == 0 ? "all tests passed" : "FAILED");
	return g_fails == 0 ? 0 : 1;
}
