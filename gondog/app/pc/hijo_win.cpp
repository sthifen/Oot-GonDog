// El motor dentro de su proceso, en Windows: un proceso por shader, así que siempre está recién arrancado.
#ifdef _WIN32
#define __USE_MINGW_SETJMP_NON_SEH // el salto del motor no pasa por las excepciones de Windows
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "arena.h"
extern "C" {
int uam_a0(int, int, const char*, unsigned char**);
int uam_b0(int, int, const char*, unsigned char**);
double __mingw_strtod(const char*, char**);
// Estas dos cambian según la versión de Windows; así dan siempre lo mismo.
#define IMP(f) extern char f[]; void* __imp_##f = (void*)f; // las que se piden como si vinieran de una DLL
IMP(um_malloc) IMP(um_free) IMP(um_calloc) IMP(um_realloc) IMP(um_strdup) IMP(um_getenv) IMP(um_abort) IMP(um_exit)
double mu_atof(const char* s) { return __mingw_strtod(s, nullptr); }
void mu_qsort(void* base, size_t n, size_t t, int (*cmp)(const void*, const void*)) { // por mezcla: los iguales no cambian de orden
    if (n < 2 || !t) return;
    const size_t m = n / 2;
    char *a = (char*)base, *b = a + m * t;
    mu_qsort(a, m, t, cmp);
    mu_qsort(b, n - m, t, cmp);
    char *w = (char*)malloc(n * t), *o = w;
    if (!w) abort();
    size_t i = 0, k = 0;
    while (i < m || k < n - m) {
        const bool pa = k >= n - m || (i < m && cmp(a + i * t, b + k * t) <= 0);
        memcpy(o, pa ? a + i++ * t : b + k++ * t, t);
        o += t;
    }
    memcpy(base, w, n * t);
    free(w);
}
}
static Arena A;
bool hijo_inicia(size_t memoria) {
    if (A.base) VirtualFree(A.base, 0, MEM_RELEASE);
    A = Arena();
    A.base = (unsigned char*)VirtualAlloc(nullptr, memoria, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    A.cap = memoria;
    return A.base != nullptr;
}
bool hijo_falto() { return A.falta; }
size_t hijo_pico() { return A.pico; }
int hijo_compila(char lib, int etapa, int opt, const char* const* env, const char* glsl, unsigned char** sale) {
    um_vacia(&A);
    A.falta = 0;
    A.env = env;
    um_actual = &A;
    volatile int r = 0;
    if (!setjmp(A.salida)) r = (lib == 'b' ? uam_b0 : uam_a0)(etapa, opt, glsl, sale);
    um_actual = nullptr;
    if (A.usado > A.pico) A.pico = A.usado;
    return r;
}
#endif
