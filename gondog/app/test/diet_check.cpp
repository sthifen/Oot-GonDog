// diet_check: qué ve la app en las texturas de sdmc:/switch/ounce2nx/games/oot-test. Solo lee la imagen.
#include <chrono>
#include <cstdio>
#include <thread>
#include "core.hpp"
namespace plat { void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); } }
int main() {
    const char* n[] = {"desconocido", "sin imagen", "no hace falta", "SIN COMPRIMIR", "a medias", "LISTAS", "hay mejora"};
    for (int i = 0; i < 2; i++) {
        auto t = std::chrono::steady_clock::now();
        int s = diet::check("sdmc:/switch/ounce2nx/games/oot-test");
        printf("%s, por contenido %d, %.2f s\n", n[s], diet::found(), std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count());
    }
}
