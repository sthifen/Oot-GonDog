// El motor dentro de su proceso, en Linux: el mismo de la consola, con una sola copia de cada compilador.
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include "arena.h"
#define V(s) extern "C" int s(int, int, const char*, unsigned char**); extern "C" unsigned char __start_estado_##s[], __stop_estado_##s[];
V(uam_a0) V(uam_b0)
static struct { int (*f)(int, int, const char*, unsigned char**); unsigned char *a, *z, *copia; } L[2] = {{uam_a0, __start_estado_uam_a0, __stop_estado_uam_a0, nullptr}, {uam_b0, __start_estado_uam_b0, __stop_estado_uam_b0, nullptr}};
static Arena A;
bool hijo_inicia(size_t memoria) {
    free(A.base);
    A = Arena();
    A.base = (unsigned char*)malloc(memoria);
    A.cap = memoria;
    if (!A.base) return false;
    for (auto& v : L) if (!v.copia) { size_t t = v.z - v.a; if (!(v.copia = (unsigned char*)malloc(t))) return false; memcpy(v.copia, v.a, t); } // el estado de recién arrancado
    return true;
}
bool hijo_falto() { return A.falta; }
size_t hijo_pico() { return A.pico; }
int hijo_compila(char lib, int etapa, int opt, const char* const* env, const char* glsl, unsigned char** sale) {
    auto& l = L[lib == 'b'];
    um_vacia(&A);
    memcpy(l.a, l.copia, l.z - l.a); // como un proceso nuevo
    A.falta = 0;
    A.env = env;
    um_actual = &A;
    volatile int r = 0;
    if (!setjmp(A.salida)) r = l.f(etapa, opt, glsl, sale);
    um_actual = nullptr;
    if (A.usado > A.pico) A.pico = A.usado;
    return r;
}
