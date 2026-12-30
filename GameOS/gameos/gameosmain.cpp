#include "gameos.hpp"
#include "gos_render.h"
#include "gos_ar.h"
#include "gos_xr.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <SDL3/SDL.h>
#ifndef DISABLE_GAMEOS_MAIN
// SDL3 has no SDL3main library: this header does its work for main() below
// (on Android it becomes the SDL_main that SDL's Java activity calls)
#include <SDL3/SDL_main.h>
#endif
#include "gos_input.h"
#include "gos_touch.h"
#include "gos_overlay.h"
#include "gos_screen_keyboard.h"
#include "android_data.h"
#include "gos_logfile.h"
#include "gos_wsl.h"

#include "utils/camera.h"
#include "utils/shader_builder.h"
#include "utils/gl_utils.h"
#include "utils/load_timer.h"
#include "utils/timing.h"
#include "utils/frame_stats.h"
#include "utils/bench_gpu.h"
#include "render_options.h"
#ifdef __linux__
#include <sys/resource.h>
#endif
#include "utils/tga_writer.h"
#include "utils/args_file.h"
#include "utils/str_bounded.h"
#include "gos_mods.h"
#include "utils/mod_picker.h"

#include <signal.h>
#include <algorithm>
#include <bit>
#include <string>
#include <vector>

#ifndef PLATFORM_WINDOWS
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#else
#include <errno.h>
#include <process.h>
#endif
#ifdef __ANDROID__
#include <jni.h>
#endif
#include "Gates/gate_cold.h"
#include "utils/mc2log.h"

extern graphics::RenderContextHandle gos_GetRenderContext();
extern void gos_DestroyRenderer();
extern void gos_RendererBeginFrame();
extern void gos_RendererEndFrame();
extern void gos_RendererHandleEvents();
extern void gos_RenderUpdateDebugInput();
extern void gos_RenderEnableDebugDrawCalls();
extern bool gos_RenderGetEnableDebugDrawCalls();
extern void gos_TakeRenderStats(uint32_t* draws, uint32_t* tris);

extern bool gosExitGameOS();

extern bool gos_CreateAudio();
extern void gos_UpdateAudio();
extern void gos_DestroyAudio();

static bool g_exit = false;
static bool g_focus_lost = false;
// the game's logic ran since the last input sample (the screen keyboard
// counts a field's missed updates only then)
static bool g_logic_since_sample = true;
static bool g_gameplay_started = false;

// -bench <csv>: fixed game step, fixed seed, no player input, per-frame
// timings written to <csv> at exit (scripts/bench.sh)
// The step is the simulation tick (code/sim_tick_clock.h, kTickSecondsF and
// kTickSeconds): the float one ulp below 1.0f / 30.0f, as in the Vulkan remaster.
static constexpr float BENCH_FRAME_LENGTH = 1000.0f / 30.0f / 1000.0f;
static_assert(std::bit_cast<unsigned>(BENCH_FRAME_LENGTH) == 0x3D088888u, "the tick's bits");
// (also the VR interface panel's longest rest, below)
static constexpr double BENCH_STEP_SECONDS = 1.0 / 30.0;
static const unsigned int BENCH_SEED = 1;
static bool g_bench = false;
void gos_SetBenchGpuHook(void (*hook)(int));
static bench::Queries<bench::TimerDriver>* gpuQueries = nullptr;

static void benchGpuStage(int part)
{
    gpuQueries->change(part == 1 ? bench::World : part == 2 ? bench::Ui : bench::Other);
}
// -bench or -deterministic: the fixed game step and seed above, so every run
// of a mission plays out the same (sound off, see InitializeGameEngine)
static bool g_fixed_step = false;

void gos_SetFixedFrameLength(float seconds);	// gameos.cpp
void gos_SetAutomatedRun(bool automated);	// gameos.cpp
// between SDL_EVENT_WILL_ENTER_BACKGROUND and SDL_EVENT_DID_ENTER_FOREGROUND: Android
// may have taken the window's surface, so nothing is drawn (gos_IsInBackground)
void gos_SetInBackground(bool background);	// gameos.cpp
// gameos.cpp: -bench named stages (gos_BenchStageId) and -benchfov
void gos_EnableBenchStages();
void gos_SetBenchFOV(float fov);
const std::vector<std::string>& gos_GetBenchStageNames();
void gos_TakeBenchStageTimes(double* out);
void gos_SetStereoSeparation(float separation);	// gameos.cpp: -stereo

// -benchscenario <fit>: the scripted scenario code/benchdirector.cpp plays.
// It names segments (timed separately) and asks for screenshots.
static const char* g_bench_csv = NULL;
static const char* g_bench_scenario = NULL;
static std::vector<std::string> g_bench_segments;   // index = FrameSample::segment
static std::string g_bench_shot;                    // screenshot for this frame

// -uismoke <walk>: the front-end screens code/uismokedriver.cpp visits
static const char* g_uismoke_walk = NULL;

const char* __stdcall gos_GetUiSmokeWalk()
{
    return g_uismoke_walk;
}

// main()'s exit status after a clean shutdown (a failed -uismoke walk)
static int g_exit_code = 0;

void __stdcall gos_SetExitCode(int code)
{
    g_exit_code = code;
}

const char* __stdcall gos_GetBenchScenario()
{
    return g_bench_scenario;
}

void __stdcall gos_BenchSegment(const char* name)
{
    if(g_bench && name)
        g_bench_segments.push_back(name);
}

void __stdcall gos_BenchScreenshot(const char* name)
{
    if(g_bench && name)
        g_bench_shot = name;
}

// The fixed tick: the seconds this game step stands for, and the ticks it ran
static double g_sim_frame_seconds = 0.0;
static uint32_t g_frame_ticks = 0;

double __stdcall gos_GetSimFrameSeconds()
{
    return g_sim_frame_seconds;
}

void __stdcall gos_NoteSimTicks(int ticks)
{
    if(ticks > 0)
        g_frame_ticks += static_cast<uint32_t>(ticks);
}

static uint32_t g_bench_state = 0;      // this frame's gos_BenchStateHash
static uint32_t g_last_state = 0;       // the latest one, for [STATEHASH] at -autoexit
static bool g_have_state = false;

void __stdcall gos_BenchStateHash(unsigned int hash)
{
    g_bench_state = hash;
    g_last_state = hash;
    g_have_state = true;
}

// <csv without .csv>_<name>.tga, so shots sit next to the run's frame CSV
static std::string bench_output_path(const char* name, const char* ext)
{
    std::string base = g_bench_csv;
    const size_t dot = base.rfind(".csv");
    if(dot != std::string::npos && dot + 4 == base.size())
        base.resize(dot);
    return base + "_" + name + ext;
}

// MC2_SHOT_FRAME's frames: "n" or "n1,n2,..."; anything that is not a
// number ends the list
static std::vector<long> parse_shot_frames(const char* text)
{
    std::vector<long> frames;
    while(text && *text) {
        char* end = NULL;
        const long f = strtol(text, &end, 10);
        if(end == text)
            break;
        frames.push_back(f);
        text = (*end == ',') ? end + 1 : NULL;
    }
    return frames;
}

// Reads back the frame just drawn (before swap) and writes it as a TGA.
static void bench_capture(const std::string& name)
{
    // The game's screen is scaled to fill the whole drawable (draw_screen's
    // viewport), which can be bigger than the game resolution, so read all of it.
    const int w = Environment.drawableWidth;
    const int h = Environment.drawableHeight;
    if(w <= 0 || h <= 0)
        return;
    std::vector<uint8_t> px((size_t)w * h * 4);
    GLint pack = 4;
    glGetIntegerv(GL_PACK_ALIGNMENT, &pack);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glPixelStorei(GL_PACK_ALIGNMENT, pack);
    const std::string path = bench_output_path(name.c_str(), ".tga");
    if(writeTGA24(path.c_str(), w, h, px.data()))
        MC2_EVENT_NOVER_OUT(Perf, "BENCH", "screenshot {}", path);
    else
        MC2_EVENT_NOVER_OUT(Perf, "BENCH", "ERROR: cannot write {}", path);
#ifndef MC2_GLES
    // MC2_SHOT_DEPTH=1: the depth buffer too, <name>_depth.pgm, 16-bit, top
    // row first: masks for staged cutscene shots (the sky is where nothing
    // was drawn; layers by distance). Desktop GL only: GLES cannot read
    // depth back.
    static const bool depth = mc2::gate::get<"MC2_SHOT_DEPTH">();
    if(depth) {
        std::vector<uint16_t> z((size_t)w * h);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, w, h, GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, z.data());
        glPixelStorei(GL_PACK_ALIGNMENT, pack);
        const std::string dpath = bench_output_path((name + "_depth").c_str(), ".pgm");
        if(writePGM16(dpath.c_str(), w, h, z.data()))
            MC2_EVENT_NOVER_OUT(Perf, "BENCH", "depth {}", dpath);
        else
            MC2_EVENT_NOVER_OUT(Perf, "BENCH", "ERROR: cannot write {}", dpath);
    }
#endif
    fflush(stdout);
}

// MC2_PERF_CTL / MC2_PERF_ACK: paths of the control and ack FIFOs given to
// "perf record --control fd:... --delay=-1" (scripts/bench.sh --perf).
// Sampling is switched on at the first gameplay frame and off when gameplay
// ends, so loading never lands in the profile. Unset: nothing happens.
// perf is Linux only; on Windows both functions do nothing.
#ifndef PLATFORM_WINDOWS
static int g_perf_ctl = -1;
static int g_perf_ack = -1;
static bool g_perf_enabled = false;
#endif

// Peak resident memory (Linux VmHWM) in MB, or -1 where unknown: printed at
// autoexit, the number that matters on a 4 GB Pi.
static long peak_resident_mb()
{
#ifdef __linux__
    FILE* f = fopen("/proc/self/status", "r");
    if(!f)
        return -1;
    char line[256];
    long kb = -1;
    while(fgets(line, sizeof(line), f))
        if(sscanf(line, "VmHWM: %ld kB", &kb) == 1)
            break;
    fclose(f);
    return kb < 0 ? -1 : kb / 1024;
#else
    return -1;
#endif
}

static void perf_control(bool enable)
{
#ifndef PLATFORM_WINDOWS
    if(g_perf_ctl < 0 || g_perf_enabled == enable)
        return;
    // drop acks left from an earlier command that timed out
    char buf[64];
    if(g_perf_ack >= 0)
        while(read(g_perf_ack, buf, sizeof(buf)) > 0) {}
    const char* cmd = enable ? "enable\n" : "disable\n";
    const ssize_t len = (ssize_t)strlen(cmd);
    if(write(g_perf_ctl, cmd, (size_t)len) != len) {
        printf("[PERF] ERROR: cannot write to the control FIFO (%s)\n", strerror(errno));
        fflush(stdout);
        return;
    }
    // wait for perf to act on it, so the first frames are not missed; but
    // not forever: a perf that never answers costs 2 s, not the whole run
    if(g_perf_ack >= 0) {
        struct pollfd p;
        p.fd = g_perf_ack;
        p.events = POLLIN;
        p.revents = 0;
        const bool acked = poll(&p, 1, 2000) > 0 && (p.revents & POLLIN) &&
                read(g_perf_ack, buf, sizeof(buf)) > 0;
        if(!acked)
            printf("[PERF] no ack from perf within 2 s\n");
    }
    g_perf_enabled = enable;
    printf("[PERF] sampling %s\n", enable ? "on" : "off");
    fflush(stdout);
#else
    (void)enable;
#endif
}

static void perf_open_control()
{
#ifndef PLATFORM_WINDOWS
    const char* ctl = mc2::gate::raw<"MC2_PERF_CTL">();
    if(!ctl || !*ctl)
        return;
    // Non-blocking opens: the launcher normally holds both FIFOs open
    // read-write, but without it a plain open would block forever. A control
    // FIFO with no reader fails (ENXIO) and perf control is switched off.
    g_perf_ctl = open(ctl, O_WRONLY | O_NONBLOCK);
    if(g_perf_ctl < 0) {
        printf("[PERF] ERROR: cannot open %s (%s); perf control off\n", ctl, strerror(errno));
        fflush(stdout);
        return;
    }
    const char* ack = mc2::gate::raw<"MC2_PERF_ACK">();
    if(ack && *ack) {
        g_perf_ack = open(ack, O_RDONLY | O_NONBLOCK);
        if(g_perf_ack < 0)
            printf("[PERF] cannot open %s (%s); not waiting for acks\n", ack, strerror(errno));
    }
#endif
}

void __stdcall gos_MarkGameplayStarted(const char* missionName)
{
    // scripts/smoke.sh requires this line before [AUTOEXIT]
    MC2_EVENT_NOVER_OUT(Smoke, "MISSION", "{} started", missionName ? missionName : "");
    fflush(stdout);
    g_gameplay_started = true;
    perf_control(true);
    // same random sequence from the first gameplay frame, whatever loading used
    if(g_fixed_step)
        gos_srand(BENCH_SEED);
}
#if 0
static camera g_camera;
#endif

static void handle_key_down( const SDL_KeyboardEvent* key ) {
    switch( key->key ) {
        case SDLK_ESCAPE:
            if(key->mod & SDL_KMOD_RALT)
                g_exit = true;
            break;
        case 'd':
            if(key->mod & SDL_KMOD_RALT)
                gos_RenderEnableDebugDrawCalls();
            break;
    }
}

// Whether the window grabs the mouse while it has focus.
//
// Under WSLg a grab never holds the Windows pointer in the window, and each one
// makes the window lose focus again at once, so after Alt+Tab back (or a click)
// the game had no focus, ignored input and showed the cursor (seen on
// 2026-11-23; with no grab, focus stayed). So there it never grabs: the cursor
// is still hidden, and a full screen window covers the screen. Only WSLg's own
// display: Xvfb (smoke runs) or another X server in WSL grab as anywhere else.
//
// Anywhere else with the same trouble (an X11 game on another Wayland desktop,
// say) is caught as it happens: focus lost within GRAB_FOCUS_LOSS_MS of a grab
// turns the grab off for the rest of the run, with a line in the log. That one
// loss still happens; a click or Alt+Tab gives the focus back.
//
// MC2_MOUSE_GRAB=0 never grabs, =1 always grabs (neither of the above).
static const Uint64 GRAB_FOCUS_LOSS_MS = 250;
static bool g_grab_off = false;     // no grab for the rest of the run
static bool g_grab_forced = false;  // MC2_MOUSE_GRAB=1
static Uint64 g_grabbed_at = 0;     // SDL_GetTicks() of the grab in place, 0 for none

static void stop_mouse_grab(const char* why)
{
    g_grab_off = true;
    printf("[INPUT] the mouse is not grabbed from now on: %s\n", why);
    fflush(stdout);
}

static bool mouse_grab_allowed()
{
    static bool decided = false;
    if(!decided) {
        decided = true;
        const char* setting = mc2::gate::raw<"MC2_MOUSE_GRAB">();
        if(setting && setting[0])
        {
            if(strcmp(setting, "0") == 0)
                stop_mouse_grab("MC2_MOUSE_GRAB=0");
            else
                g_grab_forced = true;
        }
        else if(gos_RunningInWslg())
            stop_mouse_grab("WSLg, where a grab takes the focus away");
    }
    return !g_grab_off;
}

// Focus lost: if a grab took it away, grab no more (see mouse_grab_allowed).
static void check_grab_on_focus_lost()
{
    const Uint64 grabbedAt = g_grabbed_at;
    g_grabbed_at = 0;
    if(!grabbedAt || g_grab_off || g_grab_forced)
        return;
    const Uint64 after = SDL_GetTicks() - grabbedAt;
    if(after < GRAB_FOCUS_LOSS_MS) {
        char why[96];
        snprintf(why, sizeof(why), "focus lost %u ms after a grab, which this display does not take", (unsigned)after);
        stop_mouse_grab(why);
    }
}

static void set_mouse_capture(bool enabled)
{
    graphics::RenderWindowHandle win = gos_GetWindow();
    bool fullscreen = graphics::is_window_fullscreen(win);
    const bool capture = enabled /*&& fullscreen*/ && mouse_grab_allowed();
    graphics::grab_window(win, capture);

    // With no grab there is no capture either: on X11 a capture is a pointer
    // grab too, with the same trouble. So in a window, a drag that ends
    // outside it never sees its button go up, and ends at the next click.
    SDL_CaptureMouse(capture);
    if(enabled)
        SDL_HideCursor();
    else
        SDL_ShowCursor();
    g_grabbed_at = capture ? (SDL_GetTicks() | 1u) : 0;
}

// The window events that decide who has the mouse, with the state after each:
// how the WSLg grab trouble was found, and how the next one will be. Rare: a
// line per Alt+Tab, minimize or restore, none per frame. (Not the pointer
// crossing the window's edge, which with no grab can be hundreds a game.)
static void log_window_event(const SDL_Event& event)
{
    static const struct { Uint32 event; const char* name; } logged[] = {
        { SDL_EVENT_WINDOW_FOCUS_GAINED, "focus gained" },
        { SDL_EVENT_WINDOW_FOCUS_LOST,   "focus lost" },
        { SDL_EVENT_WINDOW_MINIMIZED,    "minimized" },
        { SDL_EVENT_WINDOW_RESTORED,     "restored" },
        { SDL_EVENT_WINDOW_SHOWN,        "shown" },
        { SDL_EVENT_WINDOW_HIDDEN,       "hidden" },
    };
    const char* name = nullptr;
    for(const auto& e : logged) {
        if(e.event == event.type)
            name = e.name;
    }
    if(!name)
        return;
    SDL_Window* window = SDL_GetWindowFromID(event.window.windowID);
    const Uint32 flags = window ? SDL_GetWindowFlags(window) : 0;
    printf("[INPUT] %u ms: window %s: input focus %d, mouse focus %d, grabbed %d, ignored %d\n",
        (unsigned)SDL_GetTicks(), name,
        (flags & SDL_WINDOW_INPUT_FOCUS) ? 1 : 0, (flags & SDL_WINDOW_MOUSE_FOCUS) ? 1 : 0,
        (window && SDL_GetWindowMouseGrab(window)) ? 1 : 0,
        (g_focus_lost && event.type != SDL_EVENT_WINDOW_FOCUS_GAINED) ? 1 : 0);
    fflush(stdout);
}

// sample: the game runs this frame, so read the keys and buttons now. A frame
// that skips it (the path worker still busy, below) leaves them: sampling then
// would turn a press into "held" before the game saw it, and the click is lost.
// reset: the last sample was used, start the mouse motion and wheel afresh.
static void process_events( bool sample, bool reset ) {

    if(reset)
        input::beginUpdateMouseState();

    SDL_Event event;
    while( SDL_PollEvent( &event ) ) {

        log_window_event(event);

        // the app's own events come whether or not the window has focus
        // (Android takes it away before the app goes into the background)
        const bool appEvent = event.type == SDL_EVENT_WILL_ENTER_BACKGROUND || event.type == SDL_EVENT_DID_ENTER_FOREGROUND
            || event.type == SDL_EVENT_RENDER_DEVICE_RESET || event.type == SDL_EVENT_QUIT;
        if(g_focus_lost && !appEvent) {
            if(event.type != SDL_EVENT_WINDOW_FOCUS_GAINED) {
                continue;
            } else {
                g_focus_lost = false;
            }
        }

        // -autoexit / -bench: a stray key or the cursor at a screen edge
        // (camera scroll) would change what is drawn; only quit and window
        // events get through
        if(gos_IsAutomatedRun()) {
            switch( event.type ) {
            case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: case SDL_EVENT_MOUSE_MOTION:
            case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: case SDL_EVENT_MOUSE_WHEEL:
            case SDL_EVENT_FINGER_DOWN: case SDL_EVENT_FINGER_UP: case SDL_EVENT_FINGER_MOTION:
                continue;
            }
        }

        switch( event.type ) {
        case SDL_EVENT_KEY_DOWN:
            handle_key_down( &event.key );
            // fallthrough
        case SDL_EVENT_KEY_UP:
            input::handleKeyEvent(&event);
            break;
        case SDL_EVENT_QUIT:
            g_exit = true;
            break;
        // Android: the app is going into the background. These two events
        // arrive together; SDL then blocks this thread in a later event poll
        // until the app comes back (SDL_HINT_ANDROID_BLOCK_ON_PAUSE), and
        // pauses the sound itself. The game pauses its mission now: the
        // system may close the app without another frame.
        case SDL_EVENT_WILL_ENTER_BACKGROUND:
            printf("[APP] going into the background\n");
            fflush(stdout);
            gos_touch::cancel();
            gos_ar::pause();         // lets go of the camera
            // set first: a STOP in the suspend save must not wait on a
            // message box nobody can see (gameos_debugging.cpp)
            gos_SetInBackground(true);
            if(!gos_IsAutomatedRun() && Environment.AppSuspending)
                Environment.AppSuspending();
            break;
        case SDL_EVENT_DID_ENTER_FOREGROUND:
            printf("[APP] back in the foreground\n");
            gos_SetInBackground(false);
            gos_ar::resume();
            if(!gos_IsAutomatedRun() && Environment.AppResumed)
                Environment.AppResumed();
            break;
        // SDL found the GL context gone when the app came back and made a
        // new one. Every texture and buffer went with the old one, and the
        // engine cannot reload them (MOBILE.md, app lifecycle): quit rather
        // than draw garbage or crash.
        case SDL_EVENT_RENDER_DEVICE_RESET:
            printf("[APP] FATAL: the GL context was lost in the background; the game cannot reload its textures, quitting\n");
            g_exit = true;
            break;
        case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        {
            float w = (float)event.window.data1;(void)w;
            float h = (float)event.window.data2;(void)h;
            SPEW(("INPUT", "resize event: w: %f h:%f\n", w, h));
#ifdef __ANDROID__
            // the game keeps Android's surface at whatever size it is
            // (keepSurface, gameos_graphics.cpp): follow it when Android
            // changes it (split screen, a foldable), or the picture and
            // the touch and mouse positions are scaled to the old size
            if(gos_GetWindow())
                graphics::get_drawable_size(gos_GetWindow(), &Environment.drawableWidth, &Environment.drawableHeight);
#endif
            break;
        }
        case SDL_EVENT_WINDOW_FOCUS_LOST:
#ifdef __ANDROID__
            printf("[APP] focus lost\n");
#endif
            g_focus_lost = true;
            gos_touch::cancel();
            check_grab_on_focus_lost();
            set_mouse_capture(false);
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
#ifdef __ANDROID__
            printf("[APP] focus gained\n");
#endif
            g_focus_lost = false;
            set_mouse_capture(true);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            input::handleMouseMotion(&event);
            gos_touch::mouseUsed(&event);
            break;
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_MOTION:
            gos_touch::handleEvent(&event);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            //input::handleMouseButton(&event);
            gos_touch::mouseUsed(&event);
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            input::handleMouseWheel(&event);
            break;
        }
    }

    // -autoexit / -bench: the polled SDL state would let the desktop's (or
    // the Pi's) keyboard and mouse in. Keys and buttons stay released and the
    // cursor sits at the centre (at 0, 0 the game would edge-scroll up and
    // left every frame).
    if(gos_IsAutomatedRun()) {
        input::pinMouse(0.5f * (float)Environment.drawableWidth, 0.5f * (float)Environment.drawableHeight);
        return;
    }

    // VR controllers: every frame, so a quick press is held until sampled
    gos_xr::pollInput();
    // the touch screen, the same way
    gos_touch::poll(sample);

    if(sample) {
        input::updateMouseState();
        // a press on the screen keyboard is its key, not a click
        gos_screen_keyboard::sample(g_logic_since_sample);
        g_logic_since_sample = false;
        input::updateKeyboardState();
        // an open overlay screen takes them all
        gos_overlay::sample();
    }
}

extern bool g_disable_quads;

static void draw_screen( void )
{
    g_disable_quads = false;
    const bool hudResting = gos_xr::hudResting();   // keeps the window's frame
    if(!hudResting)
        glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
    glCullFace(GL_FRONT);
    //CHECK_GL_ERROR;
    
    // the whole window, or on a phone the game's shape fitted into it (the
    // glClears above take the bars to black)
    int viewport[4];
    gos_GetWindowViewport(viewport);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);

    CHECK_GL_ERROR;

    // TODO: reset all states to sane defaults!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
    glDepthMask(GL_TRUE);
    if(!hudResting)
        glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );

    // VR: wait for the headset's frame and find the eyes before drawing; a
    // phone's tabletop: the newest camera image and where the phone is
    gos_xr::beginFrame();
    gos_ar::beginFrame();
    gos_RendererBeginFrame();
    Environment.UpdateRenderers();
    gos_RendererEndFrame();

    glUseProgram(0);
    //CHECK_GL_ERROR;
}

extern float frameRate;

#ifdef __ANDROID__
// Android has no shell, no working directory of ours and no HOME: run in the
// app's files folder (where adb pushes the data), take the command line from
// mc2args.txt there (format: utils/args_file.h) and log to mc2.log beside it.
static bool android_prepare(int& argc, char**& argv)
{
    static std::vector<std::string> args;   // argv points into these
    static std::vector<char*> argvs;
    const char* dir = SDL_GetAndroidExternalStoragePath();
    if(dir && chdir(dir) == 0)
        setenv("HOME", dir, 1);
    gos_LogFileKeepPrevious();
    if(freopen("mc2.log", "w", stdout)) {
        dup2(fileno(stdout), fileno(stderr));
        setvbuf(stdout, NULL, _IOLBF, 0);
    }
    printf("[ANDROID] files folder: %s\n", dir ? dir : SDL_GetError());

    // On OpenSL a steady buzz at about 1 Hz came in late in long Quest sessions,
    // and it was not in the game's mix. Not overwriting: the environment or
    // mc2args.txt can still choose. A driver is only passed over if its library
    // cannot be set up: one that fails later, opening the device, gets no second try.
    // (SDL3 has no Java AudioTrack driver, SDL2's "android", and still reads
    // SDL2's name for this variable when its own, SDL_AUDIO_DRIVER, is unset.)
    setenv("SDL_AUDIODRIVER", "aaudio,openslES", 0);

    // a full APK carries the game data: copied here on the first start
    if(!android_data::install())
        return false;
    android_data::firstStartSettings();

    if(argc > 1)
        return true;
    // by full path: SDL resolves a relative one against the internal storage
    // folder and the APK assets, not the current directory
    const std::string argsPath = std::string(dir ? dir : ".") + "/mc2args.txt";
    size_t len = 0;
    char* text = (char*)SDL_LoadFile(argsPath.c_str(), &len);
    if(!text) {
        printf("[ANDROID] no %s, starting normally\n", argsPath.c_str());
        return true;
    }
    args = args_file::parse(std::string(text, len));
    SDL_free(text);

    // e.g. MC2_VSYNC=0 MC2_STOP_EXITS=1 for bench runs
    for(const auto& setting : args_file::takeEnv(args)) {
        setenv(setting.first.c_str(), setting.second.c_str(), 1);
        printf("[ANDROID] %s=%s\n", setting.first.c_str(), setting.second.c_str());
    }
    // gate reads from now on see these values. A global that copied a gate
    // before main (freeCamera, useLOSAngle: MC2_FREE_CAMERA) keeps the old
    // one, as with getenv; the [CONFIG v1] dump names it (warn=premain)
    mc2::gate::invalidateAll();
    args.insert(args.begin(), (argc > 0 && argv[0]) ? argv[0] : "mc2");
    for(std::string& a : args)
        argvs.push_back(&a[0]);
    argvs.push_back(NULL);
    argc = (int)args.size();
    argv = argvs.data();
    printf("[ANDROID] mc2args.txt:");
    for(int i = 1; i < argc; ++i)
        printf(" %s", argv[i]);
    printf("\n");
    return true;
}
#endif

#ifndef DISABLE_GAMEOS_MAIN
// Every return from main. On Android, SDL's activity starts main again in
// this process if the window comes back before the activity has finished
// (SDLActivity.handleNativeState), over this run's globals: the game's sound
// system outlives the audio engine, a crash at the first volume set. The
// process ends instead.
// The game asked to start again (the main menu's MODS,
// planning/future-features/QUEST-ONE-APP.md): mods bind once, at start, so
// the game options.cfg now names needs a new process. An automated run ends
// instead; the line the game printed says what it would have done.
static void restart_app()
{
    if(!gos_RestartRequested() || gos_IsAutomatedRun())
        return;
    fflush(stdout);
    fflush(stderr);
#if defined(__ANDROID__)
    // MC2Activity.restartApp(): a small activity in its own process starts
    // this one again once this process has gone
    JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if(!env || !activity) {
        MC2_EVENT_NOVER(Core, "MODS", "cannot restart: no activity");
        return;
    }
    jclass cls = env->GetObjectClass(activity);
    jmethodID restart = cls ? env->GetMethodID(cls, "restartApp", "()V") : nullptr;
    if(restart)
        env->CallVoidMethod(activity, restart);
    if(env->ExceptionCheck()) {
        env->ExceptionClear();
        MC2_EVENT_NOVER(Core, "MODS", "cannot restart: restartApp failed");
    } else if(!restart) {
        MC2_EVENT_NOVER(Core, "MODS", "cannot restart: no MC2Activity.restartApp");
    } else {
        MC2_EVENT_NOVER_OUT(Core, "MODS", "restarting");
    }
    if(cls)
        env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    fflush(stdout);
#else
    // this run's command line less what belongs to the run, -mod (which
    // would win over options.cfg) among it. A game chosen by the environment
    // cannot be changed in the game (code/game_picker.h, Refuse), so it
    // is never here.
    std::vector<std::string> args = gos_RestartArgs();
    if(args.empty())
        return;
#ifdef PLATFORM_WINDOWS
    char* exe = nullptr;   // this program's full path
    if(_get_pgmptr(&exe) != 0 || !exe) {
        MC2_EVENT_NOVER(Core, "MODS", "cannot restart: no program path");
        return;
    }
    // _spawnv joins the arguments with spaces
    for(std::string& a : args)
        a = mod_picker::spawnArgument(a);
#endif
    std::vector<char*> argv;
    for(std::string& a : args)
        argv.push_back(a.data());
    argv.push_back(nullptr);
    gos_LogFileHandOver();
#ifdef PLATFORM_WINDOWS
    if(_spawnv(_P_NOWAIT, exe, argv.data()) == -1)
        MC2_EVENT_NOVER(Core, "MODS", "cannot restart {}: error {}", exe, errno);
#else
    execv("/proc/self/exe", argv.data());
    // no /proc (not Linux): by the name it was started with
    execvp(argv[0], argv.data());
    MC2_EVENT_NOVER(Core, "MODS", "cannot restart {}: {}", argv[0], strerror(errno));
#endif
    fflush(stdout);
#endif
}

static int end_main(int code)
{
    gos_LogFileClosed(code);    // before restart_app hands the log over
    if(code == 0)
        restart_app();
#ifdef __ANDROID__
    printf("[APP] main ended: closing the process\n");
    fflush(stdout);
    fflush(stderr);
    _exit(code);
#endif
    return code;
}

int main(int argc, char** argv)
{
    // gate reads from here on are not static initialisers' (Gates/gate_cold.h)
    mc2::gate::markMainEntered();
#ifdef __ANDROID__
    if(!android_prepare(argc, argv))
        return end_main(1);
#endif
    // MC2_LOG / MC2_LOG_DECORATE, after Android's mc2args.txt has set the environment
    mc2::log::init();
    gos_touch::init();
    //signal(SIGTRAP, SIG_IGN);

    // gather command line
	size_t cmdline_len = 0;
    for(int i=0;i<argc;++i) {
        cmdline_len += strlen(argv[i]);
        cmdline_len += 1; // ' '
    }
    char* cmdline = new char[cmdline_len + 1];
    size_t offset = 0;
    for(int i=0;i<argc;++i) {
        size_t arglen = strlen(argv[i]);
        memcpy(cmdline + offset, argv[i], arglen);
        cmdline[offset + arglen] = ' ';
        offset += arglen + 1;
    }
    cmdline[cmdline_len] = '\0';

    // -autoexit <frames>: quit cleanly after that many frames of gameplay,
    // counted from gos_MarkGameplayStarted() (smoke runs, scripts/smoke.sh).
    // The game's own command-line parser ignores it.
    long autoexit_frames = 0;
    // -suspendexit <frames>: after that many gameplay frames, act as if the
    // app went into the background and the system closed it there (the
    // game's AppSuspending, then quit), to test the resume save on a desktop
    long suspendexit_frames = 0;
    const char* bench_csv = NULL;
    float bench_fov = 0.0f;
    bool timeGpu = false;
    for(int i=1;i<argc-1;++i) {
        if(0 == strcmp(argv[i], "-autoexit"))
            autoexit_frames = atol(argv[i+1]);
        if(0 == strcmp(argv[i], "-suspendexit"))
            suspendexit_frames = atol(argv[i+1]);
        if(0 == strcmp(argv[i], "-bench"))
            bench_csv = argv[i+1];
        if(0 == strcmp(argv[i], "-benchscenario"))
            g_bench_scenario = argv[i+1];
        if(0 == strcmp(argv[i], "-benchgpu"))
            timeGpu = atoi(argv[i+1]) != 0;
        if(0 == strcmp(argv[i], "-benchfov"))
            bench_fov = static_cast<float>(atof(argv[i+1]));
        if(0 == strcmp(argv[i], "-uismoke"))
            g_uismoke_walk = argv[i+1];
        // -stereo <separation>: side-by-side stereo debug view, eye
        // cameras <separation> world units apart (VR plan, Phase 1)
        if(0 == strcmp(argv[i], "-stereo"))
            gos_SetStereoSeparation((float)atof(argv[i+1]));
    }
    // a player's run keeps a log file and records a crash; an automated run's
    // output is read from the terminal by the script that started it
    const bool automated = bench_csv != NULL || autoexit_frames > 0 || g_uismoke_walk != NULL;
    if(!automated) {
#ifndef __ANDROID__
        gos_LogFileStart();
#endif
        gos_LogFileHeader();
    }
    // on an automated run too: to stderr, and scripts/net_smoke.sh names the lines
    gos_LogFileCatchCrashes();
    // a run that hangs says where, automated or not (STALL-DUMP.md)
    gos_StallWatchStart();
    // the MC2_* switches this run sees, as [CONFIG v1] lines: those the
    // environment sets, then a summary (MC2_CONFIG_DUMP=all: every one)
    mc2::gate::dumpConfig(stderr);

    // -mod <id> / MC2_ACTIVE_MOD: mods/<id>/ is read before the game folder
    // (planning/future-features/MOD-FORMAT.md). Before any game file is read,
    // after the log file starts, so the load order or the error is in it.
    if(!gos_ModsInit(argc, argv))
        return end_main(2);

    // -deterministic: -bench's fixed step and seed without its CSV, so two
    // -autoexit runs of a mission end in the same state (scripts/smoke.sh
    // --deterministic compares the [STATEHASH] lines). Takes no value, so it is
    // looked for in every argument.
    bool deterministic = false;
    for(int i=1;i<argc;++i)
        if(0 == strcmp(argv[i], "-deterministic"))
            deterministic = true;
    if(deterministic)
        printf("[DETERMINISTIC] fixed %.4f s game step, seed %u, sound off\n",
                BENCH_FRAME_LENGTH, BENCH_SEED);
    g_bench = bench_csv != NULL;
    g_fixed_step = g_bench || deterministic;
    gos_SetFixedFrameLength(g_fixed_step ? BENCH_FRAME_LENGTH : 0.0f);
    gos_SetAutomatedRun(automated);
    if(bench_fov < 0.0f || bench_fov >= 170.0f) {
        // tan(fov / 2) in the projection breaks down towards 180
        fprintf(stderr, "-benchfov %g: must be between 0 (off) and 170 degrees\n", bench_fov);
        return end_main(2);
    }
    if(g_bench) {
        gos_EnableBenchStages();
        gos_SetBenchFOV(bench_fov);
    }
    g_bench_csv = bench_csv;
    perf_open_control();
    std::vector<frame_stats::FrameSample> bench_frames;
    if(g_bench)
        bench_frames.reserve(autoexit_frames > 0 ? autoexit_frames : 10000);
    // the game skips its timeGetTime() seed with a fixed step
    if(g_fixed_step)
        gos_srand(BENCH_SEED);

    // fills in Environment structure
    GetGameOSEnvironment(cmdline);

    delete[] cmdline;
    cmdline = NULL;

    const auto loadStart = SDL_GetTicksNS();
    Environment.InitializeGameEngine();
    bench::TimerDriver timer;
    bench::Queries<bench::TimerDriver> queries(timer);
    double loadMs = 0.0;
    bool gpuEnabled = false;

	timing::init();

    graphics::RenderWindowHandle win = gos_GetWindow();
    graphics::RenderContextHandle ctx = gos_GetRenderContext();

    long frame_count = 0;
    double total_sec = 0.0;
    // The game runs every frame, in VR every headset frame: its tick clock
    // runs the sim at 30 Hz inside, and the frames between ticks draw the
    // units between them (SIM-TICK.md step 3c). A frame that comes while the
    // path worker is still on the last tick's paths skips it, and draws the
    // last frame's lists from the new head pose: DoGameLogic waits for the
    // worker first, so the worker has those frames to itself.
    double logic_wait = 0.0;    // seconds since the game last ran
    long frames_since_logic = 0;// frames drawn since the game last ran
    double last_dt = 0.0;
    bool ran_logic = false;
    bool input_used = true;     // the last input sample went to the game
    // VR: the interface panel redraws at most once a tick's time (menus and
    // a paused mission change too, and a high game speed ticks nearly every
    // headset frame)
    double hud_wait = 0.0;

    if(mc2::gate::get<"MC2_OVERLAY_TEST">())
        gos_overlay::openTest();

    // MC2_STALL_TEST=<seconds>: the loop sleeps that long once, to try the watchdog
    const int stall_test_seconds = mc2::gate::get<"MC2_STALL_TEST">();
    long passes = 0;

    while( !g_exit ) {

        gos_StallWatchBeat();
        if(stall_test_seconds > 0 && ++passes == 300) {
            printf("[STALL] test: the main loop sleeps %d s\n", stall_test_seconds);
            fflush(stdout);
            SDL_Delay(static_cast<Uint32>(stall_test_seconds) * 1000u);
        }

		uint64_t start_tick = timing::gettickcount();

        logic_wait += last_dt;
        if(ran_logic)
            ++frames_since_logic;
        // a fixed step never skips: DoGameLogic waits for the worker, so
        // the ticks a run plays do not depend on the worker's timing
        const bool run_logic = !ran_logic || g_fixed_step || !gos_GameStepHeldBack();
        // the game's frameLength is 1 / frameRate: the time since it last
        // ran, not since the last frame
        if(run_logic && frames_since_logic > 1)
            frameRate = static_cast<float>(1.0 / logic_wait);

        process_events(run_logic, input_used);
        input_used = run_logic;
        // not another frame: after a lost GL context it would draw with a
        // dead one
        if(g_exit)
            break;
        // a frame drawn now would go to a surface Android has taken away
        // (GL_OUT_OF_MEMORY on a Pixel 9); the next event poll blocks until
        // the app is back
        if(gos_IsInBackground()) {
            input_used = false;
            continue;
        }

		uint64_t logic_tick = timing::gettickcount();
        if(run_logic) {
            // what the tick clock banks this run: with a fixed step, 1/30 s
            // a frame on a flat screen and the display period a headset frame
            // in VR (30 ticks for 72 frames), else real time
            if(!g_fixed_step)
                g_sim_frame_seconds = logic_wait;
            else if(gos_xr::active())
                g_sim_frame_seconds = static_cast<double>(frames_since_logic) * gos_xr::displayPeriod();
            else
                g_sim_frame_seconds = BENCH_STEP_SECONDS;
            logic_wait = 0.0;
            frames_since_logic = 0;
            ran_logic = true;
            if(gos_RenderGetEnableDebugDrawCalls()) {
                gos_RenderUpdateDebugInput();
            } else {
                Environment.DoGameLogic();
                gos_overlay::update();
                g_logic_since_sample = true;
            }
        }

        win = gos_GetWindow();
        ctx = gos_GetRenderContext();

		gos_RendererHandleEvents();
        gos_UpdateAudio();

        graphics::make_current_context(ctx);
		uint64_t render_tick = timing::gettickcount();
        // MC2_SHOT_FRAME=n (with -bench): a screenshot of frame n of the run
        // (headset frames in VR), named "shot", for missions without a bench
        // scenario. A list, n1,n2,...: one each, named "shot<n>" (staged
        // cutscene art, planning/future-features/ENGINE-STAGED-ART.md).
        static const std::vector<long> shot_frames = parse_shot_frames(mc2::gate::raw<"MC2_SHOT_FRAME">());
        if(g_bench && g_gameplay_started &&
           std::find(shot_frames.begin(), shot_frames.end(), frame_count) != shot_frames.end())
            g_bench_shot = shot_frames.size() == 1 ? std::string("shot") : "shot" + std::to_string(frame_count);
        hud_wait += last_dt;
        const bool hud_due = run_logic && hud_wait >= BENCH_STEP_SECONDS;
        if(hud_due)
            hud_wait = 0.0;
        gos_xr::hudFrame(hud_due);
        if (g_bench && g_gameplay_started) {
            if (bench_frames.empty()) {
                loadMs = static_cast<double>(SDL_GetTicksNS() - loadStart) / 1e6;
                gpuEnabled = timeGpu && timer.initialize();
                if (gpuEnabled) {
                    gpuQueries = &queries;
                    gos_SetBenchGpuHook(benchGpuStage);
                }
            }
            if (gpuEnabled) queries.start(bench_frames.size());
        }
        draw_screen();
        if (gpuEnabled) queries.finish();
		uint64_t capture_ticks = 0;
        if(!g_bench_shot.empty()) {
            // not part of the frame: its time is taken off the timings below.
            // Finish the frame's GPU work first, or glReadPixels waits for it
            // inside the capture span and the shot frame looks too fast.
            glFinish();
            uint64_t capture_tick = timing::gettickcount();
            bench_capture(g_bench_shot);
            g_bench_shot.clear();
            capture_ticks = timing::gettickcount() - capture_tick;
        }
		uint64_t swap_tick = timing::gettickcount();
        graphics::swap_window(win);
        if(g_gameplay_started)
            load_timer::end();      // the mission's first frame is on the screen
		uint64_t swapped_tick = timing::gettickcount();

        g_exit |= gosExitGameOS() || gos_xr::exitRequested();

		uint64_t end_tick = timing::gettickcount();
		double dt_sec = timing::ticks2sec(end_tick - start_tick - capture_ticks);
		frameRate = static_cast<float>(1.0 / dt_sec);
		last_dt = dt_sec;

        uint32_t draws = 0, tris = 0;
        gos_TakeRenderStats(&draws, &tris);
        double stage_ms[frame_stats::kMaxStages];
        gos_TakeBenchStageTimes(stage_ms);
        const uint32_t frame_ticks = g_frame_ticks;
        g_frame_ticks = 0;
        mc2::log::tickFrame();   // MC2_LOG_EVERY_N_FRAMES

        if(g_gameplay_started) {
            ++frame_count;
            total_sec += dt_sec;
            if(g_bench) {
                frame_stats::FrameSample s;
                s.total_ms = dt_sec * 1000.0;
                s.logic_ms = timing::ticks2ms(render_tick - logic_tick);
                s.render_ms = timing::ticks2ms(swap_tick - render_tick - capture_ticks);
                s.swap_ms = timing::ticks2ms(swapped_tick - swap_tick);
                s.draws = draws;
                s.tris = tris;
                s.segment = g_bench_segments.empty() ? 0 : (uint32_t)(g_bench_segments.size() - 1);
                s.state = g_bench_state;
                g_bench_state = 0;
                s.ticks = frame_ticks;
                memcpy(s.stage_ms, stage_ms, sizeof(stage_ms));
                bench_frames.push_back(s);
            }
        }
        if(suspendexit_frames > 0 && frame_count >= suspendexit_frames && !g_exit) {
            printf("[SUSPENDEXIT] after %ld gameplay frames\n", frame_count);
            if(Environment.AppSuspending)
                Environment.AppSuspending();
            fflush(stdout);
            g_exit = true;
        }
        if(autoexit_frames > 0 && frame_count >= autoexit_frames) {
            // scripts/smoke.sh treats a missing [AUTOEXIT] line as a failure
            MC2_EVENT_NOVER_OUT(Smoke, "AUTOEXIT", "{} gameplay frames in {:.1f} s ({:.1f} fps)", frame_count,
                    total_sec, total_sec > 0.0 ? frame_count / total_sec : 0.0);
            const long peak_mb = peak_resident_mb();
            if(peak_mb >= 0)
                printf("[MEM] peak resident %ld MB\n", peak_mb);
            // the game-state checksum after the last frame (fixed step only:
            // otherwise it differs between runs anyway)
            if(g_fixed_step && g_have_state)
                MC2_EVENT_NOVER_OUT(Smoke, "STATEHASH", "{:08x}", static_cast<unsigned>(g_last_state));
            fflush(stdout);
            g_exit = true;
        }
    }

    // A game that quit before -autoexit's frames (a won -mission run) still
    // reports its end state, for smoke.sh --deterministic
    if(autoexit_frames > 0 && frame_count < autoexit_frames && g_fixed_step && g_have_state) {
        MC2_EVENT_NOVER_OUT(Smoke, "STATEHASH", "{:08x}", static_cast<unsigned>(g_last_state));
        fflush(stdout);
    }

    // stop sampling before the CSV write and shutdown
    perf_control(false);

    // written after the loop so file IO never lands inside a measured frame
    if(g_bench) {
        if (gpuEnabled) {
            gos_SetBenchGpuHook(nullptr);
            gpuQueries = nullptr;
            if (!gos_IsInBackground() && SDL_GL_GetCurrentContext()) {
                // After the last sample, outside the measured loop.
                glFinish();
                queries.collect();
                timer.release();
            }
        }
        printf("[AUDIT] init_ms=%.2f gpu=%s", loadMs,
               !timeGpu ? "off" : gpuEnabled ? "enabled" : "unsupported");
#ifdef __linux__
        struct rusage usage{};
        if (getrusage(RUSAGE_SELF, &usage) == 0)
            printf(" rss_kib=%ld", static_cast<long>(usage.ru_maxrss));
#endif
        for (const auto& option : mc2::render_options::table())
            printf(" %.*s=%.6g", static_cast<int>(option.key.size()), option.key.data(),
                   mc2::render_options::get(mc2::render_options::current(), option));
        printf("\n");
        const std::vector<std::string>& stages = gos_GetBenchStageNames();
        // one line per scenario segment, then the whole run
        for(size_t seg = 0; seg < g_bench_segments.size(); ++seg) {
            std::vector<frame_stats::FrameSample> part;
            for(size_t i = 0; i < bench_frames.size(); ++i)
                if(bench_frames[i].segment == seg)
                    part.push_back(bench_frames[i]);
            printf("%s\n", frame_stats::summaryLine(g_bench_segments[seg].c_str(),
                        frame_stats::summarize(part), stages).c_str());
        }
        printf("%s\n", frame_stats::summaryLine("all", frame_stats::summarize(bench_frames),
                    stages).c_str());
        FILE* f = fopen(bench_csv, "w");
        if(f) {
            fprintf(f, "%s%s\n", frame_stats::csvHeader(stages).c_str(),
                    timeGpu ? ",gpu_ms,gpu_world_ms,gpu_ui_ms" : "");
            for(size_t i = 0; i < bench_frames.size(); ++i) {
                fprintf(f, "%s", frame_stats::csvRow(static_cast<long>(i), bench_frames[i], stages).c_str());
                if (timeGpu) {
                    if (i < queries.results.size() && queries.results[i].total >= 0) {
                        const auto& sample = queries.results[i];
                        fprintf(f, ",%.4f,%.4f,%.4f", sample.total, sample.world, sample.ui);
                    } else {
                        fprintf(f, ",,,");
                    }
                }
                fprintf(f, "\n");
            }
            fclose(f);
        } else {
            MC2_EVENT_NOVER_OUT(Perf, "BENCH", "ERROR: cannot write {}", bench_csv);
        }
        fflush(stdout);
    }

    Environment.TerminateGameEngine();

    return end_main(g_exit_code);
}
#endif // DISABLE_GAMEOS_MAIN
