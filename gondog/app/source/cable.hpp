#pragma once
// GonDog para PC trabaja sobre una copia de lo pequeño de la Switch; lo grande llega por el cable cuando hace falta.
// Cada sitio que abre un archivo grande lo pide antes. En la consola no hace nada.
#include <cstdint>
#include <cstdio>
#include <string>
#ifdef GD_PC
namespace cable {
bool need(const std::string& path);                          // entero
bool need(const std::string& path, uint64_t off, uint64_t n); // solo ese trozo
}
#else
namespace cable {
enum Modo { Nada, Switch, Tarjeta };
inline Modo modo() { return Nada; }
inline bool need(const std::string&) { return true; }
inline bool need(const std::string&, uint64_t, uint64_t) { return true; }
}
#endif
namespace cable {
inline int mueve(const char* a, const char* b) { return need(a) ? rename(a, b) : -1; }
}
