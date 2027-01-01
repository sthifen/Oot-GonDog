#pragma once
// Modelos FRES v10 de OoT: el cuerpo de un personaje sobre el esqueleto del jugador. Portado de trasplante.py.
#include <cstdint>
#include <string>
#include <vector>

namespace fres {
using Bytes = std::vector<uint8_t>;
// Lanzan std::runtime_error si el archivo no es como se espera (otra versión del juego).
Bytes transplant(const Bytes& player, const Bytes& other); // descomprimidos los dos
Bytes hide(const Bytes& model);                            // mismo modelo, sin nada visible
// Los modelos hechos fuera suelen decir 8 huesos por vértice y traer 4: los otros cuatro pesos quedan en cero.
// like: el del juego con ese nombre. Devuelve el mismo si no hace falta o no es ese caso.
Bytes weights(const Bytes& model, const Bytes& like);
// Triángulos de lejos que piden puntos que no hay (el programa que los hizo les sumó dos veces su comienzo): los
// arregla, o los quita si no se sabe cuáles eran. La tarjeta gráfica leería fuera del modelo. true si había.
bool inside(Bytes& model);
// Con las túnicas Goron y Zora el juego apaga los materiales de la ropa del adulto. Si el cuerpo entero es de esos
// materiales (modelos de una sola pieza), desaparecería: los cambia por otros que no apaga. true si hizo falta.
bool keep_dressed(Bytes& model);
std::vector<std::string> strings(const Bytes& model);      // su tabla de textos: entre ellos, las texturas que usa
} // namespace fres
