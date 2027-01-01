#ifdef _WIN32
#include <SDL2/SDL.h>

#include "gl_win.hpp"
#define X(n, t) PFNGL##t##PROC gd_gl##n;
GD_GL(X)
#undef X
bool gd_gl_carga() {
    bool ok = true;
#define X(n, t) ok = (gd_gl##n = (PFNGL##t##PROC)SDL_GL_GetProcAddress("gl" #n)) && ok;
    GD_GL(X)
#undef X
    return ok;
}
#endif
