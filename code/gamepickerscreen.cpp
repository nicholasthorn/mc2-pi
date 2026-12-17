#include "gamepickerscreen.h"

#include "gos_overlay.h"
#include "imgui.h"
#include "overlay_widgets.h"

#include <algorithm>
#include <map>
#include <utility>

using mc2::campaigns::Campaign;
using mc2::game_picker::Choice;
using mc2::game_picker::Outcome;
using namespace overlay_widgets;

namespace game_picker_screen {
namespace {

struct State {
    Setup setup;
    Accept accept = nullptr;
    void* user = nullptr;
    Choice choice;
    std::map<std::string, std::vector<Campaign>> campaigns;     // of the games picked so far
};
State g_state;

constexpr float kListWidth = 250.0f;

const std::vector<Campaign>& campaignsOfPicked()
{
    const auto [entry, isNew] = g_state.campaigns.try_emplace(g_state.choice.game);
    auto& [game, campaigns] = *entry;
    if (isNew) campaigns = g_state.setup.campaignsOf(game);
    return campaigns;
}

const gosModEntry* pickedGame()
{
    const auto& games = g_state.setup.games;
    const auto found = std::find_if(games.begin(), games.end(), [](const gosModEntry& g) { return g.id == g_state.choice.game; });
    return found == games.end() ? nullptr : &*found;
}

Outcome outcomeNow() { return mc2::game_picker::outcome(g_state.choice, g_state.setup.running, g_state.setup.fixedAtLaunch); }

// A line of a list, tall enough for a finger; a name wider than the list is
// cut, and whole in the tooltip.
bool line(std::string_view label, bool chosen)
{
    const std::string text(label);
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
    const bool clicked = ImGui::Selectable(text.c_str(), chosen, 0, ImVec2(0.0f, kRowHeight));
    ImGui::PopStyleVar();
    if (ImGui::CalcTextSize(text.c_str()).x > ImGui::GetItemRectSize().x) ImGui::SetItemTooltip("%s", text.c_str());
    return clicked;
}

void gamesList()
{
    ImGui::BeginChild("games", ImVec2(kListWidth, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened);
    for (const gosModEntry& game : g_state.setup.games) {
        ImGui::PushID(game.id.c_str());
        if (line(game.label, game.id == g_state.choice.game))
            pickGame(game.id);
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void gamePage()
{
    const gosModEntry* game = pickedGame();
    if (!game) return;
    ImGui::PushTextWrapPos(0.0f);
    // text a mod wrote: never a format string
    if (!game->description.empty()) ImGui::TextUnformatted(game->description.c_str());
    if (!game->version.empty()) ImGui::TextUnformatted(("Version " + game->version).c_str());
    if (game->id == g_state.setup.running) ImGui::TextUnformatted("This game is running.");
    if (outcomeNow() == Outcome::Refuse) label(g_state.setup.launchNote, true);
    ImGui::PopTextWrapPos();
    ImGui::Spacing();
    ImGui::TextUnformatted("Start with:");
    ImGui::BeginChild("campaigns", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened);
    if (line("Main menu", g_state.choice.campaign.empty())) g_state.choice.campaign.clear();
    for (const Campaign& campaign : campaignsOfPicked()) {
        ImGui::PushID(campaign.file.c_str());
        if (line("New campaign: " + campaign.title, campaign.file == g_state.choice.campaign)) g_state.choice.campaign = campaign.file;
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void draw(void*)
{
    beginWindow("CHOOSE GAME", 760.0f);
    ImGui::BeginChild("body", ImVec2(0.0f, -(kButtonHeight + 8.0f)), ImGuiChildFlags_NavFlattened);
    gamesList();
    ImGui::SameLine();
    // another game's page starts at its top
    ImGui::PushID(g_state.choice.game.c_str());
    ImGui::BeginChild("game", ImVec2(0.0f, 0.0f), ImGuiChildFlags_NavFlattened);
    gamePage();
    ImGui::EndChild();
    ImGui::PopID();
    ImGui::EndChild();

    const ImVec2 size(kButtonWidth, kButtonHeight);
    const float right = ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x;
    const bool cancel = ImGui::Button("CANCEL", size) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    const Outcome outcome = outcomeNow();
    ImGui::SameLine(right - size.x);
    ImGui::BeginDisabled(outcome == Outcome::Refuse);
    const bool pressed = ImGui::Button("PLAY", size);
    ImGui::EndDisabled();
    if (outcome == Outcome::Restart) {
        // between the two, in the middle of their height
        ImGui::SameLine(size.x + 24.0f);
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (size.y - ImGui::GetTextLineHeight()) / 2.0f);
        ImGui::TextUnformatted("The game starts again for this.");
    }
    endWindow();

    if (pressed) play();
    else if (cancel) close();
}

}  // namespace

void open(Setup setup, Accept accept, void* user)
{
    g_state = State{};
    g_state.choice.game = setup.running;
    g_state.setup = std::move(setup);
    g_state.accept = accept;
    g_state.user = user;
    gos_overlay::open(draw, nullptr);
}

void close()
{
    if (isOpen()) gos_overlay::close();
}

bool isOpen() { return gos_overlay::isOpen(draw); }

bool pickGame(std::string_view id)
{
    const auto& games = g_state.setup.games;
    if (std::none_of(games.begin(), games.end(), [id](const gosModEntry& g) { return g.id == id; })) return false;
    if (id != g_state.choice.game) g_state.choice = Choice{std::string(id), {}};
    return true;
}

bool pickCampaign(std::string_view file)
{
    for (const Campaign& campaign : campaignsOfPicked()) {
        if (campaign.file != file) continue;
        g_state.choice.campaign = campaign.file;
        return true;
    }
    return false;
}

bool play()
{
    if (!isOpen() || outcomeNow() == Outcome::Refuse) return false;
    // closed first: what it calls may open something else
    const Choice choice = g_state.choice;
    close();
    g_state.accept(g_state.user, choice);
    return true;
}

const Setup& shown() { return g_state.setup; }

}  // namespace game_picker_screen
