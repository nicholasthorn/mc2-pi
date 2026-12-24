// Where a full-screen film is drawn (code/filmfit.h)
#include "doctest.h"
#include "filmfit.h"

namespace {
void checkBox(const film_fit::Box& b, long left, long top, long right, long bottom)
{
	CHECK(b.left == left);
	CHECK(b.top == top);
	CHECK(b.right == right);
	CHECK(b.bottom == bottom);
}
} // namespace

TEST_CASE("film fit: a 2:1 film at 800x600 keeps the 2001 band, rows 100 to 500")
{
	checkBox(film_fit::fit(640, 320, { 0, 0, 800, 600 }), 0, 100, 800, 500);
}

TEST_CASE("film fit: a 4:3 film fills an 800x600 screen")
{
	checkBox(film_fit::fit(320, 240, { 0, 0, 800, 600 }), 0, 0, 800, 600);
}

TEST_CASE("film fit: a wide film at 1280x1024 keeps its shape, bars above and below")
{
	// 704x400 was drawn 1280x400 (3.2:1) by the band
	checkBox(film_fit::fit(704, 400, { 0, 0, 1280, 1024 }), 0, 148, 1280, 875);
}

TEST_CASE("film fit: a film taller than the area gets bars at its sides")
{
	checkBox(film_fit::fit(320, 240, { 0, 0, 1280, 720 }), 160, 0, 1120, 720);
	checkBox(film_fit::fit(100, 100, { 10, 20, 210, 120 }), 60, 20, 160, 120);
}

TEST_CASE("film fit: no film size or no area leaves the area as given")
{
	checkBox(film_fit::fit(0, 0, { 0, 100, 800, 500 }), 0, 100, 800, 500);
	checkBox(film_fit::fit(640, 320, { 0, 0, 0, 0 }), 0, 0, 0, 0);
}
