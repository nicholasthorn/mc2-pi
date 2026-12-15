// The vendored backend, built here rather than on its own so that it calls GL
// through utils/graphics.h (GLEW, or GLES 3.1) and not through a second loader.
// Its functions are in imgui/backends/imgui_impl_opengl3.h (gos_overlay.cpp).
#include "utils/graphics.h"

#ifdef MC2_GLES
#define IMGUI_IMPL_OPENGL_ES3
#else
#define IMGUI_IMPL_OPENGL_LOADER_CUSTOM
#endif
#include "imgui/backends/imgui_impl_opengl3.cpp"
