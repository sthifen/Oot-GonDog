#include "language.hpp"
#pragma once
// Infraestructura de la app: pila de pantallas con transiciones, diálogos, tareas en segundo plano y avisos.
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "img.hpp"
#include "platform.hpp"
#include "render.hpp"
#include "ui.hpp"

using Hints = std::vector<std::pair<std::string, std::string>>;

struct Screen {
    virtual ~Screen() = default;
    virtual void update(const Input& in) = 0;
    virtual void draw(float appear) = 0;      // appear: 0..1 durante la transición
    virtual bool draw_backdrop() { return false; } // dibuja el fondo que se desenfoca (si no, se usa el de abajo)
    virtual bool modal() const { return false; }   // se dibuja encima de la pantalla anterior
    virtual Hints hints() { return {}; }
};

namespace app {
void push(Screen* s);
void pop(int n = 1);
void pop_to_root();
void quit();
bool quitting();
float time();

void dialog(const std::string& title, const std::string& msg, std::vector<std::string> buttons = {tr_ui("Aceptar", "OK")},
            std::function<void(int)> cb = nullptr, int primary = -1);
void run_busy(const std::string& msg, std::function<void(const std::atomic<bool>&)> work, std::function<void()> finish);
bool busy();
void set_cancelable(bool on); // desde el hilo de trabajo: si B todavía puede cancelar
const std::string& self_path(); // este .nro en la SD, "" si no se sabe
void replace_self(std::vector<uint8_t> nro); // al salir, cambia este .nro y lo vuelve a abrir
void set_busy_msg(const std::string& msg); // desde el hilo de trabajo
void toast(const std::string& s);

// Fondo animado por defecto ("aurora").

} // namespace app
