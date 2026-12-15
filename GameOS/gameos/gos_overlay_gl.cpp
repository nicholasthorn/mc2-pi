// The vendored backend, built here rather than on its own so that it calls GL
// through utils/graphics.h (GLEW, or GLES 3.1) and not through a second loader.
#include "utils/graphics.h"

#ifdef MC2_GLES
#define IMGUI_IMPL_OPENGL_ES3
#else
#define IMGUI_IMPL_OPENGL_LOADER_CUSTOM
#endif
#include "imgui/backends/imgui_impl_opengl3.cpp"

#include "gos_overlay_gl.h"

namespace gos_overlay_gl {

// the oldest GLSL both context kinds take: GL 3.2 core and up, and ES 3.0
#ifdef MC2_GLES
static const char* const kGlsl = "#version 300 es";
#else
static const char* const kGlsl = "#version 150";
#endif

bool init() { return ImGui_ImplOpenGL3_Init(kGlsl); }
void shutdown() { ImGui_ImplOpenGL3_Shutdown(); }
void newFrame() { ImGui_ImplOpenGL3_NewFrame(); }
void fontChanged() { ImGui_ImplOpenGL3_DestroyFontsTexture(); }
void render(ImDrawData* data) { ImGui_ImplOpenGL3_RenderDrawData(data); }

} // namespace gos_overlay_gl
