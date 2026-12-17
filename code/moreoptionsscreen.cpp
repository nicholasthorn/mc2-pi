#include "moreoptionsscreen.h"

#include "gos_overlay.h"
#include "imgui.h"
#include "overlay_widgets.h"

#include <optional>
#include <string>
#include <vector>

using namespace mc2::more_options;
using namespace overlay_widgets;

namespace more_options_screen {
namespace {

struct State {
    Setup setup;            // setup.settings is the copy being edited
    Accept accept = nullptr;
    void* user = nullptr;
    std::string help;       // for the last row the pointer or the keys were on
};
State g_state;

const char* const kNoHelp = "Point at a setting to read what it does.";

constexpr float kLabelWidth = 190.0f;

void sliderRow(Row r, bool& touched)
{
    Settings& s = g_state.setup.settings;
    const Percent range = percentRange(r);
    const long value = percent(s, r);
    // only a move writes: a hand-written 112% stays 112%
    if (const auto moved = notchSlider(mc2::ui::notchOf(value, range.lo, range.hi, range.step),
                mc2::ui::notchCount(range.lo, range.hi, range.step), std::to_string(value) + "%", 350.0f))
        setPercent(s, r, mc2::ui::valueAtNotch(*moved, range.lo, range.step));
    touched |= onLastItem();
}

void choiceRow(Row r, bool& touched)
{
    const std::vector<std::string> names = choices(r, g_state.setup.device);
    const std::optional<int> chosen = choice(g_state.setup.settings, r, g_state.setup.device);
    const bool stacked = r == Row::Monitor;     // a monitor's name is long
    for (int i = 0; i < static_cast<int>(names.size()); ++i) {
        if (i > 0 && stacked) ImGui::SetCursorPosX(kLabelWidth);
        else if (i > 0) ImGui::SameLine();
        ImGui::PushID(i);
        if (choiceButton(names[i], i == chosen, stacked ? 350.0f : 170.0f)) choose(g_state.setup.settings, r, i);
        ImGui::PopID();
        touched |= onLastItem();
    }
}

void settingRow(Row r)
{
    const Device& device = g_state.setup.device;
    ImGui::PushID(static_cast<int>(r));
    ImGui::BeginDisabled(!usable(r, device));
    label(rowLabel(r), changed(g_state.setup.settings, g_state.setup.defaults, r));
    bool touched = onLastItem();
    ImGui::SameLine(kLabelWidth);
    if (isSlider(r)) sliderRow(r, touched);
    else choiceRow(r, touched);
    ImGui::EndDisabled();
    ImGui::PopID();
    if (touched) g_state.help = rowHelp(r, device);
}

void draw(void*)
{
    beginWindow("MORE OPTIONS", 620.0f, 420.0f);
    ImGui::TextUnformatted("OK keeps these with the other options. ACCEPT there applies them.");
    ImGui::Separator();
    // the help line and the buttons keep their place under it
    ImGui::BeginChild("rows", ImVec2(0.0f, -112.0f), ImGuiChildFlags_NavFlattened);
    for (const Row r : rows(g_state.setup.device)) settingRow(r);
    ImGui::EndChild();

    helpBox(g_state.help, 58.0f);

    const ImVec2 size(kButtonWidth, kButtonHeight);
    const float right = ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x;
    const bool cancel = ImGui::Button("CANCEL", size) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    ImGui::SameLine();
    const bool defaults = ImGui::Button("DEFAULTS", size);
    ImGui::SameLine(right - size.x);
    const bool ok = ImGui::Button("OK", size);
    endWindow();

    if (ok) press(Button::Ok);
    else if (cancel) press(Button::Cancel);
    else if (defaults) press(Button::Defaults);
}

}  // namespace

void open(const Setup& setup, Accept accept, void* user)
{
    g_state = State{setup, accept, user, kNoHelp};
    gos_overlay::open(draw, nullptr);
}

void close()
{
    if (isOpen()) gos_overlay::close();
}

bool isOpen() { return gos_overlay::isOpen(draw); }

void press(Button button)
{
    if (!isOpen()) return;
    switch (button) {
    case Button::Ok: {
        // closed first: what it calls may open something else
        const Settings settings = g_state.setup.settings;
        close();
        g_state.accept(g_state.user, settings);
        break;
    }
    case Button::Cancel:
        close();
        break;
    case Button::Defaults:
        g_state.setup.settings = g_state.setup.defaults;
        g_state.help = kNoHelp;
        break;
    }
}

}  // namespace more_options_screen
