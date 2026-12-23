#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <malloc.h>

#include <sys/stat.h>
#include <unistd.h>

#include <fat.h>
#include <gccore.h>
#include <ntfs.h>
#include <ogc/console.h>
#include <ogc/lwp_watchdog.h>
#include <ogc/usb.h>
#include <ogc/usbstorage.h>
#include <wiiuse/wpad.h>

#include "common.h"
// For WII_MEMID_ATTRIBUTION and, when that is on, g_wiiMemidBytes and WII_MEMID_SLOTS:
// the per-MEMID allocation counters that PUSH_MEMID maintains at CREATE_LOG 2.  See the
// comment on those macros in MemoryHeap.h for why they exist at all.
#include "rw/MemoryHeap.h"
#include "crossplatform.h"
#include "audio_enums.h"
#include "DMAudio.h"
#include "ColStore.h"
#include "FileMgr.h"
#include "Font.h"
#include "Frontend.h"
#include "Game.h"
#include "main.h"
#include "Pad.h"
#include "PCSave.h"
#include "platform.h"
#include "RwHelper.h"
#include "skeleton.h"
#include "Sprite2d.h"
#include "Streaming.h"
#include "CdStream.h"
#include "WiiLog.h"
#include "WiiPad.h"
#include "WiiSpeaker.h"
#include "WiiTrace.h"
#include "WiiMemGuard.h"
#include "Coop.h"
#include "Camera.h"
#include "Script.h"
#include "WiiStdout.h"
// Per-build stamp: refreshed on every link so the banner never lies about the
// revision that is actually running (wii_build_stamp.h lives in the build dir).
#include "wii_build_stamp.h"

extern const char* g_GIT_SHA1;

extern volatile int32 frameCount;

// Declared here rather than by including librw's private gx header, the same way
// TexRead.cpp reaches its sibling setNativeTextureTrace.
namespace rw { namespace gx { void setFrameTrace(bool32 enabled); } }

namespace
{

// On-screen + log echo for boot-critical events; the video initializer owns
// the implementation defined later in the file.
void bootPrintf(const char *format, ...);

// MUY BIEN HARDCODEANDO COSAS 
constexpr unsigned int kFifoSize = 256 * 1024;
constexpr const char *kInstallDirectories[] = {
	"sd:/apps/reVC", "usb:/apps/reVC", "usb2:/apps/reVC",
	"usb3:/apps/reVC", "usb4:/apps/reVC",
	// Last: the data may sit in a dedicated reVC-data folder at the root of the
	// stick, with only the DOL and its metadata under apps/reVC.  An ordinary
	// whole-install-beside-the-DOL layout always wins because every entry above
	// is tried first.
	"usb:/reVC-data", "usb2:/reVC-data", "usb3:/reVC-data", "usb4:/reVC-data"
};

GXRModeObj *s_renderMode;
void *s_frameBuffers[2];
char s_installDirectory[128] = "sd:/apps/reVC";
char s_userFilesDirectory[128] = "sd:/apps/reVC";

void
onVerticalRetrace(u32)
{
	frameCount++;
}

bool
fileExists(const char *path)
{
	FILE *file = std::fopen(path, "rb");
	if(file == nullptr)
		return false;
	std::fclose(file);
	return true;
}

// Everything up to the last separator of argv[0], which a Wii loader fills in
// with the ELF's own path (usb:/apps/gtavc/boot.dol and the like).
bool
elfDirectory(int argc, char **argv, char *out, size_t size)
{
	if(argc <= 0 || argv == nullptr || argv[0] == nullptr)
		return false;
	const char *lastSeparator = std::strrchr(argv[0], '/');
	if(lastSeparator == nullptr)
		return false;
	const size_t length = (size_t)(lastSeparator - argv[0]);
	if(length == 0 || length >= size)
		return false;
	std::memcpy(out, argv[0], length);
	out[length] = '\0';
	return true;
}

// The failure this guards against is a correct install under a name the list
// below cannot know; only the outcome reaches the log, not each probe.
bool
tryInstallDirectory(const char *directory)
{
	char path[192];
	const size_t length = std::strlen(directory);
	const char *separator = length > 0 && directory[length - 1] == '/' ? "" : "/";
	std::snprintf(path, sizeof(path), "%s%sDATA/GTA_VC.DAT", directory, separator);
	if(!fileExists(path))
		return false;
	if(chdir(directory) != 0){
		bootPrintf("WII game boot: chdir failed for %s\n", directory);
		return false;
	}

	std::snprintf(s_installDirectory, sizeof(s_installDirectory), "%s", directory);
	bootPrintf("WII game boot: data found at %s\n", directory);

#ifdef WII_MEMID_ATTRIBUTION
	// Does the per-MEMID allocation attribution actually work?  Asked here, at the
	// first point the log is open, because the failure mode is silent: if PUSH_MEMID
	// ever stops expanding to a real push then every allocation is charged to MEMID_FREE
	// and the breakdown reads as one small category rather than as a fault.  That is
	// exactly how it failed once already -- the macro was left defined to nothing while
	// the machinery sat compiled in beside it, and nothing said so.
	bootPrintf("WII memid attribution: %s\n", wiiMemIdSelfTest() ? "OK" : "BROKEN - PUSH_MEMID is not nesting");
#endif
	return true;
}

bool
selectInstallDirectory(const char *launchDirectory)
{
	// Where the ELF was launched from comes first.  The data sits beside it for
	// anyone who did not name the folder reVC, and the list below cannot know
	// what they did name it -- it only covers a loader that passed no argv for
	// that directory to be derived from.
	if(launchDirectory != nullptr && tryInstallDirectory(launchDirectory))
		return true;

	for(const char *directory : kInstallDirectories)
		if(tryInstallDirectory(directory))
			return true;
	
	// deberia tirar algun mensaje en vez de un logging para la gente gaga en el dolphin!!
	bootPrintf("WII game boot: DATA/GTA_VC.DAT not found\n");
	return false;
}

// The one reliable test of whether a volume takes writes: a read-only NTFS
// mount and an absent SD card both simply fail the create.
bool
directoryAcceptsWrites(const char *directory)
{
	char path[192];
	std::snprintf(path, sizeof(path), "%s/writetest.tmp", directory);
	FILE *file = std::fopen(path, "wb");
	if(file == nullptr)
		return false;
	std::fclose(file);
	std::remove(path);
	return true;
}

// mkdir -p for a "device:/a/b" path; whatever already exists is left alone.
void
makeDirectories(const char *path)
{
	char partial[128];
	std::snprintf(partial, sizeof(partial), "%s", path);
	char *scan = std::strchr(partial, ':');
	scan = scan != nullptr ? scan + 1 : partial;
	while(*scan == '/')
		scan++;
	for(; *scan != '\0'; scan++){
		if(*scan != '/')
			continue;
		*scan = '\0';
		mkdir(partial, 0777);
		*scan = '/';
	}
	mkdir(partial, 0777);
}

// Saves and settings live beside the game when the game is on the SD card, as
// they always have.  A game on USB keeps them on the SD card too, which is the
// only place they can go when the stick is NTFS (mounted read-only), so the
// folder is created if the card does not have it yet: nothing else would, and
// every save would fail on the missing directory.  Only when the card does not
// take writes do they follow the game onto the stick, if that is writable.
// When nothing does, the SD default stays and the failure is the plain "cannot
// save" rather than a path nobody expected.
void
selectUserFilesDirectory()
{
	if(std::strncmp(s_installDirectory, "sd:", 3) == 0){
		std::snprintf(s_userFilesDirectory, sizeof(s_userFilesDirectory),
		              "%s", s_installDirectory);
		return;
	}
	makeDirectories(s_userFilesDirectory);
	if(!directoryAcceptsWrites(s_userFilesDirectory) &&
	   directoryAcceptsWrites(s_installDirectory))
		std::snprintf(s_userFilesDirectory, sizeof(s_userFilesDirectory),
		              "%s", s_installDirectory);
}

bool
initializeVideo()
{
	SYS_Report("WII dbg: video init enter\n");
	VIDEO_Init();
	SYS_Report("WII dbg: VIDEO_Init done\n");
	s_renderMode = VIDEO_GetPreferredMode(nullptr);
	for(void *&frameBuffer : s_frameBuffers){
		frameBuffer = MEM_K0_TO_K1(SYS_AllocateFramebuffer(s_renderMode));
		if(frameBuffer == nullptr)
			return false;

		// ESTA MIERDA SE COLOCA PORQUE SI NO SE BUGEAN TODOS LOS GRAFICOS por el framebuffer que viene ya garchado de los menus de la wii
		// en dolphin no pasa
		VIDEO_ClearFrameBuffer(s_renderMode, frameBuffer, COLOR_BLACK);
	}

	VIDEO_Configure(s_renderMode);
	VIDEO_SetNextFramebuffer(s_frameBuffers[0]);
	VIDEO_SetBlack(FALSE);
	VIDEO_SetPostRetraceCallback(onVerticalRetrace);
	VIDEO_Flush();
	SYS_Report("WII dbg: pre first WaitVSync\n");
	VIDEO_WaitVSync();
	SYS_Report("WII dbg: first WaitVSync done\n");
	if(s_renderMode->viTVMode & VI_NON_INTERLACE)
		VIDEO_WaitVSync();

	// Mirror every boot-critical trace onto the screen: debug.log lives next
	// to the DOL and is harmless to copy, but an empty log cannot tell apart a
	// wedged device call from one that never ran.  The console draws into
	// buffer 0 before the game fills both buffers, so the last visible line
	// under a black screen is exactly the stage reached.  It comes up before
	// GX_Init so even a GX-phase failure leaves its banner behind.
	console_init(s_frameBuffers[0], 10, 10,
	             s_renderMode->fbWidth, s_renderMode->efbHeight,
	             s_renderMode->fbWidth * VI_DISPLAY_PIX_SZ);
	std::printf("[boot] video ok\n");

	void *fifo = memalign(32, kFifoSize);
	if(fifo == nullptr){
		std::printf("[boot] DevExpress fifo alloc failed\n");
		return false;
	}
	std::memset(fifo, 0, kFifoSize);
	std::printf("[boot] GX init\n");
	GX_Init(fifo, kFifoSize);
	std::printf("[boot] GX ok\n");

	// para el background bien
	GXColor background = { 0, 0, 0, 255 };
	GX_SetCopyClear(background, GX_MAX_Z24);
	GX_SetViewport(0.0f, 0.0f, s_renderMode->fbWidth,
	               s_renderMode->efbHeight, 0.0f, 1.0f);
	GX_SetDispCopyYScale((f32)s_renderMode->xfbHeight/(f32)s_renderMode->efbHeight);
	GX_SetScissor(0, 0, s_renderMode->fbWidth, s_renderMode->efbHeight);
	GX_SetDispCopySrc(0, 0, s_renderMode->fbWidth, s_renderMode->efbHeight);
	GX_SetDispCopyDst(s_renderMode->fbWidth, s_renderMode->xfbHeight);
	GX_SetCopyFilter(s_renderMode->aa, s_renderMode->sample_pattern,
	                 GX_TRUE, s_renderMode->vfilter);
	GX_SetFieldMode(s_renderMode->field_rendering,
	                s_renderMode->viHeight == 2*s_renderMode->xfbHeight ?
	                GX_ENABLE : GX_DISABLE);
	GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
	GX_SetCullMode(GX_CULL_NONE);
	GX_SetDispCopyGamma(GX_GM_1_0);
	GX_CopyDisp(s_frameBuffers[1], GX_TRUE);
	std::printf("[boot] GX framebuffer ready\n");
	SYS_Report("WII dbg: video init done\n");

	return true;
}

// The boot console: under CREATE_LOG 0 the report half is a no-op and this
// moves printf bytes through the (silent) console device, so a normal boot
// logs and screens nothing.  It stays for the failure paths -- haltBoot only
// has the television -- where the stage name shows live instead of hiding a
// wedged device behind a silent black frame.
void
bootPrintf(const char *format, ...)
{
	char message[512];
	va_list arguments;
	va_start(arguments, format);
	std::vsnprintf(message, sizeof(message), format, arguments);
	va_end(arguments);

	WiiTraceReport("%s", message);
	std::printf("[boot] %s", message);
}

[[noreturn]] void
haltBoot(const char *stage)
{
	WiiTraceReport("WII game boot: halted at %s\n", stage);
	// Nothing after this ever runs, and the watchdog that would otherwise commit
	// the log may not have been started yet at this point in the boot, so the
	// reason for the halt is written out here or not at all.  The console is
	// the output the player can actually watch while the box sits black below.
	// The console was silenced once the banners were up, and this is the one line
	// that still has to reach the television.
	WiiStdoutHookRemove();
	std::printf("[boot] HALTED at %s\n", stage);
	std::fflush(stdout);
	WiiTraceCloseLog();
	while(true)
		VIDEO_WaitVSync();
}

} // namespace

// Overrides libogc's weak symbol to make Arena2 the one and only sbrk arena.
// At its default of 0 the whole heap is what is left of MEM1 once the ELF, the
// two framebuffers and the GX FIFO are paid for, and the watchdog's heap line
// shows that running out: arena1 at zero with MEM2 untouched beside it.
//
// The cost is latency, because MEM2 is GDDR3 and everything malloc'd moves
// there.  If that ever measures badly the answer is a small MEM1 allocator for
// chosen buffers, not flipping this back.
//
// It has to be initialised data rather than something a constructor assigns:
// allocations happen during libc and static init, before any constructor of
// ours could run.  The extern "C" block is what keeps it from becoming a
// mangled C++ symbol that would not override anything.
extern "C" {
u32 MALLOC_MEM2 = 1;
}

long _dwOperatingSystemVersion = 0;
size_t _dwMemAvailPhys = 48 * 1024 * 1024;
RwUInt32 gGameState = 0;

extern "C" void
wiiLog(const char *format, ...)
{
#if CREATE_LOG < 2
	// The one that actually costs something.  The engine calls this for every
	// model, texture, collision file and audio stream it touches, and streaming
	// touches thousands of them while driving -- each one formatting into the
	// 512 byte buffer below before anything decides whether it is wanted.
	// Leaving early is what makes CREATE_LOG 0 worth switching to.
	(void)format;
#else
	char message[512];
	va_list arguments;
	va_start(arguments, format);
	std::vsnprintf(message, sizeof(message), format, arguments);
	va_end(arguments);
	WiiTraceNote(message);
	WiiTraceLogLine(message);
#endif
}

double
psTimer(void)
{
	return ticks_to_millisecs(gettime());
}

RwBool
psInitialize(void)
{
	RsGlobal.ps = nullptr;
	RsGlobal.maximumWidth = s_renderMode->fbWidth;
	RsGlobal.maximumHeight = s_renderMode->efbHeight;
	RsGlobal.width = s_renderMode->fbWidth;
	RsGlobal.height = s_renderMode->efbHeight;
	CFileMgr::Initialise();

	// librw is built as its own target and cannot see CREATE_LOG, so the switch
	// is carried across here rather than compiled in over there.
	rw::gx::setFrameTrace(CREATE_LOG >= 2);

// Saves land beside the game data, which is where the desktop skeletons put
// them too -- glfw.cpp, sdl2.cpp and win.cpp all make this same call from
// their own initialisation.  Without it DefaultPCSaveFileName stays empty and
// every slot is written to a bare "1.b" in whatever the current directory
// happens to be.  The directory is read straight off the variable rather than
// through _psGetUserFilesFolder, which returns it but is defined further down
// with the rest of the platform hooks.
//
// The user files (saves, audio cache) cannot live where the assets live when
// that volume is read-only (an NTFS stick); keep them beside the DOL's usual
// spot on sd: instead.  The pre-run default matches the historical behavior
// for the common whole-install-on-SD layout.
C_PcSave::SetSaveDirectory(s_userFilesDirectory);
	return TRUE;
}

void psTerminate(void) {}

void
psCameraShowRaster(RwCamera *camera)
{
	RwCameraShowRaster(camera, nullptr, rwRASTERFLIPWAITVSYNC);
}

RwBool
psCameraBeginUpdate(RwCamera *camera)
{
	return RwCameraBeginUpdate(camera) != nullptr;
}

RwImage*
psGrabScreen(RwCamera *camera)
{
	rw::Image *image = RwCameraGetRaster(camera)->toImage();
	if(image)
		image->removeMask();
	return image;
}

void psMouseSetPos(RwV2d *) {}
RwBool psSelectDevice() { return TRUE; }

#ifdef WII_MEMID_ATTRIBUTION
// Allocator hooks, installed by returning a real table from psGetMemoryFunctions
// rather than nil.  Only at CREATE_LOG 2: a normal build returns nil below, and librw
// allocates with plain malloc the way it always has.
//
// This function used to return nil, and that is why the MEMID accounting added for the
// texture leak measured nothing: nil means RwEngineInit takes the Engine::init(nil)
// path, which installs librw's defaultMemfuncs -- plain malloc -- and never reaches the
// wrappers in src/fakerw.  Those wrappers are the PS2 and PC path.  On this port every
// allocation went straight to libc and nothing could see it.
//
// Returning the table routes it through RwEngineInit's gMemfuncs, which forwards to
// these.  The mustmalloc and mustrealloc entries are left nil on purpose: Engine::init
// fills those in with librw's own when they are nil, and substituting our own there
// would mean reimplementing its out-of-memory behaviour for no diagnostic gain.
//
// Only allocation is charged.  free() is passed through untouched because a byte count
// at free time needs a size header on every allocation, which would change the
// alignment of every allocation in the game.  So the per-category figures are
// cumulative allocation, not live bytes, and WiiTrace labels them as such.
//
// Signature note: the game-side RwMemoryFunctions is not librw's MemoryFunctions.  It
// is four members in the order malloc, free, realloc, calloc, and the allocating ones
// take no hint -- the hint was added in RW 3.6 and this typedef predates it.  Getting
// that wrong is a compile error rather than a silent fault, which is the good kind.
//
// Single-threaded in practice, and worth saying so rather than leaving it implied: the
// current MEMID is one global, so a charge from another thread would be attributed to
// whatever that thread last pushed.  Checked rather than assumed -- the CD stream thread
// only reads into a preallocated buffer and the watchdog thread only walks the heap, so
// every allocation that reaches here is on the game thread.  A future thread that
// allocates would need this made per-thread, and the symptom would be a few categories
// quietly undercounted rather than anything crashing.
static void *wiiChargedMalloc(size_t sz)
{
	// The zero-size guard is librw's own, from malloc_h: it returns nil rather than
	// letting malloc(0) hand back a unique pointer, and callers here do test the result
	// for nil.  mallocWrap upstream happens to guard it too, but matching the contract
	// in the function that replaces malloc_h is the point -- depending on a guard two
	// layers up is exactly the kind of thing that stops being true when someone edits
	// the layer in between.
	if(sz == 0)
		return nil;
	wiiMemIdCharge(sz);
	return malloc(sz);
}

static void wiiPassFree(void *p)
{
	free(p);
}

static void *wiiChargedRealloc(void *p, size_t sz)
{
	if(sz != 0)
		wiiMemIdCharge(sz);
	return realloc(p, sz);
}

static void *wiiChargedCalloc(size_t numObj, size_t sizeObj)
{
	wiiMemIdCharge(numObj * sizeObj);
	return calloc(numObj, sizeObj);
}

static RwMemoryFunctions s_wiiMemFuncs = {
	wiiChargedMalloc,
	wiiPassFree,
	wiiChargedRealloc,
	wiiChargedCalloc
};

RwMemoryFunctions *psGetMemoryFunctions(void) { return &s_wiiMemFuncs; }
#else
RwMemoryFunctions *psGetMemoryFunctions(void) { return nullptr; }
#endif
RwBool psInstallFileSystem(void) { return TRUE; }
RwBool psNativeTextureSupport() { return TRUE; }
const char *_psGetUserFilesFolder() { return s_userFilesDirectory; }

// Write artifacts (audio length cache etc.) have to stay out of the install
// tree when that volume is read-only NTFS; flatten such files into the
// user-files directory on sd: instead, while a whole-install-on-SD layout
// keeps taking the historical relative path.
const char *
WiiUserCachePath(const char *relative)
{
	static char path[192];
	if(std::strcmp(s_installDirectory, s_userFilesDirectory) == 0)
		return relative;
	const char *leaf = relative;
	for(const char *scan = relative; (scan = strchr(scan, '/')) != nullptr; scan++)
		leaf = scan + 1;
	std::snprintf(path, sizeof(path), "%s/%s", s_userFilesDirectory, leaf);
	return path;
}
void _InputTranslateShiftKeyUpDown(RsKeyCodes *) {}
long _InputInitialiseMouse(bool) { return 0; }
void _InputShutdownMouse() {}
bool _InputMouseNeedsExclusive() { return false; }
void _InputInitialiseJoys() {}
void InitialiseLanguage() {}
void _psSelectScreenVM(RwInt32) {}
RwBool _psSetVideoMode(RwInt32, RwInt32) { return TRUE; }

// The PC frontend lists its video modes through this pointer and derefs it
// blindly inside MENUACTION_SCREENRES drawing (Frontend.cpp), so a nullptr
// stub crashed the Display/Graphics page the first time it drew the row.  The
// Wii has exactly one hardware video mode, which is what the list says.
const char *wiiVideoModes[] = { "480i", nullptr };
RwChar **_psGetVideoModeList() { return const_cast<RwChar **>(wiiVideoModes); }
RwInt32 _psGetNumVideModes() { return 1; }

void
CapturePad(RwInt32 padID)
{
	if(padID < 0 || padID >= MAX_PADS)
		return;

	CPad *pad = CPad::GetPad(padID);
	CControllerState &state = pad->PCTempJoyState;
	state.Clear();
	WiiPadCapture(padID, state);
	WiiPadScriptedInput(padID, state);
}

// The single exit door, and the reason it is worth a log line of its own: a run
// that ends here wrote this line, and a run that ended any other way -- an
// unhandled exception, a failed allocation, a stack that ran off the end -- did
// not.  So whether debug.log ends with this or simply stops mid-file is what
// separates "something asked the game to quit" from "the game died", which are
// entirely different investigations.
void
HandleExit()
{
	if(!RsGlobal.quit)
		WiiTraceReport("WII game boot: exit requested\n");
	RsGlobal.quit = TRUE;
}

namespace
{

// The console's own buttons, and the Wiimote's power button.  They are
// registered rather than polled because the reset button and both power buttons
// are delivered as callbacks and never appear in any pad state, so there is
// nothing to poll for.
//
// All three go through HandleExit rather than exiting on the spot: it raises the
// same RsGlobal.quit the frontend's Quit option raises, so the main loop below
// unwinds and shuts the game down the one way it already knows how.  Calling
// SYS_ResetSystem from inside the callback would cut the frame in half instead.
// Each names itself first, because HandleExit cannot tell who called it and
// these three are indistinguishable from a menu Quit once the flag is set.
void
onResetButton(u32, void*)
{
	WiiTraceReport("WII system: reset button\n");
	HandleExit();
}

void
onPowerButton(void)
{
	WiiTraceReport("WII system: power button\n");
	HandleExit();
}

void
onWiimotePowerButton(s32 chan)
{
	// Every remote has a POWER button, a partner's included, and it is called on
	// the remote's own channel.  Only player 1's quits the game; a partner
	// holding theirs is switching their remote off.
	if(!WiiPadPowerButtonQuits(chan)){
		WiiTraceReport("WII system: wiimote %d power button, remote off\n", (int)chan);
		return;
	}
	WiiTraceReport("WII system: wiimote power button\n");
	HandleExit();
}

// fatInitDefault() covers whichever device booted us, but leaves the other
// side unmounted; a DOL launched from usb:/apps/reVC with an SD card also
// inserted (or assets parked on usb: with the DOL on SD) otherwise fails the
// data lookup and bounces HBC straight back to its SD listing.

// The NTFS-3G port reports what actually refused the mount through its own
// logging channel, not errno (which the Wii port leaves at zero across that
// path).  Its handler is routed into bootPrintf, which reaches debug.log --
// the exact failing NTFS call is on the card instead of only somewhere under
// haltBoot.  These five come from libntfs's logging.h, which is not a public
// header for consumers.
typedef int (ntfs_log_handler)(const char *function, const char *file, int line,
	unsigned int level, void *data, const char *format, va_list arguments);
extern "C" void ntfs_log_set_handler(ntfs_log_handler *handler);
extern "C" unsigned int ntfs_log_set_levels(unsigned int levels);
#define REVC_NTFS_LOG_QUIET  (1u << 2)
#define REVC_NTFS_LOG_INFO   (1u << 3)
#define REVC_NTFS_LOG_VERBOSE (1u << 4)
#define REVC_NTFS_LOG_PROGRESS (1u << 5)
#define REVC_NTFS_LOG_WARNING (1u << 6)
#define REVC_NTFS_LOG_ERROR  (1u << 7)
#define REVC_NTFS_LOG_PERROR (1u << 8)
#define REVC_NTFS_LOG_CRITICAL (1u << 9)

int
ntfsWiiLogHandler(const char *function, const char *file, int line,
                  unsigned int level, void *data, const char *format,
                  va_list arguments)
{
	char message[256];
	(void)file;
	(void)data;
	(void)line;
	std::vsnprintf(message, sizeof(message), format, arguments);
	bootPrintf("NTFS(%s) %s: %s\n",
	           level & REVC_NTFS_LOG_CRITICAL ? "critical" :
	           level & REVC_NTFS_LOG_ERROR ? "error" :
	           level & REVC_NTFS_LOG_PERROR ? "perror" :
	           level & REVC_NTFS_LOG_WARNING ? "warning" : "info",
	           function, message);
	return 1;
}

static bool
mountUsbStorage()
{
	// USB_Initialize under HBC has no timeout of its own; report the return so
	// a wedged USB stack is distinguishable from a wedged device.
	s32 usbInit = USB_Initialize();
	bootPrintf("WII storage: USB_Initialize=%d\n", usbInit);

	// USB mass storage registers a beat or two behind the SD on real hardware,
	// especially after a launch straight out of HBC.  Retry tight: 50 checks at
	// 100 ms keeps the worst case near five seconds without the coarse 1 s
	// steps that made a slow stick look like a hang.  Only the outcomes reach
	// the log, so a mount that works is one line and a total failure lists the
	// two attempts that got furthest.
	for(int attempt = 0; attempt < 50; attempt++){
		if(attempt > 0)
			usleep(100000);
		if(fatMountSimple("usb", &__io_usbstorage)){
			bootPrintf("WII storage: usb: mounted as FAT on attempt %d\n", attempt + 1);
			return true;
		}

		// libogc's FAT driver only speaks FAT: an NTFS stick (the most common
		// thing to plug in) stays invisible to every fallback path below.  The
		// vendored read-only NTFS-3G port picks it up instead.  Find the first
		// partition explicitly, because ntfsMount needs a start sector; most
		// sticks carry exactly one NTFS volume, so that is what gets used.
		if((attempt & 3) == 3){
			sec_t *ntfsPartitions = nullptr;
			int partitionCount =
				ntfsFindPartitions(&__io_usbstorage, &ntfsPartitions);
			bool ntfsMounted = false;
			if(partitionCount > 0 && ntfsPartitions != nullptr) {
				// ntfsInit has run by now (behind ntfsFindPartitions), so the
				// default null handler is in place; the hook takes it over
				// before the mount's internal logging does anything.
				// Subscribe to problems only: INFO/VERBOSE/PROGRESS chatter
				// (open/close/updating-times, several lines per file) made a
				// busy boot write thousands of console+card lines and was
				// itself a big boot-time cost.  Step ladders in the vendor
				// now emit DBG-level messages and stay silent here.
				ntfs_log_set_handler(ntfsWiiLogHandler);
				ntfs_log_set_levels(REVC_NTFS_LOG_WARNING |
				                    REVC_NTFS_LOG_ERROR | REVC_NTFS_LOG_PERROR |
				                    REVC_NTFS_LOG_CRITICAL);
				// Removable sticks routinely carry the dirty/hibernated marks
				// Windows fast-startup and un-ejected removals leave; the
				// plain NTFS_DEFAULT mount refuses those on sight, so recover
				// explicitly.  The driver is mounted read-only, so running the
				// recovery loop stays safe.  Case handling stays case-
				// insensitive: on-stick names arrive from xcopy in whatever
				// case Windows stored them ("data/gta_vc.dat") while the game
				// walks "DATA/GTA_VC.DAT"; libntfs's IGNORE_CASE is what makes
				// either form resolve.  (fcaseopen/casepath complements it for
				// exact-case callers.)
				ntfsMounted = ntfsMount("usb", &__io_usbstorage, ntfsPartitions[0],
				                        CACHE_DEFAULT_PAGE_COUNT,
				                        CACHE_DEFAULT_PAGE_SIZE,
				                        NTFS_FORCE | NTFS_READ_ONLY | NTFS_IGNORE_CASE);
			}
			std::free(ntfsPartitions);
			if(ntfsMounted){
				bootPrintf("WII storage: usb: mounted as NTFS on attempt %d\n", attempt + 1);
				return true;
			}
		}
	}
	bootPrintf("WII storage: usb: could not be mounted\n");
	return false;
}

} // namespace

// The writer swap lives outside the anonymous namespace only because the
// devoptab symbol is a plain C name; nothing here reaches the engine.
#include <reent.h>
#include <sys/iosupport.h>

namespace {

devoptab_t *s_stdoutWrapper;
const devoptab_t *s_consoleDevoptab;	// libogc's own, which stdout's cookie points at
// What that devoptab wrote with before it was silenced, for WiiStdoutHookRemove.
ssize_t (*s_consoleWrite)(struct _reent *r, void *fd, const char *ptr, size_t len);

ssize_t
stdoutSwallow(struct _reent *r, void *fd, const char *ptr, size_t len)
{
	// On the Wii the console device draws every byte onto the game's
	// framebuffer, so printf scrolling pushed the menus and the game image
	// around.  Upstream reads fine on PC, so instead of hunting every printf
	// call the console device itself gets a silent writer: a swallow that
	// counts the bytes, draws nothing and logs nothing.  The log goes through
	// wiiLog/WiiTraceReport only, which is the line the diagnostics use.
	(void)r; (void)fd; (void)ptr;
	return len;
}

} // namespace

void
WiiStdoutHookInstall(void)
{
	if(s_stdoutWrapper != nullptr)
		return;
	const devoptab_t *original = devoptab_list[1];
	if(original == nullptr)
		return;

	// Patched in place, which is the part that actually matters.  console_init
	// opens "CON:" into the stdout FILE, and newlib writes through the cookie
	// that fopen stored -- a pointer to libogc's devoptab, captured then and
	// never looked up again.  Swapping the entry in devoptab_list changes what
	// the table says slot 1 is, which nothing consults, so a copy installed here
	// sits there inert while every printf goes straight to the framebuffer.  The
	// console devoptab is ordinary data in the linked image, so overwriting its
	// write_r does reach the FILE, and that is what silences the ~250 printf
	// calls the engine makes.
	devoptab_t *patched = (devoptab_t*)original;
	s_consoleDevoptab = original;
	s_consoleWrite = patched->write_r;
	patched->write_r = stdoutSwallow;

	// Still installed in the table as well, and still worth it: it covers
	// anything that resolves the devoptab by fd rather than by cookie, which is
	// how the game's own file access reaches stdio.
	devoptab_t *wrapper = new (std::nothrow) devoptab_t;
	if(wrapper == nullptr)
		return;
	*wrapper = *patched;
	wrapper->name = "consoleQuiet";
	wrapper->write_r = stdoutSwallow;
	s_stdoutWrapper = wrapper;
	devoptab_list[1] = wrapper;
}

// Gives the console its own writer back.  For haltBoot, whose message is for the
// player in front of the television and would otherwise be swallowed with the rest.
void
WiiStdoutHookRemove(void)
{
	if(s_consoleDevoptab != nullptr && s_consoleWrite != nullptr)
		((devoptab_t*)s_consoleDevoptab)->write_r = s_consoleWrite;
}

// A bare Wiimote cannot play this: nothing on it walks or steers.  Rather than
// drop the player into a game they cannot control, block here on a notice -- the
// same idea as a Wii game that needs an accessory -- and re-check every frame, so
// plugging in a Nunchuk walks straight past it with no keypress.  A Classic
// Controller or a GameCube pad passes as well: both bring sticks of their own,
// and WiiPad has a full layout for each.  Returns when one is present, or when
// RsGlobal.quit is raised (power, reset, HOME), which the main loop then sees for
// itself.
static void
waitForController(void)
{
	// The frontend textures carry the font, and this runs before the menu would
	// have loaded them, so pull them in first.
	FrontEndMenuManager.LoadAllTextures();

	// So a pad that is already there is seen before the first frame of the notice
	// rather than after it.
	WiiPadScan();
	const bool waiting = !RsGlobal.quit && !WiiPadCanPlay();
	if(waiting)
		WiiTraceReport("WII pad: waiting for a controller that can play\n");

	static wchar title[32];
	static wchar body[128];
	AsciiToUnicode("Controller required", title);
	AsciiToUnicode("Connect a Nunchuk to your Wii Remote, or use a Classic Controller"
	               " or a GameCube Controller.", body);

	while(!RsGlobal.quit && !WiiPadCanPlay()){
		if(DoRWStuffStartOfFrame(0, 0, 0, 0, 0, 0, 255)){
			// The frontend's own message layout (CMenuManager::SmallMessageScreen):
			// centred on the middle of the screen and wrapped inside it, with the
			// font's drop shadow doing the outlining.
			CSprite2d::SetRecipNearClip();
			CSprite2d::InitPerFrame();
			CFont::InitPerFrame();
			DefinedState();

			CFont::SetBackgroundOff();
			CFont::SetPropOn();
			CFont::SetCentreOn();
			CFont::SetCentreSize(SCREEN_SCALE_X(430.0f));
			CFont::SetFontStyle(FONT_STANDARD);
			CFont::SetColor(CRGBA(255, 255, 255, 255));
			CFont::SetDropShadowPosition(2);
			CFont::SetDropColor(CRGBA(0, 0, 0, 255));

			CFont::SetScale(SCREEN_SCALE_X(0.6f), SCREEN_SCALE_Y(1.2f));
			CFont::PrintString(SCREEN_WIDTH / 2.0f, SCREEN_SCALE_Y(150.0f), title);
			CFont::SetScale(SCREEN_SCALE_X(SMALLTEXT_X_SCALE), SCREEN_SCALE_Y(SMALLTEXT_Y_SCALE));
			CFont::PrintString(SCREEN_WIDTH / 2.0f, SCREEN_SCALE_Y(195.0f), body);

			CFont::DrawFonts();
			DoRWStuffEndOfFrame();
		}
		VIDEO_WaitVSync();

		// Keeps the input stack ticking so a controller is seen the instant it is
		// plugged in, and so HOME and the console's own buttons still work while we
		// wait.  The scan services the speaker and the log itself.
		WiiPadScan();
	}

	if(waiting && !RsGlobal.quit)
		WiiTraceReport("WII pad: controller connected, continuing\n");
}

// A frame that takes this long is not a frame, it is a freeze.  Far above
// anything this port manages on an empty street and far below anything a player
// would put up with as "a slow patch", which is the whole point: the number only
// has to separate normal from not-normal.
static const unsigned int kStallFrameMs = 400;
// And once a stall has been reported, this long before another one is.  A single
// freeze then costs exactly one line.
static const unsigned int kStallReportGapMs = 5000;

#if CREATE_LOG >= 1 && WII_PERF_LOG
// The WII_PERF_LOG line, once per this long.
static const unsigned int kPerfReportMs = 10000;

// Tenths of a millisecond per frame, for printing as "12.3".
static unsigned int
tenthsPerFrame(u64 ticks, unsigned int frames)
{
	return (unsigned int)(ticks_to_microsecs(ticks) / 100 / frames);
}

static void
clearRenderClocks(void)
{
	rw::gx::nativeRenderTicks = 0;
	rw::gx::nativeGpuWaitTicks = 0;
	rw::gx::nativeFlipWaitTicks = 0;
	rw::gx::nativeSkinTicks = 0;
	rw::gx::nativeSkinnedVertices = 0;
	rw::gx::nativeSkinRepeats = 0;
	rw::gx::nativeSkinStalls = 0;
}

// Accumulates one frame and, once per kPerfReportMs, writes the line and starts
// over.  Render, GPU wait and vsync wait are librw's own clocks
// (rw::gx::native*Ticks); the update is what is left of the frame without them:
// the simulation, streaming, audio and input.
static void
reportFrameRate(u64 frameStart, u64 frameEnd)
{
	static u64 windowStart;
	static unsigned int frames;
	static u64 frameTicks;
	static u64 worstTicks;
	// Players in the world, fewest and most over the window, so a co-op line
	// says how many peds it was measured with.
	static int fewestPlayers = NUMPLAYERS;
	static int mostPlayers;
	if(windowStart == 0){
		windowStart = frameStart;
		clearRenderClocks();
	}
	u64 ticks = frameEnd - frameStart;
	int players = 0;
	for(int i = 0; i < NUMPLAYERS; i++)
		if(CCoop::GetPlayerPed(i) != nil)
			players++;
	if(players < fewestPlayers)
		fewestPlayers = players;
	if(players > mostPlayers)
		mostPlayers = players;
	frames++;
	frameTicks += ticks;
	if(ticks > worstTicks)
		worstTicks = ticks;
	u64 elapsed = frameEnd - windowStart;
	if(ticks_to_millisecs(elapsed) < kPerfReportMs)
		return;

	u64 render = rw::gx::nativeRenderTicks;
	u64 gpuWait = rw::gx::nativeGpuWaitTicks;
	u64 flipWait = rw::gx::nativeFlipWaitTicks;
	u64 accounted = render + gpuWait + flipWait;
	u64 update = frameTicks > accounted ? frameTicks - accounted : 0;
	unsigned int fpsTenths = (unsigned int)((u64)frames * 10000000ull /
		(ticks_to_microsecs(elapsed) + 1));
	unsigned int average = tenthsPerFrame(frameTicks, frames);
	unsigned int renderT = tenthsPerFrame(render, frames);
	unsigned int gpuT = tenthsPerFrame(gpuWait, frames);
	unsigned int flipT = tenthsPerFrame(flipWait, frames);
	unsigned int updateT = tenthsPerFrame(update, frames);
	unsigned int skinT = tenthsPerFrame(rw::gx::nativeSkinTicks, frames);
	WiiTraceReport("WII perf: %u frames %u.%u fps | frame %u.%ums worst %ums | "
	               "update %u.%u render %u.%u (skin %u.%u, %u verts) "
	               "gpu-wait %u.%u vsync-wait %u.%u | skin repeats %u stalls %u | "
	               "players %d-%d state=%d\n",
	               frames, fpsTenths / 10, fpsTenths % 10,
	               average / 10, average % 10,
	               (unsigned int)ticks_to_millisecs(worstTicks),
	               updateT / 10, updateT % 10, renderT / 10, renderT % 10,
	               skinT / 10, skinT % 10,
	               rw::gx::nativeSkinnedVertices / frames,
	               gpuT / 10, gpuT % 10, flipT / 10, flipT % 10,
	               rw::gx::nativeSkinRepeats / frames, rw::gx::nativeSkinStalls,
	               fewestPlayers, mostPlayers, (int)gGameState);

	windowStart = frameEnd;
	frames = 0;
	frameTicks = 0;
	worstTicks = 0;
	fewestPlayers = NUMPLAYERS;
	mostPlayers = 0;
	clearRenderClocks();
}
#endif

// Unattended runs, for measuring on Dolphin -- or on the console -- with nobody
// playing.  Off unless the user-files folder holds autotest.txt, whose first line
// is "<players> <seconds>", e.g. "4 90".  The game then skips the frontend and the
// wait for a controller, starts the free-roam script (data/freeroam_miami.scm),
// joins that many players as soon as their controllers are there (on Dolphin:
// emulated Wii Remotes with Nunchuks), plays that many seconds of nothing and
// quits, leaving the WII perf lines in debug.log.
static int s_autotestPlayers;
static unsigned int s_autotestSeconds;

static bool
readAutotest(void)
{
	char path[192];
	std::snprintf(path, sizeof(path), "%s/autotest.txt", s_userFilesDirectory);
	FILE *file = std::fopen(path, "r");
	if(file == nullptr)
		return false;
	int players = 0;
	unsigned int seconds = 0;
	int fields = std::fscanf(file, "%d %u", &players, &seconds);
	std::fclose(file);
	if(fields != 2 || players < 1 || seconds == 0){
		WiiTraceReport("WII autotest: %s does not read as \"<players> <seconds>\", "
		               "ignored\n", path);
		return false;
	}
	if(players > NUMPLAYERS)
		players = NUMPLAYERS;
	s_autotestPlayers = players;
	s_autotestSeconds = seconds;
	WiiTraceReport("WII autotest: %d player(s), %u s of free roam, then quit\n",
	               players, seconds);
	return true;
}

// Both of the ways a game can start, factored out because a running game has to be
// able to start another one and that is the case the boot path never exercises.
//
// `teardownFirst` is what separates them.  InitialiseGame is CGame::Initialise and
// nothing else -- it builds the pools and the world and does not clear anything --
// so run over a live world it builds a second game on top of the first.  Coming
// here from GS_PLAYING_GAME means there IS a live world, so it has to come down
// first; coming from the boot frontend there is nothing to bring down.
static void
startSavedGame(bool teardownFirst)
{
	WiiTraceReport("WII game: loading saved game\n");
	WiiTraceHeap("pre-load");

	if(teardownFirst){
		// In-game restart.  A world is already built, so it is only cleared and
		// reloaded -- the two steps the desktop skeletons use for a restart.  Note
		// CGame::Initialise is deliberately NOT run here: it opens with
		// CPools::Initialise(), which creates the object pools, and re-running that
		// over a live world rebuilds them underneath everything still holding a
		// pointer into the old ones.
		//
		// The cheats go first, as they do on the desktop skeletons: with a cheat
		// menu on this port a restart would otherwise carry the last game's
		// weather, time scale and traffic toggles into the next one.
		CPad::ResetCheats();
		CPad::StopPadsShaking();
		WiiTraceReport("WII load: shutdown (live world)\n");
		CGame::ShutDownForRestart();
		WiiTraceReport("WII load: InitialiseWhenRestarting\n");
		CGame::InitialiseWhenRestarting();
	}else{
		// Boot.  Nothing is built yet, so the world is created first and the save is
		// restored into it.  InitialiseGame on its own never reaches GenericLoad,
		// which is why picking a slot used to start the story over from the start.
		WiiTraceReport("WII load: InitialiseGame (no world yet)\n");
		InitialiseGame();
		WiiTraceReport("WII load: shutdown\n");
		CGame::ShutDownForRestart();
		WiiTraceReport("WII load: InitialiseWhenRestarting\n");
		CGame::InitialiseWhenRestarting();
	}
	DMAudio.ChangeMusicMode(MUSICMODE_GAME);

	FrontEndMenuManager.m_bGameNotLoaded = false;
	// Both cleared here as well as inside InitialiseWhenRestarting, which does it
	// itself on the success path but NOT on the failure path (Game.cpp leaves it
	// false after its own error handling).  A stale true here is not cosmetic: it
	// is the condition the next InitialiseWhenRestarting tests to decide whether
	// to load at all, so leaving it set makes a later unrelated start take the
	// load branch at a moment nothing asked for one.
	FrontEndMenuManager.m_bWantToLoad = false;
	FrontEndMenuManager.m_bWantToRestart = false;

	// DoSettingsBeforeStartingAGame fades both to zero on its way out, and the only
	// code that puts them back is InitialiseOnceAfterRW, which does not run again
	// after boot.  Harmless on the boot path (they are already at 127), essential on
	// the in-game one, which is otherwise a silent game.
	DMAudio.SetEffectsFadeVol(127);
	DMAudio.SetMusicFadeVol(127);

	gGameState = GS_PLAYING_GAME;
	WiiTraceReport("WII load: done\n");
	WiiTraceHeap("post-load");
}

static void
startFreshGame(bool teardownFirst)
{
	WiiTraceReport("WII game: starting new game\n");
	WiiTraceHeap("pre-load");
	if(teardownFirst){
		// In-game restart, on the same pair startSavedGame uses and for the same
		// reason: the world is already built, so it is cleared and re-initialised
		// in place.  This used to clear it and then run InitialiseGame, which is
		// CGame::Initialise -- the pools, the texture slots and the streaming setup
		// all built a second time on top of the first.  With m_bWantToLoad clear,
		// InitialiseWhenRestarting restarts the story rather than reading a slot,
		// which is how the PS2 build starts a new game from a running one.
		CPad::ResetCheats();
		CPad::StopPadsShaking();
		WiiTraceReport("WII new: shutdown (live world)\n");
		CGame::ShutDownForRestart();
		WiiTraceReport("WII new: InitialiseWhenRestarting\n");
		CGame::InitialiseWhenRestarting();
	}else{
		WiiTraceReport("WII new: InitialiseGame\n");
		InitialiseGame();
	}

	FrontEndMenuManager.m_bGameNotLoaded = false;
	FrontEndMenuManager.m_bWantToLoad = false;
	FrontEndMenuManager.m_bWantToRestart = false;
	DMAudio.SetEffectsFadeVol(127);
	DMAudio.SetMusicFadeVol(127);

	gGameState = GS_PLAYING_GAME;
	WiiTraceReport("WII new: done\n");
	WiiTraceHeap("post-load");
}

// coop-debug probe: which layer of the SD write path actually persists?
// A: write + fclose.  B: write + fsync, left open.  C: write only.
static void
sdWriteProbe(const char *tag)
{
	FILE *a = std::fopen("sd:/apps/reVC/probe_a.txt", "w");
	if(a != nullptr){
		std::fprintf(a, "probe A %s\n", tag);
		const int r = std::fclose(a);
		SYS_Report("WII probe: A fclose=%d errno=%d\n", r, errno);
	}else
		SYS_Report("WII probe: A open failed errno=%d\n", errno);
	FILE *b = std::fopen("sd:/apps/reVC/probe_b.txt", "w");
	if(b != nullptr){
		std::fprintf(b, "probe B %s\n", tag);
		const int r = fsync(fileno(b));
		SYS_Report("WII probe: B fsync=%d errno=%d\n", r, errno);
	}else
		SYS_Report("WII probe: B open failed errno=%d\n", errno);
	FILE *c = std::fopen("sd:/apps/reVC/probe_c.txt", "w");
	if(c != nullptr)
		std::fprintf(c, "probe C %s\n", tag);
	else
		SYS_Report("WII probe: C open failed errno=%d\n", errno);
}

int
main(int argc, char **argv)
{
	// coop-debug bisect: how far does a DOL get before it wedges?
	SYS_Report("WII dbg: main entered\n");
	// Print the banner as the very first area on the television once the
	// console exists: a build with the wrong devkitPro/libogc pairing then
	// announces itself (GCC rev mirrors the toolchain install) instead of
	// hiding behind a silent black screen.
	//
	// Video stays ahead of storage.  initializeVideo ends in console_init, which
	// installs libogc's console as stdout and so overwrites the silent writer
	// WiiStdoutHookInstall puts there; with the hook installed first, every
	// engine printf lands back on the screen.  And a haltBoot before VIDEO_Init
	// would wait on a VSync nothing has set up.
	if(!initializeVideo()){
		WiiTraceReport("WII game boot: video=failed\n");
		haltBoot("video");
	}

	if(!fatInitDefault())
		haltBoot("storage mount");

	// coop-debug probe: which layer of the SD write path actually persists?
	sdWriteProbe("boot");

	char launchPath[128];
	const char *launchDirectory =
		elfDirectory(argc, argv, launchPath, sizeof(launchPath)) ? launchPath : nullptr;

	// As early as storage allows, so a boot that never reaches the frontend still
	// leaves the reason behind.  The log has to be up before the USB mount runs:
	// its attempts are the detail most likely to explain a failed data lookup,
	// and lines written before open go nowhere.  The second call covers a loader
	// that passed no argv, and is a no-op once the first has already opened the file.
	WiiTraceOpenLog(launchDirectory);
	// A DOL launched from a read-only stick cannot keep its log beside itself;
	// the SD card's app folder is the fallback, when it exists yet.
	WiiTraceOpenLog(s_userFilesDirectory);

	// The stamp is on the screen AND in the log: whichever medium reaches the
	// user carries the exact build that ran, so a stale DOL can no longer pose.
	bootPrintf("build " REVC_WII_PLATFORM " gcc " __VERSION__ "\n");
	bootPrintf("dol %s   built %s\n", g_GIT_SHA1, WII_BUILD_STAMP);
	bootPrintf("WII game boot: launch dir=%s\n", launchDirectory ? launchDirectory : "(none)");

	// Best effort: without usb: the data lookup can still find SD installs.
	if(!mountUsbStorage())
		bootPrintf("WII storage: continuing without usb:\n");

	if(!selectInstallDirectory(launchDirectory))
		haltBoot("game data lookup");
	WiiTraceOpenLog(s_installDirectory);

	selectUserFilesDirectory();
	WiiTraceOpenLog(s_userFilesDirectory);
	bootPrintf("WII game boot: user files dir=%s\n", s_userFilesDirectory);
#ifdef WII_MEMSET_GUARD
	// The debug probes report from here on: before this, libc's own startup is
	// still using whatever reent it built, and a probe there once hung the boot.
	WiiMemGuardMarkLive();
#endif

	// Now that the boot banners are on the screen, stop the console device from
	// taking any more of it.  Installed here rather than before the banners for
	// the obvious reason, and installed over the console devoptab in place rather
	// than over the table slot, because the table slot was never the path: see
	// WiiStdoutHookInstall.
	WiiStdoutHookInstall();
	WiiTraceReport("WII log: console devoptab %s, stdout slot %s\n",
	               s_consoleDevoptab ? s_consoleDevoptab->name : "(none)",
	               devoptab_list[1] ? devoptab_list[1]->name : "(none)");

	// psInitialize stores exactly these two into RsGlobal, and the pointer has to
	// report against the same pair, so both are taken from the render mode here
	// rather than from RsGlobal, which is still empty this early.
	WiiPadInitialise(s_renderMode->fbWidth, s_renderMode->efbHeight);
	SYS_SetResetCallback(onResetButton);
	SYS_SetPowerCallback(onPowerButton);
	WPAD_SetPowerButtonCallback(onWiimotePowerButton);
	WiiTraceStartWatchdog();
	WiiTraceHeap("boot");

	bootPrintf("WII game boot: rsINITIALIZE\n");
	if(RsEventHandler(rsINITIALIZE, nullptr) == rsEVENTERROR)
		haltBoot("rsINITIALIZE");

	rw::EngineOpenParams openParameters = {
		{ s_frameBuffers[0], s_frameBuffers[1] },
		s_renderMode->fbWidth,
		s_renderMode->efbHeight
	};
	bootPrintf("WII game boot: rsRWINITIALIZE\n");
	if(RsEventHandler(rsRWINITIALIZE, &openParameters) == rsEVENTERROR){
		bootPrintf("WII game boot: rsRWINITIALIZE=failed\n");
		haltBoot("rsRWINITIALIZE");
	}

	bootPrintf("WII game boot: RenderWare initialized\n");

	// Read the settings back, here and not after InitialiseOnceAfterRW below.
	//
	// On PC this is the OS skeleton's job -- skel/glfw.cpp does it long before
	// anything else -- and the Wii has no skeleton, so without it nothing ever
	// loads reVC.ini.  Every option the player set was written correctly and then
	// silently ignored, and came back as its default on the next launch.
	//
	// It has to sit above InitialiseOnceAfterRW rather than below it, because that
	// function CONSUMES the audio preferences (it pushes the volumes, the speaker
	// config and the 3D provider into DMAudio).  Loading them afterwards would mean
	// a saved volume only took effect on the launch after next.  It also pulls in
	// the stored bindings and then re-asserts this port's own defaults over them
	// (WiiPadApplyControlDefaults at the end of LoadSettings), which is the order
	// we want.
	bootPrintf("WII game boot: loading settings\n");
	FrontEndMenuManager.LoadSettings();

	bootPrintf("WII game boot: InitialiseOnceAfterRW\n");
	if(!CGame::InitialiseOnceAfterRW())
		haltBoot("InitialiseOnceAfterRW");
	bootPrintf("WII game boot: core services initialized\n");

	// The game state machine the PC skeleton drives from its message loop.
	// The movie and PS2 memory card states have no counterpart here, so boot
	// straight into the frontend, which loads the game data only once a game
	// is actually started.
	FrontEndMenuManager.m_bGameNotLoaded = true;
	if(readAutotest()){
		// Straight into the free-roam script with the co-op camera on for more
		// than one player; the partners join in CCoop::Update as soon as their
		// controllers are there.
		CTheScripts::ScriptToLoad = 1;
		CCamera::bWiiCoopCamera = s_autotestPlayers > 1;
		CCoop::ms_nAutoJoinPartners = s_autotestPlayers - 1;
		FrontEndMenuManager.m_bStartUpFrontEndRequested = false;
		gGameState = GS_INIT_PLAYING_GAME;
	}else{
		FrontEndMenuManager.m_bStartUpFrontEndRequested = true;
		gGameState = GS_FRONTEND;
		WiiTraceReport("WII game boot: entering frontend\n");

		// Nothing to play with, no game.  This blocks on a notice and returns as
		// soon as a usable controller is there.  It also returns on RsGlobal.quit
		// (power, reset, HOME), and then the loop below does not run and the exit
		// underneath it does -- so that way out closes the log like every other one.
		waitForController();
	}

	u64 lastStallReport = 0;

	while(!RsGlobal.quit){
		const u64 frameStart = gettime();
		WiiTraceSetStep("frame begin");
		// Also cleared here so a stall reported on the frame after a reset cannot
		// inherit the previous one's worst wait.  Redundant with the clear below
		// on any frame that runs to completion, and this is the one that cannot.
		CdStreamResetWaitStats();
		switch(gGameState){
		case GS_FRONTEND:
			WiiTraceSetStep("frontend idle");
			RsEventHandler(rsFRONTENDIDLE, nullptr);
			if(FrontEndMenuManager.m_bWantToLoad){
				startSavedGame(false);
				WiiTraceReport("WII game boot: save loaded, entering game\n");
			}else if(!FrontEndMenuManager.m_bMenuActive)
				gGameState = GS_INIT_PLAYING_GAME;
			break;

		case GS_INIT_PLAYING_GAME:
			startFreshGame(false);
			WiiTraceReport("WII game boot: game data initialized\n");
			break;

		case GS_PLAYING_GAME:
			WiiTraceSetStep("playing idle");
			RsEventHandler(rsIDLE, (void*)TRUE);
			// Load Game or New Game, chosen from the pause menu.
			//
			// The desktop skeletons run this same switch inside
			//     while(!quit && !m_bWantToRestart && !SDL_QuitRequested())
			// so m_bWantToRestart is what tears the running game down and starts it
			// again -- and DoSettingsBeforeStartingAGame sets it on BOTH of those
			// choices, so it is the one signal that covers them.  This port had no
			// such loop and GS_PLAYING_GAME was terminal, so the request was never
			// consumed at all:
			//
			//   - New Game left m_bWantToRestart set with the frontend shut down and
			//     both audio fades at zero, so the game carried on in a half torn-down
			//     state instead of starting again.
			//   - Load Game additionally left m_bWantToLoad set, and that flag is what
			//     the NEXT InitialiseWhenRestarting tests to decide whether to load
			//     (Game.cpp:930), so the load never happened where it was asked for
			//     and the next unrelated start took the load branch against a world
			//     that had never been shut down for it.
			//
			// Both halves of that are the "load crashed when already in a game"
			// report.  m_bWantToLoad picks which kind of restart this is; it is set
			// for a load and left clear for a new game.
			if(FrontEndMenuManager.m_bWantToRestart){
				WiiTraceReport("WII game: restart requested from the pause menu "
				               "(%s)\n",
				               FrontEndMenuManager.m_bWantToLoad ? "load" : "new game");
				if(FrontEndMenuManager.m_bWantToLoad)
					startSavedGame(true);
				else
					startFreshGame(true);
			}
			break;

		default:
			break;
		}

		// An unattended run ends itself once it has played its time, through the
		// same quit as HOME, so the log is closed and the card synced.
		if(s_autotestPlayers > 0 && gGameState == GS_PLAYING_GAME){
			static u64 playingSince;
			if(playingSince == 0)
				playingSince = frameStart;
			else if(ticks_to_millisecs(frameStart - playingSince) >=
			        (u64)s_autotestSeconds * 1000){
				WiiTraceReport("WII autotest: %u s played, quitting\n",
				               s_autotestSeconds);
				RsGlobal.quit = TRUE;
			}
		}

		// Commits the log to the card, at most once a second.  This was only
		// being called from the wait-for-Nunchuk loop above, so for the whole of
		// actual play the log sat in its buffer: a run that froze, or that was
		// powered off mid-game, lost precisely the lines that would have said
		// what it was doing.  The cost is one fsync per second and it happens on
		// a frame that has already gone past its budget anyway.
		// One increment per completed frame, for the watchdog to judge liveness against.
		// At the very end of the iteration on purpose: a hang INSIDE a frame never
		// reaches this line, and that is exactly the case the end-of-frame stall
		// timer cannot see.  It is the whole reason the watchdog exists.
		// Last zone of the frame.  Everything the frame does is now named: game process
		// and its tail, audio, the render, and this.  Without it the frame had no
		// closing bracket, so a spin between the render finishing and the next frame
		// beginning would have reported the render's own zone.
		WiiTraceSetStep("frame end");
		WiiTraceTick();
		WiiTraceService();
		// Handed over here rather than read inside the watchdog, so that the trace
		// code stays independent of the streaming engine.  A hang that reports a
		// large pending count is spinning on a request set it cannot satisfy; one
		// that reports zero has nothing to do with streaming at all.
		WiiTraceSetStreamingState(CStreaming::ms_numModelsRequested,
		                          CStreaming::ms_numPedsLoaded);
		// Also on the watchdog line, because that is the only line a hard freeze writes.
		WiiTraceSetResidentBytes((uint32)CStreaming::ms_memoryUsed);
		// librw already maintains both of these, so this costs two reads and tells us
		// whether the arena drain is textures and rasters accumulating -- the leak the
		// code comment in the camera work names outright -- or something else entirely.
		WiiTraceSetResourceCounts(RwTexture::numAllocated, RwRaster::numAllocated,
		                         CColStore::GetLoadedColBytes(),
		                         (int)rw::gx::nativeTextureMemory);

		// Per-MEMID allocation, as running totals.
		//
		// Totals, not deltas.  Differencing here was wrong: this block runs every frame,
		// so the "delta" it produced was one frame's allocation, and since only texture
		// uploads allocate more than a few hundred KB in a single frame, the breakdown
		// reported one category and looked like a finding rather than like a mistake.
		// WiiTrace differences at the moment it prints instead, so the figure spans
		// exactly the interval being reported.
#if CREATE_LOG >= 2
		WiiTraceSetMemIdTotals((const int *)g_wiiMemidBytes, WII_MEMID_SLOTS);
#endif

		// One line for a frame that took longer than any frame should, and then
		// silence for a few seconds.  A freeze during play is otherwise entirely
		// invisible: nothing is written during a frame, so a run that hung looks
		// exactly like a run that ended.  A per-frame trace is the wrong answer to
		// that, because it fills the card and costs the very frame time it is
		// trying to measure -- so this is deliberately one debounced line rather
		// than a trace, and it is measured by the thread that stalled, which needs
		// no watchdog and no second thread to notice.
		//
		// The context is here because the obvious explanations disagree on it.
		// ms_numModelsRequested separates "outran the streamer" from "the streamer
		// was idle", and the resident and per-type loaded counts say how much was
		// in memory when it happened.  The heap is deliberately NOT sampled: that
		// walk is expensive enough to be the thing being measured.
		//
		// cdwait is the one that settles the storage question.  CdStreamSync on this
		// port is a condition variable wait with no timeout -- it returns when the
		// reader thread signals, and a thread stuck inside a read() never signals --
		// so the game thread can end a frame parked on the card with nothing to
		// show for it.  A cdwait close to the frame time means exactly that, and
		// means the frame was not slow, it was blocked; a cdwait near zero means
		// storage is not involved and the frame was slow for some other reason.
		const u64 frameEnd = gettime();
		const unsigned int frameMs = ticks_to_millisecs(frameEnd - frameStart);
		const unsigned int cdWaitMs = g_cdStreamLongestWaitMs;
		// Cleared every frame rather than only when reporting, so the number is
		// always this frame's and not whichever frame happened to notice.
		CdStreamResetWaitStats();
		if(frameMs >= kStallFrameMs &&
		   ticks_to_millisecs(frameEnd - lastStallReport) >= kStallReportGapMs){
			lastStallReport = frameEnd;
			WiiTraceReport("WII stall: frame=%ums cdwait=%ums state=%d streamReq=%d "
			               "resident=%uKB veh=%d ped=%d\n",
			               frameMs, cdWaitMs, (int)gGameState,
			               CStreaming::ms_numModelsRequested,
			               (unsigned)(CStreaming::ms_memoryUsed / 1024),
			               CStreaming::ms_numVehiclesLoaded, CStreaming::ms_numPedsLoaded);
		}
#if CREATE_LOG >= 1 && WII_PERF_LOG
		reportFrameRate(frameStart, frameEnd);
#endif
	}

	WiiTraceReport("WII game boot: exiting\n");
	sdWriteProbe("exit");
	// A present no longer waits for the GPU, so the last frame may still be
	// drawing, with librw's interrupt handlers waiting to put it on screen.
	// Nothing closes the engine on the way out, so finish that here.
	rw::gx::stopFramePacing();
	WiiTraceCloseLog();
	// HOME asked for the Wii menu rather than the loader (see WiiPadScan).  Made
	// here, with the frame finished and the log on the card.  If the IOS refuses
	// the call it returns, and falling out of main goes back to the loader instead.
	if(WiiPadReturnToMenuRequested())
		SYS_ResetSystem(SYS_RETURNTOMENU, 0, 0);
	return 0;
}
