#pragma once
// La Switch vista desde la PC: lo mismo por DBI en Linux, por DBI en Windows, o una carpeta (para probar).
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace remoto {
struct Ent {
    std::string name;
    uint64_t size = 0;
    bool dir = false;
};
using Va = std::function<bool(uint64_t)>; // cuánto lleva; false para parar
struct Consola {
    std::string id; // para no mezclar dos consolas
    virtual ~Consola() {}
    // Las rutas son desde la raíz de la tarjeta: "switch/ounce2nx/games".
    virtual bool viva() = 0;
    virtual bool lista(const std::string& dir, std::vector<Ent>& v) = 0;
    virtual bool lee(const std::string& p, uint64_t off, void* b, size_t n) = 0;
    virtual bool trae(const std::string& p, const std::string& local, uint64_t size, const Va& va) = 0;
    virtual bool pone(const std::string& local, const std::string& p, uint64_t size, const Va& va) = 0; // cambia el que haya
    virtual bool borra(const std::string& p) = 0;
    virtual bool carpeta(const std::string& p) = 0; // su madre ya existe
    virtual uint64_t libre() = 0;                   // UINT64_MAX si no se sabe
    // El juego instalado, como lo muestra DBI: un NSP que se puede leer. "" si no está.
    virtual bool instalado(std::string& p, uint64_t& size) = 0; // p sirve para lee_inst
    virtual bool lee_inst(const std::string& p, uint64_t off, void* b, size_t n, uint64_t size) = 0;
    virtual bool instala(const std::string& nsp, const Va& va) = 0;
};
std::unique_ptr<Consola> busca(); // nullptr si no hay ninguna en DBI ahora mismo
std::unique_ptr<Consola> en_carpeta(const std::string& raiz, double mb_s = 0);
} // namespace remoto
