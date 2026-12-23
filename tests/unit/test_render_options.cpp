// The graphics options table (GameOS/gameos/render_options.h).
#include "doctest.h"

#include "render_options.h"

#include <limits>
#include <ostream>   // doctest prints a std::string_view through it (MSVC)
#include <set>
#include <string>
#include <variant>

namespace ro = mc2::render_options;

TEST_SUITE("RenderOptions") {

TEST_CASE("every row has a unique key, a field and its kind's range") {
    std::set<std::string> keys;
    for (const ro::Def& d : ro::table()) {
        CHECK(keys.insert(std::string(d.key)).second);
        CHECK(!d.label.empty());
        CHECK(!d.help.empty());
        CHECK(std::visit([](auto m) { return m != nullptr; }, d.field));
        if (d.kind() == ro::Kind::Choice) CHECK(d.choices.size() >= 2);
        if (d.kind() == ro::Kind::Float) CHECK((d.lo < d.hi && d.step > 0.0f));
    }
}

TEST_CASE("the remaster's keys and ranges") {
    const ro::Def* aniso = ro::find("TexAnisoTerrain");
    REQUIRE(aniso);
    CHECK(aniso->choices.size() == 5);  // 0..4
    const ro::Def* bias = ro::find("TexMipBias");
    REQUIRE(bias);
    CHECK(bias->lo == -1.0f);
    CHECK(bias->hi == 1.0f);
    const ro::Def* gamma = ro::find("ScreenGamma");
    REQUIRE(gamma);
    CHECK(gamma->lo == doctest::Approx(0.6f));
    CHECK(gamma->hi == doctest::Approx(1.6f));
    const ro::Def* trail = ro::find("MissileTrail");
    REQUIRE(trail);
    CHECK(trail->choices.size() == 3);
    CHECK(ro::find("NoSuchKey") == nullptr);
}

TEST_CASE("ground cover: off, low or high; high on the desktop, low on the Pi and the Quest") {
    const ro::Def* cover = ro::find("GroundCover");
    REQUIRE(cover);
    CHECK(cover->built);
    CHECK(cover->kind() == ro::Kind::Choice);
    CHECK(cover->choices.size() == 3);
    CHECK(ro::Options{}.groundCover == 2);
    CHECK(ro::leanDefaults().groundCover == 1);
    ro::Options o;
    ro::set(o, *cover, 7.0);
    CHECK(o.groundCover == 2);
    ro::set(o, *cover, -1.0);
    CHECK(o.groundCover == 0);
}

TEST_CASE("ground detail: stock, low or high; high on the desktop, stock on the Pi and the Quest") {
    const ro::Def* detail = ro::find("GroundDetail");
    REQUIRE(detail);
    CHECK(detail->built);
    CHECK(detail->kind() == ro::Kind::Choice);
    CHECK(detail->choices.size() == 3);
    CHECK(ro::Options{}.groundDetail == 2);
    CHECK(ro::leanDefaults().groundDetail == 0);
}

TEST_CASE("ground detail reach: near, far or farthest; near by default") {
    const ro::Def* reach = ro::find("GroundDetailReach");
    REQUIRE(reach);
    CHECK(reach->built);
    CHECK(reach->kind() == ro::Kind::Choice);
    CHECK(reach->choices.size() == 3);
    CHECK(ro::Options{}.groundDetailReach == 0);
    CHECK(ro::leanDefaults().groundDetailReach == 0);
}

TEST_CASE("footstep sounds: off, quiet, normal and the styles on trial; normal everywhere") {
    const ro::Def* steps = ro::find("FootstepSound");
    REQUIRE(steps);
    CHECK(steps->built);
    CHECK(steps->section == ro::Section::Sound);
    CHECK(steps->choices.size() == 7);
    CHECK(ro::Options{}.footstepSound == 2);
    CHECK(ro::leanDefaults().footstepSound == 2);
    // the window puts its SOUND heading over the first one
    CHECK(ro::table().back().section == ro::Section::Sound);
}

TEST_CASE("desktop defaults are the remaster's; lean ones keep the hardware cost down") {
    const ro::Options desktop;
    CHECK(desktop.texAnisoTerrain == 4);
    CHECK(desktop.missileTrail == 2);
    CHECK(desktop.proceduralBeams);
    CHECK(desktop.screenGamma == 1.0f);
    const ro::Options lean = ro::leanDefaults();
    CHECK(lean.texAnisoTerrain == 2);
    CHECK(lean.texAnisoMechs == 2);
    CHECK(lean.screenGamma == 1.0f);
    CHECK(lean.screenBrightness == 0.0f);
    CHECK(lean.texMipBias == 0.0f);
    CHECK(!lean.missileModels);
    CHECK(!lean.proceduralBeams);
    CHECK(!lean.vfxLitParticles);
    CHECK(lean.missileTrail == 0);
}

TEST_CASE("set clamps to the range and rounds a choice") {
    ro::Options o;
    ro::set(o, *ro::find("TexMipBias"), 2.0);
    CHECK(o.texMipBias == 1.0f);
    ro::set(o, *ro::find("TexMipBias"), -0.5);
    CHECK(o.texMipBias == -0.5f);
    ro::set(o, *ro::find("TexAnisoProps"), 9);
    CHECK(o.texAnisoProps == 4);
    ro::set(o, *ro::find("TexAnisoProps"), -3);
    CHECK(o.texAnisoProps == 0);
    ro::set(o, *ro::find("TexAnisoProps"), 1.6);
    CHECK(o.texAnisoProps == 2);
    ro::set(o, *ro::find("MissileModels"), 0);
    CHECK(!o.missileModels);
    CHECK(ro::get(o, *ro::find("MissileModels")) == 0.0);
    ro::set(o, *ro::find("ScreenGamma"), std::numeric_limits<double>::infinity());  // ignored
    CHECK(o.screenGamma == 1.0f);
}

TEST_CASE("setCurrent bumps the generation only on a change") {
    const ro::Options before = ro::current();
    const uint32_t g = ro::generation();
    ro::setCurrent(before);
    CHECK(ro::generation() == g);
    ro::Options changed = before;
    changed.texMipBias = before.texMipBias == 0.5f ? 0.25f : 0.5f;
    ro::setCurrent(changed);
    CHECK(ro::generation() == g + 1);
    CHECK(ro::current() == changed);
    ro::setCurrent(before);
}

TEST_CASE("anisotropy levels and the GPU's limit") {
    CHECK(ro::anisotropyFor(0, 16.0f) == 1.0f);
    CHECK(ro::anisotropyFor(1, 16.0f) == 2.0f);
    CHECK(ro::anisotropyFor(2, 16.0f) == 4.0f);
    CHECK(ro::anisotropyFor(4, 16.0f) == 16.0f);
    CHECK(ro::anisotropyFor(4, 8.0f) == 8.0f);
    CHECK(ro::anisotropyFor(3, 1.0f) == 1.0f);  // no extension
    CHECK(ro::anisotropyFor(7, 16.0f) == 16.0f);
}

TEST_CASE("llvmpipe before Mesa 24.3 does not limit anisotropy") {
    constexpr std::string_view cpu = "llvmpipe (LLVM 15.0.7, 256 bits)";
    // Ubuntu 22.04, where the release's smoke run hung; Debian bookworm on ES
    CHECK(ro::anisotropyUnlimited(cpu, "4.5 (Core Profile) Mesa 23.2.1-1ubuntu3.1~22.04.4"));
    CHECK(ro::anisotropyUnlimited(cpu, "OpenGL ES 3.2 Mesa 22.3.6"));
    CHECK(ro::anisotropyUnlimited(cpu, "4.5 (Compatibility Profile) Mesa 24.2.8"));
    // fixed in 24.3.0
    CHECK_FALSE(ro::anisotropyUnlimited(cpu, "4.5 (Core Profile) Mesa 24.3.0"));
    CHECK_FALSE(ro::anisotropyUnlimited(cpu, "4.5 (Core Profile) Mesa 25.0.7-0ubuntu0.24.04.2"));
    CHECK_FALSE(ro::anisotropyUnlimited(cpu, "OpenGL ES 3.2 Mesa 26.0.8"));
    // a GPU does its own filtering, whatever the Mesa
    CHECK_FALSE(ro::anisotropyUnlimited("AMD Radeon RX 6600 (radeonsi, navi23, LLVM 15.0.7)", "4.6 (Core Profile) Mesa 23.2.1"));
    CHECK_FALSE(ro::anisotropyUnlimited("V3D 4.2", "OpenGL ES 3.1 Mesa 23.2.1"));
    // no version to read: leave the driver alone
    CHECK_FALSE(ro::anisotropyUnlimited(cpu, "4.5"));
    CHECK_FALSE(ro::anisotropyUnlimited(cpu, "Mesa "));
    CHECK_FALSE(ro::anisotropyUnlimited("", ""));
}

TEST_CASE("an option applied at the next mission says so") {
    CHECK(ro::appliesNote(*ro::find("GroundAo")) == "Applies at the next mission.");
    CHECK(ro::appliesNote(*ro::find("TexMipBias")).empty());
}

}  // TEST_SUITE

TEST_SUITE("RenderOptions") {

TEST_CASE("the scene grade: neutral changes nothing, a stop is 2^(1/2.2) of the encoded colour") {
    ro::Options o;
    const ro::Grade none = ro::sceneGrade(o, ro::GradeBlend::Add);
    CHECK(none.x == 1.0f);
    CHECK(none.y == 1.0f);
    CHECK(none.z == 0.0f);
    o.screenBrightness = 1.0f;
    o.screenGamma = 1.25f;
    const ro::Grade g = ro::sceneGrade(o, ro::GradeBlend::Multiply);
    CHECK(g.x == doctest::Approx(1.3703f).epsilon(0.001));
    CHECK(g.y == doctest::Approx(0.8f));
    CHECK(g.z == 1.0f);
    CHECK(ro::sceneGrade(o, ro::GradeBlend::Add).z == 2.0f);
}

}  // TEST_SUITE

TEST_SUITE("RenderOptions") {

TEST_CASE("lit particles: 70% toward the scene's light, never on glowing ones") {
    ro::Options o;
    o.vfxLitParticles = false;
    const ro::Tint light{0.5f, 1.0f, 1.5f};
    const ro::Tint off = ro::particleTint(o, light, false);
    CHECK(off.r == 1.0f);
    o.vfxLitParticles = true;
    const ro::Tint lit = ro::particleTint(o, light, false);
    CHECK(lit.r == doctest::Approx(0.65f));
    CHECK(lit.g == doctest::Approx(1.0f));
    CHECK(lit.b == doctest::Approx(1.35f));
    const ro::Tint glow = ro::particleTint(o, light, true);
    CHECK(glow.b == 1.0f);
}

}  // TEST_SUITE
