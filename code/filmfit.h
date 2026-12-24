//---------------------------------------------------------------------------
// Where a full-screen film is drawn.
//
// The 2001 code drew a campaign film in a fixed band, the screen's width by
// rows 100 to 500, and stretched the file to it. That is the film's own shape
// only at 800x600 with a 2:1 film. With menus at 1280x1024 (Omnitech) the band
// is 3.2:1 and every film was drawn too wide. A film is now drawn at its own
// shape (square dots), as large as fits the area, in its middle. A 2:1 film at
// 800x600 lands on rows 100 to 500 as before.
//---------------------------------------------------------------------------

#ifndef FILMFIT_H
#define FILMFIT_H

namespace film_fit {

struct Box {
    long left, top, right, bottom;
};

// The largest box of the film's shape inside the area, centred. A film with
// no size (not opened) gets the whole area.
inline Box fit(long filmWidth, long filmHeight, const Box& area)
{
    const long areaWidth = area.right - area.left, areaHeight = area.bottom - area.top;
    if (filmWidth <= 0 || filmHeight <= 0 || areaWidth <= 0 || areaHeight <= 0)
        return area;
    long width = areaWidth, height = areaHeight;
    if (filmWidth * areaHeight >= filmHeight * areaWidth)   // the film is the wider: bars above and below
        height = (areaWidth * filmHeight + filmWidth / 2) / filmWidth;
    else
        width = (areaHeight * filmWidth + filmHeight / 2) / filmHeight;
    Box box;
    box.left = area.left + (areaWidth - width) / 2;
    box.top = area.top + (areaHeight - height) / 2;
    box.right = box.left + width;
    box.bottom = box.top + height;
    return box;
}

} // namespace film_fit

#endif
