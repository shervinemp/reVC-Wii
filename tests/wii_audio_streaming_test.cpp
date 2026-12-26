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
 */
#define AUDIO_WII
#define WII_AUDIO_DEBUG

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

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

#include WII_AUDIO_STREAMING_SOURCE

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

/* ----------------------------------------------------------- fake decoder --- */

static int g_decoderInitCalls = 0;
static int g_decoderTerminateCalls = 0;
static int g_decoderCreateCalls = 0;
static bool g_failDecoderInit = false;

bool InitialiseWiiAudioDecoders()
{
	g_decoderInitCalls++;
	return !g_failDecoderInit;
}

void TerminateWiiAudioDecoders()
{
	g_decoderTerminateCalls++;
}

WiiAudioDecoder *CreateWiiAudioDecoder(const char *path, bool trace)
{
	(void)path;
	(void)trace;
	g_decoderCreateCalls++;
	return 0;
}

const char *WiiUserCachePath(const char *relative)
{
	(void)relative;
	return "revc81-test-no-cache/wii_sound.cache";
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
	g_failDecoderInit = false;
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

int
main(void)
{
	scenario_cutscene_preload_after_looping_radio();
	scenario_preload_retry_and_explicit_loop();
	scenario_stream_isolation_and_bounds();
	scenario_start_honours_loop_and_position();
	scenario_initialise_failure_and_shutdown();
	printf("wii_audio_streaming: %d checks, %d failures - %s\n", g_checks,
	       g_fails, g_fails == 0 ? "all tests passed" : "FAILED");
	return g_fails == 0 ? 0 : 1;
}
