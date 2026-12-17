#include "overlay_widgets.h"

#include <algorithm>
#include <string>

namespace overlay_widgets {
namespace {

const ImVec4 kOrange(0.93f, 0.55f, 0.10f, 1.0f);
const ImVec4 kChosen(0.72f, 0.37f, 0.02f, 1.0f);
const ImVec4 kChosenHot(0.85f, 0.46f, 0.06f, 1.0f);

constexpr float kHelpHeight = 58.0f;
constexpr float kFooterHeight = 112.0f; // the help line, the buttons and the space round them

}  // namespace

void beginWindow(std::string_view title, float maxWidth, float maxHeight)
{
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.03f, 0.04f, 0.06f, 0.97f));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 22.0f);    // a finger's, or a VR pointer's
    ImGui::SetNextWindowPos(ImVec2(0.5f * screen.x, 0.5f * screen.y), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(std::min(maxWidth, screen.x - 16.0f), std::min(maxHeight, screen.y - 24.0f)));
    ImGui::Begin(std::string(title).c_str(), nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar);
}

void endWindow()
{
    ImGui::End();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

bool onLastItem()
{
    if (ImGui::IsAnyItemActive()) return ImGui::IsItemActive();
    return ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)
        || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
}

void label(std::string_view text, bool changed)
{
    ImGui::AlignTextToFramePadding();
    if (changed) ImGui::PushStyleColor(ImGuiCol_Text, kOrange);
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
    if (changed) ImGui::PopStyleColor();
}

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

bool choiceButton(std::string_view text, bool chosen, float width)
{
    if (chosen) {
        ImGui::PushStyleColor(ImGuiCol_Button, kChosen);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kChosenHot);
    }
    const bool pressed = ImGui::Button(std::string(text).c_str(), ImVec2(width, kRowHeight - 4.0f));
    if (chosen) ImGui::PopStyleColor(2);
    return pressed;
}

void beginRows() { ImGui::BeginChild("rows", ImVec2(0.0f, -kFooterHeight), ImGuiChildFlags_NavFlattened); }
void endRows() { ImGui::EndChild(); }

bool cancelButton()
{
    return ImGui::Button("CANCEL", ImVec2(kButtonWidth, kButtonHeight)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
}

bool rightButton(std::string_view text)
{
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - kButtonWidth);
    return ImGui::Button(std::string(text).c_str(), ImVec2(kButtonWidth, kButtonHeight));
}

Footer footer(std::string_view help, std::string_view extra)
{
    ImGui::BeginChild("help", ImVec2(0.0f, kHelpHeight), ImGuiChildFlags_Borders);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(help.data(), help.data() + help.size());
    ImGui::PopTextWrapPos();
    ImGui::EndChild();

    const ImVec2 size(kButtonWidth, kButtonHeight);
    Footer pressed = Footer::None;
    if (cancelButton()) pressed = Footer::Cancel;
    ImGui::SameLine();
    if (ImGui::Button("DEFAULTS", size)) pressed = Footer::Defaults;
    if (!extra.empty()) {
        ImGui::SameLine();
        if (ImGui::Button(std::string(extra).c_str(), ImVec2(190.0f, size.y))) pressed = Footer::Extra;
    }
    if (rightButton("OK")) pressed = Footer::Ok;
    return pressed;
}

}  // namespace overlay_widgets
