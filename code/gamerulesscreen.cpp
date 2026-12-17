#include "gamerulesscreen.h"

#include "game_rules_page.h"
#include "gos_overlay.h"
#include "imgui.h"

#include <algorithm>
#include <optional>
#include <string>
#include <string_view>

using namespace mc2::rules;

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
constexpr float kRowHeight = 30.0f;
const ImVec4 kOrange(0.93f, 0.55f, 0.10f, 1.0f);
const ImVec4 kChosen(0.72f, 0.37f, 0.02f, 1.0f);
const ImVec4 kChosenHot(0.85f, 0.46f, 0.06f, 1.0f);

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

// The last control drawn: is the pointer, or the keyboard's frame, on it? A
// slider being dragged keeps the pointer, whatever it passes over.
bool onLastItem()
{
    if (ImGui::IsAnyItemActive()) return ImGui::IsItemActive();
    return ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)
        || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
}

// A slider on notches, showing text: one to an ImGui ID. The notch it was
// moved to, if it was.
std::optional<int> notchSlider(int notch, int last, std::string_view text, float width)
{
    // text is the slider's format string
    std::string format;
    for (const char c : text) format.append(c == '%' ? 2 : 1, c);
    ImGui::SetNextItemWidth(width);
    if (!ImGui::SliderInt("##slider", &notch, 0, last, format.c_str(), ImGuiSliderFlags_NoInput | ImGuiSliderFlags_AlwaysClamp))
        return std::nullopt;
    return notch;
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
        const bool chosen = v == value;
        if (chosen) {
            ImGui::PushStyleColor(ImGuiCol_Button, kChosen);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kChosenHot);
        }
        ImGui::PushID((int)v);
        if (ImGui::Button(ruleValueText(r, v).c_str(), ImVec2(width, kRowHeight - 4.0f))) result = v;
        ImGui::PopID();
        if (chosen) ImGui::PopStyleColor(2);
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

// A label, lit when the value is not the stock one.
void label(std::string_view text, bool changed)
{
    ImGui::AlignTextToFramePadding();
    if (changed) ImGui::PushStyleColor(ImGuiCol_Text, kOrange);
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
    if (changed) ImGui::PopStyleColor();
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
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.03f, 0.04f, 0.06f, 0.97f));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 22.0f);    // a finger's, or a VR pointer's
    ImGui::SetNextWindowPos(ImVec2(0.5f * screen.x, 0.5f * screen.y), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(760.0f, screen.x - 16.0f), screen.y - 24.0f));
    ImGui::Begin("GAME RULES", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar);
    ImGui::TextUnformatted(scopeText(g_state.setup.scope));
    if (ImGui::BeginTabBar("pages")) {
        tab("Rules", Button::TabRules, rulesTab);
        tab("Advanced", Button::TabAdvanced, advancedTab);
        tab("Weapon ranges", Button::TabRanges, rangesTab);
        ImGui::EndTabBar();
    }
    g_state.showTab.reset();

    ImGui::BeginChild("help", ImVec2(0.0f, 58.0f), ImGuiChildFlags_Borders);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(g_state.help.c_str());
    ImGui::PopTextWrapPos();
    ImGui::EndChild();

    const ImVec2 size(150.0f, 34.0f);
    const float right = ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x;
    const bool cancel = ImGui::Button("CANCEL", size) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    ImGui::SameLine();
    const bool defaults = ImGui::Button("DEFAULTS", size);
    ImGui::SameLine();
    const bool preset = ImGui::Button("BATTLETECH PRESET", ImVec2(190.0f, size.y));
    ImGui::SameLine(right - size.x);
    const bool ok = ImGui::Button("OK", size);
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();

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
