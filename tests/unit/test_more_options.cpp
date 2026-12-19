// The MORE OPTIONS window's logic (code/more_options.h)
#include "doctest.h"

#include "more_options.h"

#include <cmath>
#include <string>
#include <vector>

using namespace mc2::more_options;

namespace {

Device desktop(int monitors)
{
    Device d;
    d.desktopWindow = true;
    for (int i = 0; i < monitors; ++i) d.monitors.push_back("Screen");
    return d;
}

bool shows(const Device& d, Row r)
{
    for (const Row row : rows(d))
        if (row == r) return true;
    return false;
}

const Row kAll[] = {Row::ViewDistance, Row::ScrollSpeed, Row::ZoomSpeed, Row::FullScreen, Row::VSync, Row::Monitor, Row::Tabletop,
                    Row::GroundCover};

}  // namespace

TEST_SUITE_BEGIN("MoreOptions");

TEST_CASE("each device is offered what it has") {
    CHECK(rows(desktop(1)).size() == 6);
    CHECK_FALSE(shows(desktop(1), Row::Monitor));
    CHECK(shows(desktop(2), Row::Monitor));

    Device phone;
    phone.monitors = {"Built-in"};
    CHECK_FALSE(shows(phone, Row::FullScreen));
    CHECK(shows(phone, Row::VSync));

    Device quest = phone;
    quest.headset = true;
    CHECK(rows(quest).size() == 4);
    CHECK(shows(quest, Row::GroundCover));
    CHECK(shows(quest, Row::ViewDistance));
    CHECK_FALSE(shows(quest, Row::VSync));
    CHECK_FALSE(shows(quest, Row::Tabletop));
    quest.tabletop = true;
    CHECK(shows(quest, Row::Tabletop));
}

TEST_CASE("every row has a name and says what it does") {
    for (const Row r : kAll) {
        CHECK(rowLabel(r).size() > 0);
        CHECK_FALSE(rowHelp(r, desktop(2)).empty());
        CHECK(isSlider(r) == choices(r, desktop(2)).empty());
    }
}

TEST_CASE("the defaults are on the sliders' notches and play as the original") {
    const Settings s;
    for (const Row r : kAll) {
        CHECK_FALSE(changed(s, Settings{}, r));
        if (!isSlider(r)) continue;
        const Percent range = percentRange(r);
        const int notch = mc2::ui::notchOf(percent(s, r), range.lo, range.hi, range.step);
        CHECK(mc2::ui::valueAtNotch(notch, range.lo, range.step) == percent(s, r));
        CHECK((range.hi - range.lo) % range.step == 0);
    }
    CHECK(s.scrollSpeed == 1.0f);
    CHECK(s.zoomSpeed == 1.0f);
}

TEST_CASE("a slider's percent goes to its own setting") {
    Settings s;
    setPercent(s, Row::ScrollSpeed, 175);
    CHECK(s.scrollSpeed == doctest::Approx(1.75f));
    CHECK(s.zoomSpeed == 1.0f);
    setPercent(s, Row::ZoomSpeed, 50);
    CHECK(percent(s, Row::ZoomSpeed) == 50);
    setPercent(s, Row::ViewDistance, 80);
    CHECK(s.viewDistance == 80);
    CHECK(changed(s, Settings{}, Row::ViewDistance));
    // every notch comes back as itself
    for (long v = 50; v <= 300; v += 25) {
        setPercent(s, Row::ScrollSpeed, v);
        CHECK(percent(s, Row::ScrollSpeed) == v);
    }
}

TEST_CASE("vertical sync: the remaster's 2 is on, and is kept") {
    const Device d = desktop(1);
    Settings s;
    s.vsync = 2;
    CHECK(choice(s, Row::VSync, d) == 1);
    CHECK_FALSE(changed(s, Settings{}, Row::VSync));
    choose(s, Row::VSync, 1);
    CHECK(s.vsync == 2);
    choose(s, Row::VSync, 0);
    CHECK(s.vsync == 0);
    choose(s, Row::VSync, 1);
    CHECK(s.vsync == 1);
}

TEST_CASE("vertical sync forced off by the environment shows off and cannot be pressed") {
    Device d = desktop(1);
    d.vsyncForcedOff = true;
    CHECK(choice(Settings{}, Row::VSync, d) == 0);
    CHECK_FALSE(usable(Row::VSync, d));
    CHECK(usable(Row::FullScreen, d));
    CHECK(rowHelp(Row::VSync, d).find("MC2_VSYNC=0") != std::string::npos);
}

TEST_CASE("the choices with two sides go to their own setting") {
    const Device d = desktop(1);
    Settings s;
    for (const Row r : {Row::FullScreen, Row::Tabletop}) {
        CHECK(choice(s, r, d) == 0);
        choose(s, r, 1);
        CHECK(choice(s, r, d) == 1);
        CHECK(changed(s, Settings{}, r));
    }
    choose(s, Row::Tabletop, 0);
    CHECK_FALSE(s.tabletop);
    CHECK(s.fullScreen);
}

TEST_CASE("ground cover: off, low or high, from this build's default") {
    const Device d = desktop(1);
    Settings s;
    CHECK(s.groundCover == ground_cover::defaultLevel());
    CHECK(choices(Row::GroundCover, d) == std::vector<std::string>{"Off", "Low", "High"});
    for (int pick : {0, 1, 2}) {
        choose(s, Row::GroundCover, pick);
        CHECK(s.groundCover == pick);
        CHECK(choice(s, Row::GroundCover, d) == pick);
        CHECK(changed(s, Settings{}, Row::GroundCover) == (pick != ground_cover::defaultLevel()));
    }
}

TEST_CASE("monitors are numbered from 1; one that is gone is none of them") {
    const Device d = desktop(2);
    const std::vector<std::string> names = choices(Row::Monitor, d);
    REQUIRE(names.size() == 2);
    CHECK(names[1] == "2: Screen");
    Settings s;
    s.monitor = 3;
    CHECK_FALSE(choice(s, Row::Monitor, d).has_value());
    choose(s, Row::Monitor, 1);
    CHECK(choice(s, Row::Monitor, d) == 1);
}

TEST_CASE("DEFAULTS leaves what the window does not show")
{
    Settings s;
    s.scrollSpeed = 2.0f;
    s.fullScreen = true;
    s.vsync = 0;
    s.monitor = 1;
    Device quest;
    quest.headset = quest.tabletop = true;
    Settings onQuest = s;
    onQuest.tabletop = true;
    resetToDefaults(onQuest, Settings{}, quest);
    CHECK(onQuest.scrollSpeed == 1.0f);
    CHECK_FALSE(onQuest.tabletop);
    CHECK(onQuest.fullScreen);
    CHECK(onQuest.vsync == 0);
    CHECK(onQuest.monitor == 1);

    Device pc = desktop(2);
    pc.vsyncForcedOff = true;
    resetToDefaults(s, Settings{}, pc);
    CHECK_FALSE(s.fullScreen);
    CHECK(s.monitor == 0);
    CHECK(s.vsync == 0);
}

TEST_CASE("camera speeds from options.cfg are brought into range") {
    CHECK(speedFromFile(2.0f) == 2.0f);
    CHECK(speedFromFile(1.1f) == 1.1f);
    CHECK(speedFromFile(0.01f) == 0.5f);
    CHECK(speedFromFile(1000.0f) == 3.0f);
    CHECK(speedFromFile(0.0f) == 1.0f);
    CHECK(speedFromFile(-2.0f) == 1.0f);
    CHECK(speedFromFile(std::nanf("")) == 1.0f);
}

TEST_SUITE_END();

TEST_CASE("the Graphics section: the built options, their sliders on notches, DEFAULTS") {
    const auto graphics = graphicsRows();
    REQUIRE(!graphics.empty());
    for (const mc2::render_options::Def* def : graphics) {
        CHECK(def->built);
        CHECK(!graphicsHelp(*def).empty());
        const Settings standard;
        if (def->kind() == mc2::render_options::Kind::Float) {
            const FloatNotches n = floatNotches(*def);
            const long v = hundredths(standard, *def);
            CHECK(mc2::ui::valueAtNotch(mc2::ui::notchOf(v, n.lo, n.hi, n.step), n.lo, n.step) == v);
        } else {
            CHECK(graphicsChoices(*def).size() >= 2);
        }
    }
    Settings s;
    const mc2::render_options::Def& bias = *mc2::render_options::find("TexMipBias");
    setHundredths(s, bias, -75);
    CHECK(s.graphics.texMipBias == doctest::Approx(-0.75f));
    CHECK(graphicsChanged(s, Settings{}, bias));
    resetToDefaults(s, Settings{}, desktop(1));
    CHECK(s.graphics.texMipBias == 0.0f);
    CHECK_FALSE(graphicsChanged(s, Settings{}, bias));
}
