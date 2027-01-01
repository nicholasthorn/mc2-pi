// code/layoutsuffix.h
//
// Which of the 2001 layouts a screen drawn at the mission's resolution uses
// (the loading screen, the key reference): one is made per screen width, and
// its file name ends in that width.

#pragma once

#include <iterator>

namespace mc2
{

// The narrowest layout at least as wide as the screen; past the widest one
// (2560, 3440, 3840...), that one, not the 640 one. The HUD rounds the other
// way, as its art must fit the screen (hudLayoutWidth, mclib/hud_layout.h).
constexpr const char* layoutSuffix(int screenWidth)
{
	struct Layout
	{
		int width;
		const char* suffix;
	};
	constexpr Layout layouts[] = {
		{640, "_640"}, {1024, "_1024"}, {1280, "_1280"}, {1600, "_1600"}, {1920, "_1920"}};
	for (const Layout& layout : layouts)
	{
		if (screenWidth <= layout.width)
			return layout.suffix;
	}
	return std::end(layouts)[-1].suffix;
}

} // namespace mc2
