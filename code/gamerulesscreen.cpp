#include "gamerulesscreen.h"

#include "game_rules_page.h"
#include "gos_overlay.h"
#include "imgui.h"
#include "overlay_widgets.h"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>

using namespace mc2::rules;
using namespace overlay_widgets;

namespace game_rules_screen {
namespace {

struct State {
    Setup setup;            // setup.rules is the copy being edited
    Accept accept = nullptr;
    void* user = nullptr;
    std::string help;       // for the last row the pointer or the keys were on
    std::optional<Button> showTab;  // the tab to turn to
};
State g_state;

const char* const kNoHelp = "Point at a rule to read what it does.";

constexpr float kLabelWidth = 190.0f;

const char* scopeText(Scope scope)
{
    switch (scope) {
    case Scope::Campaign:
        return "For this campaign, from its next mission on. Saved with the campaign.";
    case Scope::SoloMission:
        return "For this mission.";
    case Scope::NewGames:
        break;
    }
    return "For new campaigns and solo missions. A campaign under way keeps its own.";
}

// One button per value, the chosen one lit: one press whatever it was before.
// The value chosen now; touched is set when onLastItem is true of any of them.
long choiceButtons(const Rule& r, const long value, bool& touched)
{
    long result = value;
    const long count = r.kind == Kind::Bool ? 2 : offeredValues(r);
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float width = std::min(170.0f, (ImGui::GetContentRegionAvail().x - gap * (float)(count - 1)) / (float)count);
    for (long v = r.lo; v < r.lo + count; ++v) {
        if (v > r.lo) ImGui::SameLine();
        ImGui::PushID((int)v);
        if (choiceButton(ruleValueText(r, v), v == value, width)) result = v;
        ImGui::PopID();
        touched |= onLastItem();
    }
    return result;
}

std::string helpFor(const Rule& r, long v, bool advanced)
{
    if (advanced) {
        const auto i = findAdvanced(r.key);
        return i ? std::string(kAdvancedInfo[*i].help) : std::string();
    }
    if (r.key != "AI") return ruleDescription(r, v);
    if (v >= kTechBrainFirst) return ruleValueText(r, v) + " is not in this build: it plays ORIGINAL.";
    if (v == 1 && !g_state.setup.magicUnavailable.empty())
        return "MAGIC cannot run here: " + g_state.setup.magicUnavailable + ". It plays ORIGINAL.";
    return std::string(aiBehaviourHelp(v, true));
}

void ruleRow(const Rule& r, bool advanced)
{
    static const GameRules stock;
    const bool active = ruleActive(r.key);
    long value = getLong(g_state.setup.rules, r);
    const long before = value;

    ImGui::PushID(r.key.data());    // a string literal (game_rules.h)
    ImGui::BeginDisabled(!active);
    label(ruleLabel(r.key), active && value != getLong(stock, r));
    bool touched = onLastItem();
    ImGui::SameLine(kLabelWidth);
    if (!active) {
        ImGui::TextUnformatted("(not yet active)");
        touched |= onLastItem();
    } else if (isSlider(r)) {
        const long step = pageStep(r, advanced);
        const int notch = notchOf(value, r.lo, r.hi, step);
        // only a move writes: a hand-written 112% stays 112%
        if (const auto moved = notchSlider(notch, notchCount(r.lo, r.hi, step), ruleValueText(r, value), 350.0f))
            value = valueAtNotch(*moved, r.lo, step);
        touched |= onLastItem();
    } else {
        value = choiceButtons(r, value, touched);
    }
    ImGui::EndDisabled();
    ImGui::PopID();

    if (value != before) setLong(g_state.setup.rules, r, value);
    if (touched) g_state.help = helpFor(r, value, advanced);
}

void rulesTab()
{
    for (const Rule& r : kRules)
        if (ruleActive(r.key)) ruleRow(r, false);

    // the rest by name only, two to a line
    ImGui::SeparatorText("Not yet active");
    ImGui::BeginDisabled();
    bool second = false;
    for (const Rule& r : kRules) {
        if (ruleActive(r.key)) continue;
        if (second) ImGui::SameLine(0.5f * ImGui::GetWindowWidth());
        label(ruleLabel(r.key), false);
        second = !second;
    }
    ImGui::EndDisabled();
}

void advancedTab()
{
    std::string_view group;
    for (std::size_t i = 0; i < kAdvancedCount; ++i) {
        if (kAdvancedInfo[i].group != group) {
            group = kAdvancedInfo[i].group;
            ImGui::SeparatorText(group.data());     // a string literal
        }
        ruleRow(kAdvancedRules[i], true);
    }
}

void rangesTab()
{
    GameRules& g = g_state.setup.rules;
    const StockBands& stock = g_state.setup.bands;
    const float gap = ImGui::GetStyle().ItemSpacing.x;
    const float width = (ImGui::GetContentRegionAvail().x - kLabelWidth - 2.0f * gap) / kRangeBands;
    for (int band = 0; band < kRangeBands; ++band) {
        ImGui::SameLine(kLabelWidth + (float)band * (width + gap));
        ImGui::TextUnformatted(kRangeBandLabels[band].data());
    }
    const int last = notchCount(kRangeMin, kRangeMax, kRangeStep);
    for (int cls = 0; cls < kRangeClassCount; ++cls) {
        ImGui::PushID(cls);
        label(kRangeClassLabels[cls], !rangeClassIsStock(g.weaponRange, cls));
        bool touched = onLastItem();
        for (int band = 0; band < kRangeBands; ++band) {
            const ClassReach reach = resolveClassReach(g.weaponRange, cls, stock);
            const long metres = static_cast<long>(reach.hi[band] + 0.5f);
            const int notch = notchOf(metres, kRangeMin, kRangeMax, kRangeStep);
            ImGui::SameLine(kLabelWidth + (float)band * (width + gap));
            ImGui::PushID(band);
            if (const auto moved = notchSlider(notch, last, std::to_string(metres) + " m", width))
                setRangeSlot(g, rangeSlot(cls, band),
                        editedRangeValue(valueAtNotch(*moved, kRangeMin, kRangeStep), band, reach.hi, stock.hi[band]));
            ImGui::PopID();
            touched |= onLastItem();
        }
        ImGui::PopID();
        if (touched)
            g_state.help = "How far " + std::string(kRangeClassHelp[cls]) + " reach, for both sides, as their weapon is listed: "
                "Short, Medium or Long. The stock ranges are " + std::to_string((long)stock.hi[0]) + ", "
                + std::to_string((long)stock.hi[1]) + " and " + std::to_string((long)stock.hi[2]) + " m.";
    }
}

// name is a string literal
void tab(std::string_view name, Button id, void (*content)())
{
    if (!ImGui::BeginTabItem(name.data(), nullptr, g_state.showTab == id ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None)) return;
    // the help line and the buttons keep their place under it
    ImGui::BeginChild("rows", ImVec2(0.0f, -112.0f), ImGuiChildFlags_NavFlattened);
    content();
    ImGui::EndChild();
    ImGui::EndTabItem();
}

void draw(void*)
{
    beginWindow("GAME RULES", 760.0f);
    ImGui::TextUnformatted(scopeText(g_state.setup.scope));
    if (ImGui::BeginTabBar("pages")) {
        tab("Rules", Button::TabRules, rulesTab);
        tab("Advanced", Button::TabAdvanced, advancedTab);
        tab("Weapon ranges", Button::TabRanges, rangesTab);
        ImGui::EndTabBar();
    }
    g_state.showTab.reset();

    helpBox(g_state.help, 58.0f);

    const ImVec2 size(kButtonWidth, kButtonHeight);
    const float right = ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x;
    const bool cancel = ImGui::Button("CANCEL", size) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    ImGui::SameLine();
    const bool defaults = ImGui::Button("DEFAULTS", size);
    ImGui::SameLine();
    const bool preset = ImGui::Button("BATTLETECH PRESET", ImVec2(190.0f, size.y));
    ImGui::SameLine(right - size.x);
    const bool ok = ImGui::Button("OK", size);
    endWindow();

    if (ok) press(Button::Ok);
    else if (cancel) press(Button::Cancel);
    else if (defaults) press(Button::Defaults);
    else if (preset) press(Button::Preset);
}

}  // namespace

void open(const Setup& setup, Accept accept, void* user)
{
    g_state = State{setup, accept, user, kNoHelp, Button::TabRules};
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
        const GameRules rules = g_state.setup.rules;
        close();
        g_state.accept(g_state.user, rules);
        break;
    }
    case Button::Cancel:
        close();
        break;
    case Button::Defaults:
        g_state.setup.rules = g_state.setup.defaults;
        g_state.help = kNoHelp;     // it may be of a value that has gone
        break;
    case Button::Preset:
        applyBattleTechPreset(g_state.setup.rules);
        g_state.help = kNoHelp;
        break;
    case Button::TabRules:
    case Button::TabAdvanced:
    case Button::TabRanges:
        g_state.showTab = button;
        break;
    }
}

}  // namespace game_rules_screen
