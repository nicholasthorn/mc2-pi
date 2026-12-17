#include "gos_render.h"

#ifdef PLATFORM_WINDOWS
#include <windows.h>
#endif
#include <stdio.h>
#include <stdlib.h> // getenv
#include <assert.h>
#include <SDL3/SDL.h>
#include "utils/graphics.h"
#include "utils/logging.h"
#include "gos_ar.h"
#include "gos_xr.h"
#include "Gates/gate.h"

#ifndef PLATFORM_WINDOWS
#define __stdcall
#endif
bool __stdcall gos_IsAutomatedRun();	// gameos.cpp

// FIXME: think how to make it better when different parts need window
SDL_Window* g_sdl_window = NULL;

namespace graphics {

static bool VERBOSE_VIDEO = true;
static bool VERBOSE_RENDER = true;
static bool VERBOSE_MODES = true;
static bool s_vsync_wanted = true;

struct RenderWindow {
    SDL_Window* window_;
    int width_;
    int height_;
    int dpi_scale_;
};

struct RenderContext {
   SDL_GLContext glcontext_;
   RenderWindow* render_window_;
};

// SDL3 names displays by an ID; the game and options.cfg count them from 0,
// in SDL_GetDisplays() order. 0 (no display) for an index out of range.
static SDL_DisplayID display_id(int display_index)
{
    int n = 0;
    SDL_DisplayID* ids = SDL_GetDisplays(&n);
    SDL_DisplayID id = 0;
    if (ids && display_index >= 0 && display_index < n)
        id = ids[display_index];
    SDL_free(ids);
    return id;
}

int get_num_displays()
{
    int n = 0;
    SDL_free(SDL_GetDisplays(&n));
    return n;
}

const char* get_display_name(int display_index)
{
    const char* name = SDL_GetDisplayName(display_id(display_index));
    return name ? name : "";
}

// the position of a display in SDL_GetDisplays(), 0 when it is not there
static int display_index_of(SDL_DisplayID id)
{
    int n = 0;
    SDL_DisplayID* ids = SDL_GetDisplays(&n);
    int index = 0;
    for (int i = 0; ids && i < n; ++i) {
        if (ids[i] == id) {
            index = i;
            break;
        }
    }
    SDL_free(ids);
    return index;
}

// a pixel format's channel masks, as the SDL2 code printed them
static void print_masks(int indent, SDL_PixelFormat format)
{
    int bpp = 0;
    Uint32 Rmask = 0, Gmask = 0, Bmask = 0, Amask = 0;
    SDL_GetMasksForPixelFormat(format, &bpp, &Rmask, &Gmask, &Bmask, &Amask);
    if (Rmask || Gmask || Bmask) {
        fprintf(stderr, "%*sRed Mask   = 0x%.8x\n", indent, "", Rmask);
        fprintf(stderr, "%*sGreen Mask = 0x%.8x\n", indent, "", Gmask);
        fprintf(stderr, "%*sBlue Mask  = 0x%.8x\n", indent, "", Bmask);
        if (Amask)
            fprintf(stderr, "%*sAlpha Mask = 0x%.8x\n", indent, "", Amask);
    }
}

//==============================================================================
// MC2_VSYNC=0 turns vsync off, e.g. to measure frame rate past the display
// refresh rate: exactly "0" (the remaster's MC2_VSYNC is an opt-in instead)
bool vsync_forced_off()
{
    return mc2::gate::state<"MC2_VSYNC">() == mc2::gate::Tri::Off;
}

static void apply_vsync()
{
    const bool forced_off = vsync_forced_off();
    const bool on = s_vsync_wanted && !forced_off;
    fprintf(stderr, "vsync: %s\n", on ? "on" : forced_off ? "off (MC2_VSYNC=0)" : "off");
    SDL_GL_SetSwapInterval(on ? 1 : 0);
}

void set_vsync(bool on)
{
    if (on == s_vsync_wanted)
        return;
    s_vsync_wanted = on;
    if (SDL_GL_GetCurrentContext())
        apply_vsync();
}

//==============================================================================
void set_verbose(bool is_verbose)
{
    VERBOSE_VIDEO = is_verbose;
    VERBOSE_RENDER = is_verbose;
    VERBOSE_MODES = is_verbose;
}

//==============================================================================
RenderWindow* create_window(
        const char* pwinname, int width, int height, int wanted_bpp, int display_index)
{
	int i, n;
    SDL_Window* window = NULL; 

    if (VERBOSE_VIDEO) {
        n = SDL_GetNumVideoDrivers();
        if (n == 0) {
            fprintf(stderr, "No built-in video drivers\n");
        } else {
            fprintf(stderr, "Built-in video drivers:");
            for (i = 0; i < n; ++i) {
                if (i > 0) {
                    fprintf(stderr, ",");
                }
                fprintf(stderr, " %s", SDL_GetVideoDriver(i));
            }
            fprintf(stderr, "\n");
        }
    }

    // SDL's own video warnings (such as an X server refusing to grab the mouse)
    // are off by default: let them reach the log, but not in smoke and bench
    // runs, whose logs are scanned for error lines that SDL's would add to
    if (!gos_IsAutomatedRun())
        SDL_SetLogPriority(SDL_LOG_CATEGORY_VIDEO, SDL_LOG_PRIORITY_WARN);

    // the default video driver (SDL_VIDEO_DRIVER picks another)
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        fprintf(stderr, "Couldn't initialize video driver: %s\n", SDL_GetError());
        return NULL;
    }
    if (VERBOSE_VIDEO) {
        fprintf(stderr, "Video driver: %s\n", SDL_GetCurrentVideoDriver());
    }

    //not really related to video, but let it be here
    if (VERBOSE_VIDEO) {
        printf("SDL revision: %s\n", SDL_GetRevision());

        const int compiled = SDL_VERSION;
        const int linked = SDL_GetVersion();
        fprintf(stderr, "We compiled against SDL version %d.%d.%d \n",
            SDL_VERSIONNUM_MAJOR(compiled), SDL_VERSIONNUM_MINOR(compiled), SDL_VERSIONNUM_MICRO(compiled));
        fprintf(stderr, "But we are linking against SDL version %d.%d.%d.\n",
            SDL_VERSIONNUM_MAJOR(linked), SDL_VERSIONNUM_MINOR(linked), SDL_VERSIONNUM_MICRO(linked));
    }

    SDL_GL_SetAttribute( SDL_GL_RED_SIZE, 8 );
    SDL_GL_SetAttribute( SDL_GL_GREEN_SIZE, 8 );
    SDL_GL_SetAttribute( SDL_GL_BLUE_SIZE, 8 );
    SDL_GL_SetAttribute( SDL_GL_ALPHA_SIZE, 8);
    SDL_GL_SetAttribute( SDL_GL_DEPTH_SIZE, 16 );
    SDL_GL_SetAttribute( SDL_GL_DOUBLEBUFFER, 1 );

    SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);

    // 4x multisampling :P
    // disable, and add as setting later.
    //SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    //SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);


    // select core profile if needed
    // COMPATIBILITY, ES,...
#ifdef MC2_GLES
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    //SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);

#ifdef __APPLE__
    // macOS gives a core profile (GL 4.1) only to forward-compatible requests
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG | SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
#endif
	//SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, GL_CONTEXT_FLAG_DEBUG_BIT);

    // some defaults just to shut up static analyzer
    int preferred_w = 800;
    int preferred_h = 600;

    int ndisp = 0;
    SDL_DisplayID* displays = SDL_GetDisplays(&ndisp);
    display_index = display_index < 0 ? 0 : display_index;
    display_index = display_index >= ndisp ? 0 : display_index;
    const SDL_DisplayID display = display_id(display_index);

    if (VERBOSE_MODES) {
        fprintf(stderr, "Number of displays: %d\n", ndisp);
        for (i = 0; i < ndisp; ++i) {
            fprintf(stderr, "Display %d: %s\n", i, SDL_GetDisplayName(displays[i]));

            const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(displays[i]);
            if (mode) {
                int bpp = SDL_BITSPERPIXEL(mode->format);
                fprintf(stderr,
                        "  Current mode: %dx%d@%gHz, %d bits-per-pixel (%s)\n",
                        mode->w, mode->h, mode->refresh_rate, bpp,
                        SDL_GetPixelFormatName(mode->format));
                print_masks(6, mode->format);
            }

            /* Print available fullscreen video modes */
            int m = 0;
            SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(displays[i], &m);
            if (m == 0) {
                fprintf(stderr, "No available fullscreen video modes\n");
            } else {
                fprintf(stderr, "  Fullscreen video modes:\n");
                for (int mode_idx = 0; mode_idx < m; ++mode_idx) {
                    const SDL_DisplayMode* fm = modes[mode_idx];
                    // get preferred mode either from given display or just first available display
                    if(mode_idx == 0 && display_index == i) {
                        preferred_w = fm->w;
                        preferred_h = fm->h;
                    }
                    fprintf(stderr, "    Mode %d: %dx%d@%gHz, %d bits-per-pixel (%s)\n",
                            mode_idx, fm->w, fm->h, fm->refresh_rate, SDL_BITSPERPIXEL(fm->format),
                            SDL_GetPixelFormatName(fm->format));
                    print_masks(8, fm->format);
                }
            }
            SDL_free(modes);
        }
    }
    SDL_free(displays);

    if (VERBOSE_RENDER) {
        n = SDL_GetNumRenderDrivers();
        if (n == 0) {
            fprintf(stderr, "No built-in render drivers\n");
        } else {
            fprintf(stderr, "Built-in render drivers:");
            for (i = 0; i < n; ++i)
                fprintf(stderr, " %s", SDL_GetRenderDriver(i));
            fprintf(stderr, "\n");
        }
    }

    (void)wanted_bpp;	// the window takes the desktop's pixel format

    preferred_w = width>0 ? width : preferred_w;
    preferred_h = height>0 ? height: preferred_h;

    //Some info about fullscreen/win size issues: https://github.com/libsdl-org/SDL/issues/8544

    // take care about DPI (not necessary in desktop fullscreen, as window size will have
    // a DPI-aware size after creation). SDL3 gives the display's content scale
    // (1.0 at 96 DPI) where SDL2 gave its DPI.
    float dpi = 96.0f;
    const float content_scale = display ? SDL_GetDisplayContentScale(display) : 0.0f;
    if (content_scale > 0.0f) {
        dpi = 96.0f * content_scale;
        fprintf(stdout, "Display%d DPI: %f\n", display_index, dpi);
        // Windows and X11 size windows in pixels: scale them up as before.
        // macOS and Wayland size them in points, already scaled to the
        // screen (on macOS the multiply made an 800x600 game ask for
        // 1888x1416 on an M2, which the screen then clamped, issue #185)
#ifndef __APPLE__
        const char* driver = SDL_GetCurrentVideoDriver();
        if (!driver || SDL_strcmp(driver, "wayland") != 0) {
            preferred_w = preferred_w * (dpi / 96);
            preferred_h = preferred_h * (dpi / 96);
        }
#endif
    }

    {
        // hidden until it is centred on its display
        window = SDL_CreateWindow(pwinname ? pwinname : "--",
            preferred_w, preferred_h,
            SDL_WINDOW_OPENGL|SDL_WINDOW_HIGH_PIXEL_DENSITY|SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIDDEN);

        if (!window) {
            fprintf(stderr, "Couldn't create window: %s\n", SDL_GetError());
            return NULL;
        }
        SDL_SetWindowPosition(window,
            SDL_WINDOWPOS_CENTERED_DISPLAY(display),
            SDL_WINDOWPOS_CENTERED_DISPLAY(display));
        SDL_GetWindowSize(window, &width, &height);

        // NULL to use window width and height and display refresh rate
        // only need to set mode if wanted fullscreen
#if 0
        if (!SDL_SetWindowFullscreenMode(window, NULL)) {
            fprintf(stderr, "Can't set up display mode: %s\n", SDL_GetError());
            SDL_DestroyWindow(window);
            return NULL;
        }
#endif
        SDL_ShowWindow(window);
    }

    RenderWindow* rw = new RenderWindow();
    rw->window_ = window;
    rw->width_ = preferred_w;
    rw->height_ = preferred_h;
    rw->dpi_scale_ = dpi / 96;

    g_sdl_window = window;

    return rw;
}

//==============================================================================
void swap_window(RenderWindowHandle h)
{
    RenderWindow* rw = (RenderWindow*)h;
    assert(rw && rw->window_);
    // in VR (MC2_OPENXR) the frame goes to the headset instead
    int width = 0, height = 0;
    SDL_GetWindowSizeInPixels(rw->window_, &width, &height);
    if (gos_xr::present(width, height))
        return;
    SDL_GL_SwapWindow(rw->window_);
}

//==============================================================================
RenderContextHandle init_render_context(RenderWindowHandle render_window)
{
    RenderWindow* rw = (RenderWindow*)render_window;
    assert(rw && rw->window_);

    SDL_GLContext glcontext = SDL_GL_CreateContext(rw->window_);
    if (!glcontext) {
        // No accelerated pixel format, e.g. a CI virtual machine without a
        // GPU: ask for the system's software GL instead (on macOS, Apple's,
        // GL 4.1 core), which can still run the game
        fprintf(stderr, "SDL_GL_CreateContext(): %s; trying a non-accelerated context\n", SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 0);
        glcontext = SDL_GL_CreateContext(rw->window_);
    }
    if (!glcontext ) {
        fprintf(stderr, "SDL_GL_CreateContext(): %s\n", SDL_GetError());
        return NULL;
    }

    if (!SDL_GL_MakeCurrent(rw->window_, glcontext)) {
        SDL_GL_DestroyContext(glcontext);
        return NULL;
    }

    {
        // differ on a high-DPI window; the mouse is mapped from one to the other
        int ww = 0, wh = 0, dw = 0, dh = 0;
        SDL_GetWindowSize(rw->window_, &ww, &wh);
        SDL_GetWindowSizeInPixels(rw->window_, &dw, &dh);
        fprintf(stderr, "window: %dx%d points, %dx%d pixels drawn\n", ww, wh, dw, dh);
    }

    apply_vsync();

    if(VERBOSE_RENDER) {
        const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(rw->window_));
        printf("Current Display Mode:\n");
        printf("Screen BPP: %d\n", mode ? SDL_BITSPERPIXEL(mode->format) : 0);
        printf("\n");
        printf("Vendor     : %s\n", glGetString(GL_VENDOR));
        printf("Renderer   : %s\n", glGetString(GL_RENDERER));
        printf("Version    : %s\n", glGetString(GL_VERSION));
        const GLubyte* exts = glGetString(GL_EXTENSIONS);
        printf("Extensions : %s\n", exts);
        printf("\n");

        int value;
        bool status = false;

        /*
           status = SDL_GL_GetAttribute(SDL_GL_RED_SIZE, &value);
           if (!status) {
           printf("SDL_GL_RED_SIZE: requested %d, got %d\n", 5, value);
           } else {
           printf("Failed to get SDL_GL_RED_SIZE: %s\n", SDL_GetError());
           }
           status = SDL_GL_GetAttribute(SDL_GL_GREEN_SIZE, &value);
           if (!status) {
           printf("SDL_GL_GREEN_SIZE: requested %d, got %d\n", 5, value);
           } else {
           printf("Failed to get SDL_GL_GREEN_SIZE: %s\n", SDL_GetError());
           }
           status = SDL_GL_GetAttribute(SDL_GL_BLUE_SIZE, &value);
           if (!status) {
           printf("SDL_GL_BLUE_SIZE: requested %d, got %d\n", 5, value);
           } else {
           printf("Failed to get SDL_GL_BLUE_SIZE: %s\n", SDL_GetError());
           }
           */
        //status = SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE, &value);
        //if (!status) {
        //    printf("SDL_GL_DEPTH_SIZE: requested %d, got %d\n", 16, value);
        //} else {
        //    printf("Failed to get SDL_GL_DEPTH_SIZE: %s\n", SDL_GetError());
        //}

		/*
        status = SDL_GL_GetAttribute(SDL_GL_MULTISAMPLEBUFFERS, &value);
        if (!status) {
            printf("SDL_GL_MULTISAMPLEBUFFERS: %d\n", value);
        } else {
            printf("Failed to get SDL_GL_MULTISAMPLEBUFFERS: %s\n",
                    SDL_GetError());
        }

        status = SDL_GL_GetAttribute(SDL_GL_MULTISAMPLESAMPLES, &value);
        if (!status) {
            printf("SDL_GL_MULTISAMPLESAMPLES: %d\n", value);
        } else {
            printf("Failed to get SDL_GL_MULTISAMPLESAMPLES: %s\n",
                    SDL_GetError());
        }
		*/
        status = SDL_GL_GetAttribute(SDL_GL_ACCELERATED_VISUAL, &value);
        if (status) {
            printf("SDL_GL_ACCELERATED_VISUAL: %d\n", value);
        } else {
            printf("Failed to get SDL_GL_ACCELERATED_VISUAL: %s\n",
                    SDL_GetError());
        }
		
        status = SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &value);
        if (status) {
            printf("SDL_GL_CONTEXT_MAJOR_VERSION: %d\n", value);
        } else {
            printf("Failed to get SDL_GL_CONTEXT_MAJOR_VERSION: %s\n", SDL_GetError());
        }

        status = SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &value);
        if (status) {
            printf("SDL_GL_CONTEXT_MINOR_VERSION: %d\n", value);
        } else {
            printf("Failed to get SDL_GL_CONTEXT_MINOR_VERSION: %s\n", SDL_GetError());
        }
    }

    RenderContext* rc = new RenderContext();
    rc->glcontext_ = glcontext;
    rc->render_window_ = render_window;

	gos_xr::init();
	// a phone's tabletop (MC2_AR_TABLE=1)
	gos_ar::init();

	return rc;
}

//==============================================================================
void destroy_render_context(RenderContextHandle rc_handle)
{
    RenderContext* rc = (RenderContext*)rc_handle;
    assert(rc);

    SDL_GL_DestroyContext(rc->glcontext_);
    delete rc;
}

//==============================================================================
void make_current_context(RenderContextHandle ctx_h)
{
    RenderContext* rc = (RenderContext*)ctx_h;
    assert(rc && rc->render_window_ && rc->glcontext_);

    RenderWindow* rw = rc->render_window_;
    assert(rw && rw->window_);

    SDL_GL_MakeCurrent(rw->window_, rc->glcontext_);
}

//==============================================================================
bool resize_window(RenderWindowHandle rw_handle, int width, int height)
{
    RenderWindow* rw = (RenderWindow*)rw_handle;
    assert(rw);

    SDL_SetWindowSize(rw->window_, width, height);
    rw->width_ = width;
    rw->height_ = height;

    return true;
}

//==============================================================================
bool set_window_fullscreen(RenderWindowHandle rw_handle, bool fullscreen)
{
    RenderWindow* rw = (RenderWindow*)rw_handle;
    assert(rw);

    // desktop fullscreen (the window's fullscreen mode stays NULL), as
    // SDL2's SDL_WINDOW_FULLSCREEN_DESKTOP was
    if(!SDL_SetWindowFullscreen(rw->window_, fullscreen)) {
        log_error("SDL_SetWindowFullscreen: %s\n", SDL_GetError());
        return false;
    }
    // SDL3 may apply it later; the caller reads the new size next
    SDL_SyncWindow(rw->window_);

    if(!fullscreen) {
        const SDL_DisplayID id = SDL_GetDisplayForWindow(rw->window_);
        SDL_SetWindowPosition(rw->window_, SDL_WINDOWPOS_CENTERED_DISPLAY(id), SDL_WINDOWPOS_CENTERED_DISPLAY(id));
    }

    return true;
}

bool is_window_fullscreen(RenderWindowHandle rw_handle)
{
    RenderWindow* rw = (RenderWindow*)rw_handle;
    assert(rw);

    SDL_WindowFlags flags = SDL_GetWindowFlags(g_sdl_window);
    bool fullscreen = (flags & SDL_WINDOW_FULLSCREEN) != 0;
    return fullscreen;
}

//==============================================================================
void grab_window(RenderWindowHandle h, bool b_grab) {
    SDL_SetWindowMouseGrab(h->window_, b_grab);
}

//==============================================================================
bool is_mode_supported(int width, int height, int bpp) {

    const SDL_DisplayID display = display_id(0);
    //display = SDL_GetDisplayForWindow(win_h);

    const SDL_PixelFormat desired_format = bpp==16 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_XRGB8888;

    SDL_DisplayMode returned;
    
    if(!SDL_GetClosestFullscreenDisplayMode(display, width, height, 0.0f, false, &returned)) {
        log_error("resize_window: %s\n", SDL_GetError());
        return false;
    }

    if(returned.w == width && returned.h == height && returned.format == desired_format)
        return true;

    return false;
}

//==============================================================================
int get_window_display_index(RenderContextHandle ctx_h)
{
    RenderContext* rc = (RenderContext*)ctx_h;
    assert(rc);

    RenderWindow* rw = rc->render_window_;
    assert(rw && rw->window_);

    return display_index_of(SDL_GetDisplayForWindow(rw->window_));
}

//==============================================================================
int get_num_display_modes(int display_index)
{
    // 0 when SDL cannot list them, which the options screen takes as none
    int count = 0;
    SDL_free(SDL_GetFullscreenDisplayModes(display_id(display_index), &count));
    return count;
}

//==============================================================================
bool get_desktop_display_mode(int display_index, int* width, int* height, int* bpp)
{
    assert(width && height && bpp);

    const SDL_DisplayMode* dm = SDL_GetDesktopDisplayMode(display_id(display_index));
    if (!dm) {
        log_error("SDL_GetDesktopDisplayMode failed: %s", SDL_GetError());
        return false;
    }

    *width = dm->w;
    *height = dm->h;
    *bpp = SDL_BITSPERPIXEL(dm->format);
    return true;
}

//==============================================================================
bool get_display_mode_by_index(int display_index, int mode_index, int* width, int* height, int* bpp)
{
    assert(width && height && bpp);

    int count = 0;
    SDL_DisplayMode** modes = SDL_GetFullscreenDisplayModes(display_id(display_index), &count);
    if (!modes || mode_index < 0 || mode_index >= count) {
        log_error("SDL_GetFullscreenDisplayModes: no mode %d on display %d: %s", mode_index, display_index, SDL_GetError());
        SDL_free(modes);
        return false;
    }

    *width = modes[mode_index]->w;
    *height = modes[mode_index]->h;
    *bpp = SDL_BITSPERPIXEL(modes[mode_index]->format);
    SDL_free(modes);
    return true;
}

//==============================================================================
void get_window_size(RenderWindowHandle rw_handle, int* width, int* height)
{
    RenderWindow* rw = (RenderWindow*)rw_handle;
    assert(rw && width && height);
    SDL_GetWindowSize(rw_handle->window_, width, height);
    log_info("SDL_GetWindowSize: %dx%d\n", *width, *height);
    // sometimes window(and drawable) can actually have smaller size (e.g. like 2 pixels, happened when launching from root user)
    //assert(rw->width_ == *width);
    //assert(rw->height_ == *height);
}

//==============================================================================
int get_window_bpp(RenderWindowHandle rw_handle)
{
    RenderWindow* rw = (RenderWindow*)rw_handle;
    assert(rw);
    SDL_PixelFormat fmt = SDL_GetWindowPixelFormat(rw_handle->window_);
    return SDL_BITSPERPIXEL(fmt);
}

//==============================================================================
void get_drawable_size(RenderWindowHandle rw_handle, int* width, int* height)
{
    RenderWindow* rw = (RenderWindow*)rw_handle;
    assert(rw && width && height);
	// TOD: does it make sense to cahce this value? probably not
	SDL_GetWindowSizeInPixels(rw->window_, width, height);
}

bool get_display_size(int display_index, int* width, int* height)
{
    const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(display_id(display_index));
    if(!mode || mode->w <= 0 || mode->h <= 0)
        return false;
    *width = mode->w;
    *height = mode->h;
    return true;
}

//==============================================================================
void destroy_window(RenderWindowHandle rw_handle)
{
    RenderWindow* rw = (RenderWindow*)rw_handle;
    SDL_DestroyWindow(rw->window_);
    delete rw;

    g_sdl_window = NULL;
}

}; // namespace graphics
