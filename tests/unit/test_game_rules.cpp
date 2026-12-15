// tests/unit/test_game_rules.cpp
//
// code/game_rules.h: the rule table, validation, the options.cfg keys, mod
// and ruleset files, the [GameRules] save block, and the weapon range
// maths it carries (code/weapon_range_rules.h).
//
// Ported from mc2-vulkan-remastered tests/unit/test_game_rules.cpp
// (c5bc87466). Their 44 cases are kept word for word where they test only
// the header. Not ported: the cases through LogisticsMissionInfo, their
// Gates preferences, campaign add-on mounting (campaign_mod_catalogue.h),
// the dialog layout file and the drop-down hit test, none of which this
// port has. The cases marked "ours" stand in for them: the same save block
// and options.cfg keys, written and read through our FitIniFile.
#include "doctest.h"

#include "game_rules.h"
#include "game_rules_fit.h"
#include "heat_model.h"
#include "inifile.h"

#include <cstdio>
#include <ostream>   // doctest prints std::string_view; MSVC needs the full ostream
#include <set>
#include <string>
#include <vector>

using namespace mc2::rules;

namespace {
// Other cases publish rules; these restore the unpublished snapshot after.
struct Unpublished {
    bool was = g_published;
    GameRules current = g_current;
    Unpublished() { g_published = false; }
    ~Unpublished() { g_current = current; g_published = was; }
};

std::string writeRules(const GameRules& g, const char* name, bool force = false) {
    const std::string path = std::string(name) + ".fit";
    FitIniFile out;
    REQUIRE(out.create(path.c_str()) == NO_ERR);
    out.writeBlock("General");
    FitAdapter a{out};
    writeFit(a, g, force);
    out.close();
    return path;
}

GameRules readRules(const std::string& path, bool* hasAi = nullptr) {
    FitIniFile in;
    REQUIRE(in.open(path.c_str()) == NO_ERR);
    FitAdapter a{in};
    if (hasAi) *hasAi = fitHasAi(a);
    const GameRules g = readFit(a);
    in.close();
    return g;
}
}  // namespace

TEST_CASE("game rules: defaults equal today's behaviour") {
    const GameRules g;
    CHECK(g.dropLimitMode == kDropTonnage);
    CHECK_FALSE(g.dropWeightPurchase);
    CHECK(g.heat == kHeatMC2);
    CHECK(g.ammoExplosions == kAmmoExplMC2);
    // Theirs checks this against their MC2_CALLED_SHOT_FIX gate here; ours is
    // Classic, the stock game (no called-shot floors were ever shipped here).
    CHECK(g.calledShots == kCalledClassic);
    CHECK(g.pilotSkillWeight == 100);
    CHECK(g.salvage == kSalvageMC2);
    CHECK(g.cbillMultiplier == 100);
    // Unlimited ammo is a player preference, not a rule: the struct must not shadow it (the dialog shows the Preferences value).
    CHECK(find("UnlimitedAmmo") == std::nullopt);
    for (std::size_t i = 0; i < kRuleCount; ++i) {
        const long v = getLong(g, kRules[i]);
        CHECK(v >= kRules[i].lo);
        CHECK(v <= kRules[i].hi);
        CHECK(find(kRules[i].key) == i);
    }
    CHECK(find("heat") == find("HEAT"));
}

TEST_CASE("game rules: range rejection leaves the field untouched") {
    GameRules g;
    const Rule* cbill = &kRules[find("CBillMultiplier").value()];
    CHECK(setLong(g, *cbill, 201) == Verdict::OutOfRange);
    CHECK(setLong(g, *cbill, 49) == Verdict::OutOfRange);
    CHECK(g.cbillMultiplier == 100);
    CHECK(setLong(g, *cbill, 50) == Verdict::Ok);
    CHECK(g.cbillMultiplier == 50);
    CHECK(setFromText(g, *cbill, "abc") == Verdict::Garbage);
    CHECK(setFromText(g, *cbill, "150x") == Verdict::Garbage);
    CHECK(setFromText(g, *cbill, " 150 ") == Verdict::Ok);
    CHECK(g.cbillMultiplier == 150);
    const Rule* heat = &kRules[find("Heat").value()];
    CHECK(setLong(g, *heat, 3) == Verdict::OutOfRange);
    CHECK(setLong(g, *heat, -1) == Verdict::OutOfRange);
    CHECK(g.heat == kHeatMC2);
    const Rule* purchase = &kRules[find("DropWeightPurchase").value()];
    CHECK(setFromText(g, *purchase, "TRUE") == Verdict::Ok);
    CHECK(g.dropWeightPurchase);
    CHECK(setFromText(g, *purchase, "2") == Verdict::OutOfRange);
    CHECK(g.dropWeightPurchase);
    CHECK(setFromText(g, *purchase, "maybe") == Verdict::Garbage);
    CHECK(g.dropWeightPurchase);

    GameRules bad;
    bad.heat = 9;
    bad.cbillMultiplier = 5;
    bad.salvage = kSalvageScarce;
    CHECK(sanitize(bad) == 2);
    CHECK(bad.heat == kHeatMC2);
    CHECK(bad.cbillMultiplier == 100);
    CHECK(bad.salvage == kSalvageScarce);
}

TEST_CASE("game rules: unknown keys are ignored and the BattleTech preset round trips") {
    CHECK_FALSE(find("NoSuchRule").has_value());
    CHECK_FALSE(find("").has_value());

    const GameRules preset = battleTechPreset();
    CHECK_FALSE(preset == GameRules{});
    GameRules viaText;
    for (const Rule& r : kRules)
        CHECK(setFromText(viaText, r, std::to_string(getLong(preset, r))) == Verdict::Ok);
    CHECK(viaText == preset);
    // Every preset value is inside its range (the owner will retune the numbers, not the shape).
    GameRules copy = preset;
    CHECK(sanitize(copy) == 0);
}

TEST_CASE("game rules: static layout labels and the publish decision") {
    for (const Rule& r : kRules)
        if (r.kind == Kind::Enum) {
            REQUIRE(r.labels != nullptr);
            CHECK(r.nLabels == static_cast<std::size_t>(r.hi + 1));
        }
    // A networked game (legacy MPlayer or the mc2::net lockstep session) publishes the defaults whatever the local rules say.
    CHECK(rulesToPublish(true, battleTechPreset()) == GameRules{});
    CHECK(rulesToPublish(false, battleTechPreset()) == battleTechPreset());
}

TEST_CASE("game rules: the published snapshot defaults and republishes") {
    Unpublished guard;
    g_current = GameRules{};
    CHECK(current() == GameRules{});
    publish(battleTechPreset());
    CHECK(current() == battleTechPreset());
    publish(GameRules{});
    CHECK(current() == GameRules{});
}

// ours: their options.cfg case without the Preferences writer and reader.
TEST_CASE("game rules: options.cfg keys round trip garbage and out-of-range values keep the default (ours)") {
    std::string text = "FITini\n[MechCommander2]\n";
    for (const auto& e : cfgEntries(battleTechPreset())) text += std::string(1, e.type) + " " + e.key + " = " + e.text + "\n";
    text += "FITend\n";
    CHECK(text.find("l GameRulesHeat = 2") != std::string::npos);
    CHECK(cfgEntries(GameRules{}).size() == kRuleCount + kAdvancedCount + kRangeSlots + 1);
    GameRules reloaded;
    loadCfgText(reloaded, text);
    CHECK(reloaded == battleTechPreset());

    // No keys at all (an old options.cfg) leaves today's defaults.
    GameRules fresh;
    loadCfgText(fresh, "FITini\n[MechCommander2]\nl MusicVolume = 10\nFITend\n");
    CHECK(fresh == GameRules{});

    // Out of range, garbage and a bad bool keep the default; keys are case-insensitive and the first occurrence wins.
    GameRules edited;
    loadCfgText(edited,
        "FITini\r\n[MechCommander2]\r\nl GameRulesHeat = 77\r\nl GameRulesCBillMultiplier = 120\r\n"
        "l GameRulesAmmoExplosions = abc\r\nl GameRulesCalledShots = 1x\r\nl GameRulesPilotSkillWeight = \r\n"
        "b GameRulesDropWeightPurchase = banana\r\nl gamerulessalvage = 0\r\nl GameRulesSalvage = 2\r\nFITend\r\n");
    CHECK(edited.heat == kHeatMC2);
    CHECK(edited.cbillMultiplier == 120);
    CHECK(edited.ammoExplosions == kAmmoExplMC2);
    CHECK(edited.calledShots == kCalledClassic);
    CHECK(edited.pilotSkillWeight == 100);
    CHECK_FALSE(edited.dropWeightPurchase);
    CHECK(edited.salvage == kSalvageGenerous);

    // A commented-out key is ignored and does not shadow the real one after it.
    GameRules commented;
    loadCfgText(commented, "// l GameRulesHeat = 2\r\n; l GameRulesCBillMultiplier = 60\r\n  # l GameRulesSalvage = 2\r\nl GameRulesHeat = 0\r\n");
    CHECK(commented.heat == kHeatOff);
    CHECK(commented.cbillMultiplier == 100);
    CHECK(commented.salvage == kSalvageMC2);
}

// ours: their LogisticsMissionInfo save cases, on the block itself.
TEST_CASE("game rules: the [GameRules] block is written only off default and round trips through FitIniFile (ours)") {
    bool has = false;
    const std::string stockPath = writeRules(GameRules{}, "game_rules_stock_scratch");
    CHECK(readRules(stockPath, &has) == GameRules{});
    CHECK_FALSE(has);   // a default campaign saves as an older build did
    std::remove(stockPath.c_str());

    const std::string forcedPath = writeRules(GameRules{}, "game_rules_forced_scratch", true);
    CHECK(readRules(forcedPath, &has) == GameRules{});
    CHECK(has);
    std::remove(forcedPath.c_str());

    GameRules custom = battleTechPreset();
    custom.ai = 1;
    custom.mods = "magic-brain-1.45";
    custom.weaponRange[rangeSlot(0, 0)] = 70;
    custom.damageScale = 75;
    custom.bvExcess = 20;
    const std::string path = writeRules(custom, "game_rules_custom_scratch");
    CHECK(readRules(path, &has) == custom);
    CHECK(has);
    std::remove(path.c_str());
}

// The block's place in a campaign save (code/logisticsmissioninfo.cpp, through
// code/game_rules_fit.h): after [AdditionalPurchaseFiles], before the pilots.
// The blocks around it must read back unchanged, and it must hold only its own
// keys.
TEST_CASE("game rules: the block sits between the save's other blocks") {
    GameRules custom;
    custom.cbillMultiplier = 150;
    custom.salvage = kSalvageScarce;
    const char* path = "game_rules_save_scratch.fit";
    {
        FitIniFile out;
        REQUIRE(out.create(path) == NO_ERR);
        out.writeBlock("General");
        out.writeIdLong("CBills", 1234);
        out.writeBlock("AdditionalPurchaseFiles");
        out.writeIdString("File0", "extra.csv");
        saveRules(out, custom);
        out.writeBlock("Pilot0");
        out.writeIdString("FileName", "pmw00031");
        out.close();
    }
    FitIniFile in;
    REQUIRE(in.open(path) == NO_ERR);
    long cbills = 0;
    REQUIRE(in.seekBlock("General") == NO_ERR);
    CHECK(in.readIdLong("CBills", cbills) == NO_ERR);
    CHECK(cbills == 1234);
    char text[64] = {};
    REQUIRE(in.seekBlock("AdditionalPurchaseFiles") == NO_ERR);
    CHECK(in.readIdString("File0", text, 63) == NO_ERR);
    CHECK(std::string(text) == "extra.csv");
    CHECK(in.readIdString("File1", text, 63) != NO_ERR);   // the reader's loop ends here
    CHECK(loadRules(in) == custom);
    long ignored = 0;
    CHECK(in.readIdLong("CBills", ignored) != NO_ERR);     // the block holds only its own keys
    REQUIRE(in.seekBlock("Pilot0") == NO_ERR);
    CHECK(in.readIdString("FileName", text, 63) == NO_ERR);
    CHECK(std::string(text) == "pmw00031");
    in.close();
    std::remove(path);
}


TEST_CASE("game rules: numeric rules are snapping sliders and the presets land on notches") {
    const std::size_t pilot = *find("PilotSkillWeight"), cbill = *find("CBillMultiplier"), step = *find("DropWeightStep");
    for (const Rule& r : kRules) CHECK(isSlider(r) == (r.kind == Kind::Int || r.kind == Kind::Percent));
    CHECK(!isSlider(kRules[*find("Heat")]));
    CHECK(!isSlider(kRules[*find("DropWeightPurchase")]));

    for (const Rule& r : kRules) {
        if (!isSlider(r)) continue;
        CHECK(valueFromSlider(r, 0) == r.lo);
        CHECK(valueFromSlider(r, kSliderRes) == r.hi);
        for (long v = r.lo; v <= r.hi; v += sliderStep(r)) CHECK(valueFromSlider(r, sliderFromValue(r, v)) == v);   // every notch round trips
        for (long pos = 0; pos <= kSliderRes; ++pos) {                                                             // any position snaps to an allowed value
            const long v = valueFromSlider(r, pos);
            CHECK(v >= r.lo);
            CHECK(v <= r.hi);
            CHECK((v - r.lo) % sliderStep(r) == 0);
        }
        // the dialog applies values through setLong: every snapped value is accepted
        GameRules g;
        CHECK(setLong(g, r, valueFromSlider(r, 437)) == Verdict::Ok);
    }
    // Percent rules snap to 25 % notches; Int rules to single steps.
    CHECK(valueFromSlider(kRules[pilot], 500) == 100);
    CHECK(valueFromSlider(kRules[pilot], 450) == 100);
    CHECK(valueFromSlider(kRules[cbill], 0) == 50);
    CHECK(valueFromSlider(kRules[cbill], 170) == 75);
    CHECK(valueFromSlider(kRules[step], 1000) == 50);
    // The default mark sits on a notch; the BattleTech preset values are on notches too.
    const GameRules d;
    for (std::size_t i : {pilot, cbill, step}) CHECK(valueFromSlider(kRules[i], sliderFromValue(kRules[i], getLong(d, kRules[i]))) == getLong(d, kRules[i]));
    const GameRules bt = battleTechPreset();
    for (std::size_t i : {pilot, cbill, step}) CHECK(valueFromSlider(kRules[i], sliderFromValue(kRules[i], getLong(bt, kRules[i]))) == getLong(bt, kRules[i]));
    // Keyboard: one notch per press, clamped at both ends; an off-grid hand-edited value starts from its nearest notch.
    CHECK(nudgeValue(kRules[pilot], 100, 1) == 125);
    CHECK(nudgeValue(kRules[pilot], 100, -1) == 75);
    CHECK(nudgeValue(kRules[pilot], 200, 1) == 200);
    CHECK(nudgeValue(kRules[cbill], 50, -1) == 50);
    CHECK(nudgeValue(kRules[step], 5, 1) == 6);
    CHECK(nudgeValue(kRules[step], 50, 1) == 50);
    CHECK(nudgeValue(kRules[step], 1, -1) == 1);
    CHECK(nudgeValue(kRules[pilot], 110, 1) == 125);
}

TEST_CASE("game rules: AI boxes map options.cfg GameRulesAI to (mode, TechBrain level) and back") {
    using mc2::rules::AiMode;
    struct Row { long stored; AiMode mode; long level; };
    // 0 Stock, 1 Magic, 2..5 TechBrain levels 0..3 (Stock Enhanced, Veteran, Elite, Legend): the owner's existing values keep their selection.
    for (const Row& r : {Row{0, AiMode::Stock, 0}, Row{1, AiMode::Magic, 0}, Row{2, AiMode::TechBrain, 0}, Row{3, AiMode::TechBrain, 1},
                         Row{4, AiMode::TechBrain, 2}, Row{5, AiMode::TechBrain, 3}}) {
        GameRules loaded;
        loadCfgText(loaded, "l GameRulesAI = " + std::to_string(r.stored) + "\n");
        CHECK(loaded.ai == r.stored);
        CHECK(mc2::rules::aiMode(loaded.ai) == r.mode);
        CHECK(mc2::rules::aiTechLevel(loaded.ai) == r.level);
        CHECK(mc2::rules::aiFromChoice(r.mode, r.level) == r.stored);
    }
    CHECK(mc2::rules::aiFromChoice(AiMode::Stock, 3) == 0);    // the level is ignored unless TechBrain is picked
    CHECK(mc2::rules::aiFromChoice(AiMode::Magic, 3) == 1);
    CHECK(mc2::rules::aiFromChoice(AiMode::TechBrain, 9) == 5);
    CHECK(mc2::rules::aiFromChoice(AiMode::TechBrain, -1) == 2);
    CHECK(mc2::rules::aiLabel(3) == "TechBrain: Veteran");
    CHECK(mc2::rules::kTechBrainLevelLabels[1] == "Veteran");
}

TEST_CASE("game rules: every rule value has player help") {
    for (const auto& r : mc2::rules::kRules)
        for (long v = r.lo; v <= r.hi; ++v) {
            INFO(r.key, " value ", v);
            CHECK_FALSE(mc2::rules::ruleDescription(r, v).empty());
        }
}

TEST_CASE("game rules: the page gives every rule one row, the AI level its own row under AI, and ammunition the last row") {
    using namespace mc2::rules;
    CHECK(kRowCount == 14);
    std::set<std::size_t> shown;
    for (std::size_t row = 0; row < kRowCount; ++row) {
        const std::size_t rule = ruleOfRow(row);
        if (rule == kRuleCount) continue;
        CHECK(kRules[rule].key != "PurchaseVehicles");   // it lives on the MODS panel
        CHECK(shown.insert(rule).second);                // no rule twice
        CHECK(rowOfRule(rule) == row);
    }
    CHECK(shown.size() == kRuleCount - 1);               // every other rule is on the page
    CHECK(ruleOfRow(kDifficultySlot) == kRuleCount);
    CHECK(ruleOfRow(kAmmoSlot) == kRuleCount);
    CHECK(kAmmoSlot == kRowCount - 1);
    CHECK(rowOfRule(kRuleCount) == kRowCount);
    // AI behaviour and its difficulty read as one control with two parts: the rows are neighbours.
    std::size_t ai = kRuleCount;
    for (std::size_t i = 0; i < kRuleCount; ++i) if (kRules[i].key == "AI") ai = i;
    REQUIRE(ai < kRuleCount);
    CHECK(rowOfRule(ai) + 1 == kDifficultySlot);
}

TEST_CASE("game rules: mod rules file layers stock < mod < explicit player keys") {
    std::vector<std::string> changed, problems;

    // Stock only: no mod text changes nothing.
    GameRules stock;
    CHECK(stock == GameRules{});

    // Mod adds: bare keys, the GameRules prefix, a type letter, comments and CRLF all read.
    GameRules g;
    applyModRulesText(g, "// howto\r\nSalvage = 2\r\nl GameRulesCBillMultiplier = 150\r\n; note\r\n\r\nPurchaseVehicles = TRUE\r\n", changed, problems);
    CHECK(problems.empty());
    CHECK(g.salvage == kSalvageScarce);
    CHECK(g.cbillMultiplier == 150);
    CHECK(g.purchaseVehicles);
    CHECK(changed == std::vector<std::string>{"Salvage=2", "CBillMultiplier=150", "PurchaseVehicles=1"});

    // Load order: a later mod overrides an earlier one per key; untouched keys survive.
    applyModRulesText(g, "Salvage = 0\n", changed, problems);
    CHECK(g.salvage == kSalvageGenerous);
    CHECK(g.cbillMultiplier == 150);

    // Explicit player keys win over every mod, only for the keys the player wrote.
    loadCfgText(g, "l GameRulesSalvage = 1\n");
    CHECK(g.salvage == kSalvageMC2);
    CHECK(g.cbillMultiplier == 150);

    // Bad entries: one problem each naming the line, the valid lines around them still apply, the field is untouched.
    GameRules b;
    std::vector<std::string> ch2, pr2;
    applyModRulesText(b, "Heat = 9\nNoSuchRule = 1\nSalvage\nCBillMultiplier = abc\nGameRulesMods = x\nHeat = 0\n", ch2, pr2);
    CHECK(pr2.size() == 5);
    CHECK(b.heat == 0);
    CHECK(b.cbillMultiplier == 100);
    CHECK(b.mods.empty());
    CHECK(ch2 == std::vector<std::string>{"Heat=0"});
}

TEST_CASE("advanced: every knob defaults to stock and a stock ruleset is recognised") {
    const GameRules g;
    CHECK(advancedIsStock(g));
    CHECK(rangesAreStock(g.weaponRange)); CHECK(g.damageScale == 100); CHECK(g.heatGeneration == 100); CHECK(g.heatDissipation == 100);
    CHECK(g.bvWeapon == 100); CHECK(g.bvArmor == 100); CHECK(g.bvStructure == 100); CHECK(g.bvExcess == 50);
    for (const Rule& r : kAdvancedRules) CHECK(r.lo <= getLong(g, r)); // the stock value is inside every range
    for (const Rule& r : kAdvancedRules) CHECK(getLong(g, r) <= r.hi);
    static_assert(kAdvancedCount == 7);
    for (std::size_t i = 0; i < kAdvancedCount; ++i) CHECK(kAdvancedInfo[i].key == kAdvancedRules[i].key);
}

TEST_CASE("advanced: a ruleset file round-trips every rule and every knob") {
    GameRules g = newCampaignDefaults();
    g.dropLimitMode = kDropBattleValue; g.pilotSkillWeight = 150; g.purchaseVehicles = true;
    g.weaponRange[rangeSlot(0, 0)] = 70; g.weaponRange[rangeSlot(1, 2)] = 300; g.damageScale = 75; g.heatGeneration = 0; g.heatDissipation = 250;
    g.bvWeapon = 120; g.bvArmor = 80; g.bvStructure = 90; g.bvExcess = 20;
    const std::string text = rulesetText(g);
    GameRules back;
    std::vector<std::string> changed, problems;
    applyModRulesText(back, text, changed, problems);
    CHECK(problems.empty());
    back.mods = g.mods; // a ruleset never carries the mod selection
    CHECK(back == g);
    // The same text is a valid mod rules file and loads identically.
    GameRules viaMod; std::vector<std::string> c2, p2;
    applyModRulesText(viaMod, text, c2, p2);
    CHECK(p2.empty());
    CHECK(viaMod.weaponRange[rangeSlot(0, 0)] == 70); CHECK(viaMod.weaponRange[rangeSlot(1, 2)] == 300);
    // Saving what was loaded gives the same file.
    back.mods.clear(); g.mods.clear();
    CHECK(rulesetText(back) == rulesetText(g));
}

TEST_CASE("advanced: reset to stock, bad values and notes") {
    GameRules g; g.weaponRange[rangeSlot(2, 1)] = 300; g.bvExcess = 5; g.heat = kHeatHarsh;
    CHECK_FALSE(advancedIsStock(g));
    resetAdvanced(g);
    CHECK(advancedIsStock(g));
    CHECK(g.heat == kHeatHarsh); // only the knobs reset
    GameRules h; std::vector<std::string> ch, pr;
    applyModRulesText(h, "RangeLaserShort = 1000\nDamageScale = abc\nNoSuchKnob = 5\nHeatDissipation = 150   // faster\n", ch, pr);
    CHECK(pr.size() == 3);
    CHECK(rangesAreStock(h.weaponRange)); CHECK(h.damageScale == 100); // a bad line leaves the knob stock
    CHECK(h.heatDissipation == 150);
    GameRules s; s.weaponRange[rangeSlot(0, 0)] = 9999; s.damageScale = 0;
    CHECK(sanitize(s) == 2);
    CHECK(advancedIsStock(s));
}

TEST_CASE("advanced: the heat helpers are identities at stock") {
    CHECK(mc2::heat::scaleHeat(7.0f, 100) == 7.0f);
    CHECK(mc2::heat::scaleCoolSeconds(20, 100) == 20);
    CHECK(mc2::heat::scaleHeat(10.0f, 50) == 5.0f);
    CHECK(mc2::heat::scaleHeat(10.0f, 0) == 0.0f);
    CHECK(mc2::heat::scaleCoolSeconds(20, 200) == 10);   // twice the dissipation: half the time to cool
    CHECK(mc2::heat::scaleCoolSeconds(20, 50) == 40);
    CHECK(mc2::heat::scaleCoolSeconds(1, 500) == 1);     // never below one second
}

TEST_CASE("advanced: options.cfg carries every percent knob") {
    GameRules g;
    loadCfgText(g, "l GameRulesDamageScale = 200\r\nl GameRulesBvExcess = 0\nl GameRulesHeatGeneration = 9999\nl GameRulesDamageScale = 50\n");
    CHECK(g.damageScale == 200);      // the first line wins
    CHECK(g.bvExcess == 0);
    CHECK(g.heatGeneration == 100);   // out of range: the default stays

    GameRules changed;
    for (const Rule& r : kAdvancedRules) setLong(changed, r, r.hi);
    std::string text;
    for (const CfgEntry& e : cfgEntries(changed)) text += std::string(1, e.type) + " " + e.key + " = " + e.text + "\n";
    GameRules back;
    loadCfgText(back, text);
    CHECK(back == changed);
}

TEST_CASE("advanced: the damage scale is an identity at stock") {
    for (float d : {0.0f, 0.1f, 0.3f, 7.25f, 255.0f}) CHECK(scaleDamage(d, 100) == d);
    CHECK(scaleDamage(10.0f, 10) == doctest::Approx(1.0f));
    CHECK(scaleDamage(10.0f, 50) == 5.0f);
    CHECK(scaleDamage(10.0f, 500) == 50.0f);
}

TEST_CASE("advanced: networked games publish stock knobs") {
    GameRules g; g.weaponRange[rangeSlot(0, 2)] = 250; g.damageScale = 200;
    CHECK(advancedIsStock(rulesToPublish(true, g)));
    CHECK(rulesToPublish(false, g).weaponRange[rangeSlot(0, 2)] == 250);
}

// ---- Weapon ranges: per class Short / Medium / Long in meters (code/weapon_range_rules.h) ----
namespace {
const StockBands kStock{};   // 0-60, 30-120, 60-180 (gamesys.fit)
}

TEST_CASE("weapon ranges: stock rules give the stock window of every weapon, bit for bit") {
    const RangeValues stockRanges{};
    for (long id = 0; id < 300; ++id)
        for (long band = 0; band < 3; ++band) {
            const Window w = weaponWindow(stockRanges, id, band, kStock);
            CHECK(w.lo == kStock.lo[band]); CHECK(w.hi == kStock.hi[band]);
            CHECK(overriddenReach(stockRanges, id, band, kStock) == -1.0f);
        }
    CHECK(weaponWindow(stockRanges, 140, 3, kStock).hi == 0.0f);   // the mixed bands carry no window
    CHECK(weaponWindow(stockRanges, 140, -1, kStock).hi == 0.0f);
}

TEST_CASE("weapon ranges: the class table covers the stock weapons and nothing else") {
    CHECK(rangeClassOf(140) == 0); CHECK(rangeClassOf(156) == 0); CHECK(rangeClassOf(145) == 1); CHECK(rangeClassOf(154) == 1);
    CHECK(rangeClassOf(120) == 2); CHECK(rangeClassOf(124) == 3); CHECK(rangeClassOf(125) == 4); CHECK(rangeClassOf(135) == 4);
    CHECK(rangeClassOf(101) == 5); CHECK(rangeClassOf(104) == 6); CHECK(rangeClassOf(114) == 7); CHECK(rangeClassOf(160) == 8);
    CHECK(rangeClassOf(161) == 8); CHECK(rangeClassOf(155) == 9);
    CHECK(rangeClassOf(98) == 6); CHECK(rangeClassOf(105) == 7); CHECK(rangeClassOf(107) == 5); CHECK(rangeClassOf(121) == 2);   // rows the magic-ballistic-weapons mod restores
    CHECK(rangeClassOf(133) == 3); CHECK(rangeClassOf(136) == 4); CHECK(rangeClassOf(126) == 8); CHECK(rangeClassOf(148) == 0);
    for (long id : {0L, 1L, 106L, 115L, 127L, 162L, 255L, 256L, 1000L, -1L}) CHECK(rangeClassOf(id) == -1);   // anti-missile systems, undefined and out of table
    int covered = 0;
    for (long id = 0; id < 256; ++id) if (rangeClassOf(id) >= 0) ++covered;
    CHECK(covered == 13 + 3 + 7 + 3 + 3 + 13 + 4 + 2 + 3 + 1);
}

TEST_CASE("weapon ranges: a class override changes only that class and scales the band minimum") {
    RangeValues r{};
    r[rangeSlot(0, 0)] = 90;   // Laser Short 60 -> 90
    r[rangeSlot(0, 1)] = 150;  // Laser Medium 120 -> 150
    const Window laserMed = weaponWindow(r, 140, 1, kStock);
    CHECK(laserMed.hi == 150.0f);
    CHECK(laserMed.lo == doctest::Approx(30.0f * 150.0f / 120.0f));
    CHECK(weaponWindow(r, 156, 0, kStock).hi == 90.0f);
    CHECK(weaponWindow(r, 156, 0, kStock).lo == 0.0f);
    CHECK(weaponWindow(r, 141, 2, kStock).hi == 180.0f);      // Laser Long untouched: its slot is 0 -> stock reach (a class with any slot set keeps stock for the others)
    CHECK(weaponWindow(r, 145, 1, kStock).hi == 120.0f);      // PPC is another class: stock
    CHECK(weaponWindow(r, 999, 1, kStock).hi == 120.0f);      // a mod's weapon: stock
    CHECK(overriddenReach(r, 140, 1, kStock) == 150.0f);
    CHECK(overriddenReach(r, 145, 1, kStock) == -1.0f);
}

TEST_CASE("weapon ranges: Short < Medium < Long is enforced on read and on edit") {
    RangeValues r{};
    r[rangeSlot(3, 0)] = 200;  // SRM Short past the stock Medium (120) and Long (180)
    const ClassReach reach = resolveClassReach(r, 3, kStock);
    CHECK(reach.hi[0] == 200.0f); CHECK(reach.hi[1] == 205.0f); CHECK(reach.hi[2] == 210.0f);
    CHECK(reach.hi[0] < reach.hi[1]); CHECK(reach.hi[1] < reach.hi[2]);
    // The slider edit stops a step short of the neighbour and snaps to the step grid.
    const float eff[3] = {60.0f, 120.0f, 180.0f};
    CHECK(editedRangeValue(500, 0, eff, 60.0f) == 115);        // Short capped at Medium - 5
    CHECK(editedRangeValue(1, 1, eff, 120.0f) == 65);          // Medium floored at Short + 5
    CHECK(editedRangeValue(124, 1, eff, 120.0f) == 125);       // snaps to 5
    CHECK(editedRangeValue(9999, 2, eff, 180.0f) == kRangeMax);
    CHECK(editedRangeValue(5, 0, eff, 60.0f) == kRangeMin);
    CHECK(editedRangeValue(60, 0, eff, 60.0f) == 0);           // equal to stock = stock (0): the row reads MC2 Default again
    CHECK(editedRangeValue(180, 2, eff, 180.0f) == 0);
}

TEST_CASE("weapon ranges: reset to stock clears every range and a stock key set is stock") {
    GameRules g; g.weaponRange[rangeSlot(5, 1)] = 150; g.weaponRange[rangeSlot(6, 2)] = 500;
    CHECK_FALSE(advancedIsStock(g));
    resetAdvanced(g);
    CHECK(advancedIsStock(g)); CHECK(g == GameRules{});
    GameRules sane; sane.weaponRange[0] = 3; sane.weaponRange[1] = 700;
    CHECK(sanitize(sane) == 2); CHECK(rangesAreStock(sane.weaponRange));
    for (int s = 0; s < kRangeSlots; ++s) { const auto key = rangeSlotKey(s); CHECK(findRangeSlot(key) == s); CHECK(findRangeSlot("GameRules" + key) == std::nullopt); }
    CHECK(findRangeSlot("rangelaserShort") == 0);   // keys are case-insensitive
    CHECK(findRangeSlot("RangeScale") == std::nullopt);
}
