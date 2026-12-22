# GameOS/gameos/utils: the helpers here that are libraries of their own. The
# other files of this folder are built by GameOS/gameos/CMakeLists.txt.

include("${CMAKE_SOURCE_DIR}/cmake/mc2_isolated_library.cmake")

# the mod folders: their manifests, their order, which file a read gets, the picker
mc2_isolated_library(mc2_mod_layers
    mod_layers.cpp
    mod_layers.h
    mod_picker.cpp
    mod_picker.h)
