#pragma once
// code/brain_execution_policy.h
//
// The AI rule's brain choice (GameRules::ai, code/game_rules.h). From the
// Vulkan remaster's file of the same name: only the Magic Enhanced part, as
// theirs. Their TechBrain policy (ai 2 to 5, decide(), the per-mission
// Policy) is not ported; those levels are not offered here.
//
//   0 Original        the stock ABL brains, untouched.
//   1 Magic Enhanced  Magic's ABL library 1.45: every open of the stock
//                     data/missions/corebrain.abx or a stock warrior brain
//                     reads mods/magic-brain-1.45/<same path> instead, but
//                     only with no active mod (a mod campaign keeps its own
//                     library) and only when the profile is installed.
#include <string>
#include <string_view>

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

// True when the Magic profile is installed under `root` ("mods"): its manifest and its corebrain.
bool profileInstalled(std::string_view root = "mods");

}  // namespace mc2::brainpolicy
