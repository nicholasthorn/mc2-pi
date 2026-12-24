# Full-screen films keep their shape (2026-12-24)

Branch `fix/film-fit-screen`.

A campaign film (`PreVideo`, `FinalVideo`) was drawn in a fixed band, the screen's width by
rows 100 to 500, and stretched to it. That is a film's own shape only at 800x600 with a 2:1
film. With the front end at 1280x1024 (Omnitech's menus) the band is 3.2:1, so a 1.76:1 film
was drawn almost twice too wide. The credits (screen width by 600 rows) and the intro film
(the whole screen) made the same assumption.

Now each is drawn at the file's own shape (square dots), as large as fits the screen, in its
middle (`code/filmfit.h`, `MC2Movie::fitRect`). A 2:1 film at 800x600 lands on rows 100 to 500
as before, and a 4:3 film fills 800x600 as before. Films in a pane (mission selection, the
radio video) are untouched.

Verified:

- Unit tests (`test_film_fit.cpp`), `scripts/check.sh`, x64 GCC, desktop GL.
- Headless (Xvfb, llvmpipe, desktop GL), Omnitech data at 1280x1024, a 704x400 campaign film:
  a picture of the screen shows it 1280x727 on rows 148 to 875, faces natural. Before, the
  same film filled 1280x400.

Not verified: the stock films (`cinema1` to `5`, `credits`, `msft`), which are not on this
machine: their sizes were not read, so "unchanged at 800x600" rests on their being 2:1 and
4:3. A film whose dots are not square is drawn as if they were. GLES, Windows and Clang builds
(CI). Nobody has watched a film play, on a screen or in the headset.
