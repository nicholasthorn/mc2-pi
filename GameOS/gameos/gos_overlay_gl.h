#ifndef GOS_OVERLAY_GL_H
#define GOS_OVERLAY_GL_H

// ImGui's OpenGL backend, for gos_overlay.cpp: compiled in gos_overlay_gl.cpp
// with the engine's own GL functions.
struct ImDrawData;

namespace gos_overlay_gl {

bool init();
void shutdown();
void newFrame();
void fontChanged();         // rebuilds the font's texture at the next newFrame
void render(ImDrawData* data);

} // namespace gos_overlay_gl

#endif // GOS_OVERLAY_GL_H
