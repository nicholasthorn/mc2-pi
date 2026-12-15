#include "utils/overlay_layout.h"

#include <algorithm>
#include <cmath>

namespace overlay_layout {

Layout make(int drawableWidth, int drawableHeight, const int viewport[4], int gameWidth, int gameHeight)
{
    Layout l;
    if(drawableWidth <= 0 || drawableHeight <= 0 || viewport[2] <= 0 || viewport[3] <= 0
            || gameWidth <= 0 || gameHeight <= 0)
        return l;
    l.height = kHeight;
    l.width = kHeight * (float)gameWidth / (float)gameHeight;
    l.scaleX = (float)viewport[2] / l.width;
    l.scaleY = (float)viewport[3] / l.height;
    l.left = (float)viewport[0];
    l.top = (float)(drawableHeight - viewport[1] - viewport[3]);
    l.windowWidth = (float)drawableWidth / l.scaleX;
    l.windowHeight = (float)drawableHeight / l.scaleY;
    l.valid = true;
    return l;
}

void toUnits(const Layout& layout, float pixelX, float pixelY, float& x, float& y)
{
    x = (pixelX - layout.left) / layout.scaleX;
    y = (pixelY - layout.top) / layout.scaleY;
}

float fontDensity(const Layout& layout)
{
    const float larger = std::max(layout.scaleX, layout.scaleY);
    return std::clamp(std::ceil(larger * 4.0f) / 4.0f, 1.0f, 4.0f);
}

} // namespace overlay_layout
