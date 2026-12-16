#include "gos_overlay.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdint>
#include <iterator>

#include "gameos.hpp"
#include "gos_input.h"
#include "gos_xr.h"
#include "imgui/backends/imgui_impl_opengl3.h"
#include "imgui/imgui.h"
#include "imgui/karla_font.inc"
#include "utils/overlay_layout.h"
#include "utils/timing.h"

namespace {

const float kFontSize = 17.0f;      // in the overlay's units

// the oldest GLSL both kinds of context take: GL 3.2 core and up, and ES 3.0
#ifdef MC2_GLES
const char* const kGlsl = "#version 300 es";
#else
const char* const kGlsl = "#version 150";
#endif

gos_overlay::Draw g_draw = nullptr;
void* g_user = nullptr;
// A screen opened or closed, and the buttons and keys that were down then are
// still to go up: until they have, they are neither the screen's nor the
// game's. The click on "Rules" presses nothing in the screen it opens, and the
// one on its Close nothing in the menu under it.
bool g_awaitRelease = false;
bool g_built = false;               // update() has left an image to draw

float g_fontDensity = 0.0f;
uint64_t g_lastStep = 0;            // timing::gettickcount

// the keys ImGui moves between and changes its controls with
const struct { SDL_Scancode scancode; ImGuiKey key; } kKeys[] = {
    { SDL_SCANCODE_UP, ImGuiKey_UpArrow },          { SDL_SCANCODE_DOWN, ImGuiKey_DownArrow },
    { SDL_SCANCODE_LEFT, ImGuiKey_LeftArrow },      { SDL_SCANCODE_RIGHT, ImGuiKey_RightArrow },
    { SDL_SCANCODE_RETURN, ImGuiKey_Enter },        { SDL_SCANCODE_KP_ENTER, ImGuiKey_KeypadEnter },
    { SDL_SCANCODE_SPACE, ImGuiKey_Space },         { SDL_SCANCODE_ESCAPE, ImGuiKey_Escape },
    { SDL_SCANCODE_TAB, ImGuiKey_Tab },             { SDL_SCANCODE_HOME, ImGuiKey_Home },
    { SDL_SCANCODE_END, ImGuiKey_End },             { SDL_SCANCODE_PAGEUP, ImGuiKey_PageUp },
    { SDL_SCANCODE_PAGEDOWN, ImGuiKey_PageDown },
};

void start()
{
    if(ImGui::GetCurrentContext())
        return;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;       // writes no files
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    // true always: it only fails with its own GL loader, which we leave out
    ImGui_ImplOpenGL3_Init(kGlsl);
}

// The backend's side of a new frame, with the font sharp at the window's size.
void newBackendFrame(float density)
{
    ImFontAtlas* fonts = ImGui::GetIO().Fonts;
    const bool changed = density != g_fontDensity;
    if(changed) {
        ImGui_ImplOpenGL3_DestroyFontsTexture();    // NewFrame makes the new one
        fonts->Clear();
        ImFontConfig config;
        config.RasterizerDensity = density;
        fonts->AddFontFromMemoryCompressedTTF(KarlaRegular_compressed_data,
                (int)KarlaRegular_compressed_size, kFontSize, &config);
        g_fontDensity = density;
    }
    ImGui_ImplOpenGL3_NewFrame();
    if(changed)
        fonts->ClearTexData();      // the texture has it now
}

float stepSeconds()
{
    const uint64_t now = timing::gettickcount();
    const float fixed = gos_GetFixedFrameLength();
    const float passed = fixed > 0.0f ? fixed : (float)timing::ticks2sec(now - g_lastStep);
    g_lastStep = now;
    return std::clamp(passed, 0.0001f, 0.1f);
}

} // namespace

namespace gos_overlay {

void open(Draw draw, void* user)
{
    g_draw = draw;
    g_user = user;
    g_awaitRelease = true;
    // what the last screen left down, and where it left the cursor: this one
    // runs before the next sample says otherwise
    if(ImGui::GetCurrentContext()) {
        ImGuiIO& io = ImGui::GetIO();
        io.ClearEventsQueue();
        io.ClearInputKeys();
        io.ClearInputMouse();
    }
}

void close()
{
    if(!isOpen())
        return;
    g_draw = nullptr;
    g_user = nullptr;
    g_awaitRelease = true;
    g_built = false;
}

bool isOpen()
{
    return g_draw != nullptr;
}

bool isOpen(Draw draw)
{
    return isOpen() && g_draw == draw;
}

void sample()
{
    if(!isOpen() && !g_awaitRelease)
        return;

    const input::MouseInfo* mouse = input::getMouseInfo();
    const input::KeyboardInfo* keyboard = input::getKeyboardInfo();
    // hidden at the last sample, a button or key still down reads as just
    // pressed at this one: down all the same
    const bool anyDown = std::any_of(std::begin(mouse->button_state_), std::end(mouse->button_state_), input::isDown)
        || std::any_of(std::begin(keyboard->last_state_), std::end(keyboard->last_state_), input::isDown);
    if(!anyDown)
        g_awaitRelease = false;

    if(isOpen() && ImGui::GetCurrentContext()) {
        ImGuiIO& io = ImGui::GetIO();
        float x = 0.0f, y = 0.0f;   // 0 to 1 across the game's screen
        gos_GetMouseInfo(&x, &y, nullptr, nullptr, nullptr, nullptr);
        io.AddMousePosEvent(x * io.DisplaySize.x, y * io.DisplaySize.y);
        static_assert(input::MouseInfo::NUM_BUTTONS == ImGuiMouseButton_COUNT, "both have five buttons");
        static const int kButton[] = { ImGuiMouseButton_Left, ImGuiMouseButton_Middle, ImGuiMouseButton_Right, 3, 4 };
        for(int i = 0; i < input::MouseInfo::NUM_BUTTONS; ++i)
            io.AddMouseButtonEvent(kButton[i], !g_awaitRelease && input::isDown(mouse->button_state_[i]));
        for(const auto& k : kKeys)
            io.AddKeyEvent(k.key, !g_awaitRelease && input::isDown(keyboard->last_state_[k.scancode]));
        if(mouse->wheel_vert_ != 0.0f || mouse->wheel_hor_ != 0.0f)
            io.AddMouseWheelEvent(mouse->wheel_hor_, mouse->wheel_vert_);
    }
    input::hideAll();
}

void update()
{
    if(!isOpen())
        return;
    int viewport[4];
    gos_GetWindowViewport(viewport);
    const overlay_layout::Layout layout = overlay_layout::make(Environment.drawableWidth, Environment.drawableHeight,
            viewport, Environment.screenWidth, Environment.screenHeight);
    if(!layout.valid)
        return;

    start();
    newBackendFrame(overlay_layout::fontDensity(layout));
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(layout.width, overlay_layout::kHeight);
    io.DisplayFramebufferScale = ImVec2(layout.scaleX, layout.scaleY);
    io.DeltaTime = stepSeconds();
    // the game's cursor is not drawn meanwhile; VR controllers draw their own
    io.MouseDrawCursor = !gos_VRPointerActive();
    ImGui::NewFrame();
    g_draw(g_user);
    ImGui::Render();
    g_built = isOpen();

    // The backend draws on a window whose top left is DisplayPos: the whole
    // window, so that the game's screen inside it (a phone's bars) starts at
    // 0, 0. A tenth of a pixel more, for its rounding down to pixels.
    ImDrawData* data = ImGui::GetDrawData();
    data->DisplayPos = ImVec2(-layout.left / layout.scaleX, -layout.top / layout.scaleY);
    data->DisplaySize = ImVec2(((float)Environment.drawableWidth + 0.1f) / layout.scaleX,
            ((float)Environment.drawableHeight + 0.1f) / layout.scaleY);
}

void render()
{
    // the headset keeps showing the interface's last image: this one's too
    if(g_built && !gos_xr::hudResting())
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void shutdown()
{
    close();
    if(!ImGui::GetCurrentContext())
        return;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext();
    g_fontDensity = 0.0f;
}

} // namespace gos_overlay
