# GameOS/gameos/utils: the helpers here that are libraries of their own. The
# other files of this folder are built by GameOS/gameos/CMakeLists.txt.

include("${CMAKE_SOURCE_DIR}/cmake/mc2_isolated_library.cmake")

# the mod folders: their manifests, their order, which file a read gets, the picker
mc2_isolated_library(mc2_mod_layers
    mod_layers.cpp
    mod_layers.h
    mod_picker.cpp
    mod_picker.h)

# what the player sees and points at in VR, AR and on a touch screen, as numbers:
# the eyes' views, where the table and the HUD stand, how a picture fits a screen,
# what a stick, ray, finger or drawn key asks for
mc2_isolated_library(mc2_view_input
    ar_view.cpp
    ar_view.h
    input_latch.h
    pointer_latch.h
    screen_fit.cpp
    screen_fit.h
    screen_keyboard.cpp
    screen_keyboard.h
    stereo.cpp
    stereo.h
    table_anchor.cpp
    table_anchor.h
    touch_bar.cpp
    touch_bar.h
    touch_gestures.cpp
    touch_gestures.h
    vr_controls.cpp
    vr_controls.h
    vr_eye.cpp
    vr_eye.h
    vr_hud.h
    vr_math.h
    vr_pointer.cpp
    vr_pointer.h
    world_pick.cpp
    world_pick.h)
