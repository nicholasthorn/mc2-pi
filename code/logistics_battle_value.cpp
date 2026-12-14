// code/logistics_battle_value.cpp: see logistics_battle_value.h.
#include "logistics_battle_value.h"

#include <cctype>
#include <optional>
#include <sstream>
#include <string>
#include <utility>

#include "battle_value_loadout.h"
#include "battle_value_profile.h"   // generated: the built-in profile
#include "cmponent.h"
#include "difficulty_estimate.h"
#include "file.h"
#include "game_rules.h"
#include "logisticscomponent.h"
#include "logisticsdata.h"
#include "logisticsmech.h"
#include "logisticspilot.h"
#include "logisticsvariant.h"

namespace mc2bv {

static_assert(kShort == LogisticsComponent::SHORT && kMedium == LogisticsComponent::MEDIUM &&
              kLong == LogisticsComponent::LONG && kNoRange == LogisticsComponent::NO_RANGE);

const Profile* loadedProfile() {
    static const std::optional<Profile> profile = []() -> std::optional<Profile> {
        // A loose or mod copy of the profile, where there is one; else the
        // one built in from this repo's data/defs.
        std::string text = kBuiltInBattleValueProfile;
        File file;
        if (file.open("data/defs/rules/battle_value.fit") == NO_ERR) {
            std::string loose(file.fileSize(), '\0');
            if (file.read(reinterpret_cast<MemoryPtr>(loose.data()), static_cast<long>(loose.size())) ==
                static_cast<long>(loose.size()))
                text = std::move(loose);
        }
        std::istringstream in(text);
        return readProfile(in);
    }();
    return profile ? &*profile : nullptr;
}

namespace {
PartKind kindOf(LogisticsComponent& c) {
    if (c.isWeapon()) return PartKind::Weapon;
    const int form = c.getType();
    if (form == COMPONENT_FORM_JUMPJET) return PartKind::JumpJet;
    if (form == COMPONENT_FORM_ECM) return PartKind::Ecm;
    if (form == COMPONENT_FORM_SENSOR) return PartKind::Sensor;
    return PartKind::Other;
}
}  // namespace

// The rules of the campaign or single mission in logistics: the published
// snapshot is the last mission's, which may be another campaign's.
static const mc2::rules::GameRules& bayRules() {
    return LogisticsData::instance ? LogisticsData::instance->getRules() : mc2::rules::current();
}

int variantValue(LogisticsVariant& variant) {
    const Profile* profile = loadedProfile();
    if (!profile) return 0;
    LogisticsComponent* parts[64];
    long count = 64;
    if (variant.getComponents(count, parts) != 0) return 0;

    Loadout loadout;
    loadout.armor = variant.getArmor();
    if (const LogisticsChassis* chassis = variant.getChassis()) loadout.structure = chassis->getStructure();
    loadout.speed = variant.getSpeed();
    loadout.maxHeat = variant.getMaxHeat();
    for (long i = 0; i < count; ++i) {
        LogisticsComponent& c = *parts[i];
        loadout.parts.push_back({kindOf(c), c.getID(), c.getRangeType(), c.getDamage(), c.getMissilesOnHit(),
                                 c.getRecycleTime(), c.getHeat()});
    }
    return loadoutValue(loadout, *profile, bayRules());
}

std::string lanceDifficultyLine() {
    namespace dif = mc2::difficulty;
    if (!LogisticsData::instance) return {};
    const int mission = dif::missionIndex(LogisticsData::instance->getCurrentMission().Data());
    if (mission == dif::kNoMission || !loadedProfile()) return {};
    EList<LogisticsMech*, LogisticsMech*> group;
    LogisticsData::instance->getForceGroup(group);
    float lance = 0.0f;
    for (auto iter = group.Begin(); !iter.IsDone(); iter++) {
        LogisticsMech* mech = *iter;
        if (!mech || !mech->getVariant()) continue;
        const LogisticsPilot* pilot = mech->getPilot();
        lance += dif::mechStrength(variantValue(*mech->getVariant()), pilot ? pilot->getGunnery() : 50.0f,
                                   pilot ? pilot->getPiloting() : 50.0f);
    }
    const dif::Tier* tier = dif::tierFor(dif::ratio(lance, mission, bayRules().ai));
    if (!tier) return {};
    std::string text = std::string("ESTIMATED DIFFICULTY: ") + tier->name;
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

}  // namespace mc2bv
