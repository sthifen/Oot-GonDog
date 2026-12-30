#include "language.hpp"
#ifndef __SWITCH__
// Título de mentira para probar en la PC: sus archivos viven en la carpeta "titulo/".
#include <dirent.h>
#include <openssl/sha.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdlib>

#include "core.hpp"

namespace title {
static const std::string D = "titulo";
void sha256(const void* p, size_t n, uint8_t out[32]) { SHA256((const unsigned char*)p, n, out); }
static std::vector<std::string> list() {
    std::vector<std::string> v;
    if (DIR* d = opendir(D.c_str())) {
        while (dirent* e = readdir(d))
            if (e->d_name[0] != '.') v.push_back(e->d_name);
        closedir(d);
    }
    return v;
}
std::string installed_cnmt() {
    for (auto& n : list())
        if (n.find(".cnmt.nca") != std::string::npos) return n.substr(0, 32);
    return "";
}
bool has_data(int which) { const char* e = getenv("GONDOG_UNICO"); return e && atoi(e) >= which; }
Running running() { return getenv("GONDOG_RUNNING") ? Game : getenv("GONDOG_SELF") ? Self : No; }
bool read(std::vector<core::File>& out, std::string&) {
    for (auto& n : list()) {
        core::File f{n, {}};
        core::read_file(D + "/" + n, f.data);
        out.push_back(f);
    }
    return true;
}
bool install(const std::vector<core::File>& files, std::string& err) {
    if (getenv("GONDOG_FAIL")) { err = tr_ui("No se pudo instalar (prueba).", "Test installation failed."); return false; }
    mkdir(D.c_str(), 0777);
    for (auto& n : list()) unlink((D + "/" + n).c_str());
    for (auto& f : files) core::write_file(D + "/" + f.name, f.data);
    if (getenv("GONDOG_DIE")) _exit(77); // apagón después del título y antes de los .ini
    return true;
}
void begin_work() {}
void end_work() {}
} // namespace title
#endif
