/* Host test for src/audio/WiiAudioStreaming.cpp with a recording WiiAudioStream
 * and stubbed decoder/cache hooks.
 *
 * WiiAudioStreaming.cpp is included whole (the stream loop/volume state,
 * length cache reads/writes and preload/start routing run unmodified); the
 * underlying WiiAudioStream is replaced by a recording fake so the test can
 * assert exactly which SetLoop flag a track receives.
 *
 * Build and run:
 *   g++ -std=c++17 -Wall -Wextra -I tests/audio_stub -I src/audio \
 *       -I src/wii-port tests/wii_audio_streaming_test.cpp \
 *       -o tests/build/wii_audio_streaming_test.exe
 *   tests/build/wii_audio_streaming_test.exe
 *
 * Checks:
 *   1. A cutscene track preloaded on stream 0 after a looping radio track is
 *      one-shot: the old stream-0 loop flag is cleared before the new track is
 *      prepared and started (matching the OAL/Miles preload behaviour).
 *   2. The same holds when the failed preload is retried, while an explicit
 *      SetLoop(true) after Preload still makes the preloaded track loop.
 *   3. A stale loop flag on stream 0 does not leak into preloads on streams
 *      1/2, and out-of-range stream/track calls remain no-ops.
 *   4. Normal Start() still honours the caller's loop flag and position, and
 *      a failed Start/Preload closes the stream.
 *   5. Decoder initialisation failure and shutdown/uninitialise ordering are
 *      reported cleanly.
 *   6. A valid length cache round-trips without opening decoders; legacy v1
 *      caches, corrupted length bytes, corrupted trailing bytes and truncated
 *      caches are rejected, and a rejected load never leaves partially loaded
 *      lengths active (GetLength rescans through the decoder instead).
 *   7. A cache write publishes a completed temporary file atomically: a
 *      write/flush/fsync/close/rename failure leaves an existing cache file
 *      byte-for-byte untouched, removes the temporary file and reports failure.
 *   8. Music stream volume applies the user-track boost setting (64 = 2x,
 *      32 = 1.5x) to non-effect streams and pan splitting, while effects
 *      streams keep the unchanged effects/128 formulas.
 */
#define AUDIO_WII
#define WII_AUDIO_DEBUG

#include <assert.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <map>
#include <string>
#include <vector>

/* Minimal common.h surface for this host test.  The engine's common.h pulls
 * in RenderWare and the rest of the engine; WiiAudioStreaming only needs the
 * fixed-width aliases and booleans used by sampman.h and audio_enums.h.
 * Defining the guard keeps the engine header (when -I src/core is present)
 * from pulling in RenderWare. */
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

#include "crossplatform.h"
#include "wii-port/WiiLog.h"
#include "wii-port/WiiTrace.h"
#include "WiiAudioDecoder.h"
#include "WiiAudioStream.h"

#ifndef WII_AUDIO_STREAMING_SOURCE
#define WII_AUDIO_STREAMING_SOURCE "../src/audio/WiiAudioStreaming.cpp"
#endif

/* Cache-writer fault injection: the production source is included with its
 * stdio file operations mapped to local wrappers so the tests can simulate an
 * SD write/flush/sync/close/rename failure and observe whether a completed
 * temporary file is atomically published to the final cache path.  The macros
 * are removed immediately after the include; all test helpers below use the
 * real stdio functions. */
static int g_cacheIoWriteCalls;
static int g_cacheIoFlushCalls;
static int g_cacheIoFsyncCalls;
static int g_cacheIoCloseCalls;
static int g_cacheIoRenameCalls;
static int g_cacheIoRemoveCalls;
static int g_cacheIoFailWriteOnCall;
static bool g_cacheIoFailFlush;
static bool g_cacheIoFailFsync;
static bool g_cacheIoFailClose;
static bool g_cacheIoFailRename;
static bool g_cacheIoFailRemove;
static std::vector<std::string> g_cacheIoWritePaths;
static std::vector<std::string> g_cacheIoRenameFrom;
static std::vector<std::string> g_cacheIoRenameTo;

static FILE *testCacheIoFopen(const char *path, const char *mode);
static size_t testCacheIoFwrite(const void *ptr, size_t size, size_t nmemb,
                                FILE *stream);
static int testCacheIoFflush(FILE *stream);
static int testCacheIoFsync(int fd);
static int testCacheIoFclose(FILE *stream);
static int testCacheIoRename(const char *from, const char *to);
static int testCacheIoRemove(const char *path);

#define fopen testCacheIoFopen
#define fwrite testCacheIoFwrite
#define fflush testCacheIoFflush
#define fsync testCacheIoFsync
#define fclose testCacheIoFclose
#define rename testCacheIoRename
#define remove testCacheIoRemove

#include WII_AUDIO_STREAMING_SOURCE

#undef fopen
#undef fwrite
#undef fflush
#undef fsync
#undef fclose
#undef rename
#undef remove

#ifndef WII_SFXCACHE_SOURCE
#define WII_SFXCACHE_SOURCE "../src/audio/WiiSfxCache.cpp"
#endif
#include WII_SFXCACHE_SOURCE

static FILE *
testCacheIoFopen(const char *path, const char *mode)
{
	if(mode != 0 && (strchr(mode, 'w') != 0 || strchr(mode, 'a') != 0 ||
	                 strchr(mode, '+') != 0))
		g_cacheIoWritePaths.push_back(path != 0 ? path : "");
	return fopen(path, mode);
}

static size_t
testCacheIoFwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream)
{
	g_cacheIoWriteCalls++;
	if(g_cacheIoFailWriteOnCall > 0 &&
	   g_cacheIoWriteCalls == g_cacheIoFailWriteOnCall){
		/* Model a short write (disk full/error): write all but one element. */
		size_t partial = nmemb > 0 ? nmemb - 1 : 0;
		if(partial > 0 && size > 0)
			fwrite(ptr, size, partial, stream);
		return partial;
	}
	return fwrite(ptr, size, nmemb, stream);
}

static int
testCacheIoFflush(FILE *stream)
{
	g_cacheIoFlushCalls++;
	int result = fflush(stream);
	return g_cacheIoFailFlush ? EOF : result;
}

static int
testCacheIoFsync(int fd)
{
	g_cacheIoFsyncCalls++;
	int result = fsync(fd);
	return g_cacheIoFailFsync ? -1 : result;
}

static int
testCacheIoFclose(FILE *stream)
{
	g_cacheIoCloseCalls++;
	int result = fclose(stream);
	return g_cacheIoFailClose ? EOF : result;
}

static int
testCacheIoRename(const char *from, const char *to)
{
	g_cacheIoRenameCalls++;
	g_cacheIoRenameFrom.push_back(from != 0 ? from : "");
	g_cacheIoRenameTo.push_back(to != 0 ? to : "");
	if(g_cacheIoFailRename)
		return -1;
	return rename(from, to);
}

static int
testCacheIoRemove(const char *path)
{
	g_cacheIoRemoveCalls++;
	if(g_cacheIoFailRemove)
		return -1;
	return remove(path);
}

static void
resetCacheIo(void)
{
	g_cacheIoWriteCalls = 0;
	g_cacheIoFlushCalls = 0;
	g_cacheIoFsyncCalls = 0;
	g_cacheIoCloseCalls = 0;
	g_cacheIoRenameCalls = 0;
	g_cacheIoRemoveCalls = 0;
	g_cacheIoFailWriteOnCall = 0;
	g_cacheIoFailFlush = false;
	g_cacheIoFailFsync = false;
	g_cacheIoFailClose = false;
	g_cacheIoFailRename = false;
	g_cacheIoFailRemove = false;
	g_cacheIoWritePaths.clear();
	g_cacheIoRenameFrom.clear();
	g_cacheIoRenameTo.clear();
}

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

static int g_logCount = 0;
static int g_traceCount = 0;

void wiiLog(const char *format, ...)
{
	(void)format;
	g_logCount++;
}

void WiiTraceReport(const char *format, ...)
{
	(void)format;
	g_traceCount++;
}

extern "C" void DCFlushRange(void *start, uint32_t length)
{
	(void)start;
	(void)length;
}

/* ----------------------------------------------------------- fake decoder --- */

static int g_decoderInitCalls = 0;
static int g_decoderTerminateCalls = 0;
static int g_decoderCreateCalls = 0;
static int g_liveDecoders = 0;
static bool g_failDecoderInit = false;
static uint32 g_fakeLengths[TOTAL_STREAMED_SOUNDS];
static const char *g_cachePath = "revc84-test-no-cache/wii_sound.cache";
static uint32_t g_musicBoostVolume = 0;

uint32_t
WiiAudioMusicBoostVolume(void)
{
	return g_musicBoostVolume;
}

bool InitialiseWiiAudioDecoders()
{
	g_decoderInitCalls++;
	return !g_failDecoderInit;
}

void TerminateWiiAudioDecoders()
{
	g_decoderTerminateCalls++;
}

class FakeLengthDecoder : public WiiAudioDecoder
{
public:
	explicit FakeLengthDecoder(uint32_t length) : m_length(length)
	{
		g_liveDecoders++;
	}
	~FakeLengthDecoder() { g_liveDecoders--; }
	bool Open(const char *path) { (void)path; return true; }
	void Close() {}
	uint32_t Decode(void *buffer, uint32_t capacity)
	{
		(void)buffer;
		(void)capacity;
		return 0;
	}
	bool Seek(uint32_t milliseconds) { (void)milliseconds; return true; }
	uint32_t Tell() const { return 0; }
	uint32_t GetLength() const { return m_length; }
	uint32_t GetSampleRate() const { return 32000; }
	uint32_t GetChannels() const { return 2; }
	WiiPcmByteOrder GetByteOrder() const { return WII_PCM_LITTLE_ENDIAN; }

private:
	uint32_t m_length;
};

static int
firstTrackForPath(const char *path)
{
	if(path == 0)
		return -1;
	for(int i = 0; i < TOTAL_STREAMED_SOUNDS; i++)
		if(strcmp(path, StreamedNameTable[i]) == 0)
			return i;
	return -1;
}

static uint32
fakeLengthForTrack(int track)
{
	int index = firstTrackForPath(StreamedNameTable[track]);
	return index >= 0 ? g_fakeLengths[index] : 0;
}

WiiAudioDecoder *CreateWiiAudioDecoder(const char *path, bool trace)
{
	(void)trace;
	g_decoderCreateCalls++;
	int index = firstTrackForPath(path);
	return new FakeLengthDecoder(index >= 0 ? g_fakeLengths[index] : 0);
}

const char *WiiUserCachePath(const char *relative)
{
	(void)relative;
	return g_cachePath;
}

/* ------------------------------------------------------ fake stream state --- */

struct FakeStreamState
{
	int index;
	bool initialised;
	bool open;
	bool prepared;
	bool playing;
	bool paused;
	bool loop;
	int openCalls;
	int prepareCalls;
	int startCalls;
	int closeCalls;
	int shutdownCalls;
	int setLoopCalls;
	int loopTrueCalls;
	int loopFalseCalls;
	int serviceCalls;
	uint32_t preparePosition;
	uint32_t position;
	uint32_t length;
	uint32_t leftVolume;
	uint32_t rightVolume;
	std::string path;
	std::vector<std::string> calls;

	FakeStreamState()
	 : index(-1), initialised(false), open(false), prepared(false),
	   playing(false), paused(false), loop(false), openCalls(0),
	   prepareCalls(0), startCalls(0), closeCalls(0), shutdownCalls(0),
	   setLoopCalls(0), loopTrueCalls(0), loopFalseCalls(0),
	   serviceCalls(0), preparePosition(0), position(0), length(1234),
	   leftVolume(0), rightVolume(0)
	{
	}
};

static std::map<const WiiAudioStream*, FakeStreamState> g_states;
static FakeStreamState *g_streams[MAX_STREAMS];
static bool g_failOpen[MAX_STREAMS];
static bool g_failPrepare[MAX_STREAMS];
static bool g_failStart[MAX_STREAMS];

static void
resetGlobals(void)
{
	g_logCount = 0;
	g_traceCount = 0;
	g_decoderInitCalls = 0;
	g_decoderTerminateCalls = 0;
	g_decoderCreateCalls = 0;
	g_liveDecoders = 0;
	g_failDecoderInit = false;
	g_cachePath = "revc84-test-no-cache/wii_sound.cache";
	g_musicBoostVolume = 0;
	resetCacheIo();
	for(int i = 0; i < TOTAL_STREAMED_SOUNDS; i++)
		g_fakeLengths[i] = 0;
	g_states.clear();
	for(int i = 0; i < MAX_STREAMS; i++) {
		g_streams[i] = 0;
		g_failOpen[i] = false;
		g_failPrepare[i] = false;
		g_failStart[i] = false;
	}
}

static FakeStreamState *
fakeState(int stream)
{
	return stream >= 0 && stream < MAX_STREAMS ? g_streams[stream] : 0;
}

static FakeStreamState &
lookupState(const WiiAudioStream *stream)
{
	return g_states[stream];
}

/* Out-of-line definitions for the WiiAudioStream methods used by
 * WiiAudioStreaming.  The real stream is covered by wii_audio_test.cpp; here
 * it only records calls and honours the failure switches above. */
WiiAudioStream::WiiAudioStream()
{
	g_states[this] = FakeStreamState();
}

WiiAudioStream::~WiiAudioStream()
{
	g_states.erase(this);
}

bool
WiiAudioStream::Initialise(int32_t voice)
{
	FakeStreamState &s = lookupState(this);
	s.index = (int)voice;
	s.initialised = true;
	if(s.index >= 0 && s.index < MAX_STREAMS)
		g_streams[s.index] = &s;
	s.calls.push_back("init");
	return true;
}

void
WiiAudioStream::Shutdown()
{
	FakeStreamState &s = lookupState(this);
	s.shutdownCalls++;
	s.initialised = false;
	s.open = false;
	s.prepared = false;
	s.playing = false;
	s.paused = false;
	s.calls.push_back("shutdown");
}

bool
WiiAudioStream::Open(const char *path)
{
	FakeStreamState &s = lookupState(this);
	s.openCalls++;
	s.path = path != 0 ? path : "";
	s.calls.push_back("open");
	if(s.index >= 0 && s.index < MAX_STREAMS && g_failOpen[s.index])
		return false;
	s.open = true;
	s.prepared = false;
	s.playing = false;
	s.paused = false;
	return true;
}

void
WiiAudioStream::Close()
{
	FakeStreamState &s = lookupState(this);
	s.closeCalls++;
	s.calls.push_back("close");
	s.open = false;
	s.prepared = false;
	s.playing = false;
	s.paused = false;
}

bool
WiiAudioStream::Prepare(uint32_t milliseconds)
{
	FakeStreamState &s = lookupState(this);
	s.prepareCalls++;
	s.preparePosition = milliseconds;
	s.calls.push_back("prepare");
	if(s.index >= 0 && s.index < MAX_STREAMS && g_failPrepare[s.index])
		return false;
	s.prepared = true;
	s.playing = false;
	s.paused = false;
	return true;
}

bool
WiiAudioStream::StartPrepared()
{
	FakeStreamState &s = lookupState(this);
	s.startCalls++;
	s.calls.push_back("start");
	if(s.index >= 0 && s.index < MAX_STREAMS && g_failStart[s.index])
		return false;
	s.playing = true;
	return true;
}

void
WiiAudioStream::Pause(bool pause)
{
	FakeStreamState &s = lookupState(this);
	s.paused = pause;
	s.calls.push_back(pause ? "pause" : "resume");
}

void
WiiAudioStream::Service()
{
	FakeStreamState &s = lookupState(this);
	s.serviceCalls++;
}

void
WiiAudioStream::SetLoop(bool loop)
{
	FakeStreamState &s = lookupState(this);
	s.setLoopCalls++;
	s.loop = loop;
	if(loop)
		s.loopTrueCalls++;
	else
		s.loopFalseCalls++;
	s.calls.push_back(loop ? "loop:1" : "loop:0");
}

void
WiiAudioStream::SetVolume(uint32_t left, uint32_t right)
{
	FakeStreamState &s = lookupState(this);
	s.leftVolume = left;
	s.rightVolume = right;
}

uint32_t
WiiAudioStream::GetPosition() const
{
	return lookupState(this).position;
}

uint32_t
WiiAudioStream::GetLength() const
{
	return lookupState(this).length;
}

/* --------------------------------------------------------------- scenarios --- */

static void
scenario_cutscene_preload_after_looping_radio(void)
{
	resetGlobals();
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise failed");
		CHECK(g_decoderInitCalls == 1, "decoder init calls=%d",
		      g_decoderInitCalls);
		FakeStreamState *s0 = fakeState(0);
		CHECK(s0 != 0 && s0->initialised, "stream 0 not initialised");
		CHECK(fakeState(1) != 0 && fakeState(1)->initialised,
		      "stream 1 not initialised");
		CHECK(fakeState(2) != 0 && fakeState(2)->initialised,
		      "stream 2 not initialised");

		/* Radio station: the game enables loop then starts the track. */
		streaming.SetLoop(true, 0);
		CHECK(s0->loop, "SetLoop(true) did not reach stream 0");
		int opensBefore = s0->openCalls;
		CHECK(streaming.Start(STREAMED_SOUND_RADIO_WILD, 0, 0),
		      "radio Start failed");
		CHECK(s0->openCalls == opensBefore + 1, "radio open calls=%d",
		      s0->openCalls);
		CHECK(s0->open && s0->prepared && s0->playing,
		      "radio stream state open=%d prepared=%d playing=%d",
		      s0->open, s0->prepared, s0->playing);
		CHECK(s0->loop, "radio stream not looped");
		CHECK(s0->loopTrueCalls == 2 && s0->loopFalseCalls == 0,
		      "radio loop calls true=%d false=%d",
		      s0->loopTrueCalls, s0->loopFalseCalls);
		CHECK(s0->preparePosition == 0, "radio prepare pos=%u",
		      s0->preparePosition);

		/* Cutscene begins: ChangeMusicMode stops the radio, then
		 * PreloadCutSceneMusic calls PreloadStreamedFile (stream 0) and
		 * later StartPreloadedStreamedFile. */
		streaming.Stop(0);
		CHECK(!s0->open && !s0->playing, "radio Stop left open/playing");
		CHECK(s0->closeCalls == 1, "radio close calls=%d",
		      s0->closeCalls);

		int trueBefore = s0->loopTrueCalls;
		int falseBefore = s0->loopFalseCalls;
		streaming.Preload(STREAMED_SOUND_CUTSCENE_ASS_1, 0);
		CHECK(s0->open && s0->prepared && !s0->playing,
		      "preload state open=%d prepared=%d playing=%d",
		      s0->open, s0->prepared, s0->playing);
		CHECK(s0->path == StreamedNameTable[STREAMED_SOUND_CUTSCENE_ASS_1],
		      "preload opened '%s'", s0->path.c_str());
		CHECK(!s0->loop,
		      "cutscene preload inherited stale stream-0 loop flag");
		CHECK(s0->loopFalseCalls == falseBefore + 1,
		      "preload did not apply loop=false falseCalls=%d",
		      s0->loopFalseCalls);
		CHECK(s0->loopTrueCalls == trueBefore,
		      "preload applied loop=true trueCalls=%d",
		      s0->loopTrueCalls);

		streaming.StartPreloaded(0);
		CHECK(s0->playing, "preloaded cutscene did not start");
		CHECK(!s0->loop, "cutscene preloaded stream started looping");
		CHECK(s0->startCalls == 2, "stream start calls=%d",
		      s0->startCalls);
		CHECK(s0->loopTrueCalls == trueBefore,
		      "StartPreloaded re-applied stale loop=true trueCalls=%d",
		      s0->loopTrueCalls);
		CHECK(s0->loopFalseCalls == falseBefore + 2,
		      "StartPreloaded loop=false calls=%d",
		      s0->loopFalseCalls);

		streaming.Service();
		CHECK(s0->serviceCalls == 1 &&
		      fakeState(1)->serviceCalls == 1 &&
		      fakeState(2)->serviceCalls == 1,
		      "Service calls %d/%d/%d", s0->serviceCalls,
		      fakeState(1)->serviceCalls, fakeState(2)->serviceCalls);
	}
	CHECK(g_decoderTerminateCalls == 1, "terminate calls=%d",
	      g_decoderTerminateCalls);
}

static void
scenario_preload_retry_and_explicit_loop(void)
{
	resetGlobals();
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise failed");
		FakeStreamState *s0 = fakeState(0);

		streaming.SetLoop(true, 0);
		CHECK(s0->loop, "SetLoop(true) not recorded");

		/* A failed preload still drops the old loop flag, so the retry
		 * cannot inherit it. */
		g_failOpen[0] = true;
		streaming.Preload(STREAMED_SOUND_CUTSCENE_ASS_1, 0);
		CHECK(!s0->open, "failed preload left stream open");
		CHECK(s0->closeCalls == 1, "failed preload close calls=%d",
		      s0->closeCalls);
		g_failOpen[0] = false;

		int trueBefore = s0->loopTrueCalls;
		streaming.Preload(STREAMED_SOUND_CUTSCENE_ASS_1, 0);
		CHECK(s0->open && s0->prepared && !s0->playing,
		      "retry preload state open=%d prepared=%d playing=%d",
		      s0->open, s0->prepared, s0->playing);
		CHECK(!s0->loop, "retried preload inherited stale loop flag");
		CHECK(s0->loopTrueCalls == trueBefore,
		      "retry preload re-applied loop=true");

		/* Explicitly requesting loop after Preload is still honoured. */
		streaming.SetLoop(true, 0);
		CHECK(s0->loop, "explicit SetLoop(true) after preload ignored");
		streaming.StartPreloaded(0);
		CHECK(s0->playing && s0->loop,
		      "explicitly looped preload did not start looped");
		CHECK(s0->loopTrueCalls == trueBefore + 2,
		      "explicit loop not passed once trueCalls=%d",
		      s0->loopTrueCalls);

		/* A failed prepare also closes and leaves the stream retryable
		 * as one-shot. */
		streaming.Stop(0);
		streaming.SetLoop(true, 0);
		g_failPrepare[0] = true;
		streaming.Preload(STREAMED_SOUND_ANNOUNCE_BRIDGE_OPEN, 0);
		CHECK(!s0->open, "failed prepare left stream open");
		g_failPrepare[0] = false;
		streaming.Preload(STREAMED_SOUND_ANNOUNCE_BRIDGE_OPEN, 0);
		CHECK(s0->open && s0->prepared && !s0->loop,
		      "preload after failed prepare loop=%d", s0->loop);
		streaming.StartPreloaded(0);
		CHECK(s0->playing && !s0->loop,
		      "preload after failed prepare not one-shot");
	}
}

static void
scenario_stream_isolation_and_bounds(void)
{
	resetGlobals();
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise failed");
		FakeStreamState *s0 = fakeState(0);
		FakeStreamState *s1 = fakeState(1);
		FakeStreamState *s2 = fakeState(2);

		/* Each stream's stale loop flag is cleared by that stream's own
		 * preload (including non-cutscene mission/announcement tracks) and
		 * preloading one stream does not disarm another stream's flag. */
		streaming.SetLoop(true, 0);
		streaming.SetLoop(true, 1);
		streaming.SetLoop(true, 2);
		CHECK(s0->loop && s1->loop && s2->loop,
		      "loop flags not set: %d/%d/%d",
		      s0->loop, s1->loop, s2->loop);
		streaming.Preload(STREAMED_SOUND_ANNOUNCE_BRIDGE_CLOSED, 1);
		CHECK(s1->open && s1->prepared && !s1->playing,
		      "stream 1 preload state open=%d prepared=%d playing=%d",
		      s1->open, s1->prepared, s1->playing);
		CHECK(!s1->loop, "stream 1 preload looped");
		CHECK(s1->loopFalseCalls == 1,
		      "stream 1 loop false calls=%d", s1->loopFalseCalls);
		CHECK(s0->loop && s2->loop,
		      "stream 1 preload cleared another stream: %d/%d",
		      s0->loop, s2->loop);
		streaming.Preload(STREAMED_SOUND_CUTSCENE_ASS_2, 2);
		CHECK(s2->open && s2->prepared && !s2->playing && !s2->loop,
		      "stream 2 preload state open=%d prepared=%d loop=%d",
		      s2->open, s2->prepared, s2->loop);
		CHECK(s0->loop, "stream 1/2 preload touched stream 0 loop");

		/* Stream 0's deferred loop flag must survive those preloads: a
		 * later Start on stream 0 still loops without a new SetLoop. */
		streaming.Start(STREAMED_SOUND_RADIO_WILD, 0, 0);
		CHECK(s0->playing && s0->loop,
		      "stream 0 loop lost after other preloads: playing=%d loop=%d",
		      s0->playing, s0->loop);
		streaming.Stop(0);

		/* Out-of-range stream and track calls are no-ops. */
		int s0OpenCalls = s0->openCalls;
		streaming.SetLoop(true, MAX_STREAMS);
		streaming.Preload(STREAMED_SOUND_CUTSCENE_ASS_1, MAX_STREAMS);
		streaming.StartPreloaded(MAX_STREAMS);
		streaming.Pause(true, MAX_STREAMS);
		streaming.Stop(MAX_STREAMS);
		CHECK(streaming.GetPosition(MAX_STREAMS) == 0,
		      "out-of-range GetPosition");
		CHECK(!streaming.IsPlaying(MAX_STREAMS),
		      "out-of-range IsPlaying");
		CHECK(s0->openCalls == s0OpenCalls,
		      "out-of-range calls touched stream 0 opens=%d",
		      s0->openCalls);
		CHECK(!streaming.Start((tTrack)TOTAL_STREAMED_SOUNDS, 0, 0),
		      "out-of-range track Start succeeded");
		CHECK(!streaming.Start(STREAMED_SOUND_RADIO_MP3_PLAYER, 0, 0),
		      "MP3 player track Start succeeded");
		CHECK(s0->openCalls == s0OpenCalls,
		      "rejected Start opened a stream");

		/* Pause/Stop/Service map to the selected stream only. */
		streaming.Pause(true, 1);
		CHECK(s1->paused && !s2->paused, "Pause routing mismatch");
		streaming.Stop(1);
		CHECK(!s1->open && s2->open, "Stop routing mismatch");
	}
}

static void
scenario_start_honours_loop_and_position(void)
{
	resetGlobals();
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise failed");
		FakeStreamState *s0 = fakeState(0);

		streaming.SetLoop(true, 0);
		CHECK(streaming.Start(STREAMED_SOUND_CITY_AMBIENT, 5000, 0),
		      "looped Start failed");
		CHECK(s0->preparePosition == 5000, "Start pos=%u",
		      s0->preparePosition);
		CHECK(s0->playing && s0->loop, "looped Start state playing=%d loop=%d",
		      s0->playing, s0->loop);
		streaming.Stop(0);

		streaming.SetLoop(false, 0);
		CHECK(streaming.Start(STREAMED_SOUND_CITY_AMBIENT, 0, 0),
		      "one-shot Start failed");
		CHECK(s0->playing && !s0->loop,
		      "one-shot Start state playing=%d loop=%d",
		      s0->playing, s0->loop);

		/* Failed Start closes the stream and clears open/prepared. */
		streaming.Stop(0);
		g_failStart[0] = true;
		CHECK(!streaming.Start(STREAMED_SOUND_CITY_AMBIENT, 0, 0),
		      "Start succeeded with failing StartPrepared");
		CHECK(!s0->open && !s0->playing, "failed Start left stream open");
		g_failStart[0] = false;
	}
}

static void
scenario_initialise_failure_and_shutdown(void)
{
	resetGlobals();
	g_failDecoderInit = true;
	{
		WiiAudioStreaming streaming;
		CHECK(!streaming.Initialise(100, 100, 100, 100),
		      "Initialise succeeded with failing decoder init");
		CHECK(g_decoderInitCalls == 1, "decoder init calls=%d",
		      g_decoderInitCalls);
		CHECK(fakeState(0) == 0, "stream 0 initialised after decoder failure");
		CHECK(!streaming.Start(STREAMED_SOUND_CITY_AMBIENT, 0, 0),
		      "Start succeeded after decoder init failure");
		CHECK(streaming.GetLength(STREAMED_SOUND_CITY_AMBIENT) == 0,
		      "GetLength non-zero after decoder init failure");
	}
	CHECK(g_decoderTerminateCalls == 0,
	      "terminate called after failed decoder init=%d",
	      g_decoderTerminateCalls);

	resetGlobals();
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise failed");
		CHECK(fakeState(0) != 0 && fakeState(1) != 0 &&
		      fakeState(2) != 0,
		      "streams not initialised");
	}
	CHECK(g_decoderTerminateCalls == 1,
	      "shutdown terminate calls=%d", g_decoderTerminateCalls);
}

static std::string
readTextFile(const char *path)
{
	std::string text;
	FILE *file = fopen(path, "rb");
	if(file == 0)
		return text;
	char block[256];
	size_t n;
	while((n = fread(block, 1, sizeof(block), file)) > 0)
		text.append(block, n);
	fclose(file);
	return text;
}

static void
scenario_music_boost_wiring(void)
{
	/* The production hook is defined in sampman_wii.cpp from the stored
	 * SampleManager setting and the MusicManager user-track/interruption
	 * condition; the streaming host test supplies its own stub above. */
	std::string source = readTextFile("src/audio/sampman_wii.cpp");
	CHECK(!source.empty(), "boost wiring: could not read sampman_wii.cpp");
	CHECK(source.find("#include \"MusicManager.h\"") != std::string::npos,
	      "boost wiring: MusicManager.h not included");
	CHECK(source.find("wiiAudioMP3BoostVolume = volume;") !=
	      std::string::npos,
	      "boost wiring: SetMP3BoostVolume does not update the hook state");
	CHECK(source.find("MusicManager.GetRadioInCar() == USERTRACK") !=
	      std::string::npos,
	      "boost wiring: user-track radio condition missing");
	CHECK(source.find("!MusicManager.CheckForMusicInterruptions()") !=
	      std::string::npos,
	      "boost wiring: music interruption guard missing");
	CHECK(source.find("return wiiAudioMP3BoostVolume;") !=
	      std::string::npos,
	      "boost wiring: active boost volume not returned");
}

static void
checkStreamVolume(const char *label, int index, uint32_t left, uint32_t right)
{
	FakeStreamState *state = fakeState(index);
	CHECK(state != 0, "%s: stream %d missing", label, index);
	CHECK(state != 0 && state->leftVolume == left &&
	      state->rightVolume == right,
	      "%s: stream %d volume=%u/%u want %u/%u", label, index,
	      state ? state->leftVolume : 0, state ? state->rightVolume : 0,
	      left, right);
}

static void
scenario_music_boost_volume(void)
{
	resetGlobals();
	g_musicBoostVolume = 64;
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(127, 127, 64, 127),
		      "boost: Initialise failed");

		/* Active boost 64 (1.0) doubles musicVolume 64 -> 128:
		 * 127*100*128>>14 = 99, then left/right * 2 = 198. */
		for(int i = 0; i < MAX_STREAMS; i++)
			checkStreamVolume("boost-active", i, 198, 198);

		/* Inactive boost returns the unchanged 127*100*64>>14 = 49
		 * volume, mapped to 98/98. */
		g_musicBoostVolume = 0;
		streaming.UpdateMusicVolume(127, 127, 64, 127);
		for(int i = 0; i < MAX_STREAMS; i++)
			checkStreamVolume("boost-inactive", i, 98, 98);

		/* Partial boost 32 (0.5): effective music 96,
		 * 127*100*96>>14 = 74, mapped to 148/148. */
		g_musicBoostVolume = 32;
		streaming.UpdateMusicVolume(127, 127, 64, 127);
		for(int i = 0; i < MAX_STREAMS; i++)
			checkStreamVolume("boost-half", i, 148, 148);

		/* A different musicVolume confirms the boost scales musicVolume:
		 * 32 + (32*32/64) = 48; 127*100*48>>14 = 37, mapped to 74/74. */
		streaming.UpdateMusicVolume(127, 127, 32, 127);
		for(int i = 0; i < MAX_STREAMS; i++)
			checkStreamVolume("boost-scaled", i, 74, 74);

		/* Effects streams keep their own formulas regardless of boost:
		 * stream 1/2 use 128*volume*effectsVolume (98 -> 198), other
		 * effects streams use effectsFade*volume*effectsVolume
		 * (98 -> 196). */
		g_musicBoostVolume = 64;
		streaming.SetVolumeAndPan(100, 63, true, 1, 127, 127, 64, 127);
		checkStreamVolume("effect-stream-1", 1, 198, 198);
		streaming.SetVolumeAndPan(100, 63, true, 0, 127, 127, 64, 127);
		checkStreamVolume("effect-stream-0", 0, 196, 196);

		/* Pan splitting happens after the boosted volume:
		 * pan=0 -> left 198/right 0, pan=127 -> left 0/right 198. */
		streaming.SetVolumeAndPan(100, 0, false, 2, 127, 127, 64, 127);
		checkStreamVolume("boost-pan-left", 2, 198, 0);
		streaming.SetVolumeAndPan(100, 127, false, 2, 127, 127, 64, 127);
		checkStreamVolume("boost-pan-right", 2, 0, 198);
	}
	CHECK(g_decoderTerminateCalls == 1,
	      "boost: terminate calls=%d", g_decoderTerminateCalls);
	resetGlobals();
}

static const char *TestCachePath = "revc84-test.wii_sound.cache";

static std::string
cacheTempPath(void)
{
	return std::string(TestCachePath) + ".tmp";
}

static bool
fileExists(const char *path)
{
	FILE *file = fopen(path, "rb");
	if(file == 0)
		return false;
	fclose(file);
	return true;
}

static void
appendU32(std::vector<uint8_t> &data, uint32 value)
{
	uint8_t bytes[sizeof(uint32)];
	memcpy(bytes, &value, sizeof(value));
	data.insert(data.end(), bytes, bytes + sizeof(bytes));
}

static bool
writeCacheFile(const std::vector<uint8_t> &data)
{
	FILE *file = fopen(TestCachePath, "wb");
	if(file == 0)
		return false;
	bool ok = data.empty() ||
	          fwrite(data.data(), 1, data.size(), file) == data.size();
	fclose(file);
	return ok;
}

static bool
readCacheFile(std::vector<uint8_t> &data)
{
	FILE *file = fopen(TestCachePath, "rb");
	if(file == 0)
		return false;
	uint8_t block[256];
	size_t n;
	while((n = fread(block, 1, sizeof(block), file)) > 0)
		data.insert(data.end(), block, block + n);
	fclose(file);
	return true;
}

static void
fillFakeLengths(uint32 base)
{
	for(int i = 0; i < TOTAL_STREAMED_SOUNDS; i++)
		g_fakeLengths[i] = base + (uint32)i;
}

static void
removeCacheFiles(void)
{
	remove(TestCachePath);
	std::string temp = cacheTempPath();
	remove(temp.c_str());
}

static void
setupCacheWriter(uint32 base)
{
	resetGlobals();
	g_cachePath = TestCachePath;
	removeCacheFiles();
	fillFakeLengths(base);
}

static void
prepareCacheReader(uint32 base)
{
	resetGlobals();
	g_cachePath = TestCachePath;
	fillFakeLengths(base);
}

static bool
generateValidCache(uint32 base)
{
	setupCacheWriter(base);
	bool ok = false;
	{
		WiiAudioStreaming streaming;
		ok = streaming.Initialise(100, 100, 100, 100);
		for(int i = 0; ok && i < TOTAL_STREAMED_SOUNDS; i++) {
			if(streaming.GetLength((tTrack)i) != fakeLengthForTrack(i))
				ok = false;
		}
	}
	FILE *file = fopen(TestCachePath, "rb");
	if(file == 0)
		ok = false;
	else
		fclose(file);
	return ok && g_liveDecoders == 0;
}

static void
scenario_cache_roundtrip_and_length_corruption(void)
{
	CHECK(generateValidCache(2000),
	      "failed to generate a valid length cache");
	CHECK(g_decoderCreateCalls == TOTAL_STREAMED_SOUNDS,
	      "cache generation decoder calls=%d", g_decoderCreateCalls);

	/* A valid cache is loaded without opening any decoder. */
	prepareCacheReader(7000);
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise with valid cache failed");
		CHECK(g_decoderCreateCalls == 0,
		      "valid cache opened %d decoders", g_decoderCreateCalls);
		CHECK(streaming.GetLength(STREAMED_SOUND_RADIO_WILD) == 2000,
		      "valid cache first length=%u",
		      streaming.GetLength(STREAMED_SOUND_RADIO_WILD));
		CHECK(streaming.GetLength((tTrack)(TOTAL_STREAMED_SOUNDS - 1)) ==
		      2000u + (uint32)(TOTAL_STREAMED_SOUNDS - 1),
		      "valid cache last length=%u",
		      streaming.GetLength((tTrack)(TOTAL_STREAMED_SOUNDS - 1)));
		CHECK(g_decoderCreateCalls == 0,
		      "valid cache decoded lengths=%d", g_decoderCreateCalls);
	}

	/* Flipping one byte of the first cached length must reject the cache
	 * and make GetLength decode/rescan instead of returning garbage. */
	CHECK(generateValidCache(2000),
	      "failed to regenerate valid cache for corruption test");
	{
		std::vector<uint8_t> data;
		CHECK(readCacheFile(data), "could not read generated cache");
		const size_t firstLength = sizeof(LengthCacheMagic) + 2 * sizeof(uint32);
		CHECK(data.size() > firstLength + sizeof(uint32),
		      "generated cache too small=%u", (unsigned)data.size());
		if(data.size() > firstLength)
			data[firstLength] ^= 0x01;
		CHECK(writeCacheFile(data), "could not write corrupted cache");
	}
	prepareCacheReader(9000);
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise with corrupt length cache failed");
		CHECK(streaming.GetLength(STREAMED_SOUND_RADIO_WILD) == 9000,
		      "corrupt length cache returned cached length=%u",
		      streaming.GetLength(STREAMED_SOUND_RADIO_WILD));
		CHECK(g_decoderCreateCalls == 1,
		      "corrupt length cache did not rescan (decoders=%d)",
		      g_decoderCreateCalls);
	}
	CHECK(g_liveDecoders == 0, "live decoders after corrupt cache=%d",
	      g_liveDecoders);
	remove(TestCachePath);
}

static void
scenario_cache_trailing_byte_and_truncation(void)
{
	/* A corrupt trailing byte (checksum in the checked format; last length
	 * byte in an unchecked cache) must also reject the entire cache. */
	CHECK(generateValidCache(3000),
	      "failed to generate cache for trailing-byte test");
	{
		std::vector<uint8_t> data;
		CHECK(readCacheFile(data), "could not read generated cache");
		CHECK(!data.empty(), "generated cache empty");
		if(!data.empty())
			data[data.size() - 1] ^= 0x01;
		CHECK(writeCacheFile(data), "could not write trailing-byte cache");
	}
	prepareCacheReader(10000);
	{
		const tTrack last = (tTrack)(TOTAL_STREAMED_SOUNDS - 1);
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise with trailing-byte cache failed");
		CHECK(streaming.GetLength(last) ==
		      10000u + (uint32)(TOTAL_STREAMED_SOUNDS - 1),
		      "trailing-byte cache returned cached length=%u",
		      streaming.GetLength(last));
		CHECK(g_decoderCreateCalls == 1,
		      "trailing-byte cache did not rescan (decoders=%d)",
		      g_decoderCreateCalls);
	}

	/* A byte in the last cached length must also be covered by validation
	 * (the checksum must cover every length, not just a prefix). */
	CHECK(generateValidCache(3500),
	      "failed to generate cache for last-length corruption test");
	{
		std::vector<uint8_t> data;
		CHECK(readCacheFile(data), "could not read generated cache");
		const size_t lastLength = sizeof(LengthCacheMagic) + 2 * sizeof(uint32) +
		                          (TOTAL_STREAMED_SOUNDS - 1) * sizeof(uint32);
		CHECK(data.size() > lastLength, "generated cache too small for last length");
		if(data.size() > lastLength)
			data[lastLength] ^= 0x01;
		CHECK(writeCacheFile(data), "could not write last-length cache");
	}
	prepareCacheReader(10500);
	{
		const tTrack last = (tTrack)(TOTAL_STREAMED_SOUNDS - 1);
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise with last-length cache failed");
		CHECK(streaming.GetLength(last) ==
		      10500u + (uint32)(TOTAL_STREAMED_SOUNDS - 1),
		      "last-length cache returned cached length=%u",
		      streaming.GetLength(last));
		CHECK(g_decoderCreateCalls == 1,
		      "last-length cache did not rescan (decoders=%d)",
		      g_decoderCreateCalls);
	}

	/* A truncated cache must not leave its already-read prefix in
	 * m_lengths when LoadLengthCache rejects it. */
	CHECK(generateValidCache(4000),
	      "failed to generate cache for truncation test");
	{
		std::vector<uint8_t> data;
		CHECK(readCacheFile(data), "could not read generated cache");
		const size_t partial = sizeof(LengthCacheMagic) + 2 * sizeof(uint32) +
		                       2 * sizeof(uint32);
		CHECK(data.size() > partial, "generated cache too small to truncate");
		if(data.size() > partial)
			data.resize(partial);
		CHECK(writeCacheFile(data), "could not write truncated cache");
	}
	prepareCacheReader(11000);
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise with truncated cache failed");
		CHECK(streaming.GetLength(STREAMED_SOUND_RADIO_WILD) == 11000,
		      "truncated cache returned partial length=%u",
		      streaming.GetLength(STREAMED_SOUND_RADIO_WILD));
		CHECK(g_decoderCreateCalls == 1,
		      "truncated cache did not rescan (decoders=%d)",
		      g_decoderCreateCalls);
	}
	CHECK(g_liveDecoders == 0, "live decoders after cache tests=%d",
	      g_liveDecoders);
	remove(TestCachePath);
}

static std::vector<uint8_t>
sentinelCacheBytes(void)
{
	const char text[] = "previous-cache-must-survive";
	std::vector<uint8_t> data;
	for(size_t i = 0; i < sizeof(text) - 1; i++)
		data.push_back((uint8_t)text[i]);
	return data;
}

static bool
writePathsMention(const char *path)
{
	for(size_t i = 0; i < g_cacheIoWritePaths.size(); i++)
		if(g_cacheIoWritePaths[i] == path)
			return true;
	return false;
}

static void
checkFailedCacheWrite(const char *kind, uint32 base,
                      int failWriteOnCall, bool failFlush, bool failFsync,
                      bool failClose, bool failRename)
{
	std::vector<uint8_t> sentinel = sentinelCacheBytes();
	std::string temp = cacheTempPath();

	resetGlobals();
	g_cachePath = TestCachePath;
	removeCacheFiles();
	CHECK(writeCacheFile(sentinel),
	      "%s: could not write sentinel cache", kind);
	fillFakeLengths(base);

	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "%s: Initialise failed", kind);
		CHECK(g_cacheIoRenameCalls == 0,
		      "%s: load-only Initialise renamed a file", kind);

		g_cacheIoFailWriteOnCall = failWriteOnCall;
		g_cacheIoFailFlush = failFlush;
		g_cacheIoFailFsync = failFsync;
		g_cacheIoFailClose = failClose;
		g_cacheIoFailRename = failRename;

		bool lengthsOk = true;
		for(int i = 0; i < TOTAL_STREAMED_SOUNDS; i++){
			if(streaming.GetLength((tTrack)i) != fakeLengthForTrack(i)){
				lengthsOk = false;
				break;
			}
		}
		CHECK(lengthsOk, "%s: resolved lengths not returned after failed write",
		      kind);
	}

	std::vector<uint8_t> after;
	bool readBack = readCacheFile(after);
	CHECK(readBack, "%s: existing cache file disappeared", kind);
	CHECK(after == sentinel,
	      "%s: failed write changed existing cache bytes (got %u, want %u)",
	      kind, (unsigned)after.size(), (unsigned)sentinel.size());
	CHECK(!fileExists(temp.c_str()),
	      "%s: temporary cache file was left behind", kind);
	CHECK(writePathsMention(temp.c_str()),
	      "%s: cache write did not target temporary path %s", kind,
	      temp.c_str());
	CHECK(!writePathsMention(TestCachePath),
	      "%s: cache write targeted final path directly", kind);
	if(failRename)
		CHECK(g_cacheIoRenameCalls == 1,
		      "%s: rename calls=%d want 1", kind, g_cacheIoRenameCalls);
	else
		CHECK(g_cacheIoRenameCalls == 0,
		      "%s: rename calls=%d want 0", kind, g_cacheIoRenameCalls);
	CHECK(g_liveDecoders == 0, "%s: live decoders=%d", kind, g_liveDecoders);
	removeCacheFiles();
}

static void
scenario_cache_atomic_publish(void)
{
	std::vector<uint8_t> sentinel = sentinelCacheBytes();
	std::string temp = cacheTempPath();

	/* A successful write goes to the temporary path and is renamed to the
	 * final cache only after flush/fsync/close succeed. */
	resetGlobals();
	g_cachePath = TestCachePath;
	removeCacheFiles();
	CHECK(writeCacheFile(sentinel),
	      "atomic publish: could not write sentinel cache");
	/* A stale temp file from an interrupted earlier write must be replaced,
	 * not appended to when the next cache is published. */
	{
		FILE *stale = fopen(temp.c_str(), "wb");
		CHECK(stale != 0, "atomic publish: could not create stale temp");
		if(stale != 0){
			fwrite("stale-temp", 1, 10, stale);
			fclose(stale);
		}
	}
	fillFakeLengths(2000);

	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "atomic publish: Initialise failed");
		bool lengthsOk = true;
		for(int i = 0; i < TOTAL_STREAMED_SOUNDS; i++){
			if(streaming.GetLength((tTrack)i) != fakeLengthForTrack(i)){
				lengthsOk = false;
				break;
			}
		}
		CHECK(lengthsOk, "atomic publish: GetLength mismatch");
	}
	CHECK(g_cacheIoWriteCalls == 5,
	      "atomic publish: fwrite calls=%d want 5", g_cacheIoWriteCalls);
	CHECK(g_cacheIoFlushCalls == 1,
	      "atomic publish: fflush calls=%d want 1", g_cacheIoFlushCalls);
	CHECK(g_cacheIoFsyncCalls == 1,
	      "atomic publish: fsync calls=%d want 1", g_cacheIoFsyncCalls);
	CHECK(g_cacheIoCloseCalls == 2,
	      "atomic publish: fclose calls=%d want 2", g_cacheIoCloseCalls);
	CHECK(g_cacheIoRenameCalls == 1,
	      "atomic publish: rename calls=%d want 1", g_cacheIoRenameCalls);
	if(g_cacheIoRenameCalls == 1){
		CHECK(g_cacheIoRenameFrom[0] == temp,
		      "atomic publish: rename from '%s' want '%s'",
		      g_cacheIoRenameFrom[0].c_str(), temp.c_str());
		CHECK(g_cacheIoRenameTo[0] == TestCachePath,
		      "atomic publish: rename to '%s' want '%s'",
		      g_cacheIoRenameTo[0].c_str(), TestCachePath);
	}
	CHECK(writePathsMention(temp.c_str()),
	      "atomic publish: write did not target temporary path %s",
	      temp.c_str());
	CHECK(!writePathsMention(TestCachePath),
	      "atomic publish: write targeted final path directly");
	CHECK(!fileExists(temp.c_str()),
	      "atomic publish: temporary cache remained after rename");

	/* The published final file is a complete valid checksummed cache. */
	prepareCacheReader(7000);
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "atomic publish: reload of published cache failed");
		CHECK(g_decoderCreateCalls == 0,
		      "atomic publish: published cache opened %d decoders",
		      g_decoderCreateCalls);
		CHECK(streaming.GetLength(STREAMED_SOUND_RADIO_WILD) == 2000,
		      "atomic publish: first length=%u",
		      streaming.GetLength(STREAMED_SOUND_RADIO_WILD));
		CHECK(streaming.GetLength((tTrack)(TOTAL_STREAMED_SOUNDS - 1)) ==
		      2000u + (uint32)(TOTAL_STREAMED_SOUNDS - 1),
		      "atomic publish: last length=%u",
		      streaming.GetLength((tTrack)(TOTAL_STREAMED_SOUNDS - 1)));
	}
	CHECK(g_liveDecoders == 0, "atomic publish: live decoders=%d",
	      g_liveDecoders);
	removeCacheFiles();
}

static void
scenario_cache_write_failures_are_atomic(void)
{
	checkFailedCacheWrite("fwrite-fail", 2100, 5, false, false, false, false);
	checkFailedCacheWrite("fflush-fail", 2200, 0, true, false, false, false);
	checkFailedCacheWrite("fsync-fail", 2300, 0, false, true, false, false);
	checkFailedCacheWrite("fclose-fail", 2400, 0, false, false, true, false);
	checkFailedCacheWrite("rename-fail", 2500, 0, false, false, false, true);
}

static void
scenario_cache_legacy_version_rejected(void)
{
	resetGlobals();
	g_cachePath = TestCachePath;
	remove(TestCachePath);
	std::vector<uint8_t> data;
	for(size_t i = 0; i < sizeof(LengthCacheMagic); i++)
		data.push_back((uint8_t)LengthCacheMagic[i]);
	appendU32(data, 1); /* old unchecked cache format */
	appendU32(data, TOTAL_STREAMED_SOUNDS);
	for(int i = 0; i < TOTAL_STREAMED_SOUNDS; i++)
		appendU32(data, 5000u + (uint32)i);
	CHECK(writeCacheFile(data), "could not write legacy cache");

	prepareCacheReader(12000);
	{
		WiiAudioStreaming streaming;
		CHECK(streaming.Initialise(100, 100, 100, 100),
		      "Initialise with legacy cache failed");
		CHECK(streaming.GetLength(STREAMED_SOUND_RADIO_WILD) == 12000,
		      "legacy unchecked cache returned cached length=%u",
		      streaming.GetLength(STREAMED_SOUND_RADIO_WILD));
		CHECK(g_decoderCreateCalls == 1,
		      "legacy cache did not rescan (decoders=%d)",
		      g_decoderCreateCalls);
	}
	remove(TestCachePath);
}

/* ------------------------------------- save failure detection (REVC-86) --- */
/* PCSave.cpp and FileMgr.cpp are included whole with their stdio operations
 * mapped to local wrappers so the tests can simulate a short write, a write
 * error indicator, a close failure and a missing save directory.  The macros
 * are removed immediately after each include; all test helpers below use the
 * real stdio functions. */
static int g_saveIoFopenCalls;
static int g_saveIoWriteCalls;
static int g_saveIoCloseCalls;
static int g_saveIoFailWriteOnCall;
static bool g_saveIoFailWriteSetsError;
static bool g_saveIoFailWriteReturnsFull;
static bool g_saveIoErrorFlag;
static bool g_saveIoFailClose;
static int g_saveIoReadCalls;
static int g_saveIoFailReadShortOnCall;
static int g_saveIoFputcCalls;
static int g_saveIoFailFputcOnCall;
static bool g_saveIoFailFputcSetsError;

static FILE *testSaveIoFopen(const char *path, const char *mode);
static size_t testSaveIoFwrite(const void *ptr, size_t size, size_t nmemb,
                               FILE *stream);
static size_t testSaveIoFread(void *ptr, size_t size, size_t nmemb,
                              FILE *stream);
static int testSaveIoFputc(int c, FILE *stream);
static int testSaveIoFclose(FILE *stream);
static int testSaveIoFeof(FILE *stream);
static int testSaveIoFerror(FILE *stream);

static char *
testFileMgrCasePath(const char *path, bool)
{
	size_t length = strlen(path);
	char *copy = (char*)malloc(length + 1);
	if(copy != 0)
		memcpy(copy, path, length + 1);
	return copy;
}

static void
testFileMgrDebug(const char *, ...)
{
}

#define casepath testFileMgrCasePath
#define debug testFileMgrDebug
#define fopen testSaveIoFopen
#define fwrite testSaveIoFwrite
#define fread testSaveIoFread
#define fputc testSaveIoFputc
#define fclose testSaveIoFclose
#define feof testSaveIoFeof
#define ferror testSaveIoFerror

#ifndef WII_FILEMGR_SOURCE
#define WII_FILEMGR_SOURCE "../src/core/FileMgr.cpp"
#endif
#include WII_FILEMGR_SOURCE

#undef fopen
#undef fwrite
#undef fread
#undef fputc
#undef fclose
#undef feof
#undef ferror
#undef casepath
#undef debug

static FILE *
testSaveIoFopen(const char *path, const char *mode)
{
	g_saveIoFopenCalls++;
	return fopen(path, mode);
}

static size_t
testSaveIoFwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream)
{
	g_saveIoWriteCalls++;
	if(g_saveIoFailWriteOnCall > 0 &&
	   g_saveIoWriteCalls == g_saveIoFailWriteOnCall){
		if(g_saveIoFailWriteReturnsFull){
			if(g_saveIoFailWriteSetsError)
				g_saveIoErrorFlag = true;
			return fwrite(ptr, size, nmemb, stream);
		}
		size_t partial = nmemb > 0 ? nmemb - 1 : 0;
		if(partial > 0 && size > 0)
			fwrite(ptr, size, partial, stream);
		if(g_saveIoFailWriteSetsError)
			g_saveIoErrorFlag = true;
		return partial;
	}
	return fwrite(ptr, size, nmemb, stream);
}

static size_t
testSaveIoFread(void *ptr, size_t size, size_t nmemb, FILE *stream)
{
	g_saveIoReadCalls++;
	if(g_saveIoFailReadShortOnCall > 0 &&
	   g_saveIoReadCalls == g_saveIoFailReadShortOnCall){
		size_t partial = nmemb > 0 ? nmemb - 1 : 0;
		if(partial > 0 && size > 0)
			fread(ptr, size, partial, stream);
		return partial;
	}
	return fread(ptr, size, nmemb, stream);
}

static int
testSaveIoFputc(int c, FILE *stream)
{
	g_saveIoFputcCalls++;
	if(g_saveIoFailFputcOnCall > 0 &&
	   g_saveIoFputcCalls == g_saveIoFailFputcOnCall){
		if(g_saveIoFailFputcSetsError)
			g_saveIoErrorFlag = true;
		return EOF;
	}
	return fputc(c, stream);
}

static int
testSaveIoFclose(FILE *stream)
{
	g_saveIoCloseCalls++;
	int result = fclose(stream);
	if(g_saveIoFailClose){
		g_saveIoFailClose = false;
		return EOF;
	}
	return result;
}

static int
testSaveIoFeof(FILE *stream)
{
	return feof(stream);
}

static int
testSaveIoFerror(FILE *stream)
{
	return g_saveIoErrorFlag ? 1 : ferror(stream);
}

/* Minimal engine surface required by PCSave.cpp. */
struct SYSTEMTIME
{
	unsigned short wYear;
	unsigned short wMonth;
	unsigned short wDayOfWeek;
	unsigned short wDay;
	unsigned short wHour;
	unsigned short wMinute;
	unsigned short wSecond;
	unsigned short wMilliseconds;
};

#ifndef MAX_PATH
#define MAX_PATH 260
#endif

static int g_saveDeleteCalls;
static bool g_saveDeleteFail;
static char g_saveDeleteLastPath[260];

static int
DeleteFile(const char *path)
{
	g_saveDeleteCalls++;
	if(path == 0){
		g_saveDeleteLastPath[0] = '\0';
		return -1;
	}
	snprintf(g_saveDeleteLastPath, sizeof(g_saveDeleteLastPath), "%s", path);
	if(g_saveDeleteFail)
		return -1;
	return remove(path);
}

#define __GTA_GAME_H__
enum eLevelName
{
	LEVEL_IGNORE = -1,
	LEVEL_GENERIC = 0,
	LEVEL_BEACH,
	LEVEL_MAINLAND,
	NUM_LEVELS
};

#ifndef WII_PCSAVE_SOURCE
#define WII_PCSAVE_SOURCE "../src/save/PCSave.cpp"
#endif
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-overflow"
#endif
#include WII_PCSAVE_SOURCE
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

/* Globals and link stubs referenced by PCSave.cpp but owned by other engine
 * translation units. */
char DefaultPCSaveFileName[260];
char ValidSaveName[260];
char LoadFileName[256];
wchar SlotFileName[SAVE_SLOT_COUNT][260];
wchar SlotSaveDate[SAVE_SLOT_COUNT][70];
int CheckSum;
eLevelName m_LevelToLoad = LEVEL_GENERIC;
int Slots[SAVE_SLOT_COUNT];
bool b_FoundRecentSavedGameWantToLoad;
bool JustLoadedDontFadeInYet;
bool StillToFadeOut;
uint32 TimeStartedCountingForFade;
uint32 TimeToStayFadedBeforeFadeOut = 1750;
char SaveFileNameJustSaved[260];

static int g_saveGenericMode;
static int g_saveGenericCalls;
static int g_saveBeforeSaveCalls;
static int g_saveCheckCorruptCalls;
static unsigned g_saveCheckCorruptMask;
static int g_saveCheckCorruptSlot;
static char g_saveCheckCorruptPath[260];

CText TheText;

wchar *
CText::Get(const char *key)
{
	(void)key;
	static wchar empty[8] = { 0 };
	return empty;
}

void
CMessages::InsertNumberInString(wchar *src, int32 n1, int32 n2, int32 n3,
                                int32 n4, int32 n5, int32 n6, wchar *dst)
{
	(void)src;
	(void)n1;
	(void)n2;
	(void)n3;
	(void)n4;
	(void)n5;
	(void)n6;
	if(dst != 0)
		dst[0] = 0;
}

void
AsciiToUnicode(const char *src, wchar *dst)
{
	(void)src;
	if(dst != 0)
		dst[0] = 0;
}

char *
UnicodeToAsciiForSaveLoad(wchar *src)
{
	(void)src;
	static char month[4] = "JAN";
	return month;
}

const char *
_psGetUserFilesFolder()
{
	return "";
}

int
align4bytes(int32 size)
{
	return (size + 3) & ~3;
}

void
DoGameSpecificStuffBeforeSave()
{
	g_saveBeforeSaveCalls++;
}

void
MakeValidSaveName(int32 slot)
{
	size_t maxBase = sizeof(ValidSaveName) - 16;
	size_t baseLength = strlen(DefaultPCSaveFileName);
	if(baseLength > maxBase)
		baseLength = maxBase;
	memcpy(ValidSaveName, DefaultPCSaveFileName, baseLength);
	snprintf(ValidSaveName + baseLength, sizeof(ValidSaveName) - baseLength,
	         "%i.b", (int)(slot + 1));
}

bool
CheckDataNotCorrupt(int32 slot, char *name)
{
	g_saveCheckCorruptCalls++;
	g_saveCheckCorruptSlot = slot;
	if(name != 0)
		snprintf(g_saveCheckCorruptPath, sizeof(g_saveCheckCorruptPath), "%s",
		         name);
	else
		g_saveCheckCorruptPath[0] = '\0';
	if(slot >= 0 && slot < 32 &&
	   (g_saveCheckCorruptMask & (1u << slot)) != 0)
		return true;
	return false;
}

bool
GenericSave(int file)
{
	g_saveGenericCalls++;
	if(g_saveGenericMode == 1){
		CFileMgr::Write(file, "PART", 4);
		PcSaveHelper.nErrorCode = SAVESTATUS_ERR_SAVE_WRITE;
		return false;
	}
	CFileMgr::Write(file, "GTAVC_SAVE_TEST", 15);
	return true;
}

static void
resetSaveIo(void)
{
	g_saveIoFopenCalls = 0;
	g_saveIoWriteCalls = 0;
	g_saveIoReadCalls = 0;
	g_saveIoFailReadShortOnCall = 0;
	g_saveIoFputcCalls = 0;
	g_saveIoFailFputcOnCall = 0;
	g_saveIoFailFputcSetsError = false;
	g_saveIoCloseCalls = 0;
	g_saveIoFailWriteOnCall = 0;
	g_saveIoFailWriteSetsError = false;
	g_saveIoFailWriteReturnsFull = false;
	g_saveIoErrorFlag = false;
	g_saveIoFailClose = false;
	g_saveDeleteCalls = 0;
	g_saveDeleteFail = false;
	g_saveDeleteLastPath[0] = '\0';
	g_saveCheckCorruptCalls = 0;
	g_saveCheckCorruptMask = 0;
	g_saveCheckCorruptSlot = -1;
	g_saveCheckCorruptPath[0] = '\0';
}

static bool
fileHasBytes(const char *path, size_t expected)
{
	FILE *file = fopen(path, "rb");
	if(file == 0)
		return false;
	fseek(file, 0, SEEK_END);
	long length = ftell(file);
	fclose(file);
	return length == (long)expected;
}

static void
scenario_filemgr_read_write_error_detection(void)
{
	const char *readPath = "revc86-save-test-read.b";
	const char *normalPath = "revc86-save-test-normal.b";
	const char *errorPath = "revc86-save-test-error.b";
	const char *shortWritePath = "revc87-save-test-short.b";
	remove(readPath);
	remove(normalPath);
	remove(errorPath);
	remove(shortWritePath);

	FILE *fixture = fopen(readPath, "wb");
	CHECK(fixture != 0, "filemgr: could not create read fixture");
	if(fixture != 0){
		fwrite("AB", 1, 2, fixture);
		fclose(fixture);
	}
	resetSaveIo();
	int fd = CFileMgr::OpenFile(readPath, "rb");
	CHECK(fd > 0, "filemgr: open read fixture failed fd=%d", fd);
	if(fd > 0){
		char buffer[4] = { 0, 0, 0, 0 };
		size_t got = CFileMgr::Read(fd, buffer, sizeof(buffer));
		CHECK(got == 2, "filemgr: short read got=%u want 2", (unsigned)got);
		CHECK(CFileMgr::GetErrorReadWrite(fd) != 0,
		      "filemgr: EOF/short read was not reported as an error");
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "filemgr: close read fixture failed");
	}
	remove(readPath);

	resetSaveIo();
	fd = CFileMgr::OpenFile(normalPath, "wb");
	CHECK(fd > 0, "filemgr: open normal write failed fd=%d", fd);
	if(fd > 0){
		CHECK(CFileMgr::Write(fd, "DATA", 4) == 4,
		      "filemgr: clean write returned short count");
		CHECK(CFileMgr::GetErrorReadWrite(fd) == 0,
		      "filemgr: clean write reported an error");
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "filemgr: close normal write failed");
	}
	remove(normalPath);

	resetSaveIo();
	fd = CFileMgr::OpenFile(errorPath, "wb");
	CHECK(fd > 0, "filemgr: open error write failed fd=%d", fd);
	if(fd > 0){
		g_saveIoFailWriteOnCall = 1;
		g_saveIoFailWriteSetsError = true;
		size_t wrote = CFileMgr::Write(fd, "DATA", 4);
		CHECK(wrote < 4, "filemgr: simulated write failure wrote=%u",
		      (unsigned)wrote);
		CHECK(CFileMgr::GetErrorReadWrite(fd) != 0,
		      "filemgr: write error indicator was not reported");
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "filemgr: close error write failed");
	}
	remove(errorPath);

	/* A short write whose stdio ferror indicator stays clear must still be
	 * remembered as a write error, because GenericSave checks only
	 * GetErrorReadWrite after its checksum write. */
	resetSaveIo();
	fd = CFileMgr::OpenFile(shortWritePath, "wb");
	CHECK(fd > 0, "filemgr: open short write failed fd=%d", fd);
	if(fd > 0){
		g_saveIoFailWriteOnCall = 1;
		g_saveIoFailWriteSetsError = false;
		g_saveIoFailWriteReturnsFull = false;
		size_t wrote = CFileMgr::Write(fd, "DATA", 4);
		CHECK(wrote == 3, "filemgr: short write wrote=%u want 3",
		      (unsigned)wrote);
		CHECK(CFileMgr::GetErrorReadWrite(fd) != 0,
		      "filemgr: short write without ferror was not remembered");
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "filemgr: close short write failed");
	}
	remove(shortWritePath);

	/* Reopening the slot clears the remembered write error. */
	resetSaveIo();
	fd = CFileMgr::OpenFile(shortWritePath, "wb");
	CHECK(fd > 0, "filemgr: reopen after short write failed fd=%d", fd);
	if(fd > 0){
		CHECK(CFileMgr::Write(fd, "DATA", 4) == 4,
		      "filemgr: clean write after reopen was short");
		CHECK(CFileMgr::GetErrorReadWrite(fd) == 0,
		      "filemgr: write error survived reopen");
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "filemgr: close reopen write failed");
	}
	remove(shortWritePath);
}

static void
scenario_filemgr_text_write_error_detection(void)
{
	const char *path = "revc90-filemgr-text-write.txt";
	remove(path);

	/* Clean text-mode writes still translate LF to CRLF. */
	resetSaveIo();
	int fd = CFileMgr::OpenFile(path, "w");
	CHECK(fd > 0, "filemgr text: open clean write failed fd=%d", fd);
	if(fd > 0){
		size_t wrote = CFileMgr::Write(fd, "A\nB", 3);
		CHECK(wrote == 3,
		      "filemgr text: clean write wrote=%u want 3",
		      (unsigned)wrote);
		CHECK(CFileMgr::GetErrorReadWrite(fd) == 0,
		      "filemgr text: clean write reported an error");
		CHECK(g_saveIoFputcCalls == 4,
		      "filemgr text: clean write fputc calls=%d want 4",
		      g_saveIoFputcCalls);
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "filemgr text: close clean write failed");
	}
	CHECK(fileHasBytes(path, 4),
	      "filemgr text: clean write did not expand LF to CRLF");
	remove(path);

	/* A failed CR write in the LF expansion is reported, not ignored. */
	resetSaveIo();
	fd = CFileMgr::OpenFile(path, "w");
	CHECK(fd > 0, "filemgr text: open CR-failure write failed fd=%d", fd);
	if(fd > 0){
		g_saveIoFailFputcOnCall = 2;
		g_saveIoFailFputcSetsError = false;
		size_t wrote = CFileMgr::Write(fd, "A\nB", 3);
		CHECK(wrote == 1,
		      "filemgr text: CR-failure write wrote=%u want 1",
		      (unsigned)wrote);
		CHECK(CFileMgr::GetErrorReadWrite(fd) != 0,
		      "filemgr text: CR failure without ferror was not remembered");
		CHECK(g_saveIoFputcCalls == 2,
		      "filemgr text: CR-failure fputc calls=%d want 2",
		      g_saveIoFputcCalls);
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "filemgr text: close CR-failure write failed");
	}
	CHECK(fileHasBytes(path, 1),
	      "filemgr text: CR failure wrote extra bytes after failure");
	remove(path);

	/* A failed LF write after a successful CR also reports short/failed. */
	resetSaveIo();
	fd = CFileMgr::OpenFile(path, "w");
	CHECK(fd > 0, "filemgr text: open LF-failure write failed fd=%d", fd);
	if(fd > 0){
		g_saveIoFailFputcOnCall = 3;
		g_saveIoFailFputcSetsError = false;
		size_t wrote = CFileMgr::Write(fd, "A\nB", 3);
		CHECK(wrote == 1,
		      "filemgr text: LF-failure write wrote=%u want 1",
		      (unsigned)wrote);
		CHECK(CFileMgr::GetErrorReadWrite(fd) != 0,
		      "filemgr text: LF failure without ferror was not remembered");
		CHECK(g_saveIoFputcCalls == 3,
		      "filemgr text: LF-failure fputc calls=%d want 3",
		      g_saveIoFputcCalls);
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "filemgr text: close LF-failure write failed");
	}
	CHECK(fileHasBytes(path, 2),
	      "filemgr text: LF failure wrote extra bytes after failure");
	remove(path);

	/* Reopening the slot clears the remembered text write error. */
	resetSaveIo();
	fd = CFileMgr::OpenFile(path, "w");
	CHECK(fd > 0, "filemgr text: reopen after failure failed fd=%d", fd);
	if(fd > 0){
		CHECK(CFileMgr::Write(fd, "C", 1) == 1,
		      "filemgr text: clean write after reopen was short");
		CHECK(CFileMgr::GetErrorReadWrite(fd) == 0,
		      "filemgr text: write error survived reopen");
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "filemgr text: close reopen write failed");
	}
	CHECK(fileHasBytes(path, 1),
	      "filemgr text: reopen clean write bytes mismatch");
	remove(path);
}

static void
scenario_pcclass_save_routine_write_checks(void)
{
	const char *okPath = "revc86-save-routine-ok.b";
	const char *failPath = "revc86-save-routine-fail.b";
	uint8 data[8] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88 };
	remove(okPath);
	remove(failPath);

	resetSaveIo();
	int fd = CFileMgr::OpenFile(okPath, "wb");
	CHECK(fd > 0, "save routine: open failed fd=%d", fd);
	if(fd > 0){
		CheckSum = 0;
		PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
		bool ok = PcSaveHelper.PcClassSaveRoutine(fd, data, 3);
		CHECK(ok, "save routine: valid write returned false");
		CHECK(CheckSum == 173, "save routine: checksum=%d want 173",
		      CheckSum);
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "save routine: close failed");
	}
	CHECK(fileHasBytes(okPath, 8),
	      "save routine: valid write file size is not 8 bytes");
	remove(okPath);

	/* Short header write: only the Write return-count check can see this. */
	resetSaveIo();
	fd = CFileMgr::OpenFile(failPath, "wb");
	CHECK(fd > 0, "save routine: open header-fail failed fd=%d", fd);
	if(fd > 0){
		CheckSum = 0;
		strcpy(ValidSaveName, "revc86-save-header-check");
		PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
		g_saveIoFailWriteOnCall = 1;
		g_saveIoFailWriteSetsError = false;
		bool ok = PcSaveHelper.PcClassSaveRoutine(fd, data, 5);
		CHECK(!ok, "save routine: short header write was accepted");
		CHECK(PcSaveHelper.nErrorCode == SAVESTATUS_ERR_SAVE_WRITE,
		      "save routine: short header error code=%d want write",
		      (int)PcSaveHelper.nErrorCode);
		CHECK(strcmp(SaveFileNameJustSaved, ValidSaveName) == 0,
		      "save routine: failed header did not record save name");
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "save routine: close header-fail failed");
	}
	remove(failPath);

	/* Short data write: only the Write return-count check can see this. */
	resetSaveIo();
	fd = CFileMgr::OpenFile(failPath, "wb");
	CHECK(fd > 0, "save routine: open data-fail failed fd=%d", fd);
	if(fd > 0){
		CheckSum = 0;
		strcpy(ValidSaveName, "revc86-save-data-check");
		PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
		g_saveIoFailWriteOnCall = 2;
		g_saveIoFailWriteSetsError = false;
		bool ok = PcSaveHelper.PcClassSaveRoutine(fd, data, 5);
		CHECK(!ok, "save routine: short data write was accepted");
		CHECK(PcSaveHelper.nErrorCode == SAVESTATUS_ERR_SAVE_WRITE,
		      "save routine: short data error code=%d want write",
		      (int)PcSaveHelper.nErrorCode);
		CHECK(CFileMgr::CloseFile(fd) == 0,
		      "save routine: close data-fail failed");
	}
	remove(failPath);

	/* Full-count writes with the error indicator set: caught by
	 * GetErrorReadWrite in both header and data paths. */
	for(int failCall = 1; failCall <= 2; failCall++){
		resetSaveIo();
		fd = CFileMgr::OpenFile(failPath, "wb");
		CHECK(fd > 0, "save routine: open error-flag failed fd=%d", fd);
		if(fd > 0){
			CheckSum = 0;
			strcpy(ValidSaveName, "revc86-save-error-flag");
			PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
			g_saveIoFailWriteOnCall = failCall;
			g_saveIoFailWriteReturnsFull = true;
			g_saveIoFailWriteSetsError = true;
			bool ok = PcSaveHelper.PcClassSaveRoutine(fd, data, 5);
			CHECK(!ok,
			      "save routine: error indicator on write %d was accepted",
			      failCall);
			CHECK(PcSaveHelper.nErrorCode == SAVESTATUS_ERR_SAVE_WRITE,
			      "save routine: error-flag code=%d want write",
			      (int)PcSaveHelper.nErrorCode);
			CHECK(g_saveIoWriteCalls == failCall,
			      "save routine: error on write %d did not stop writes (calls=%d)",
			      failCall, g_saveIoWriteCalls);
			CHECK(CFileMgr::CloseFile(fd) == 0,
			      "save routine: close error-flag failed");
		}
		remove(failPath);
	}
}

static void
scenario_save_slot_failure_reporting(void)
{
	const char *base = "revc86-save-slot-GTAVCsf";
	const char *written = "revc86-save-slot-GTAVCsf1.b";
	remove(written);

	strcpy(DefaultPCSaveFileName, base);
	g_saveGenericMode = 0;
	g_saveGenericCalls = 0;
	g_saveBeforeSaveCalls = 0;
	resetSaveIo();
	int8 result = PcSaveHelper.SaveSlot(0);
	CHECK(result == 0, "save slot: success returned %d", (int)result);
	CHECK(PcSaveHelper.nErrorCode == SAVESTATUS_SUCCESSFUL,
	      "save slot: success error code=%d", (int)PcSaveHelper.nErrorCode);
	CHECK(g_saveGenericCalls == 1, "save slot: GenericSave calls=%d want 1",
	      g_saveGenericCalls);
	CHECK(g_saveBeforeSaveCalls == 1,
	      "save slot: before-save calls=%d want 1", g_saveBeforeSaveCalls);
	CHECK(g_saveIoCloseCalls == 1,
	      "save slot: success fclose calls=%d want 1", g_saveIoCloseCalls);
	CHECK(fileHasBytes(written, 15),
	      "save slot: saved file does not contain stub payload");
	remove(written);

	strcpy(DefaultPCSaveFileName, "revc86-save-missing-dir-86/GTAVCsf");
	g_saveGenericCalls = 0;
	g_saveBeforeSaveCalls = 0;
	resetSaveIo();
	result = PcSaveHelper.SaveSlot(0);
	CHECK(result != 0,
	      "save slot: create failure returned success (%d)", (int)result);
	CHECK(PcSaveHelper.nErrorCode == SAVESTATUS_ERR_SAVE_CREATE,
	      "save slot: create failure code=%d want create",
	      (int)PcSaveHelper.nErrorCode);
	CHECK(g_saveGenericCalls == 0,
	      "save slot: GenericSave called on create failure");
	CHECK(g_saveIoCloseCalls == 0,
	      "save slot: close called on create failure");

	strcpy(DefaultPCSaveFileName, base);
	remove(written);
	g_saveGenericMode = 1;
	g_saveGenericCalls = 0;
	g_saveBeforeSaveCalls = 0;
	resetSaveIo();
	result = PcSaveHelper.SaveSlot(0);
	CHECK(result != 0,
	      "save slot: GenericSave failure returned success (%d)",
	      (int)result);
	CHECK(PcSaveHelper.nErrorCode == SAVESTATUS_ERR_SAVE_WRITE,
	      "save slot: GenericSave failure code=%d want write",
	      (int)PcSaveHelper.nErrorCode);
	CHECK(g_saveIoCloseCalls == 1,
	      "save slot: GenericSave failure left file open (fclose=%d)",
	      g_saveIoCloseCalls);
	remove(written);

	g_saveGenericMode = 0;
	g_saveGenericCalls = 0;
	g_saveBeforeSaveCalls = 0;
	resetSaveIo();
	g_saveIoFailClose = true;
	result = PcSaveHelper.SaveSlot(0);
	CHECK(result != 0,
	      "save slot: close failure returned success (%d)", (int)result);
	CHECK(PcSaveHelper.nErrorCode == SAVESTATUS_ERR_SAVE_CLOSE,
	      "save slot: close failure code=%d want close",
	      (int)PcSaveHelper.nErrorCode);
	CHECK(g_saveGenericCalls == 1,
	      "save slot: close failure GenericSave calls=%d want 1",
	      g_saveGenericCalls);
	CHECK(g_saveIoCloseCalls == 1,
	      "save slot: close failure fclose calls=%d want 1",
	      g_saveIoCloseCalls);
	resetSaveIo();
	remove(written);
}

static void
scenario_save_slot_deletion_reporting(void)
{
	const char *base = "revc87-save-delete-GTAVCsf";
	const char *path = "revc87-save-delete-GTAVCsf1.b";
	remove(path);
	strcpy(DefaultPCSaveFileName, base);

	FILE *fixture = fopen(path, "wb");
	CHECK(fixture != 0, "delete slot: could not create success fixture");
	if(fixture != 0){
		fwrite("KEEP", 1, 4, fixture);
		fclose(fixture);
	}
	resetSaveIo();
	SlotSaveDate[0][0] = L'X';
	SlotSaveDate[0][1] = L'\0';
	PcSaveHelper.nErrorCode = SAVESTATUS_ERR_SAVE_WRITE;
	bool deleted = PcSaveHelper.DeleteSlot(0);
	CHECK(deleted, "delete slot: successful delete returned false");
	CHECK(PcSaveHelper.nErrorCode == SAVESTATUS_SUCCESSFUL,
	      "delete slot: success code=%d want success",
	      (int)PcSaveHelper.nErrorCode);
	CHECK(g_saveDeleteCalls == 1,
	      "delete slot: success DeleteFile calls=%d want 1",
	      g_saveDeleteCalls);
	CHECK(strcmp(g_saveDeleteLastPath, path) == 0,
	      "delete slot: success DeleteFile path=%s want %s",
	      g_saveDeleteLastPath, path);
	CHECK(SlotSaveDate[0][0] == 0,
	      "delete slot: success did not clear slot date");
	CHECK(!fileExists(path), "delete slot: success left file behind");
	remove(path);

	fixture = fopen(path, "wb");
	CHECK(fixture != 0, "delete slot: could not create failure fixture");
	if(fixture != 0){
		fwrite("KEEP", 1, 4, fixture);
		fclose(fixture);
	}
	resetSaveIo();
	g_saveDeleteFail = true;
	SlotSaveDate[0][0] = L'Y';
	SlotSaveDate[0][1] = L'\0';
	PcSaveHelper.nErrorCode = SAVESTATUS_SUCCESSFUL;
	deleted = PcSaveHelper.DeleteSlot(0);
	CHECK(!deleted, "delete slot: failed delete returned success");
	CHECK(PcSaveHelper.nErrorCode == SAVESTATUS_DELETEFAILED8,
	      "delete slot: failure code=%d want delete-failed",
	      (int)PcSaveHelper.nErrorCode);
	CHECK(g_saveDeleteCalls == 1,
	      "delete slot: failure DeleteFile calls=%d want 1",
	      g_saveDeleteCalls);
	CHECK(strcmp(g_saveDeleteLastPath, path) == 0,
	      "delete slot: failure DeleteFile path=%s want %s",
	      g_saveDeleteLastPath, path);
	CHECK(SlotSaveDate[0][0] == L'Y',
	      "delete slot: failed delete cleared slot date");
	CHECK(fileExists(path), "delete slot: failed delete removed fixture");
	resetSaveIo();
	remove(path);
}

struct SaveSlotHeaderFixture
{
	int size;
	wchar FileName[24];
	SYSTEMTIME SaveDateTime;
};

static void
initSaveSlotHeader(SaveSlotHeaderFixture &header, const wchar *name)
{
	memset(&header, 0, sizeof(header));
	header.size = 0x12345678;
	for(int i = 0; name[i] != 0 && i < 23; i++)
		header.FileName[i] = name[i];
	header.FileName[23] = 0;
	header.SaveDateTime.wYear = 2026;
	header.SaveDateTime.wMonth = 12;
	header.SaveDateTime.wDayOfWeek = 6;
	header.SaveDateTime.wDay = 26;
	header.SaveDateTime.wHour = 16;
	header.SaveDateTime.wMinute = 54;
	header.SaveDateTime.wSecond = 2;
	header.SaveDateTime.wMilliseconds = 0;
}

static bool
writeSaveSlotFixture(const char *path, const void *bytes, size_t length,
                     bool withTail)
{
	FILE *file = fopen(path, "wb");
	if(file == 0)
		return false;
	bool ok = fwrite(bytes, 1, length, file) == length;
	if(ok && withTail){
		const char tail[4] = { 'T', 'A', 'I', 'L' };
		ok = fwrite(tail, 1, sizeof(tail), file) == sizeof(tail);
	}
	if(fclose(file) != 0)
		ok = false;
	return ok;
}

static bool
wideEquals(const wchar *a, const wchar *b)
{
	while(*a != 0 && *a == *b){
		a++;
		b++;
	}
	return *a == *b;
}

static void
scenario_save_slot_probe_header_validation(void)
{
	static const wchar validName[] = {
		'R', 'E', 'V', 'C', '8', '9', ' ', 'S', 'A', 'V', 'E', 0
	};
	const char *prefix = "revc89-save-slot-GTAVCsf";
	char paths[SAVE_SLOT_COUNT][260];
	SaveSlotHeaderFixture header;

	snprintf(DefaultPCSaveFileName, sizeof(DefaultPCSaveFileName), "%s",
	         prefix);
	for(int i = 0; i < SAVE_SLOT_COUNT; i++){
		snprintf(paths[i], sizeof(paths[i]), "%s%d.b", prefix, i + 1);
		remove(paths[i]);
	}

	/* A complete header with a valid top line is still accepted. */
	initSaveSlotHeader(header, validName);
	resetSaveIo();
	g_saveCheckCorruptMask = 1u << 7;
	CHECK(writeSaveSlotFixture(paths[7], &header, sizeof(header), true),
	      "slot probe: could not create valid-header fixture");
	PcSaveHelper.PopulateSlotInfo();
	CHECK(Slots[7] == SLOT_OK,
	      "slot probe: valid header was not accepted (slot=%d)", Slots[7]);
	CHECK(wideEquals(SlotFileName[7], validName),
	      "slot probe: valid header name was not copied");
	CHECK(g_saveCheckCorruptCalls == 1,
	      "slot probe: valid header CheckDataNotCorrupt calls=%d want 1",
	      g_saveCheckCorruptCalls);
	CHECK(g_saveCheckCorruptSlot == 7,
	      "slot probe: valid header CheckDataNotCorrupt slot=%d want 7",
	      g_saveCheckCorruptSlot);
	CHECK(strcmp(g_saveCheckCorruptPath, paths[7]) == 0,
	      "slot probe: valid header CheckDataNotCorrupt path=%s want %s",
	      g_saveCheckCorruptPath, paths[7]);
	remove(paths[7]);

	/* A truncated header must not be accepted from uninitialised stack. */
	initSaveSlotHeader(header, validName);
	resetSaveIo();
	g_saveCheckCorruptMask = 1u << 0;
	CHECK(writeSaveSlotFixture(paths[0], &header, sizeof(header) - 1, false),
	      "slot probe: could not create short-header fixture");
	PcSaveHelper.PopulateSlotInfo();
	CHECK(Slots[0] == SLOT_CORRUPTED,
	      "slot probe: short header slot=%d want corrupted", Slots[0]);
	CHECK(SlotFileName[0][0] == 0,
	      "slot probe: short header populated a slot name");
	CHECK(g_saveCheckCorruptCalls == 0,
	      "slot probe: short header CheckDataNotCorrupt calls=%d want 0",
	      g_saveCheckCorruptCalls);
	remove(paths[0]);

	/* A short read whose EOF/error indicators stay clear is also rejected. */
	initSaveSlotHeader(header, validName);
	resetSaveIo();
	g_saveCheckCorruptMask = 1u << 3;
	CHECK(writeSaveSlotFixture(paths[3], &header, sizeof(header), true),
	      "slot probe: could not create injected-short-read fixture");
	g_saveIoFailReadShortOnCall = 1;
	PcSaveHelper.PopulateSlotInfo();
	CHECK(Slots[3] == SLOT_CORRUPTED,
	      "slot probe: injected short read slot=%d want corrupted", Slots[3]);
	CHECK(SlotFileName[3][0] == 0,
	      "slot probe: injected short read populated a slot name");
	CHECK(g_saveCheckCorruptCalls == 0,
	      "slot probe: injected short read CheckDataNotCorrupt calls=%d want 0",
	      g_saveCheckCorruptCalls);
	resetSaveIo();
	remove(paths[3]);

	/* A full header read with the FileMgr error flag set is rejected. */
	initSaveSlotHeader(header, validName);
	resetSaveIo();
	g_saveCheckCorruptMask = 1u << 1;
	CHECK(writeSaveSlotFixture(paths[1], &header, sizeof(header), true),
	      "slot probe: could not create read-error fixture");
	g_saveIoErrorFlag = true;
	PcSaveHelper.PopulateSlotInfo();
	g_saveIoErrorFlag = false;
	CHECK(Slots[1] == SLOT_CORRUPTED,
	      "slot probe: read-error header slot=%d want corrupted", Slots[1]);
	CHECK(SlotFileName[1][0] == 0,
	      "slot probe: read-error header populated a slot name");
	CHECK(g_saveCheckCorruptCalls == 0,
	      "slot probe: read-error header CheckDataNotCorrupt calls=%d want 0",
	      g_saveCheckCorruptCalls);
	resetSaveIo();
	remove(paths[1]);

	/* The explicit empty-file marker is still left empty. */
	memset(&header, 0, sizeof(header));
	memcpy(&header, TopLineEmptyFile, sizeof(TopLineEmptyFile) - 1);
	resetSaveIo();
	CHECK(writeSaveSlotFixture(paths[2], &header, sizeof(header), true),
	      "slot probe: could not create empty-marker fixture");
	PcSaveHelper.PopulateSlotInfo();
	CHECK(Slots[2] == SLOT_EMPTY,
	      "slot probe: empty marker slot=%d want empty", Slots[2]);
	CHECK(SlotFileName[2][0] == 0,
	      "slot probe: empty marker populated a slot name");
	CHECK(g_saveCheckCorruptCalls == 0,
	      "slot probe: empty marker CheckDataNotCorrupt calls=%d want 0",
	      g_saveCheckCorruptCalls);
	resetSaveIo();
	remove(paths[2]);

	for(int i = 0; i < SAVE_SLOT_COUNT; i++)
		remove(paths[i]);
	DefaultPCSaveFileName[0] = '\0';
}

static void
scenario_save_slot_probe_month_validation(void)
{
	static const wchar validName[] = {
		'R', 'E', 'V', 'C', '9', '1', ' ', 'S', 'A', 'V', 'E', 0
	};
	const char *prefix = "revc91-save-month-GTAVCsf";
	char paths[SAVE_SLOT_COUNT][260];
	SaveSlotHeaderFixture header;

	snprintf(DefaultPCSaveFileName, sizeof(DefaultPCSaveFileName), "%s",
	         prefix);
	for(int i = 0; i < SAVE_SLOT_COUNT; i++){
		snprintf(paths[i], sizeof(paths[i]), "%s%d.b", prefix, i + 1);
		remove(paths[i]);
	}

	/* Month 0 is outside the valid 1..12 range and must be rejected. */
	initSaveSlotHeader(header, validName);
	header.SaveDateTime.wMonth = 0;
	resetSaveIo();
	g_saveCheckCorruptMask = 1u << 4;
	CHECK(writeSaveSlotFixture(paths[4], &header, sizeof(header), true),
	      "slot month: could not create month-0 fixture");
	PcSaveHelper.PopulateSlotInfo();
	CHECK(Slots[4] == SLOT_CORRUPTED,
	      "slot month: month 0 slot=%d want corrupted", Slots[4]);
	CHECK(SlotFileName[4][0] == 0,
	      "slot month: month 0 populated a slot name");
	CHECK(g_saveCheckCorruptCalls == 0,
	      "slot month: month 0 CheckDataNotCorrupt calls=%d want 0",
	      g_saveCheckCorruptCalls);
	remove(paths[4]);

	/* Month 13 is outside the valid range and must be rejected. */
	initSaveSlotHeader(header, validName);
	header.SaveDateTime.wMonth = 13;
	resetSaveIo();
	g_saveCheckCorruptMask = 1u << 5;
	CHECK(writeSaveSlotFixture(paths[5], &header, sizeof(header), true),
	      "slot month: could not create month-13 fixture");
	PcSaveHelper.PopulateSlotInfo();
	CHECK(Slots[5] == SLOT_CORRUPTED,
	      "slot month: month 13 slot=%d want corrupted", Slots[5]);
	CHECK(SlotFileName[5][0] == 0,
	      "slot month: month 13 populated a slot name");
	CHECK(g_saveCheckCorruptCalls == 0,
	      "slot month: month 13 CheckDataNotCorrupt calls=%d want 0",
	      g_saveCheckCorruptCalls);
	remove(paths[5]);

	/* January (the lower valid bound) is still accepted. */
	initSaveSlotHeader(header, validName);
	header.SaveDateTime.wMonth = 1;
	resetSaveIo();
	g_saveCheckCorruptMask = 1u << 6;
	CHECK(writeSaveSlotFixture(paths[6], &header, sizeof(header), true),
	      "slot month: could not create January fixture");
	PcSaveHelper.PopulateSlotInfo();
	CHECK(Slots[6] == SLOT_OK,
	      "slot month: valid January was not accepted (slot=%d)", Slots[6]);
	CHECK(wideEquals(SlotFileName[6], validName),
	      "slot month: valid January name was not copied");
	CHECK(g_saveCheckCorruptCalls == 1,
	      "slot month: January CheckDataNotCorrupt calls=%d want 1",
	      g_saveCheckCorruptCalls);
	CHECK(g_saveCheckCorruptSlot == 6,
	      "slot month: January CheckDataNotCorrupt slot=%d want 6",
	      g_saveCheckCorruptSlot);
	remove(paths[6]);

	for(int i = 0; i < SAVE_SLOT_COUNT; i++)
		remove(paths[i]);
	DefaultPCSaveFileName[0] = '\0';
}

/* ------------------------------------ SFX cache LRU order (REVC-92) --- */
static const char *SfxCacheTestPath = "revc92-sfx-cache.bin";
static const uint32_t SfxCacheFixtureSize = 4096;

static uint8_t
sfxCachePatternByte(uint32_t position)
{
	return (uint8_t)((position * 37u + 11u) & 0xFFu);
}

static bool
writeSfxCacheFixture(void)
{
	FILE *file = fopen(SfxCacheTestPath, "wb");
	if(file == 0)
		return false;
	bool ok = true;
	for(uint32_t i = 0; i < SfxCacheFixtureSize; i++){
		if(fputc(sfxCachePatternByte(i), file) == EOF){
			ok = false;
			break;
		}
	}
	if(fclose(file) != 0)
		ok = false;
	return ok;
}

static bool
verifySfxCacheData(const uint8_t *data, uint32_t offset, uint32_t size)
{
	if(data == 0 || offset > SfxCacheFixtureSize ||
	   size > SfxCacheFixtureSize - offset)
		return false;
	for(uint32_t i = 0; i < size; i++)
		if(data[i] != sfxCachePatternByte(offset + i))
			return false;
	return true;
}

static void
scenario_sfx_cache_lru_order(void)
{
	CHECK(writeSfxCacheFixture(), "sfx cache: could not create fixture");
	FILE *file = fopen(SfxCacheTestPath, "rb");
	CHECK(file != 0, "sfx cache: could not open fixture");
	if(file == 0){
		remove(SfxCacheTestPath);
		return;
	}

	{
		WiiSfxCache cache;
		CHECK(!cache.Initialise(NULL, 4, 96),
		      "sfx cache: NULL file accepted");
		CHECK(!cache.Initialise(file, 0, 96),
		      "sfx cache: zero sample count accepted");
		CHECK(!cache.Initialise(file, 4, 31),
		      "sfx cache: under-32 budget accepted");
		CHECK(cache.Initialise(file, 5, 96),
		      "sfx cache: basic initialise failed");
		CHECK(cache.GetBudget() == 96,
		      "sfx cache: budget=%u want 96", cache.GetBudget());
		CHECK(cache.GetResidentBytes() == 0 && cache.GetHits() == 0 &&
		      cache.GetMisses() == 0 && cache.GetEvictions() == 0,
		      "sfx cache: initial counters not zero");

		const uint8_t *p0 = cache.Acquire(0, 0, 32);
		const uint8_t *p1 = cache.Acquire(1, 128, 32);
		const uint8_t *p2 = cache.Acquire(2, 256, 32);
		CHECK(verifySfxCacheData(p0, 0, 32) &&
		      verifySfxCacheData(p1, 128, 32) &&
		      verifySfxCacheData(p2, 256, 32),
		      "sfx cache: initial loads returned wrong bytes");
		CHECK(cache.GetResidentBytes() == 96 && cache.GetMisses() == 3 &&
		      cache.GetEvictions() == 0,
		      "sfx cache: initial resident=%u misses=%u evictions=%u",
		      cache.GetResidentBytes(), cache.GetMisses(),
		      cache.GetEvictions());

		/* Release 1 and 2 so they are evictable; sample 0 stays pinned. */
		cache.Release(1);
		cache.Release(2);

		/* Touching sample 0 makes sample 1 the oldest unpinned entry. */
		CHECK(cache.Acquire(0, 0, 32) == p0,
		      "sfx cache: resident hit returned a different pointer");
		CHECK(cache.GetHits() == 1,
		      "sfx cache: hit count=%u want 1", cache.GetHits());
		const uint8_t *p3 = cache.Acquire(3, 384, 32);
		CHECK(verifySfxCacheData(p3, 384, 32),
		      "sfx cache: eviction load returned wrong bytes");
		CHECK(cache.GetEvictions() == 1 && cache.GetResidentBytes() == 96,
		      "sfx cache: first eviction count=%u resident=%u",
		      cache.GetEvictions(), cache.GetResidentBytes());

		cache.Release(0);
		cache.Release(0);
		const uint8_t *p4 = cache.Acquire(4, 512, 32);
		CHECK(verifySfxCacheData(p4, 512, 32),
		      "sfx cache: second eviction load returned wrong bytes");
		CHECK(cache.GetEvictions() == 2 && cache.GetMisses() == 5 &&
		      cache.GetHits() == 1 && cache.GetResidentBytes() == 96,
		      "sfx cache: second eviction hits=%u misses=%u evictions=%u "
		      "resident=%u", cache.GetHits(), cache.GetMisses(),
		      cache.GetEvictions(), cache.GetResidentBytes());

		/* Order after the loads is [0,3,4].  Touch 0 then 3 so all three
		 * resident entries are pinned and the head is pinned. */
		CHECK(cache.Acquire(0, 0, 32) == p0,
		      "sfx cache: sample 0 lost after eviction of sample 2");
		CHECK(cache.Acquire(3, 384, 32) == p3,
		      "sfx cache: sample 3 lost after eviction of sample 2");
		CHECK(cache.Acquire(1, 128, 32) == NULL,
		      "sfx cache: evicted a pinned entry");
		CHECK(cache.GetResidentBytes() == 96 && cache.GetMisses() == 5 &&
		      cache.GetEvictions() == 2,
		      "sfx cache: all-pinned miss changed state resident=%u "
		      "misses=%u evictions=%u", cache.GetResidentBytes(),
		      cache.GetMisses(), cache.GetEvictions());

		/* Unpin 0 and 3 but keep 4 pinned.  Order is [4,0,3], so the next
		 * miss must skip pinned head 4 and evict 0. */
		cache.Release(0);
		cache.Release(0);
		cache.Release(3);
		cache.Release(3);
		const uint8_t *p1b = cache.Acquire(1, 128, 32);
		CHECK(verifySfxCacheData(p1b, 128, 32),
		      "sfx cache: reload after pinned-head skip failed");
		CHECK(cache.GetEvictions() == 3 && cache.GetMisses() == 6 &&
		      cache.GetResidentBytes() == 96,
		      "sfx cache: pinned-head skip evictions=%u misses=%u "
		      "resident=%u", cache.GetEvictions(), cache.GetMisses(),
		      cache.GetResidentBytes());

		/* Evicting the head must unlink it cleanly for subsequent order. */
		cache.Release(4);
		cache.Release(3);
		const uint8_t *p2b = cache.Acquire(2, 256, 32);
		CHECK(verifySfxCacheData(p2b, 256, 32),
		      "sfx cache: reload after pinned head unpinned failed");
		CHECK(cache.GetEvictions() == 4 && cache.GetMisses() == 7,
		      "sfx cache: next eviction=%u misses=%u",
		      cache.GetEvictions(), cache.GetMisses());
		cache.Release(1);
		const uint8_t *p0b = cache.Acquire(0, 0, 32);
		CHECK(verifySfxCacheData(p0b, 0, 32),
		      "sfx cache: later eviction returned wrong bytes");
		CHECK(cache.GetEvictions() == 5 && cache.GetMisses() == 8 &&
		      cache.GetResidentBytes() == 96,
		      "sfx cache: later eviction=%u misses=%u resident=%u",
		      cache.GetEvictions(), cache.GetMisses(),
		      cache.GetResidentBytes());

		cache.Shutdown();
		CHECK(cache.GetBudget() == 0 && cache.GetResidentBytes() == 0 &&
		      cache.GetHits() == 0 && cache.GetMisses() == 0 &&
		      cache.GetEvictions() == 0,
		      "sfx cache: shutdown did not reset counters");
		CHECK(cache.Acquire(0, 0, 32) == NULL,
		      "sfx cache: acquire after shutdown succeeded");

		/* Reinitialise and verify a mismatched-size hit still updates LRU
		 * order: sample 0 is oldest, a mismatched Acquire returns NULL but
		 * moves 0 to the newest position, so the next miss evicts 1. */
		CHECK(cache.Initialise(file, 4, 96),
		      "sfx cache: second initialise failed");
		const uint8_t *q0 = cache.Acquire(0, 0, 32);
		const uint8_t *q1 = cache.Acquire(1, 128, 32);
		const uint8_t *q2 = cache.Acquire(2, 256, 32);
		CHECK(verifySfxCacheData(q0, 0, 32) &&
		      verifySfxCacheData(q1, 128, 32) &&
		      verifySfxCacheData(q2, 256, 32),
		      "sfx cache: second initialise loads failed");
		cache.Release(0);
		cache.Release(1);
		cache.Release(2);
		CHECK(cache.Acquire(0, 0, 64) == NULL,
		      "sfx cache: mismatched size returned data");
		CHECK(cache.GetHits() == 0 && cache.GetMisses() == 3,
		      "sfx cache: mismatched size changed counts hits=%u misses=%u",
		      cache.GetHits(), cache.GetMisses());
		const uint8_t *q3 = cache.Acquire(3, 384, 32);
		CHECK(verifySfxCacheData(q3, 384, 32),
		      "sfx cache: post-mismatch eviction returned wrong bytes");
		CHECK(cache.GetEvictions() == 1 && cache.GetMisses() == 4,
		      "sfx cache: post-mismatch evictions=%u misses=%u",
		      cache.GetEvictions(), cache.GetMisses());
		CHECK(cache.Acquire(0, 0, 32) == q0,
		      "sfx cache: mismatch touch did not keep sample 0 resident "
		      "(evictions=%u misses=%u)", cache.GetEvictions(),
		      cache.GetMisses());
		CHECK(cache.GetHits() == 1,
		      "sfx cache: post-mismatch hit count=%u want 1",
		      cache.GetHits());
	}
	fclose(file);
	remove(SfxCacheTestPath);
}

static uint32_t
sfxCacheNextRandom(uint32_t &state)
{
	state ^= state << 13;
	state ^= state >> 17;
	state ^= state << 5;
	return state;
}

static void
scenario_sfx_cache_lru_differential(void)
{
	CHECK(writeSfxCacheFixture(),
	      "sfx cache differential: could not create fixture");
	FILE *file = fopen(SfxCacheTestPath, "rb");
	CHECK(file != 0, "sfx cache differential: could not open fixture");
	if(file == 0){
		remove(SfxCacheTestPath);
		return;
	}

	const uint32_t sampleCount = 12;
	const uint32_t budget = 192;
	const uint32_t sizes[sampleCount] = {
		32, 64, 32, 96, 32, 64, 16, 48, 32, 64, 16, 80
	};
	struct ReferenceEntry
	{
		bool resident;
		uint32_t allocationSize;
		uint32_t dataSize;
		uint32_t offset;
		uint32_t lastUse;
		uint32_t pins;
	};
	ReferenceEntry reference[sampleCount] = {};
	uint32_t referenceSerial = 0;
	uint32_t referenceHits = 0;
	uint32_t referenceMisses = 0;
	uint32_t referenceEvictions = 0;
	uint32_t referenceResident = 0;

	auto referenceRelease = [&](uint32_t sample){
		if(reference[sample].pins > 0)
			reference[sample].pins--;
	};
	auto referenceEvict = [&]() -> bool {
		int victim = -1;
		uint32_t victimAge = 0;
		for(uint32_t i = 0; i < sampleCount; i++){
			ReferenceEntry &entry = reference[i];
			if(!entry.resident || entry.pins != 0)
				continue;
			uint32_t age = referenceSerial - entry.lastUse;
			if(victim < 0 || age > victimAge){
				victim = (int)i;
				victimAge = age;
			}
		}
		if(victim < 0)
			return false;
		referenceResident -= reference[victim].allocationSize;
		memset(&reference[victim], 0, sizeof(reference[victim]));
		referenceEvictions++;
		return true;
	};
	auto referenceAcquire = [&](uint32_t sample, uint32_t offset,
	                            uint32_t size) -> bool {
		if(sample >= sampleCount || size == 0)
			return false;
		ReferenceEntry &entry = reference[sample];
		entry.lastUse = ++referenceSerial;
		if(entry.resident){
			if(entry.dataSize != size)
				return false;
			entry.pins++;
			referenceHits++;
			return true;
		}
		uint32_t allocationSize = (size + 31u) & ~31u;
		if(allocationSize > budget)
			return false;
		while(referenceResident > budget - allocationSize)
			if(!referenceEvict())
				return false;
		entry.resident = true;
		entry.allocationSize = allocationSize;
		entry.dataSize = size;
		entry.offset = offset;
		entry.pins = 1;
		referenceResident += allocationSize;
		referenceMisses++;
		return true;
	};

	{
		WiiSfxCache cache;
		CHECK(cache.Initialise(file, sampleCount, budget),
		      "sfx cache differential: initialise failed");
		uint32_t randomState = 0x92C0FFEEu;
		bool ok = true;
		for(uint32_t op = 0; op < 600 && ok; op++){
			uint32_t random = sfxCacheNextRandom(randomState);
			bool acquire = (random & 1u) == 0;
			uint32_t sample = (random >> 8) % sampleCount;
			uint32_t offset = sample * 128u + ((random >> 16) % 32u);
			uint32_t size = sizes[sample];
			if(acquire){
				const uint8_t *data = cache.Acquire(sample, offset, size);
				bool expected = referenceAcquire(sample, offset, size);
				if((data != 0) != expected){
					CHECK(false, "sfx cache differential: op=%u sample=%u "
					      "acquire=%d expected=%d", op, sample,
					      data != 0 ? 1 : 0, expected ? 1 : 0);
					ok = false;
					break;
				}
				if(data != 0){
					if(!verifySfxCacheData(data,
					                       reference[sample].offset,
					                       size)){
						CHECK(false, "sfx cache differential: "
						      "op=%u sample=%u wrong bytes", op,
						      sample);
						ok = false;
						break;
					}
					if(((random >> 4) & 1u) != 0){
						cache.Release(sample);
						referenceRelease(sample);
					}
				}
			}else{
				cache.Release(sample);
				referenceRelease(sample);
			}
			if(cache.GetHits() != referenceHits ||
			   cache.GetMisses() != referenceMisses ||
			   cache.GetEvictions() != referenceEvictions ||
			   cache.GetResidentBytes() != referenceResident){
				CHECK(false, "sfx cache differential: op=%u stats "
				      "hits=%u/%u misses=%u/%u evictions=%u/%u "
				      "resident=%u/%u", op, cache.GetHits(),
				      referenceHits, cache.GetMisses(),
				      referenceMisses, cache.GetEvictions(),
				      referenceEvictions, cache.GetResidentBytes(),
				      referenceResident);
				ok = false;
				break;
			}
		}
		CHECK(ok, "sfx cache differential: sequence mismatch");
		CHECK(cache.GetHits() > 0 && cache.GetMisses() > 0 &&
		      cache.GetEvictions() > 0,
		      "sfx cache differential: insufficient coverage hits=%u "
		      "misses=%u evictions=%u", cache.GetHits(),
		      cache.GetMisses(), cache.GetEvictions());
		cache.Shutdown();
		CHECK(cache.GetBudget() == 0 && cache.GetResidentBytes() == 0 &&
		      cache.Acquire(0, 0, 32) == NULL,
		      "sfx cache differential: shutdown did not clear cache");
	}
	fclose(file);
	remove(SfxCacheTestPath);
}

int
main(void)
{
	scenario_cutscene_preload_after_looping_radio();
	scenario_preload_retry_and_explicit_loop();
	scenario_stream_isolation_and_bounds();
	scenario_start_honours_loop_and_position();
	scenario_music_boost_wiring();
	scenario_music_boost_volume();
	scenario_initialise_failure_and_shutdown();
	scenario_cache_roundtrip_and_length_corruption();
	scenario_cache_trailing_byte_and_truncation();
	scenario_cache_atomic_publish();
	scenario_cache_write_failures_are_atomic();
	scenario_cache_legacy_version_rejected();
	scenario_filemgr_read_write_error_detection();
	scenario_filemgr_text_write_error_detection();
	scenario_pcclass_save_routine_write_checks();
	scenario_save_slot_failure_reporting();
	scenario_save_slot_deletion_reporting();
	scenario_save_slot_probe_header_validation();
	scenario_save_slot_probe_month_validation();
	scenario_sfx_cache_lru_order();
	scenario_sfx_cache_lru_differential();
	printf("wii_audio_streaming: %d checks, %d failures - %s\n", g_checks,
	       g_fails, g_fails == 0 ? "all tests passed" : "FAILED");
	return g_fails == 0 ? 0 : 1;
}
