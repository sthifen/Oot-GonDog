// El juego instalado, visto desde la PC: se lee por DBI y se instala por DBI. Con la tarjeta puesta en la PC no se ve lo
// instalado: se recuerda lo que puso GonDog y el NSP queda en la tarjeta para instalarlo desde la consola.
#include <SDL.h>
#include <unistd.h>

#include <atomic>
#include <cstring>

#include "core.hpp"
#include "cover.hpp"
#include "json.hpp"
#include "language.hpp"
#include "pc.hpp"
#include "sha256.hpp"

namespace title {
namespace {
std::string puesto; // recién instalado, con la tarjeta en la PC
std::atomic<bool> falta_ponerlo{false};
std::atomic<int> trabajando{0};
}
void sha256(const void* p, size_t n, uint8_t out[32]) { sha::de(p, n, out); }
std::string installed_cnmt() {
    if (cable::modo() == cable::Switch) if (auto i = cable::instalado(); i.sabe) return i.cnmt;
    if (!puesto.empty()) return puesto;
    core::Bytes b;
    if (!core::read_file(std::string(core::kData) + "/estado.json", b)) return "";
    auto j = nlohmann::json::parse(b.begin(), b.end(), nullptr, false);
    return j.is_object() ? j.value("cnmt", "") : "";
}
bool has_data(int which) { // un solo NSP con todo adentro
    if (cable::modo() != cable::Switch) return false;
    return cable::instalado().size > (which > 1 ? 20ull << 30 : 1ull << 30);
}
std::string data_root() { return ""; } // por DBI no se ve lo de adentro
std::string extra_root() { return ""; }
Running running() { return No; }
bool read(std::vector<core::File>& out, std::string& err) {
    std::vector<uint8_t> n;
    if (cable::modo() == cable::Switch) {
        if (cable::lee_instalado(n) && core::parse_nsp(n, out, err)) return true;
    } else if (core::read_file(cable::por_instalar(), n) && core::parse_nsp(n, out, err)) {
        for (auto& f : out) if (!f.name.compare(0, 32, installed_cnmt())) return true;
    }
    out.clear(); // el respaldo se guarda sin el juego: esa versión se vuelve a poner desde la lista
    err.clear();
    return true;
}
bool install(const std::vector<core::File>& files, std::string& err) {
    std::string nombres, cnmt;
    for (auto& f : files) { nombres += f.name + '\0'; if (f.name.find(".cnmt.nca") != std::string::npos) cnmt = f.name.substr(0, 32); }
    while (nombres.size() % 32) nombres += '\0';
    core::Bytes b = {'P', 'F', 'S', '0'};
    auto p32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) b.push_back(v >> i * 8); };
    auto p64 = [&](uint64_t v) { for (int i = 0; i < 8; i++) b.push_back(v >> i * 8); };
    p32(files.size()); p32(nombres.size()); p32(0);
    uint64_t at = 0;
    uint32_t n = 0;
    for (auto& f : files) { p64(at); p64(f.data.size()); p32(n); p32(0); at += f.data.size(); n += f.name.size() + 1; }
    b.insert(b.end(), nombres.begin(), nombres.end());
    for (auto& f : files) b.insert(b.end(), f.data.begin(), f.data.end());
    if (!cable::encola(b, cnmt, err)) return false;
    puesto = cnmt;
    falta_ponerlo = cable::modo() == cable::Tarjeta;
    return true;
}
bool header_crypt(uint8_t*, bool) { return false; }
bool control_get(core::Bytes&, core::Bytes&, bool&, std::string& err) { err = tr_ui("La portada se cambia con GonDog en la consola.", "Change the cover with GonDog on the console."); return false; }
bool control_put(const core::Bytes&, std::string&) { return false; }
void begin_work() { if (!trabajando++) SDL_DisableScreenSaver(); }
void end_work() { if (!--trabajando) SDL_EnableScreenSaver(); }
bool working() { return trabajando > 0; }
} // namespace title
namespace gdpc {
bool por_instalar() { return title::falta_ponerlo; }
std::string como_instalar() {
    return tr_ui("Vuelve a poner la tarjeta. En la consola abre DBI, entra a «Browse SD card» e instala GonDog-Zelda.nsp encima del que tienes. Antes de eso no abras Zelda. Luego puedes borrar ese archivo.", "Put the card back. On the console, open DBI, choose “Browse SD card” and install GonDog-Zelda.nsp over the one you have. Don’t open Zelda before that. You can delete the file afterwards.");
}
} // namespace gdpc
