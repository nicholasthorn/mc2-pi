// code/game_rules_fit.h
//
// The campaign save's [GameRules] block through our FitIniFile. The
// remaster's readFit / writeFit (code/game_rules.h, kept as theirs) pass
// std::string_view keys, which their FitIniFile takes; ours takes const
// char*, so this adapter copies each key into a string first.
#pragma once

#include "game_rules.h"
#include "inifile.h"

#include <string>
#include <string_view>

namespace mc2::rules {

struct FitAdapter {
    FitIniFile& f;
    long writeBlock(std::string_view b) { return f.writeBlock(std::string(b).c_str()); }
    long writeIdBoolean(std::string_view k, bool v) { return f.writeIdBoolean(std::string(k).c_str(), v); }
    long writeIdLong(std::string_view k, long v) { return f.writeIdLong(std::string(k).c_str(), v); }
    long writeIdString(std::string_view k, std::string_view v) { return f.writeIdString(std::string(k).c_str(), std::string(v).c_str()); }
    long seekBlock(std::string_view b) { return f.seekBlock(std::string(b).c_str()); }
    long readIdBoolean(std::string_view k, bool& v) { return f.readIdBoolean(std::string(k).c_str(), v); }
    long readIdLong(std::string_view k, long& v) { return f.readIdLong(std::string(k).c_str(), v); }
    long readIdString(std::string_view k, char* out, unsigned long n) { return f.readIdString(std::string(k).c_str(), out, n); }
};

// The block, written only when a rule is not stock.
inline void saveRules(FitIniFile& file, const GameRules& g) {
    FitAdapter a{file};
    writeFit(a, g);
}

// The block's rules; stock when the save has none (an older save).
inline GameRules loadRules(FitIniFile& file) {
    FitAdapter a{file};
    return readFit(a);
}

}  // namespace mc2::rules
