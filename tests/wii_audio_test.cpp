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
 *  10. The real WAV/IMA ADPCM decoder (included whole with allocator counters)
 *      decodes valid blocks whose decoded size exceeds the 32 KB stream buffer
 *      across calls (mono and stereo, partial last frame, multi-block, Seek,
 *      Tell and too-small capacity), keeps standard blocks byte-identical to a
 *      reference decoder, and frees previous ADPCM scratch when a malformed WAV
 *      carries repeated fmt chunks (ADPCM->ADPCM and ADPCM->PCM).
 */
#define AUDIO_WII
#define WII_AUDIO_DEBUG

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <malloc.h>
#include <new>
#include <stdlib.h>
#include <strings.h>
#include <sys/types.h>

#include <set>
#include <string>
#include <vector>

#include "asndlib.h"
#include "gccore.h"
#include "mpg123.h"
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

/* ----------------------------------------------------- real WAV decoder --- */
/* The stream tests above use FakeDecoder; the WAV decoder section below
 * includes src/audio/WiiAudioDecoder.cpp whole so the real RIFF parser and IMA
 * ADPCM block decoder run.  Its three exported factory/init hooks are renamed
 * (the stream test already owns the real names), its malloc/free/memalign calls
 * are routed through counters, and libmpg123 is stubbed because only WAV input
 * is exercised here. */
#ifndef __GTA_COMMON_H__
#define __GTA_COMMON_H__
typedef uint8_t uint8;
typedef int8_t int8;
typedef uint16_t uint16;
typedef int16_t int16;
typedef uint32_t uint32;
typedef int32_t int32;
typedef uintptr_t uintptr;
typedef intptr_t intptr;
typedef uint64_t uint64;
typedef int64_t int64;
typedef uint16_t wchar;
typedef uint8_t bool8;
typedef uint16_t bool16;
typedef uint32_t bool32;
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef nil
#define nil 0
#endif
#endif

static int g_decoderAllocCalls = 0;
static int g_decoderLiveAllocs = 0;
static int g_decoderDoubleFrees = 0;
static std::set<void *> g_decoderLivePointers;

static void
resetDecoderAllocCounters(void)
{
	g_decoderAllocCalls = 0;
	g_decoderLiveAllocs = 0;
	g_decoderDoubleFrees = 0;
	g_decoderLivePointers.clear();
}

static void *
testDecoderMalloc(size_t size)
{
	void *p = malloc(size);
	if(p != 0){
		g_decoderAllocCalls++;
		g_decoderLiveAllocs++;
		g_decoderLivePointers.insert(p);
	}
	return p;
}

static void
testDecoderFree(void *p)
{
	if(p != 0){
		if(g_decoderLivePointers.erase(p) == 0){
			g_decoderDoubleFrees++;
			return;
		}
		g_decoderLiveAllocs--;
		free(p);
	}
}

static void *
testDecoderMemalign(size_t alignment, size_t size)
{
	void *p = memalign(alignment, size);
	if(p != 0){
		g_decoderAllocCalls++;
		g_decoderLiveAllocs++;
		g_decoderLivePointers.insert(p);
	}
	return p;
}

#define InitialiseWiiAudioDecoders RealInitialiseWiiAudioDecoders
#define TerminateWiiAudioDecoders RealTerminateWiiAudioDecoders
#define CreateWiiAudioDecoder RealCreateWiiAudioDecoder
#define malloc testDecoderMalloc
#define free testDecoderFree
#define memalign testDecoderMemalign

#ifndef WII_AUDIO_DECODER_SOURCE
#define WII_AUDIO_DECODER_SOURCE "../src/audio/WiiAudioDecoder.cpp"
#endif

#include WII_AUDIO_DECODER_SOURCE

#undef malloc
#undef free
#undef memalign
#undef CreateWiiAudioDecoder
#undef TerminateWiiAudioDecoders
#undef InitialiseWiiAudioDecoders

extern "C" {
int mpg123_init(void) { return MPG123_OK; }
void mpg123_exit(void) {}
mpg123_handle *mpg123_new(const char *, int *) { return 0; }
void mpg123_delete(mpg123_handle *) {}
const char *mpg123_strerror(mpg123_handle *) { return "stub"; }
int mpg123_param(mpg123_handle *, int, long, double) { return MPG123_ERR; }
int mpg123_format_none(mpg123_handle *) { return MPG123_ERR; }
void mpg123_rates(const long **list, size_t *number)
{
	*list = 0;
	*number = 0;
}
int mpg123_format(mpg123_handle *, long, int, int) { return MPG123_ERR; }
int mpg123_replace_reader_handle(mpg123_handle *,
                                 mpg123_ssize_t (*)(void *, void *, size_t),
                                 off_t (*)(void *, off_t, int),
                                 void (*)(void *))
{
	return MPG123_ERR;
}
int mpg123_open_handle(mpg123_handle *, void *) { return MPG123_ERR; }
int mpg123_getformat(mpg123_handle *, long *, int *, int *) { return MPG123_ERR; }
int mpg123_read(mpg123_handle *, unsigned char *, size_t, size_t *) { return MPG123_ERR; }
off_t mpg123_seek(mpg123_handle *, off_t, int) { return (off_t)-1; }
off_t mpg123_tell(mpg123_handle *) { return (off_t)-1; }
off_t mpg123_length(mpg123_handle *) { return (off_t)-1; }
int mpg123_close(mpg123_handle *) { return MPG123_ERR; }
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

/* ------------------------------------------------ WAV/IMA decoder tests --- */

static const int kRefImaStepTable[89] = {
	7, 8, 9, 10, 11, 12, 13, 14,
	16, 17, 19, 21, 23, 25, 28, 31,
	34, 37, 41, 45, 50, 55, 60, 66,
	73, 80, 88, 97, 107, 118, 130, 143,
	157, 173, 190, 209, 230, 253, 279, 307,
	337, 371, 408, 449, 494, 544, 598, 658,
	724, 796, 876, 963, 1060, 1166, 1282, 1411,
	1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
	3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484,
	7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
	15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
	32767
};

static int16_t
refDecodeImaSample(int32_t &sample, int32_t &stepIndex, uint8_t adpcm)
{
	uint16_t step = (uint16_t)kRefImaStepTable[stepIndex];
	if((adpcm & 4) != 0)
		stepIndex += ((adpcm & 3) + 1) * 2;
	else
		stepIndex--;
	if(stepIndex < 0)
		stepIndex = 0;
	if(stepIndex > 88)
		stepIndex = 88;
	int32_t delta = step >> 3;
	if((adpcm & 1) != 0)
		delta += step >> 2;
	if((adpcm & 2) != 0)
		delta += step >> 1;
	if((adpcm & 4) != 0)
		delta += step;
	if((adpcm & 8) != 0)
		delta = -delta;
	sample += delta;
	if(sample < -32768)
		sample = -32768;
	if(sample > 32767)
		sample = 32767;
	return (int16_t)sample;
}

static void
refDecodeImaBlocks(const std::vector<uint8_t> &data, uint32_t channels,
                   uint32_t blockSize, std::vector<int16_t> &out)
{
	uint32_t bytesPerChannel = blockSize / channels;
	uint32_t samplesPerBlock = (bytesPerChannel - 4) * 2 + 1;
	size_t blockCount = data.size() / blockSize;
	out.clear();
	out.reserve(blockCount * samplesPerBlock * channels);
	std::vector<int16_t> blockOut(samplesPerBlock * channels);
	for(size_t blockIndex = 0; blockIndex < blockCount; blockIndex++){
		const uint8_t *block = data.data() + blockIndex * blockSize;
		int32_t sample[2] = { 0, 0 };
		int32_t stepIndex[2] = { 0, 0 };
		for(uint32_t channel = 0; channel < channels; channel++){
			const uint8_t *header = block + channel * 4;
			sample[channel] = (int16_t)(header[0] | (header[1] << 8));
			stepIndex[channel] = header[2] > 88 ? 88 : header[2];
			blockOut[channel] = (int16_t)sample[channel];
		}
		for(uint32_t frame = 1; frame < samplesPerBlock; frame += 8){
			uint32_t groupFrames = samplesPerBlock - frame;
			if(groupFrames > 8)
				groupFrames = 8;
			uint32_t group = (frame - 1) / 8;
			for(uint32_t channel = 0; channel < channels; channel++){
				const uint8_t *packedData = block + channels * 4 +
				    group * channels * 4 + channel * 4;
				for(uint32_t s = 0; s < groupFrames; s++){
					uint8_t packed = packedData[s / 2];
					uint8_t nibble = (s & 1) == 0 ?
					                 packed & 0x0F : packed >> 4;
					blockOut[(frame + s) * channels + channel] =
					    refDecodeImaSample(sample[channel],
					                       stepIndex[channel], nibble);
				}
			}
		}
		out.insert(out.end(), blockOut.begin(), blockOut.end());
	}
}

static void
putLittle16(std::vector<uint8_t> &out, uint16_t value)
{
	out.push_back((uint8_t)(value & 0xFF));
	out.push_back((uint8_t)(value >> 8));
}

static void
putLittle32(std::vector<uint8_t> &out, uint32_t value)
{
	out.push_back((uint8_t)(value & 0xFF));
	out.push_back((uint8_t)((value >> 8) & 0xFF));
	out.push_back((uint8_t)((value >> 16) & 0xFF));
	out.push_back((uint8_t)(value >> 24));
}

static std::vector<uint8_t>
makeFmtPayload(uint16_t encoding, uint16_t channels, uint32_t sampleRate,
               uint16_t blockSize, uint16_t bits)
{
	std::vector<uint8_t> payload;
	putLittle16(payload, encoding);
	putLittle16(payload, channels);
	putLittle32(payload, sampleRate);
	putLittle32(payload, sampleRate * blockSize);
	putLittle16(payload, blockSize);
	putLittle16(payload, bits);
	return payload;
}

static void
appendWavChunk(std::vector<uint8_t> &out, const char *id,
               const std::vector<uint8_t> &payload)
{
	out.insert(out.end(), id, id + 4);
	putLittle32(out, (uint32_t)payload.size());
	out.insert(out.end(), payload.begin(), payload.end());
	if((payload.size() & 1u) != 0)
		out.push_back(0);
}

static bool
writeWavFormats(const char *path,
                const std::vector<std::vector<uint8_t> > &formats,
                const std::vector<uint8_t> &data,
                const std::vector<uint8_t> *trailing = 0)
{
	std::vector<uint8_t> body;
	body.push_back('W');
	body.push_back('A');
	body.push_back('V');
	body.push_back('E');
	for(size_t i = 0; i < formats.size(); i++)
		appendWavChunk(body, "fmt ", formats[i]);
	appendWavChunk(body, "data", data);
	if(trailing != 0)
		appendWavChunk(body, "JUNK", *trailing);
	std::vector<uint8_t> file;
	file.push_back('R');
	file.push_back('I');
	file.push_back('F');
	file.push_back('F');
	putLittle32(file, (uint32_t)(body.size() + 4));
	file.insert(file.end(), body.begin(), body.end());
	FILE *fp = fopen(path, "wb");
	if(fp == 0)
		return false;
	size_t written = fwrite(file.data(), 1, file.size(), fp);
	fclose(fp);
	return written == file.size();
}

static bool
writeWav(const char *path, uint16_t encoding, uint16_t channels,
         uint32_t sampleRate, uint16_t blockSize, uint16_t bits,
         const std::vector<uint8_t> &data)
{
	std::vector<std::vector<uint8_t> > formats;
	formats.push_back(makeFmtPayload(encoding, channels, sampleRate,
	                                 blockSize, bits));
	return writeWavFormats(path, formats, data);
}

static std::vector<uint8_t>
makeImaBlock(uint32_t channels, uint32_t blockSize, uint32_t seed)
{
	std::vector<uint8_t> block(blockSize, 0);
	for(uint32_t channel = 0; channel < channels; channel++){
		int16_t predictor = (int16_t)((seed & 0x7FFF) + channel * 977);
		uint8_t stepIndex = (uint8_t)((seed + channel * 37) % 89);
		uint32_t offset = channel * 4;
		block[offset] = (uint8_t)((uint16_t)predictor & 0xFF);
		block[offset + 1] = (uint8_t)((uint16_t)predictor >> 8);
		block[offset + 2] = stepIndex;
		block[offset + 3] = 0;
	}
	uint32_t rng = seed ? seed : 1u;
	for(uint32_t i = channels * 4; i < blockSize; i++){
		rng = rng * 1664525u + 1013904223u;
		block[i] = (uint8_t)(rng >> 24);
	}
	return block;
}

static bool
pcmBytesMatch(const std::vector<uint8_t> &buffer, size_t bufferOffset,
              const std::vector<int16_t> &ref, size_t frameOffset,
              size_t frames, uint32_t channels)
{
	size_t bytes = frames * channels * sizeof(int16_t);
	if(buffer.size() < bufferOffset + bytes)
		return false;
	if(ref.size() < (frameOffset + frames) * channels)
		return false;
	return memcmp(buffer.data() + bufferOffset,
	              ref.data() + frameOffset * channels, bytes) == 0;
}

static void
scenario_decoder_wav_ima_blocks(void)
{
	const char *monoPath = "revc83-wav-mono-large.wav";
	const char *stereoPath = "revc83-wav-stereo-large.wav";
	const char *smallPath = "revc83-wav-stereo-small.wav";
	remove(monoPath);
	remove(stereoPath);
	remove(smallPath);

	/* Mono blockAlign 8196 decodes to 16385 frames / 32770 bytes, two bytes
	 * more than the stream buffer.  The old decoder divided the capacity by
	 * the whole decoded block, got zero blocks and returned 0 (end of
	 * stream). */
	{
		const uint32_t blockSize = 8196;
		const uint32_t rate = 1000;
		const uint32_t framesPerBlock = (blockSize - 4) * 2 + 1;
		std::vector<uint8_t> data = makeImaBlock(1, blockSize, 0x1234);
		std::vector<int16_t> ref;
		refDecodeImaBlocks(data, 1, blockSize, ref);
		CHECK(ref.size() == framesPerBlock, "mono ref frames=%u expected=%u",
		      (unsigned)ref.size(), (unsigned)framesPerBlock);
		CHECK(writeWav(monoPath, 0x11, 1, rate, (uint16_t)blockSize, 4,
		               data), "mono large WAV write failed");
		std::vector<uint8_t> out(32768 + 512);
		resetDecoderAllocCounters();
		{
			WiiWavDecoder decoder(false);
			CHECK(decoder.Open(monoPath), "large mono Open failed");
			CHECK(decoder.GetSampleRate() == rate, "large mono rate=%u",
			      decoder.GetSampleRate());
			CHECK(decoder.GetChannels() == 1, "large mono channels=%u",
			      decoder.GetChannels());
			CHECK(decoder.GetByteOrder() == WII_PCM_BIG_ENDIAN,
			      "large mono byte order");
			CHECK(decoder.GetLength() == framesPerBlock * 1000u / rate,
			      "large mono length=%u", decoder.GetLength());
			CHECK(decoder.Decode(out.data(), 1) == 0,
			      "large mono decoded with 1-byte capacity");
			CHECK(decoder.Tell() == 0,
			      "large mono Tell after tiny capacity=%u", decoder.Tell());
			uint32_t n = decoder.Decode(out.data(), 32768);
			CHECK(n == 32768, "large mono first decode=%u", n);
			CHECK(n == 32768 && pcmBytesMatch(out, 0, ref, 0, 16384, 1),
			      "large mono first chunk mismatch");
			CHECK(decoder.Tell() == 16384,
			      "large mono partial Tell=%u", decoder.Tell());
			/* Seeking while a block is only partly emitted must drop the
			 * partial block state and restart from the target block. */
			CHECK(decoder.Seek(0), "large mono partial Seek(0) failed");
			CHECK(decoder.Tell() == 0, "large mono Tell after Seek(0)=%u",
			      decoder.Tell());
			uint32_t n3 = decoder.Decode(out.data(), 32768);
			CHECK(n3 == 32768, "large mono replay first decode=%u", n3);
			CHECK(n3 == 32768 && pcmBytesMatch(out, 0, ref, 0, 16384, 1),
			      "large mono replay chunk mismatch");
			CHECK(decoder.Tell() == 16384,
			      "large mono replay Tell=%u", decoder.Tell());
			/* Re-opening while a block is partly emitted must also reset
			 * the block state (Open calls Close). */
			CHECK(decoder.Open(monoPath), "large mono reopen failed");
			uint32_t n4 = decoder.Decode(out.data(), 32768);
			CHECK(n4 == 32768, "large mono reopen first decode=%u", n4);
			CHECK(n4 == 32768 && pcmBytesMatch(out, 0, ref, 0, 16384, 1),
			      "large mono reopen chunk mismatch");
			uint32_t n2 = decoder.Decode(out.data(), 32768);
			CHECK(n2 == 2, "large mono tail decode=%u", n2);
			CHECK(n2 == 2 && pcmBytesMatch(out, 0, ref, 16384, 1, 1),
			      "large mono tail mismatch");
			CHECK(decoder.Tell() == 16385,
			      "large mono end Tell=%u", decoder.Tell());
			CHECK(decoder.Decode(out.data(), 32768) == 0,
			      "large mono did not end after one block");
			CHECK(decoder.Seek(100000),
			      "large mono Seek past end failed");
			CHECK(decoder.Decode(out.data(), 32768) == 0,
			      "large mono decode after seek past end");
		}
		CHECK(g_decoderAllocCalls == 4, "mono decoder alloc calls=%d",
		      g_decoderAllocCalls);
		CHECK(g_decoderLiveAllocs == 0, "mono decoder live allocs=%d",
		      g_decoderLiveAllocs);
		CHECK(g_decoderDoubleFrees == 0, "mono decoder double frees=%d",
		      g_decoderDoubleFrees);
		remove(monoPath);
	}

	/* Stereo blockAlign 8200 decodes to 8193 frames / 32772 bytes per block.
	 * Two blocks exercise resuming a split block and continuing into the next
	 * block, plus Seek resetting the partial block. */
	{
		const uint32_t blockSize = 8200;
		const uint32_t rate = 1000;
		const uint32_t framesPerBlock = (blockSize / 2 - 4) * 2 + 1;
		std::vector<uint8_t> block0 = makeImaBlock(2, blockSize, 0x2345);
		std::vector<uint8_t> block1 = makeImaBlock(2, blockSize, 0x3456);
		std::vector<uint8_t> data;
		data.insert(data.end(), block0.begin(), block0.end());
		data.insert(data.end(), block1.begin(), block1.end());
		std::vector<int16_t> ref;
		refDecodeImaBlocks(data, 2, blockSize, ref);
		CHECK(ref.size() == 2 * framesPerBlock * 2,
		      "stereo ref samples=%u expected=%u", (unsigned)ref.size(),
		      (unsigned)(2 * framesPerBlock * 2));
		CHECK(writeWav(stereoPath, 0x11, 2, rate, (uint16_t)blockSize, 4,
		               data), "stereo large WAV write failed");
		std::vector<uint8_t> out(32768 + 512);
		resetDecoderAllocCounters();
		{
			WiiWavDecoder decoder(false);
			CHECK(decoder.Open(stereoPath), "large stereo Open failed");
			CHECK(decoder.GetChannels() == 2, "large stereo channels=%u",
			      decoder.GetChannels());
			CHECK(decoder.GetLength() == 2 * framesPerBlock * 1000u / rate,
			      "large stereo length=%u", decoder.GetLength());
			uint32_t n = decoder.Decode(out.data(), 32768);
			CHECK(n == 32768, "large stereo first decode=%u", n);
			CHECK(n == 32768 && pcmBytesMatch(out, 0, ref, 0, 8192, 2),
			      "large stereo first chunk mismatch");
			CHECK(decoder.Tell() == 8192,
			      "large stereo first Tell=%u", decoder.Tell());
			uint32_t n2 = decoder.Decode(out.data(), 32768);
			CHECK(n2 == 32768, "large stereo second decode=%u", n2);
			CHECK(n2 == 32768 &&
			      pcmBytesMatch(out, 0, ref, 8192, 8192, 2),
			      "large stereo second chunk mismatch");
			CHECK(decoder.Tell() == 16384,
			      "large stereo second Tell=%u", decoder.Tell());
			uint32_t n3 = decoder.Decode(out.data(), 32768);
			CHECK(n3 == 8, "large stereo tail decode=%u", n3);
			CHECK(n3 == 8 && pcmBytesMatch(out, 0, ref, 16384, 2, 2),
			      "large stereo tail mismatch");
			CHECK(decoder.Tell() == 16386,
			      "large stereo end Tell=%u", decoder.Tell());
			CHECK(decoder.Decode(out.data(), 32768) == 0,
			      "large stereo did not end after two blocks");
			CHECK(decoder.Seek(8193), "large stereo Seek block 1 failed");
			CHECK(decoder.Tell() == 8193,
			      "large stereo Tell after Seek=%u", decoder.Tell());
			uint32_t n4 = decoder.Decode(out.data(), 32768);
			CHECK(n4 == 32768, "large stereo seek decode=%u", n4);
			CHECK(n4 == 32768 &&
			      pcmBytesMatch(out, 0, ref, 8193, 8192, 2),
			      "large stereo seek chunk mismatch");
			uint32_t n5 = decoder.Decode(out.data(), 32768);
			CHECK(n5 == 4, "large stereo seek tail decode=%u", n5);
			CHECK(n5 == 4 && pcmBytesMatch(out, 0, ref, 16385, 1, 2),
			      "large stereo seek tail mismatch");
		}
		CHECK(g_decoderAllocCalls == 2, "stereo decoder alloc calls=%d",
		      g_decoderAllocCalls);
		CHECK(g_decoderLiveAllocs == 0, "stereo decoder live allocs=%d",
		      g_decoderLiveAllocs);
		CHECK(g_decoderDoubleFrees == 0, "stereo decoder double frees=%d",
		      g_decoderDoubleFrees);
		remove(stereoPath);
	}

	/* Standard blockAlign 1024 stereo blocks still decode byte-identically
	 * across multiple calls and blocks.  The WAV also has a JUNK chunk after
	 * data: one large-capacity Decode must stop at the declared data size and
	 * never decode the trailing chunk as an extra block. */
	{
		const uint32_t blockSize = 1024;
		const uint32_t rate = 1000;
		const uint32_t framesPerBlock = (blockSize / 2 - 4) * 2 + 1;
		std::vector<uint8_t> block0 = makeImaBlock(2, blockSize, 0x4567);
		std::vector<uint8_t> block1 = makeImaBlock(2, blockSize, 0x5678);
		std::vector<uint8_t> data;
		data.insert(data.end(), block0.begin(), block0.end());
		data.insert(data.end(), block1.begin(), block1.end());
		std::vector<int16_t> ref;
		refDecodeImaBlocks(data, 2, blockSize, ref);
		std::vector<std::vector<uint8_t> > formats;
		formats.push_back(makeFmtPayload(0x11, 2, rate, (uint16_t)blockSize, 4));
		std::vector<uint8_t> trailing(2048, 0x5A);
		CHECK(writeWavFormats(smallPath, formats, data, &trailing),
		      "small stereo WAV write failed");
		std::vector<uint8_t> out(4096 + 512);
		std::vector<uint8_t> all;
		resetDecoderAllocCounters();
		{
			WiiWavDecoder decoder(false);
			CHECK(g_decoderLiveAllocs == 0 && g_decoderLivePointers.empty(),
			      "allocator state not clean before small stereo");
			CHECK(decoder.Open(smallPath), "small stereo Open failed");
			CHECK(decoder.GetLength() == 2 * framesPerBlock * 1000u / rate,
			      "small stereo length=%u", decoder.GetLength());
			for(int i = 0; i < 16; i++){
				uint32_t n = decoder.Decode(out.data(), 4096);
				if(n == 0)
					break;
				all.insert(all.end(), out.begin(), out.begin() + n);
			}
			size_t expected = ref.size() * sizeof(int16_t);
			CHECK(all.size() == expected,
			      "small stereo bytes=%u expected=%u", (unsigned)all.size(),
			      (unsigned)expected);
			CHECK(all.size() == expected &&
			      memcmp(all.data(), ref.data(), expected) == 0,
			      "small stereo content mismatch");
			CHECK(decoder.Tell() == 2 * framesPerBlock * 1000u / rate,
			      "small stereo end Tell=%u", decoder.Tell());
			CHECK(decoder.Decode(out.data(), 4096) == 0,
			      "small stereo did not end after two blocks");
			CHECK(decoder.Seek(0), "small stereo Seek(0) failed");
			std::vector<uint8_t> single(8192 + 512);
			uint32_t n = decoder.Decode(single.data(), 8192);
			CHECK(n == expected,
			      "small stereo single-call decode=%u expected=%u", n,
			      (unsigned)expected);
			CHECK(n == expected &&
			      memcmp(single.data(), ref.data(), expected) == 0,
			      "small stereo single-call content mismatch");
			CHECK(decoder.Decode(single.data(), 8192) == 0,
			      "small stereo single-call read past data chunk");
		}
		CHECK(g_decoderLiveAllocs == 0,
		      "small stereo live allocs=%d", g_decoderLiveAllocs);
		CHECK(g_decoderDoubleFrees == 0,
		      "small stereo double frees=%d", g_decoderDoubleFrees);
		remove(smallPath);
	}
}

static void
scenario_decoder_wav_ima_partial_group_resume(void)
{
	const char *path = "revc93-wav-ima-partial.wav";
	remove(path);
	const uint32_t blockSize = 520;
	const uint32_t rate = 1000;
	const uint32_t framesPerBlock = (blockSize / 2 - 4) * 2 + 1;
	std::vector<uint8_t> data = makeImaBlock(2, blockSize, 0x93AB);
	std::vector<int16_t> ref;
	refDecodeImaBlocks(data, 2, blockSize, ref);
	CHECK(ref.size() == framesPerBlock * 2,
	      "partial group ref samples=%u expected=%u",
	      (unsigned)ref.size(), (unsigned)(framesPerBlock * 2));
	CHECK(writeWav(path, 0x11, 2, rate, (uint16_t)blockSize, 4, data),
	      "partial group WAV write failed");
	std::vector<uint8_t> out(4096 + 512);
	resetDecoderAllocCounters();
	{
		WiiWavDecoder decoder(false);
		CHECK(decoder.Open(path), "partial group Open failed");
		const uint32_t capacities[] = {
			4, 6, 10, 14, 18, 22, 30, 38, 42, 50, 54, 58, 62
		};
		const uint32_t capacityCount =
			sizeof(capacities) / sizeof(capacities[0]);
		uint32_t frameOffset = 0;
		uint32_t calls = 0;
		bool allOk = true;
		while(calls < 512){
			uint32_t capacity = capacities[calls % capacityCount];
			uint32_t n = decoder.Decode(out.data(), capacity);
			calls++;
			if(n == 0)
				break;
			if(n % 4 != 0){
				allOk = false;
				break;
			}
			uint32_t frames = n / 4;
			if(frameOffset + frames > framesPerBlock ||
			   !pcmBytesMatch(out, 0, ref, frameOffset, frames, 2)){
				allOk = false;
				break;
			}
			frameOffset += frames;
		}
		CHECK(allOk, "partial group resume mismatch at offset=%u",
		      frameOffset);
		CHECK(frameOffset == framesPerBlock,
		      "partial group frames=%u want %u", frameOffset,
		      framesPerBlock);
		CHECK(decoder.Tell() == framesPerBlock * 1000u / rate,
		      "partial group Tell=%u", decoder.Tell());
		CHECK(decoder.Decode(out.data(), 2052) == 0,
		      "partial group did not end");
		CHECK(decoder.Seek(0), "partial group Seek(0) failed");
		uint32_t whole = decoder.Decode(out.data(), 2052);
		CHECK(whole == framesPerBlock * 4,
		      "partial group single-call decode=%u expected=%u", whole,
		      framesPerBlock * 4);
		CHECK(whole == framesPerBlock * 4 &&
		      memcmp(out.data(), ref.data(), whole) == 0,
		      "partial group single-call content mismatch");
	}
	CHECK(g_decoderLiveAllocs == 0, "partial group live allocs=%d",
	      g_decoderLiveAllocs);
	CHECK(g_decoderDoubleFrees == 0, "partial group double frees=%d",
	      g_decoderDoubleFrees);
	remove(path);
}

static void
scenario_decoder_duplicate_fmt(void)
{
	const char *path = "revc83-wav-duplicate-fmt.wav";
	remove(path);

	/* Malformed WAV with two ADPCM fmt chunks: the first buffer must be freed
	 * before the second allocation, not just overwritten and forgotten. */
	{
		std::vector<std::vector<uint8_t> > formats;
		formats.push_back(makeFmtPayload(0x11, 1, 8000, 512, 4));
		formats.push_back(makeFmtPayload(0x11, 1, 8000, 1024, 4));
		std::vector<uint8_t> data = makeImaBlock(1, 1024, 0x6789);
		std::vector<int16_t> ref;
		refDecodeImaBlocks(data, 1, 1024, ref);
		CHECK(writeWavFormats(path, formats, data),
		      "duplicate ADPCM fmt WAV write failed");
		std::vector<uint8_t> out(4096 + 512);
		resetDecoderAllocCounters();
		{
			WiiWavDecoder decoder(false);
			CHECK(decoder.Open(path), "duplicate ADPCM fmt Open failed");
			CHECK(g_decoderAllocCalls == 3,
			      "duplicate ADPCM fmt alloc calls=%d",
			      g_decoderAllocCalls);
			CHECK(g_decoderLiveAllocs == 2,
			      "duplicate ADPCM fmt live allocs=%d",
			      g_decoderLiveAllocs);
			uint32_t n = decoder.Decode(out.data(), 4096);
			size_t expected = ref.size() * sizeof(int16_t);
			CHECK(n == expected,
			      "duplicate ADPCM fmt decode=%u expected=%u", n,
			      (unsigned)expected);
			CHECK(n == expected &&
			      pcmBytesMatch(out, 0, ref, 0, ref.size(), 1),
			      "duplicate ADPCM fmt content mismatch");
		}
		CHECK(g_decoderLiveAllocs == 0,
		      "duplicate ADPCM fmt leaked live allocs=%d",
		      g_decoderLiveAllocs);
		CHECK(g_decoderDoubleFrees == 0,
		      "duplicate ADPCM fmt double frees=%d", g_decoderDoubleFrees);
		remove(path);
	}

	/* First fmt is ADPCM, second switches to PCM: the abandoned ADPCM scratch
	 * must not be kept until Close. */
	{
		std::vector<std::vector<uint8_t> > formats;
		formats.push_back(makeFmtPayload(0x11, 1, 8000, 512, 4));
		formats.push_back(makeFmtPayload(1, 1, 8000, 2, 16));
		std::vector<uint8_t> pcm;
		putLittle16(pcm, 0x1234);
		putLittle16(pcm, (uint16_t)-2345);
		CHECK(writeWavFormats(path, formats, pcm),
		      "ADPCM->PCM fmt WAV write failed");
		std::vector<uint8_t> out(80);
		resetDecoderAllocCounters();
		{
			WiiWavDecoder decoder(false);
			CHECK(decoder.Open(path), "ADPCM->PCM Open failed");
			CHECK(decoder.GetChannels() == 1 &&
			      decoder.GetByteOrder() == WII_PCM_LITTLE_ENDIAN,
			      "ADPCM->PCM did not switch to PCM");
			CHECK(g_decoderAllocCalls == 2,
			      "ADPCM->PCM alloc calls=%d", g_decoderAllocCalls);
			CHECK(g_decoderLiveAllocs == 1,
			      "ADPCM->PCM live allocs=%d", g_decoderLiveAllocs);
			uint32_t n = decoder.Decode(out.data(), 16);
			CHECK(n == pcm.size() &&
			      memcmp(out.data(), pcm.data(), pcm.size()) == 0,
			      "ADPCM->PCM decode=%u content mismatch", n);
		}
		CHECK(g_decoderLiveAllocs == 0,
		      "ADPCM->PCM leaked live allocs=%d", g_decoderLiveAllocs);
		CHECK(g_decoderDoubleFrees == 0,
		      "ADPCM->PCM double frees=%d", g_decoderDoubleFrees);
		remove(path);
	}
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
	scenario_decoder_wav_ima_blocks();
	scenario_decoder_wav_ima_partial_group_resume();
	scenario_decoder_duplicate_fmt();
	printf("wii_audio: %d checks, %d failures - %s\n", g_checks, g_fails,
	       g_fails == 0 ? "all tests passed" : "FAILED");
	return g_fails == 0 ? 0 : 1;
}
