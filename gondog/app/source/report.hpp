#pragma once
// Reporte de un problema: un .zip con los registros y el contexto, y una página en la red local para bajarlo
// con el celular. La app no manda nada a ningún servidor: lo envía la persona, si quiere.
#include <string>

#include "core.hpp"

namespace report {
const char* issue_name(int index); // qué pasó
constexpr int kWhats = 6;
struct Answers {
    int what = -1;
    bool before = false; // pasó en la partida anterior, no en la última
    std::string where;
};
struct Report {
    std::string name;    // archivo .zip
    std::string saved;   // dónde quedó en la SD, "" si no se pudo guardar
    std::string title, summary;
    core::Bytes zip;
};
bool make(const Answers& a, const core::Status& st, diet::State textures, Report& out, std::string& err);

// Página del reporte. url trae una clave al azar: solo la abre quien ve el código de la pantalla.
bool serve(const Report& r, std::string& url, std::string& err);
void stop();
int downloads();
} // namespace report
