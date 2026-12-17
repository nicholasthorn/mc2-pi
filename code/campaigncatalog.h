// code/campaigncatalog.h
#pragma once

#include "campaign_list.h"

#include <string_view>
#include <vector>

// The campaigns a game offers (a mod's id, "" for stock; it need not be the
// running one), as New Campaign lists them when that game runs: each file
// once, the game folder's loose ones first, then those its mod layers hold,
// stock's two, and any other in its archives.
std::vector<mc2::campaigns::Campaign> campaignsOfGame(std::string_view game);
