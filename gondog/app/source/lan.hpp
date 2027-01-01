#pragma once
// Las texturas enteras desde el navegador de una PC de la misma red: la persona suelta en una página solo los archivos
// que cambian al comprimir (3 y 4), y la app le va pidiendo los trozos que necesita. El resto lo lee de la SD.
#include <memory>
#include <string>

#include "core.hpp"
#include "files.hpp"

namespace lan {
struct Source : diet::Opened {
    std::string names;                               // los que hay que soltar: "3 y 4"
    virtual bool ready() = 0;                        // ya soltó los que hacen falta
    virtual void finish(const std::string& msg) = 0; // lo que dirá la página al terminar
};
std::shared_ptr<Source> open(const std::string& game, const std::atomic<bool>& stop, std::string& url, std::string& err); // nullptr y err si no se pudo

// Los archivos del juego que faltan, desde el navegador de una PC: cada uno queda en su carpeta de la SD.
struct Inbox {
    std::atomic<uint64_t> got{0}; // lo recibido en esta visita
    virtual ~Inbox() {}
    virtual std::string now() = 0; // el que está llegando
    virtual std::vector<files::Piece> pieces() = 0;
};
// Un archivo suelto desde el navegador de un celular o una PC: una portada o un mod.
enum Kind { Photo, Mod, Trees }; // Trees: los árboles originales, sueltos o dentro de la carpeta del juego
struct Mail {
    std::atomic<bool> ready{false};
    std::atomic<uint64_t> got{0}, size{0};
    virtual ~Mail() {}
    virtual std::string file() = 0; // portada: su nombre en la carpeta; mod: la ruta del archivo
    virtual std::string name() = 0;
};
std::shared_ptr<Mail> mail(Kind kind, std::string& url, std::string& err);
std::shared_ptr<Inbox> receive(const std::string& game, std::string& url, std::string& err);
} // namespace lan
