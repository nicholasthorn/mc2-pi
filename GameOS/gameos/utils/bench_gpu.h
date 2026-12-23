#pragma once

#include "graphics.h"
#include "bench_queries.h"
#include <SDL3/SDL.h>
#include <array>

namespace bench {

class TimerDriver {
    std::array<GLuint, Queries<TimerDriver>::capacity> names{};
#ifdef MC2_GLES
    static constexpr GLenum target = GL_TIME_ELAPSED_EXT;
    PFNGLGETQUERYOBJECTUI64VEXTPROC read64 = nullptr;
#else
    static constexpr GLenum target = GL_TIME_ELAPSED;
#endif
public:
    double now() const { return static_cast<double>(SDL_GetTicksNS()) / 1e6; }

    bool initialize() {
        GLint bits = 0;
#ifdef MC2_GLES
        if (!SDL_GL_ExtensionSupported("GL_EXT_disjoint_timer_query")) return false;
        read64 = reinterpret_cast<PFNGLGETQUERYOBJECTUI64VEXTPROC>(
            SDL_GL_GetProcAddress("glGetQueryObjectui64vEXT"));
        if (!read64) return false;
        glGetQueryiv(target, GL_QUERY_COUNTER_BITS_EXT, &bits);
#else
        if (!GLEW_VERSION_3_3 && !GLEW_ARB_timer_query) return false;
        glGetQueryiv(target, GL_QUERY_COUNTER_BITS, &bits);
#endif
        if (!bits) return false;
        glGenQueries(static_cast<GLsizei>(names.size()), names.data());
        return names[0] != 0;
    }

    void release() { glDeleteQueries(static_cast<GLsizei>(names.size()), names.data()); }
    void begin(unsigned slot) { glBeginQuery(target, names[slot]); }
    void end() { glEndQuery(target); }

    bool disjoint() const {
#ifdef MC2_GLES
        GLint flag = 0;
        glGetIntegerv(GL_GPU_DISJOINT_EXT, &flag);
        return flag != 0;
#else
        return false;
#endif
    }

    bool available(unsigned slot) const {
        GLuint ready = 0;
        glGetQueryObjectuiv(names[slot], GL_QUERY_RESULT_AVAILABLE, &ready);
        return ready != 0;
    }

    double milliseconds(unsigned slot) const {
        GLuint64 ns = 0;
#ifdef MC2_GLES
        read64(names[slot], GL_QUERY_RESULT, &ns);
#else
        glGetQueryObjectui64v(names[slot], GL_QUERY_RESULT, &ns);
#endif
        return static_cast<double>(ns) / 1e6;
    }
};

} // namespace bench
