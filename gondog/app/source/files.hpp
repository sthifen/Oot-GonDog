#pragma once
// Los archivos que pone cada quien: cuáles están, cuáles faltan y en qué carpeta va cada uno.
#include <string>
#include <vector>

#include "core.hpp"

namespace files {
enum State { Missing, Bad, Ok };
struct Piece {
    std::string path; // dentro de la carpeta del juego
    State state = Missing;
    std::string why;  // si está mal
    bool extra = false; // se puede seguir sin él
    std::string name() const { return path.substr(path.rfind('/') + 1); }
};
std::string home(const std::string& game); // la carpeta del juego, o la de siempre si aún no existe
std::vector<Piece> check(const std::string& game);
size_t left(const std::vector<Piece>& v); // cuántos no están bien
// ¿Este comienzo de archivo es el que va ahí? "" si sirve.
std::string refuse(const std::string& path, const uint8_t* b, size_t n);
} // namespace files
