#pragma once
// Portada: el ícono de Zelda en el menú HOME. Se cambia solo el archivo del ícono; el juego y las partidas no se tocan.
#include <string>
#include <vector>

#include "core.hpp"

namespace cover {
struct Item {
    std::string id;   // "bosque.jpg", "mia:foto.png"; "" es sin portada
    std::string name; // lo que se lee debajo
    core::Bytes img;
};
std::vector<Item> list();     // las de GonDog y las de sdmc:/switch/gondog/portadas
std::string current();        // id de la puesta; "" si no hay
bool apply(const Item& it, std::string& err);
bool forget(const std::string& id); // borra una de las propias
void keep();                  // al cambiar de versión se pierde: la vuelve a poner
// De cualquier PNG o JPEG a lo que acepta el HOME: 256x256, sin partes progresivas, hasta 128 KB.
bool to_icon(const core::Bytes& img, core::Bytes& jpg);
bool shrink(const core::Bytes& img, int wide, core::Bytes& jpg); // a ese ancho como mucho, con su forma
// Arma el archivo del ícono a partir del original. Aparte para poder probarlo en la PC.
bool build(const core::Bytes& base, const core::Bytes& nacp, const core::Bytes& jpg, core::Bytes& out, std::string& err);
constexpr const char* kFolder = "switch/gondog/portadas";
} // namespace cover

namespace title {
// El archivo de ícono con que vino la versión instalada, y su control.nacp.
bool control_get(core::Bytes& original, core::Bytes& nacp, bool& changed, std::string& err);
bool control_put(const core::Bytes& nca, std::string& err);
bool header_crypt(uint8_t* header, bool encrypt); // los primeros 0xC00 bytes
} // namespace title
