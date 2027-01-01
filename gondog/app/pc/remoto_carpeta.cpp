// Una «Switch» que es una carpeta: <raiz>/sd es la tarjeta e <raiz>/instalado.nsp el juego instalado. Para probar sin consola.
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "remoto.hpp"
#ifdef __linux__
#include <linux/fs.h>
#include <sys/ioctl.h>
#endif

namespace remoto {
namespace {
struct Carpeta : Consola {
    std::string r;
    double vel;
    Carpeta(const std::string& raiz, double mb) : r(raiz), vel(mb) { id = "prueba"; }
    void tarda(uint64_t n) { if (vel > 0) std::this_thread::sleep_for(std::chrono::microseconds((int64_t)(n / vel))); }
    bool viva() override { struct stat s; return !stat((r + "/sd").c_str(), &s) && stat((r + "/sin-cable").c_str(), &s); }
    bool lista(const std::string& dir, std::vector<Ent>& v) override {
        DIR* d = viva() ? opendir((r + "/sd/" + dir).c_str()) : nullptr;
        if (!d) return false;
        while (dirent* e = readdir(d)) {
            const std::string n = e->d_name;
            struct stat s;
            if (n == "." || n == ".." || stat((r + "/sd/" + dir + "/" + n).c_str(), &s)) continue;
            v.push_back({n, S_ISDIR(s.st_mode) ? 0 : (uint64_t)s.st_size, S_ISDIR(s.st_mode)});
        }
        closedir(d);
        return true;
    }
    bool trozo(const std::string& p, uint64_t off, void* b, size_t n) {
        FILE* f = viva() ? fopen(p.c_str(), "rb") : nullptr;
        if (!f) return false;
        const bool ok = !fseeko(f, off, SEEK_SET) && fread(b, 1, n, f) == n;
        fclose(f);
        tarda(n);
        return ok;
    }
    bool lee(const std::string& p, uint64_t off, void* b, size_t n) override { return trozo(r + "/sd/" + p, off, b, n); }
    bool copia(const std::string& a, const std::string& z, const Va& va) {
        FILE *i = fopen(a.c_str(), "rb"), *o = i ? fopen(z.c_str(), "wb") : nullptr;
        std::vector<char> b(4u << 20);
        uint64_t t = 0;
        size_t n;
        bool ok = o;
#ifdef FICLONE
        if (ok && vel <= 0 && !ioctl(fileno(o), FICLONE, fileno(i))) { fclose(i); return !fclose(o); } // sin gastar disco
#endif
        while (ok && (n = fread(b.data(), 1, b.size(), i)) > 0) { ok = viva() && fwrite(b.data(), 1, n, o) == n && (!va || va(t += n)); tarda(n); }
        if (i) fclose(i);
        if (o) ok = !fclose(o) && ok;
        return ok;
    }
    bool trae(const std::string& p, const std::string& l, uint64_t, const Va& va) override { return viva() && copia(r + "/sd/" + p, l, va); }
    bool pone(const std::string& l, const std::string& p, uint64_t, const Va& va) override { unlink((r + "/sd/" + p).c_str()); return viva() && copia(l, r + "/sd/" + p, va); }
    bool borra(const std::string& p) override { return viva() && !unlink((r + "/sd/" + p).c_str()); }
    bool carpeta(const std::string& p) override { struct stat s; if (!viva()) return false; mkdir((r + "/sd/" + p).c_str(), 0777); return !stat((r + "/sd/" + p).c_str(), &s); }
    uint64_t libre() override { const char* e = getenv("GONDOG_LIBRE"); return e ? strtoull(e, nullptr, 10) << 20 : UINT64_MAX; }
    bool instalado(std::string& p, uint64_t& size) override {
        struct stat s;
        p = r + "/instalado.nsp";
        if (!viva()) return false;
        size = stat(p.c_str(), &s) ? 0 : s.st_size;
        if (!size) p.clear();
        return true;
    }
    bool lee_inst(const std::string& p, uint64_t off, void* b, size_t n, uint64_t) override { return trozo(p, off, b, n); }
    bool instala(const std::string& nsp, const Va& va) override {
        const bool ok = viva() && copia(nsp, r + "/instalado.nsp", va);
        if (ok && getenv("GONDOG_CIERRA")) fclose(fopen((r + "/sin-cable").c_str(), "w")); // como DBI abierto con el icono de Zelda
        return ok;
    }
};
} // namespace
std::unique_ptr<Consola> en_carpeta(const std::string& raiz, double mb) { return std::make_unique<Carpeta>(raiz, mb); }
} // namespace remoto
