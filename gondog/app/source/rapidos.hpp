#pragma once
// Shaders rápidos hechos en la consola: con la copia del juego que ya está en la SD y la receta (data/rapidos.bin).
#include <atomic>
#include <cstdint>
#include <string>

namespace rapidos {
enum State { Unknown, NoGame, LowMemory, Ready, Halfway, Done, Other }; // Done: ya están puestos, hechos aquí o en una PC. Other: hay otros completos, no se tocan
struct Info {
    State state = Unknown;
    uint32_t need = 0, total = 0; // cuántos hay que hacer, y cuántos son
    uint32_t rest = 0;   // los demás del juego: se puede jugar sin ellos, con los de shaders.pack
    bool low = false;    // falta memoria para hacerlos
    uint32_t failed = 0; // no salieron la última vez: el juego usa los suyos
    bool inside = false; // hay unos en el NSP instalado: se copian y ya
    bool own = false; // hay shaders de antes guardados: se puede volver
};
Info check(const std::string& game);
uint64_t packed(const std::string& game); // los que trae un NSP único y aún no están en la SD: cuántos bytes
bool unpack(const std::string& game, std::atomic<uint64_t>& done, const std::atomic<bool>& stop); // los pone en la SD
struct Result {
    int rc = -1; // 0 listos, 1 en pausa, -1 error
    uint32_t made = 0, skipped = 0;
    std::string err;
};
Result run(const std::string& game, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total, const std::atomic<bool>& stop, bool rest = false); // rest: también los demás
void fit(const std::string& game, bool newer); // los aparta si la versión instalada es anterior a la 130
void lists(const std::string& game); // las que usa el juego para leerlos por adelantado: solo las que falten
bool undo(const std::string& game, std::string& err); // vuelve a los shaders de antes
} // namespace rapidos
