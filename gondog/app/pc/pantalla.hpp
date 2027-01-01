#pragma once
#include <atomic>
#include <functional>
#include <string>

#include "app.hpp"
#include "core.hpp"
Screen* make_connect_screen(); // lo primero que se ve: conectar la Switch o elegir su tarjeta
namespace gdpc {
extern std::atomic<int> ocupado; // hay un trabajo largo en marcha
bool falta();                    // queda algo por pasar a la Switch
bool por_instalar();             // tarjeta en la PC: el NSP quedó ahí y falta instalarlo desde la consola
std::string como_instalar();
void al_pasar(std::function<void()> f); // lo que se dice cuando ya quedó en la Switch
void insiste();                  // pasarlo ahora, aunque se haya dejado para luego
bool pasa_ya();                  // lo mismo, pero ya: true cuando no queda nada (o la persona lo dejó para luego)
void tick();                     // pasa a la Switch lo que haya cambiado, cuando no se está haciendo nada
bool espanol();                  // el idioma del sistema
void estado();                   // «Switch conectada», abajo en la barra
bool teclado(const std::string& titulo, const std::string& guia, const std::string& antes, std::string& sale, int mas);
// Los archivos del juego, desde la carpeta que eligió la persona. "" si todo salió bien.
std::string mete_juego(const std::string& juego, const std::string& dir, const std::atomic<bool>& para);
std::string junta_arboles(const std::string& dir, std::string& zip);
std::string busca_arboles(const std::atomic<bool>& para); // un romfs original en las carpetas de la persona, o ""
bool misma_imagen(const std::string& juego, const std::string& dir, std::string& partes, std::string& err);
} // namespace gdpc
