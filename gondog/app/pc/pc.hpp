#pragma once
// Lo propio de GonDog para PC.
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "remoto.hpp"

namespace gdpc {
uint64_t free_ram();
void abre_web(const std::string& url);
void abre_carpeta(const std::string& dir);
std::string elige_archivo(const std::string& titulo); // "" si se arrepintió
std::string elige_carpeta(const std::string& titulo);
std::string casa();                                   // donde GonDog guarda lo suyo en esta PC
std::vector<uint8_t> recurso(const std::string& n);   // los de romfs/, que van dentro del programa
bool hay_recurso(const std::string& n);
std::vector<std::string> tarjetas();                  // unidades que parecen la SD de una Switch
bool soltado(std::string& p);                         // lo que arrastró a la ventana
void pon_soltado(const std::string& p);
} // namespace gdpc

namespace cable {
using Di = std::function<void(const std::string&)>;
enum Modo { Nada, Switch, Tarjeta };
Modo modo();
std::string nombre();                                  // qué se está usando, para mostrarlo
bool abre(std::unique_ptr<remoto::Consola> c, const Di& di, const std::atomic<bool>& para, std::string& err);
bool usa_tarjeta(const std::string& raiz, std::string& err);
bool conectada();                                      // se revisa aparte: no espera
bool quedo_algo(std::string& id);                      // una sesión anterior se cortó sin terminar de pasar
uint64_t por_pasar(int* cuantos = nullptr);            // bytes
bool pasa(const Di& di, const std::atomic<bool>& para, std::string& err);
void paciencia(bool si);                               // si se suelta el cable, esperar a que vuelva en vez de fallar
bool esperando();                                      // se soltó y se está esperando
bool originales(const std::string& dir, std::string& err); // leer el juego de esta carpeta y no por el cable
std::string originales();
bool cabe_aqui(uint64_t& hacen, uint64_t& hay);        // en el disco de la PC, lo que falta traer
void cierra();                                         // al salir: se borra lo que ya no hace falta
uint64_t libre();                                      // en la tarjeta de la consola
uint64_t leido();                                      // por el cable, en total
// El juego instalado, leído de la consola
struct Inst { bool sabe = false; std::string cnmt; uint64_t size = 0; };
Inst instalado();
bool lee_instalado(std::vector<uint8_t>& nsp);
bool encola(const std::vector<uint8_t>& nsp, const std::string& cnmt, std::string& err); // para instalar al pasar
std::string por_instalar();                            // en la tarjeta: el NSP que la persona instala con DBI
} // namespace cable
