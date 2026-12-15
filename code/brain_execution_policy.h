#pragma once
// code/brain_execution_policy.h
//
// The AI rule's brain choice (GameRules::ai, code/game_rules.h). From the
// Vulkan remaster's file of the same name: only the Magic Enhanced part, as
// theirs (their profileInstalled is a static in code/ablmc2.cpp). Their TechBrain policy (ai 2 to 5, decide(), the per-mission
// Policy) is not ported; those levels are not offered here.
//
//   0 Original        the stock ABL brains, untouched.
//   1 Magic Enhanced  Magic's ABL library 1.45: every open of the stock
//                     data/missions/corebrain.abx or a stock warrior brain
//                     reads mods/magic-brain-1.45/<same path> instead, but
//                     only with no active mod (a mod campaign keeps its own
//                     library) and only when the profile is installed.
//
// Ours, not the remaster's: a mission runs one library, decided before its
// corebrain loads and recorded in its in-mission saves (Library below; the
// decision and the record are in code/ablmc2.cpp and code/saveload.cpp).
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mc2::brainpolicy {

// Mod campaigns need their complete authored library, including stock-named dependencies.
inline bool magicCampaign(std::string_view activeMod) { return activeMod.empty(); }

// The stock files the Magic profile replaces: its corebrain library and the warrior scripts it carries.
inline bool profileKey(std::string_view key) {
	return key == "data/missions/corebrain.abx" ||
		(key.starts_with("data/missions/warriors/") && (key.ends_with(".abl") || key.ends_with(".abi")));
}

// Input is a normalized relative ABL key. Empty means use the original asset. Pure: the profile file the Smarter rule selects,
// whether or not the install has it.
inline std::string magicAsset(std::string_view key, long ai) {
	if (ai != 1 || key.find("..") != std::string_view::npos || !profileKey(key)) return {};
	return std::string("mods/magic-brain-1.45/").append(key);
}

// The same choice against the install's files (`exists` probes a profile path): empty unless the profile file is there, so an
// install without the profile keeps the stock brain.
template <class Exists>
inline std::string magicAsset(std::string_view key, long ai, Exists&& exists) {
	const auto profile = magicAsset(key, ai);
	return profile.empty() || !exists(std::string_view(profile)) ? std::string{} : profile;
}

// The key magicAsset takes, from a path as the game opens it: lower case,
// '/' between folders (a system.cfg missionPath may use a backslash).
inline std::string key(std::string_view path) {
	constexpr char kBackslash = 0x5c;
	std::string k(path);
	for (char& c : k) {
		if (c == kBackslash) c = '/';
		else if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
	}
	return k;
}

// The brain library a mission runs, and its name in an in-mission save.
enum class Library { Stock, Magic };

inline std::string_view libraryName(Library library) {
	return library == Library::Magic ? "magic-brain-1.45" : "stock";
}

// None for a name this build has no library for.
inline std::optional<Library> libraryNamed(std::string_view name) {
	if (name == libraryName(Library::Stock)) return Library::Stock;
	if (name == libraryName(Library::Magic)) return Library::Magic;
	return std::nullopt;
}

// The rule asks for Magic's library: Magic Enhanced, in a stock campaign.
inline bool wantsMagic(long ai, std::string_view activeMod) { return ai == 1 && magicCampaign(activeMod); }

// The first of the stock warrior brains (keys) the profile lacks, empty when
// it has them all. A warrior missing there would run stock against Magic's
// library, which it cannot call, so Magic runs only with every one.
template <class Exists>
inline std::string firstMissingWarrior(const std::vector<std::string>& stockKeys, Exists&& exists) {
	for (const std::string& k : stockKeys)
		if (k.starts_with("data/missions/warriors/") && profileKey(k) && !exists(std::string_view(magicAsset(k, 1))))
			return k;
	return {};
}

}  // namespace mc2::brainpolicy
