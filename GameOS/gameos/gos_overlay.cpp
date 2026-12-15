#include "gos_overlay.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdint>

#include "gameos.hpp"
#include "gos_input.h"
#include "gos_overlay_gl.h"
#include "gos_xr.h"
#include "imgui/imgui.h"
#include "imgui/karla_font.inc"
#include "utils/mc2log.h"
#include "utils/overlay_layout.h"
#include "Gates/gate.h"

namespace {

const float kFontSize = 17.0f;      // in the overlay's units

gos_overlay::Draw g_draw = nullptr;
void* g_user = nullptr;
// the game still has the buttons and keys hidden from it: after the screen
// closes, until those that were down then have gone up
bool g_hiding = false;
// the buttons and keys are the open screen's: not until those that were down
// when it opened (the click that opened it, say) have gone up
bool g_armed = false;

bool g_ready = false;               // ImGui and its backend are up
bool g_failed = false;              // they would not start: not tried again
float g_fontDensity = 0.0f;
uint64_t g_lastFrame = 0;           // SDL_GetTicksNS

// the keys ImGui's own navigation uses, and what an edit field needs
const struct { SDL_Scancode scancode; ImGuiKey key; } kKeys[] = {
    { SDL_SCANCODE_UP, ImGuiKey_UpArrow },          { SDL_SCANCODE_DOWN, ImGuiKey_DownArrow },
    { SDL_SCANCODE_LEFT, ImGuiKey_LeftArrow },      { SDL_SCANCODE_RIGHT, ImGuiKey_RightArrow },
    { SDL_SCANCODE_RETURN, ImGuiKey_Enter },        { SDL_SCANCODE_KP_ENTER, ImGuiKey_KeypadEnter },
    { SDL_SCANCODE_SPACE, ImGuiKey_Space },         { SDL_SCANCODE_ESCAPE, ImGuiKey_Escape },
    { SDL_SCANCODE_TAB, ImGuiKey_Tab },             { SDL_SCANCODE_BACKSPACE, ImGuiKey_Backspace },
    { SDL_SCANCODE_DELETE, ImGuiKey_Delete },       { SDL_SCANCODE_HOME, ImGuiKey_Home },
    { SDL_SCANCODE_END, ImGuiKey_End },             { SDL_SCANCODE_PAGEUP, ImGuiKey_PageUp },
    { SDL_SCANCODE_PAGEDOWN, ImGuiKey_PageDown },
};

overlay_layout::Layout currentLayout()
{
    int viewport[4];
    gos_GetWindowViewport(viewport);
    return overlay_layout::make(Environment.drawableWidth, Environment.drawableHeight, viewport,
            Environment.screenWidth, Environment.screenHeight);
}

bool isDown(int state)
{
    return state == input::KS_PRESSED || state == input::KS_HELD;
}

bool start()
{
    if(g_ready || g_failed)
        return g_ready;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;       // writes no files
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    // the game's cursor is under the screen, and is not drawn meanwhile
    io.MouseDrawCursor = true;
    ImGui::StyleColorsDark();
    if(!gos_overlay_gl::init()) {
        MC2_LOG(Gl, Error, "overlay: ImGui's OpenGL backend did not start");
        ImGui::DestroyContext();
        g_failed = true;
        return false;
    }
    g_ready = true;
    return true;
}

// the font, sharp at the window's size
void useFont(float density)
{
    if(density == g_fontDensity)
        return;
    ImGuiIO& io = ImGui::GetIO();
    if(g_fontDensity != 0.0f) {
        gos_overlay_gl::fontChanged();
        io.Fonts->Clear();
    }
    ImFontConfig config;
    config.RasterizerDensity = density;
    io.Fonts->AddFontFromMemoryCompressedTTF(KarlaRegular_compressed_data,
            (int)KarlaRegular_compressed_size, kFontSize, &config);
    g_fontDensity = density;
}

float frameSeconds()
{
    const uint64_t now = SDL_GetTicksNS();
    const float fixed = gos_GetFixedFrameLength();
    const float passed = fixed > 0.0f ? fixed : (float)((double)(now - g_lastFrame) * 1e-9);
    g_lastFrame = now;
    return std::clamp(passed, 0.0001f, 0.1f);
}

// MC2_OVERLAY_TEST=1: a screen that tries the pointer, the keys, scrolling and
// the text, on any display
void drawTest(void*)
{
    static int s_presses = 0;
    static bool s_box = true;
    static float s_slider = 50.0f;
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos(ImVec2(0.5f * screen.x, 0.5f * screen.y), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(480.0f, 400.0f));
    ImGui::Begin("Overlay test", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);
    ImGui::Text("Screen %.0f x %.0f units, window %d x %d pixels", (double)screen.x, (double)screen.y,
            Environment.drawableWidth, Environment.drawableHeight);
    const ImVec2 mouse = ImGui::GetMousePos();
    ImGui::Text("Pointer %.0f, %.0f", (double)mouse.x, (double)mouse.y);
    if(ImGui::Button("Press", ImVec2(120.0f, 32.0f))) {
        ++s_presses;
        MC2_LOG(Gl, Info, "overlay test: pressed {}", s_presses);
    }
    ImGui::SameLine();
    ImGui::Text("pressed %d", s_presses);
    ImGui::Checkbox("A box", &s_box);
    ImGui::SliderFloat("A slider", &s_slider, 0.0f, 100.0f, "%.0f");
    ImGui::BeginChild("rows", ImVec2(0.0f, 150.0f), ImGuiChildFlags_Borders);
    for(int i = 1; i <= 30; ++i)
        ImGui::Text("Row %d of 30", i);
    ImGui::EndChild();
    if(ImGui::Button("Close", ImVec2(120.0f, 32.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        gos_overlay::close();
    ImGui::End();
}

void openTestOnce()
{
    static bool s_asked = false;
    if(s_asked)
        return;
    s_asked = true;
    if(mc2::gate::get<"MC2_OVERLAY_TEST">())
        gos_overlay::open(drawTest, nullptr);
}

} // namespace

namespace gos_overlay {

void open(Draw draw, void* user)
{
    g_draw = draw;
    g_user = user;
    g_armed = false;
}

void close()
{
    g_draw = nullptr;
    g_user = nullptr;
}

bool isOpen()
{
    return g_draw != nullptr;
}

void sample()
{
    const bool on = isOpen();
    if(!on && !g_hiding)
        return;

    const input::MouseInfo* mouse = input::getMouseInfo();
    const input::KeyboardInfo* keyboard = input::getKeyboardInfo();
    // A button or key hidden at the last sample reads as just pressed at this
    // one if it is still down, so "down" is right whichever it says.
    bool anyDown = false;
    for(int state : mouse->button_state_)
        anyDown = anyDown || isDown(state);
    for(int state : keyboard->last_state_)
        anyDown = anyDown || isDown(state);
    g_armed = g_armed || !anyDown;

    if(on && g_ready) {
        ImGuiIO& io = ImGui::GetIO();
        const overlay_layout::Layout layout = currentLayout();
        if(layout.valid) {
            float x = 0.0f, y = 0.0f;
            overlay_layout::toUnits(layout, mouse->x_, mouse->y_, x, y);
            io.AddMousePosEvent(x, y);
        }
        static_assert(input::MouseInfo::NUM_BUTTONS == ImGuiMouseButton_COUNT, "both have five buttons");
        static const int kButton[] = { ImGuiMouseButton_Left, ImGuiMouseButton_Middle, ImGuiMouseButton_Right, 3, 4 };
        for(int i = 0; i < input::MouseInfo::NUM_BUTTONS; ++i)
            io.AddMouseButtonEvent(kButton[i], g_armed && isDown(mouse->button_state_[i]));
        for(const auto& k : kKeys)
            io.AddKeyEvent(k.key, g_armed && isDown(keyboard->last_state_[k.scancode]));
        if(mouse->wheel_vert_ != 0.0f || mouse->wheel_hor_ != 0.0f)
            io.AddMouseWheelEvent(mouse->wheel_hor_, mouse->wheel_vert_);
    }
    input::hideAll();
    g_hiding = on || anyDown;
}

void render()
{
    openTestOnce();
    // the headset keeps showing the interface's last image: this one's too
    if(!isOpen() || gos_xr::hudResting())
        return;
    const overlay_layout::Layout layout = currentLayout();
    if(!layout.valid || !start())
        return;

    useFont(overlay_layout::fontDensity(layout));
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(layout.width, layout.height);
    io.DisplayFramebufferScale = ImVec2(layout.scaleX, layout.scaleY);
    io.DeltaTime = frameSeconds();
    gos_overlay_gl::newFrame();
    ImGui::NewFrame();
    g_draw(g_user);
    ImGui::Render();

    // The backend draws on a window whose top left is DisplayPos: the whole
    // window, so that the game's screen inside it (a phone's bars) starts at
    // 0, 0. A tenth of a pixel more, for its rounding down to pixels.
    ImDrawData* data = ImGui::GetDrawData();
    data->DisplayPos = ImVec2(-layout.left / layout.scaleX, -layout.top / layout.scaleY);
    data->DisplaySize = ImVec2(layout.windowWidth + 0.1f / layout.scaleX, layout.windowHeight + 0.1f / layout.scaleY);
    gos_overlay_gl::render(data);
}

void shutdown()
{
    close();
    if(!g_ready)
        return;
    gos_overlay_gl::shutdown();
    ImGui::DestroyContext();
    g_ready = false;
    g_fontDensity = 0.0f;
}

} // namespace gos_overlay
