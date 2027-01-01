#include "language.hpp"
#ifndef __SWITCH__
// Título de mentira para probar en la PC: sus archivos viven en la carpeta "titulo/".
#include <dirent.h>
#include <openssl/sha.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdlib>

#include "core.hpp"
#include "cover.hpp"
#include <openssl/evp.h>
#include <cstring>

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
std::string data_root() { const char* e = getenv("GONDOG_UNICO_DIR"); return e && has_data(1) ? e : ""; }
std::string extra_root() { const char* e = getenv("GONDOG_UNICO_EXTRA"); return e && has_data(2) ? e : ""; }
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
// Con GONDOG_HEADER_KEY (64 cifras) y GONDOG_NACP se prueban las portadas con archivos de verdad.
bool header_crypt(uint8_t* h, bool enc) {
    const char* e = getenv("GONDOG_HEADER_KEY");
    if (!e || strlen(e) < 64) return false;
    uint8_t key[32];
    for (int i = 0; i < 32; i++) key[i] = strtoul(std::string(e + i * 2, 2).c_str(), nullptr, 16);
    EVP_CIPHER_CTX* c = EVP_CIPHER_CTX_new();
    bool ok = true;
    for (int i = 0; i < 6; i++) {
        uint8_t iv[16] = {0};
        iv[15] = i;
        int n = 0;
        ok = ok && EVP_CipherInit_ex(c, EVP_aes_128_xts(), nullptr, key, iv, enc) && EVP_CipherUpdate(c, h + i * 0x200, &n, h + i * 0x200, 0x200) && n == 0x200;
    }
    EVP_CIPHER_CTX_free(c);
    return ok;
}
static std::string control_now(core::Bytes& b) {
    for (auto& n : list()) {
        core::Bytes h;
        if (n.find(".cnmt") != std::string::npos || !core::read_file(D + "/" + n, b) || b.size() < 0xC00) continue;
        h.assign(b.begin(), b.begin() + 0xC00);
        if (header_crypt(h.data(), false) && !memcmp(&h[0x200], "NCA3", 4) && h[0x205] == 2) return n;
    }
    return "";
}
bool control_get(core::Bytes& original, core::Bytes& nacp, bool& changed, std::string& err) {
    err = tr_ui("Primero instala el juego desde Versiones.", "Install the game from Versions first.");
    const std::string n = control_now(original), keep = std::string(core::kData) + "/portada/original/base.nca";
    if (n.empty() || !getenv("GONDOG_NACP") || !core::read_file(getenv("GONDOG_NACP"), nacp)) return false;
    core::Bytes b;
    changed = core::read_file(keep, b) && b != original;
    if (changed) original = b;
    else core::write_file(keep, original);
    err.clear();
    return true;
}
bool control_put(const core::Bytes& nca, std::string& err) {
    core::Bytes b;
    const std::string n = control_now(b);
    if (n.empty() || getenv("GONDOG_FAIL")) { err = tr_ui("No se pudo instalar (prueba).", "Test installation failed."); return false; }
    unlink((D + "/" + n).c_str());
    return core::write_file(D + "/" + core::sha_hex(nca.data(), nca.size()).substr(0, 32) + ".nca", nca);
}
void begin_work() {}
void end_work() {}
} // namespace title
#endif
