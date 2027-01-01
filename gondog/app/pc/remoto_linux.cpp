// La Switch en DBI («Run MTP responder»), desde Linux: gvfs la monta. Se lee por su carpeta y se escribe con «gio copy»,
// que es lo que DBI acepta (escribir por la carpeta da error).
#ifndef _WIN32
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

#include "remoto.hpp"

extern "C" char** environ;
namespace remoto {
namespace {
// Corre un programa y da su salida según llega. El entorno es el de la persona, con los mensajes en inglés para leerlos.
int corre(const std::vector<std::string>& a, const std::function<bool(const char*, size_t)>& sale, int quieto_s) {
    int p[2];
    if (pipe2(p, O_CLOEXEC)) return -1;
    std::vector<char*> av, ev;
    for (auto& s : a) av.push_back((char*)s.c_str());
    av.push_back(nullptr);
    static char c1[] = "LC_ALL=C.UTF-8", c2[] = "LANGUAGE=en";
    for (char** e = environ; *e; e++)
        if (strncmp(*e, "LC_ALL=", 7) && strncmp(*e, "LANGUAGE=", 9) && strncmp(*e, "LD_LIBRARY_PATH=", 16)) ev.push_back(*e);
    ev.push_back(c1);
    ev.push_back(c2);
    ev.push_back(nullptr);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_adddup2(&fa, p[1], 1);
    posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
    pid_t pid;
    const int rc = posix_spawnp(&pid, av[0], &fa, nullptr, av.data(), ev.data());
    posix_spawn_file_actions_destroy(&fa);
    close(p[1]);
    if (rc) { close(p[0]); return -1; }
    char b[4096];
    bool mata = false;
    for (int q = 0;;) {
        pollfd f = {p[0], POLLIN, 0};
        const int k = poll(&f, 1, 500);
        if (k < 0) { if (errno == EINTR) continue; break; }
        if (!k) { if ((mata = (quieto_s && ++q > quieto_s * 2) || (sale && !sale("", 0)))) break; continue; }
        const ssize_t n = read(p[0], b, sizeof(b));
        if (n <= 0) break;
        q = 0;
        if (sale && !sale(b, n)) { mata = true; break; }
    }
    close(p[0]);
    if (mata) kill(pid, SIGTERM);
    int st = 0;
    waitpid(pid, &st, 0);
    return mata ? -2 : WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
std::string esc(const std::string& s) {
    std::string o;
    char t[4];
    for (unsigned char c : s)
        if (isalnum(c) || strchr("/-_.~()", c)) o += c;
        else { snprintf(t, sizeof(t), "%%%02X", c); o += t; }
    return o;
}
// «Transferred 12.3 MB out of 620.4 MB (30.1 MB/s)»
double cifra(const std::string& s) {
    size_t p = s.rfind("Transferred ");
    if (p == std::string::npos) return -1;
    char* e;
    double v = strtod(s.c_str() + p + 12, &e);
    while (*e == ' ' || (unsigned char)*e == 0xC2 || (unsigned char)*e == 0xA0) e++;
    const char* u[] = {"kB", "MB", "GB"};
    double k = 1e3;
    for (auto& x : u) { if (!strncmp(e, x, 2)) return v * k; k *= 1e3; }
    return !strncmp(e, "byte", 4) ? v : -1;
}
struct Dbi : Consola {
    std::string m, u, sd = "1: SD Card", sdi = "5: SD Card install", ins = "4: Installed games";
    std::string inst;
    explicit Dbi(const std::string& dir, const std::string& host) : m(dir + "/mtp:host=" + host), u("mtp://" + host) { id = host; }
    bool almacenes() { // los números pueden cambiar según cómo esté configurado DBI
        DIR* d = opendir(m.c_str());
        if (!d) return false;
        bool ok = false;
        while (dirent* e = readdir(d)) {
            const std::string n = e->d_name;
            auto acaba = [&](const char* q) { const size_t k = strlen(q); return n.size() >= k && !n.compare(n.size() - k, k, q); };
            if (acaba("SD Card install")) sdi = n;
            else if (acaba("Installed games")) ins = n;
            else if (acaba("SD Card")) { sd = n; ok = true; }
        }
        closedir(d);
        return ok;
    }
    bool viva() override { struct stat s; return !stat((m + "/" + sd).c_str(), &s); }
    std::string loc(const std::string& p) const { return m + "/" + sd + "/" + p; }
    std::string uri(const std::string& p) const { return u + "/" + esc(sd + "/" + p); }
    bool lista_de(const std::string& dir, std::vector<Ent>& v) {
        DIR* d = opendir(dir.c_str());
        if (!d) return false;
        while (dirent* e = readdir(d)) {
            const std::string n = e->d_name;
            struct stat s;
            if (n == "." || n == ".." || stat((dir + "/" + n).c_str(), &s)) continue;
            v.push_back({n, S_ISDIR(s.st_mode) ? 0 : (uint64_t)s.st_size, S_ISDIR(s.st_mode)});
        }
        closedir(d);
        return true;
    }
    bool lista(const std::string& dir, std::vector<Ent>& v) override { return lista_de(loc(dir), v); }
    // Un solo archivo abierto: pedir 250 trozos de una parte del juego no la abre 250 veces.
    std::string ab;
    int fd = -1;
    bool lee_de(const std::string& p, uint64_t off, void* b, size_t n) {
        for (int vez = 0; vez < 2; vez++) {
            if (fd < 0 || ab != p) {
                if (fd >= 0) close(fd);
                fd = open(p.c_str(), O_RDONLY | O_CLOEXEC);
                ab = p;
                if (fd < 0) return false;
            }
            size_t t = 0;
            while (t < n) { const ssize_t k = pread(fd, (char*)b + t, n - t, off + t); if (k <= 0) break; t += k; }
            if (t == n) return true;
            suelta();
        }
        return false;
    }
    void suelta() { if (fd >= 0) close(fd); fd = -1; ab.clear(); }
    ~Dbi() override { suelta(); }
    bool lee(const std::string& p, uint64_t off, void* b, size_t n) override { return lee_de(loc(p), off, b, n); }
    bool copia(const std::string& a, const std::string& z, uint64_t size, const Va& va) {
        suelta();
        std::string cola;
        uint64_t van = 0;
        const int rc = corre({"gio", "copy", "-p", a, z}, [&](const char* b, size_t n) {
            cola.append(b, n);
            if (cola.size() > 400) cola.erase(0, cola.size() - 200);
            const double c = cifra(cola);
            if (c >= 0) van = std::min<uint64_t>((uint64_t)c, size);
            return !va || va(van);
        }, 180);
        return rc == 0;
    }
    bool igual(const std::string& l, const std::string& p, uint64_t size) { // el tamaño, el comienzo y el final
        struct stat s;
        bool ok = false;
        for (int i = 0; i < 10 && !(ok = !stat(p.c_str(), &s) && (uint64_t)s.st_size == size); i++) std::this_thread::sleep_for(std::chrono::milliseconds(200));
        FILE* f = ok ? fopen(l.c_str(), "rb") : nullptr;
        if (!f) return false;
        const size_t n = std::min<uint64_t>(size, 256u << 10);
        std::vector<char> a(n), b(n);
        for (uint64_t off : {(uint64_t)0, size - n}) ok = ok && !fseeko(f, off, SEEK_SET) && fread(a.data(), 1, n, f) == n && lee_de(p, off, b.data(), n) && a == b;
        fclose(f);
        suelta();
        return ok;
    }
    bool trae(const std::string& p, const std::string& l, uint64_t size, const Va& va) override {
        struct stat s;
        return copia(uri(p), l, size, va) && !stat(l.c_str(), &s) && (uint64_t)s.st_size == size;
    }
    bool pone(const std::string& l, const std::string& p, uint64_t size, const Va& va) override { return copia(l, uri(p), size, va) && igual(l, loc(p), size); }
    bool borra(const std::string& p) override { suelta(); struct stat s; return corre({"gio", "remove", uri(p)}, nullptr, 30) == 0 || stat(loc(p).c_str(), &s); }
    bool carpeta(const std::string& p) override { struct stat s; if (!stat(loc(p).c_str(), &s)) return true; corre({"gio", "mkdir", uri(p)}, nullptr, 30); return !stat(loc(p).c_str(), &s); }
    uint64_t libre() override {
        std::string o;
        corre({"gio", "info", "-f", "-a", "filesystem::free", u + "/" + esc(sd)}, [&](const char* b, size_t n) { o.append(b, n); return true; }, 20);
        const size_t p = o.find("filesystem::free: ");
        const uint64_t v = p == std::string::npos ? 0 : strtoull(o.c_str() + p + 18, nullptr, 10);
        return v ? v : UINT64_MAX;
    }
    bool instalado(std::string& p, uint64_t& size) override {
        p.clear();
        size = 0;
        std::vector<Ent> g;
        if (!lista_de(m + "/" + ins, g)) return false;
        // Primero las carpetas que parecen Zelda: así no se recorren todos los juegos.
        std::stable_sort(g.begin(), g.end(), [](const Ent& a, const Ent& b) { auto z = [](const Ent& e) { return e.name.find("Zelda") != std::string::npos || e.name.find("Ocarina") != std::string::npos; }; return z(a) > z(b); });
        for (auto& e : g) {
            std::vector<Ent> w;
            if (!e.dir || !lista_de(m + "/" + ins + "/" + e.name, w)) continue;
            for (auto& x : w) {
                std::string t = x.name;
                for (auto& c : t) c = toupper((unsigned char)c);
                if (x.dir || t.find("[01003B3F305EA000]") == std::string::npos) continue;
                p = m + "/" + ins + "/" + e.name + "/" + x.name;
                size = x.size;
                return true;
            }
        }
        return true;
    }
    // DBI arma este archivo al vuelo y no siempre deja leer un trozo suelto: si no, se baja entero (son unos 2,5 MB).
    std::vector<char> ins_b;
    std::string ins_p;
    bool lee_inst(const std::string& p, uint64_t off, void* b, size_t n, uint64_t size) override {
        if (size > (64u << 20)) return lee_de(p, off, b, n);
        if (ins_p != p || ins_b.size() != size) {
            char t[] = "/tmp/gondog-XXXXXX";
            const int f = mkstemp(t);
            if (f < 0) return false;
            ins_b.assign(size, 0);
            ins_p.clear();
            bool ok = copia(u + "/" + esc(p.substr(m.size() + 1)), t, size, nullptr);
            FILE* q = ok ? fopen(t, "rb") : nullptr;
            ok = q && fread(ins_b.data(), 1, size, q) == size;
            if (q) fclose(q);
            close(f);
            unlink(t);
            if (!ok) return false;
            ins_p = p;
        }
        if (off + n > size) return false;
        memcpy(b, &ins_b[off], n);
        return true;
    }
    bool instala(const std::string& nsp, const Va& va) override {
        ins_p.clear();
        struct stat s;
        if (stat(nsp.c_str(), &s)) return false;
        return copia(nsp, u + "/" + esc(sdi) + "/" + esc(nsp.substr(nsp.rfind('/') + 1)), s.st_size, va);
    }
};
std::string monturas() {
    const char* x = getenv("XDG_RUNTIME_DIR");
    return (x ? std::string(x) : "/run/user/" + std::to_string(getuid())) + "/gvfs";
}
bool es_dbi(const std::string& n) { return n.find("DBI") != std::string::npos || n.find("Nintendo") != std::string::npos; }
} // namespace

std::unique_ptr<Consola> busca() {
    const std::string g = monturas();
    for (int vez = 0; vez < 2; vez++) {
        if (DIR* d = opendir(g.c_str())) {
            std::vector<std::string> v;
            while (dirent* e = readdir(d)) if (!strncmp(e->d_name, "mtp:host=", 9) && es_dbi(e->d_name)) v.push_back(e->d_name + 9);
            closedir(d);
            for (auto& h : v) {
                auto c = std::make_unique<Dbi>(g, h);
                if (c->almacenes()) return c;
            }
        }
        if (vez) break;
        // Conectada pero sin montar: pasa si el escritorio no lo hace solo.
        std::string o;
        corre({"gio", "mount", "-li"}, [&](const char* b, size_t n) { o.append(b, n); return true; }, 10);
        bool hay = false;
        for (size_t p = 0; (p = o.find("activation_root=mtp://", p)) != std::string::npos;) {
            const size_t a = p + 16, z = o.find('\n', a);
            const std::string r = o.substr(a, z - a);
            p = a;
            if (es_dbi(r)) { corre({"gio", "mount", r}, nullptr, 15); hay = true; }
        }
        if (!hay) break;
    }
    return nullptr;
}
} // namespace remoto
#endif
