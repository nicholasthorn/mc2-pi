#include "gos_overlay.h"

#include "gameos.hpp"
#include "imgui/imgui.h"
#include "utils/mc2log.h"

namespace {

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
    ImGui::SliderFloat("A slider", &s_slider, 0.0f, 100.0f, "%.0f", ImGuiSliderFlags_NoInput);
    ImGui::BeginChild("rows", ImVec2(0.0f, 150.0f), ImGuiChildFlags_Borders);
    for(int i = 1; i <= 30; ++i)
        ImGui::Text("Row %d of 30", i);
    ImGui::EndChild();
    if(ImGui::Button("Close", ImVec2(120.0f, 32.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false))
        gos_overlay::close();
    ImGui::End();
}

} // namespace

void gos_overlay::openTest()
{
    open(drawTest, nullptr);
}
