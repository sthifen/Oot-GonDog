#include "language.hpp"
#include "report.hpp"

#ifndef GD_PC
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#endif
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>
#ifdef __SWITCH__
#include <switch.h>
#else
#include <random>
#endif

#include <algorithm>
#include <cstring>
#include <ctime>
#include <thread>

#include "net.hpp"
#include "cable.hpp"

namespace report {
const char* issue_name(int index) {
    const char* const names[] = {tr_ui("Se cerró solo", "Game crashed"), tr_ui("Se quedó cargando", "Stuck on loading screen"), tr_ui("Se congeló", "Game froze"), tr_ui("Se ve mal", "Visual glitch"), tr_ui("Va muy lento", "Poor performance"), tr_ui("Otra cosa", "Other")};
    return names[index];
}

namespace {
using core::Bytes;

// ── Zip ──
void le(Bytes& b, uint64_t v, int n) { while (n--) { b.push_back(v & 255); v >>= 8; } }
struct Zip {
    Bytes out, dir;
    int n = 0;
    uint32_t when;
    Zip() {
        time_t t = time(nullptr);
        tm* m = localtime(&t);
        when = (uint32_t)std::max(0, m->tm_year - 80) << 25 | (m->tm_mon + 1) << 21 | m->tm_mday << 16 | m->tm_hour << 11 |
               m->tm_min << 5 | m->tm_sec / 2;
    }
    bool add(const std::string& name, const uint8_t* p, size_t len) {
        z_stream z = {};
        if (deflateInit2(&z, 6, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) return false;
        Bytes c(deflateBound(&z, len));
        z.next_in = (Bytef*)p;
        z.avail_in = len;
        z.next_out = c.data();
        z.avail_out = c.size();
        bool ok = deflate(&z, Z_FINISH) == Z_STREAM_END;
        c.resize(z.total_out);
        deflateEnd(&z);
        if (!ok) return false;
        uint32_t at = out.size();
        auto head = [&](Bytes& b) {
            le(b, 20, 2); le(b, 0x800, 2); le(b, 8, 2); le(b, when, 4); // nombres en UTF-8, deflate
            le(b, crc32(0, p, len), 4); le(b, c.size(), 4); le(b, len, 4); le(b, name.size(), 2); le(b, 0, 2);
        };
        le(out, 0x04034b50, 4);
        head(out);
        out.insert(out.end(), name.begin(), name.end());
        out.insert(out.end(), c.begin(), c.end());
        le(dir, 0x02014b50, 4); le(dir, 20, 2);
        head(dir);
        le(dir, 0, 2); le(dir, 0, 2); le(dir, 0, 2); le(dir, 0, 4); le(dir, at, 4);
        dir.insert(dir.end(), name.begin(), name.end());
        n++;
        return true;
    }
    bool add(const std::string& name, const std::string& s) { return add(name, (const uint8_t*)s.data(), s.size()); }
    Bytes finish() {
        uint32_t at = out.size();
        out.insert(out.end(), dir.begin(), dir.end());
        le(out, 0x06054b50, 4); le(out, 0, 4); le(out, n, 2); le(out, n, 2); le(out, dir.size(), 4); le(out, at, 4); le(out, 0, 2);
        return std::move(out);
    }
};

// Un registro enorme: el principio y el final, que es lo que se mira.
bool read_log(const std::string& p, Bytes& b) {
    constexpr long kHead = 1 << 20, kTail = 7 << 20;
    cable::need(p);
    FILE* f = fopen(p.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    auto part = [&](long at, long len) {
        size_t o = b.size();
        b.resize(o + len);
        fseek(f, at, SEEK_SET);
        b.resize(o + fread(b.data() + o, 1, len, f));
    };
    if (n <= kHead + kTail) part(0, std::max(0l, n));
    else {
        const char* cut = tr_ui("\n[... GonDog quito la parte del medio ...]\n", "\n[Middle of log omitted by GonDog]\n");
        part(0, kHead);
        b.insert(b.end(), cut, cut + strlen(cut));
        part(n - kTail, kTail);
    }
    fclose(f);
    return !b.empty();
}
std::string line_with(const std::string& s, const char* what, bool last) {
    size_t p = last ? s.rfind(what) : s.find(what);
    if (p == std::string::npos) return "";
    size_t a = s.rfind('\n', p), e = s.find('\n', p);
    a = a == std::string::npos ? 0 : a + 1;
    return s.substr(a, std::min(e == std::string::npos ? s.size() - a : e - a, (size_t)300));
}
std::string mb(uint64_t n) { return std::to_string(n >> 20) + " MB"; }

// Cuántos shaders y una huella de su lista (claves y tamaños), para comparar con otro. No incluye su código.
std::string pack_info(const std::string& p) {
    struct stat st;
    cable::need(p);
    FILE* f = fopen(p.c_str(), "rb");
    if (!f) return tr_ui("no está", "missing");
    uint8_t h[16];
    std::string r = tr_ui("dañado o de otro formato", "damaged or unrecognized format");
    if (fread(h, 1, 16, f) == 16 && !memcmp(h, "O2NSHPK1", 8)) {
        uint32_t n;
        memcpy(&n, h + 8, 4);
        Bytes b(n <= (1u << 20) ? n * 16ull : 0);
        if (!b.empty() && fread(b.data(), 1, b.size(), f) == b.size() && !stat(p.c_str(), &st))
            r = std::to_string(n) + " shaders, " + mb(st.st_size) + tr_ui(", lista ", ", list hash ") + core::sha_hex(b.data(), b.size()).substr(0, 16);
    }
    fclose(f);
    return r;
}

std::string console_info() {
#ifdef __SWITCH__
    std::string s;
    char t[96];
    u32 v = hosversionGet();
    snprintf(t, sizeof(t), "Firmware: %u.%u.%u\n", HOSVER_MAJOR(v), HOSVER_MINOR(v), HOSVER_MICRO(v));
    s += t;
    if (R_SUCCEEDED(splInitialize())) {
        u64 e = 0;
        if (R_SUCCEEDED(splGetConfig((SplConfigItem)65000, &e))) {
            snprintf(t, sizeof(t), "Atmosphere: %u.%u.%u\n", (unsigned)(e >> 56) & 255, (unsigned)(e >> 48) & 255, (unsigned)(e >> 40) & 255);
            s += t;
        }
        splExit();
    }
    if (R_SUCCEEDED(setsysInitialize())) {
        SetSysProductModel m = SetSysProductModel_Invalid;
        const char* names[] = {"?", tr_ui("Switch (primer modelo)", "Switch (original)"), "Switch (Copper)", tr_ui("Switch (modelo 2019)", "Switch (2019)"), "Switch Lite", "Switch (Calcio)", "Switch OLED"};
        if (R_SUCCEEDED(setsysGetProductModel(&m)) && (unsigned)m < 7) s += std::string(tr_ui("Consola: ", "Console model — ")) + names[m] + "\n";
        setsysExit();
    }
    s64 free = 0;
    FsFileSystem* sd = fsdevGetDeviceFileSystem("sdmc");
    if (sd && R_SUCCEEDED(fsFsGetFreeSpace(sd, "/", &free))) s += tr_ui("Libre en la SD: ", "Free space on SD card — ") + mb(free) + "\n";
    return s;
#else
#if defined(GD_PC) && defined(_WIN32)
    return tr_ui("Hecho desde la PC (Windows)\n", "Created on a computer (Windows)\n");
#elif defined(GD_PC)
    return tr_ui("Hecho desde la PC (Linux)\n", "Created on a computer (Linux)\n");
#else
    return tr_ui("Consola: PC (prueba)\n", "Console — PC test build\n");
#endif
#endif
}

#ifdef GD_PC
#define GD_ATMOSPHERE "atmosphere/"
#else
#define GD_ATMOSPHERE "sdmc:/atmosphere/"
#endif

// El informe de cierre de Atmosphere más nuevo: el del juego o, con `otro`, el de cualquier otro programa (uno de fondo que se cae tumba a Zelda).
std::string crash_file(bool otro) {
    const std::string dir = GD_ATMOSPHERE "crash_reports";
    std::string best;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            for (auto& c : n) c = tolower((unsigned char)c);
            if (n.size() > 21 && n.compare(n.size() - 4, 4, ".log") == 0 && (n.find("_01003b3f305ea000.log") == std::string::npos) == otro && e->d_name > best) best = e->d_name;
        }
        closedir(d);
    }
    return best.empty() ? "" : dir + "/" + best;
}

// Los programas de fondo que arrancan con la consola, con su nombre si lo traen.
std::string background() {
    const std::string dir = GD_ATMOSPHERE "contents";
    std::string r;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            const std::string b = dir + "/" + e->d_name;
            if (e->d_name[0] == '.' || !core::exists(b + "/flags/boot2.flag")) continue;
            r += std::string("  ") + e->d_name;
            Bytes t;
            if (read_log(b + "/toolbox.json", t)) {
                const std::string x(t.begin(), t.end());
                size_t a = x.find("\"name\"");
                if (a != std::string::npos && (a = x.find('"', x.find(':', a))) != std::string::npos)
                    if (size_t z = x.find('"', a + 1); z != std::string::npos) r += " " + x.substr(a + 1, std::min<size_t>(z - a - 1, 60));
            }
            r += "\n";
        }
        closedir(d);
    }
    return r;
}

// Se quedan los cinco últimos reportes.
void trim(const std::string& dir) {
    std::vector<std::string> v;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.compare(0, 7, "GonDog-") == 0 && n.size() > 11 && n.compare(n.size() - 4, 4, ".zip") == 0) v.push_back(n);
        }
        closedir(d);
    }
    std::sort(v.begin(), v.end());
    for (size_t i = 0; i + 5 < v.size(); i++) unlink((dir + "/" + v[i]).c_str());
}
} // namespace

bool make(const Answers& a, const core::Status& st, diet::State textures, Report& r, std::string& err) {
    const char* tex[] = {tr_ui("sin saber", "unknown"), tr_ui("no encuentra la imagen", "game image missing"), tr_ui("no hace falta", "compression not needed"), tr_ui("sin comprimir", "uncompressed"), tr_ui("a medias", "compression interrupted"), tr_ui("comprimidas", "compressed"), tr_ui("comprimidas, hay mejora", "compressed, further optimization available"), tr_ui("en un solo NSP", "included in the NSP"),
        tr_ui("archivos revueltos", "mix of original and compressed files")};
    static_assert(sizeof(tex) / sizeof(tex[0]) == diet::Mixed + 1);
    char when[32];
    time_t now = time(nullptr);
    strftime(when, sizeof(when), "%Y-%m-%d %H:%M", localtime(&now));
    std::string logs = st.folder + "/logs/";
    struct { const char* name; Bytes b; } log[] = {{"last.log", {}}, {"prev.log", {}}};
    if (!st.folder.empty())
        for (auto& l : log) read_log(logs + l.name, l.b);

    const char* what = issue_name(std::clamp(a.what, 0, kWhats - 1));
    std::string s = std::string(tr_ui("Qué pasó: ", "Issue — ")) + what + "\n";
    s += std::string(tr_ui("Cuándo: ", "Session — ")) + (a.before ? tr_ui("en la partida anterior (prev.log)", "previous play session (prev.log)") : tr_ui("en la última partida (last.log)", "most recent play session (last.log)")) + "\n";
    s += tr_ui("Dónde o qué hacía: ", "Location or activity — ") + (a.where.empty() ? tr_ui("(no lo escribió)", "not specified") : a.where) + "\n\n";
    s += tr_ui("Versión instalada: ", "Installed version — ") + gd_label(st.label) + (st.edited ? tr_ui(" (con ajustes propios)", " (custom settings)") : "") + "\n";
    if (!st.pending.empty()) s += tr_ui("OJO: hay un cambio de versión a medias\n", "GonDog was interrupted while switching versions.\n");
    s += std::string("GonDog: ") + core::kVersion + "\n";
    s += std::string(tr_ui("Texturas: ", "Texture status — ")) + tex[textures] + "\n";
    if (!st.folder.empty()) {
        const char* gs[] = {tr_ui("falta exefs/main", "exefs/main is missing"), "compatible", "OTRA VERSIÓN", tr_ui("exefs/main dañado", "exefs/main is damaged")};
        s += std::string(tr_ui("Juego: ", "Game — ")) + gs[st.game.state] + tr_ui(", actualización ", ", update ") + std::to_string(st.game.update) + ", id " + (st.game.id.empty() ? "?" : st.game.id) + "\n";
        s += "shaders.pack: " + pack_info(st.folder + "/shaders.pack") + "\n";
        s += "shaders.fix.pack: " + pack_info(st.folder + "/shaders.fix.pack") + "\n";
        s += std::string("shaders.prekey: ") + (mods::keyed(st.folder) ? tr_ui("sí", "yes") : tr_ui("falta", "missing")) + "\n";
    }
    s += console_info() + tr_ui("Fecha: ", "Date — ") + when + "\n";
    r.summary = s;

    std::string full = tr_ui("REPORTE DE GONDOG\n\n", "GonDog diagnostic report\n\n") + s;
    if (title::running() == title::Game) full += tr_ui("OJO: Zelda estaba abierto al hacer el reporte\n", "Zelda was running when GonDog created this report.\n");
    full += tr_ui("Id instalado: ", "Installed content ID — ") + title::installed_cnmt() + "\n";
    if (const std::string b = background(); !b.empty()) full += tr_ui("Programas de fondo encendidos:\n", "Background programs turned on:\n") + b;
    for (auto& l : log) {
        std::string t(l.b.begin(), l.b.end());
        full += std::string("\n== ") + l.name + (l.b.empty() ? tr_ui(": no está\n", " — missing\n") : "\n");
        for (const char* k : {"runtime (build", "I settings: "})
            if (std::string x = line_with(t, k, false); !x.empty()) full += x + "\n";
        for (const char* k : {" ended at uptime", "GPU page fault", "0 missing", "clocks now:"})
            if (std::string x = line_with(t, k, true); !x.empty()) full += x + "\n";
    }

    Bytes miss; // objetos invisibles: casi siempre son shaders que faltan
    if (read_log(logs + "shaders-missing.txt", miss))
        full += tr_ui("\nShaders que faltaron en la última partida: ", "\nShaders missing in the last session: ") + std::to_string(std::count(miss.begin(), miss.end(), '\n')) + "\n";

    Zip z;
    bool ok = z.add("reporte.txt", full);
    for (auto& l : log)
        if (!l.b.empty()) ok = ok && z.add(l.name, l.b.data(), l.b.size());
    std::vector<std::pair<std::string, std::string>> more = {
        {"last-summary.txt", logs + "last-summary.txt"}, {"shaders-missing.txt", logs + "shaders-missing.txt"}, {"game.ini", st.folder + "/game.ini"}, {"settings.ini", st.folder + "/settings.ini"},
        {"gondog/pasos.txt", std::string(core::kData) + "/pasos.txt"}, {"gondog/pasos-anterior.txt", std::string(core::kData) + "/pasos-anterior.txt"},
        {"gondog/registro.txt", std::string(core::kData) + "/registro.txt"}, {"atmosphere.log", crash_file(false)}, {"atmosphere-otro.log", crash_file(true)}};
    for (auto& m : more) {
        Bytes b;
        if (!m.second.empty() && read_log(m.second, b)) ok = ok && z.add(m.first, b.data(), b.size());
    }
    if (!ok) { err = tr_ui("No se pudo armar el reporte.", "Could not create the report."); return false; }
    r.zip = z.finish();
    strftime(when, sizeof(when), "%Y-%m-%d-%H%M%S", localtime(&now));
    r.name = std::string("GonDog-") + when + ".zip";
    r.title = "[" + gd_label(st.label) + "] " + what + (a.where.empty() ? "" : ": " + a.where);
    std::string dir = std::string(core::kData) + "/reportes";
    r.saved = core::make_dirs(dir) && core::write_file(dir + "/" + r.name, r.zip) ? "/switch/gondog/reportes/" + r.name : "";
    trim(dir);
    return true;
}

#ifdef GD_PC
// En la PC el archivo ya está a mano: solo hace falta la dirección para contarlo en GitHub.
bool serve(const Report& r, std::string& url, std::string& err) {
    std::string o;
    char t[4];
    auto pon = [&](const std::string& s) { for (unsigned char c : s) { if (isalnum(c) || strchr("-_.~", c)) o += c; else { snprintf(t, sizeof(t), "%%%02X", c); o += t; } } };
    o = std::string(core::kRepo) + "/issues/new?title=";
    pon(r.title);
    o += "&body=";
    pon(r.summary + tr_ui("\nAdjunta aquí el archivo ", "\nPlease attach ") + r.name + tr_ui("\n", " to this issue.\n"));
    url = o;
    err.clear();
    return false;
}
void stop() {}
int downloads() { return 0; }
#else
// ── Página ──
namespace {
constexpr int kPort = 8099;
std::thread g_thread;
std::atomic<bool> g_run{false};
std::atomic<int> g_downloads{0};
int g_listen = -1;
std::string g_path, g_page, g_name;
Bytes g_zip;

std::string html(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '<') o += "&lt;";
        else if (c == '>') o += "&gt;";
        else if (c == '&') o += "&amp;";
        else if (c == '"') o += "&quot;";
        else o += c;
    }
    return o;
}
std::string url_part(const std::string& s) {
    std::string o;
    char t[4];
    for (unsigned char c : s) {
        if (isalnum(c) || strchr("-_.~", c)) o += c;
        else { snprintf(t, sizeof(t), "%%%02X", c); o += t; }
    }
    return o;
}
const char* const kHead = R"HTML(<!doctype html><html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Reporte de GonDog</title><style>
:root{color-scheme:light}
body{font:17px/1.45 system-ui,-apple-system,"Segoe UI",sans-serif;margin:0 auto;max-width:560px;padding:28px 20px;background:#2c1d11;color:#f3e2bb}
h1{font:700 30px "Palatino Linotype",Palatino,Georgia,serif;margin:0 0 4px;color:#f7cd60}h2{font-size:18px;margin:26px 0 6px}p{margin:0 0 12px;color:#d3b987}
a{display:block;text-align:center;text-decoration:none;font-weight:600;border-radius:9px;padding:16px;border:2px solid #86541a;background:linear-gradient(#fbdc86,#f3c550);color:#3a2110}
a.b{background:none;color:#f7cd60}
pre{white-space:pre-wrap;overflow-wrap:anywhere;font-size:13px;background:#dfc48f;color:#3a2110;border-radius:8px;padding:14px}
</style></head><body>)HTML";
const char* const kHeadEn = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>GonDog report</title><style>
:root{color-scheme:light}
body{font:17px/1.45 system-ui,-apple-system,"Segoe UI",sans-serif;margin:0 auto;max-width:560px;padding:28px 20px;background:#2c1d11;color:#f3e2bb}
h1{font:700 30px "Palatino Linotype",Palatino,Georgia,serif;margin:0 0 4px;color:#f7cd60}h2{font-size:18px;margin:26px 0 6px}p{margin:0 0 12px;color:#d3b987}
a{display:block;text-align:center;text-decoration:none;font-weight:600;border-radius:9px;padding:16px;border:2px solid #86541a;background:linear-gradient(#fbdc86,#f3c550);color:#3a2110}
a.b{background:none;color:#f7cd60}
pre{white-space:pre-wrap;overflow-wrap:anywhere;font-size:13px;background:#dfc48f;color:#3a2110;border-radius:8px;padding:14px}
</style></head><body>)HTML";

bool send_all(int s, const void* d, size_t n) {
    const char* p = (const char*)d;
#ifdef MSG_NOSIGNAL
    const int flags = MSG_NOSIGNAL;
#else
    const int flags = 0;
#endif
    while (n && g_run) {
        ssize_t w = send(s, p, std::min(n, (size_t)65536), flags);
        if (w <= 0) return false;
        p += w;
        n -= w;
    }
    return !n;
}
void handle(int s) {
    std::string q;
    char t[2048];
    while (q.find("\r\n\r\n") == std::string::npos && q.size() < 16384) {
        ssize_t r = recv(s, t, sizeof(t), 0);
        if (r <= 0) return;
        q.append(t, r);
    }
    bool head = q.compare(0, 5, "HEAD ") == 0;
    if (!head && q.compare(0, 4, "GET ")) return;
    size_t a = q.find(' ') + 1;
    std::string path = q.substr(a, q.find_first_of(" ?\r", a) - a);
    bool file = path == g_path + "/" + g_name, page = path == g_path;
    const void* body = file ? (const void*)g_zip.data() : page ? g_page.data() : tr_ui("No encontrado", "Not found");
    size_t n = file ? g_zip.size() : page ? g_page.size() : strlen((const char*)body);
    std::string h = std::string("HTTP/1.1 ") + (file || page ? "200 OK" : "404 Not Found") + "\r\nContent-Type: " +
                    (file ? "application/zip" : page ? "text/html; charset=utf-8" : "text/plain") + "\r\nContent-Length: " + std::to_string(n) +
                    (file ? "\r\nContent-Disposition: attachment; filename=\"" + g_name + "\"" : "") +
                    "\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\n\r\n";
    if (send_all(s, h.data(), h.size()) && !head && send_all(s, body, n) && file) g_downloads++;
}
void loop() {
    while (g_run) {
        pollfd p = {g_listen, POLLIN, 0};
        if (poll(&p, 1, 200) <= 0) continue;
        int c = accept(g_listen, nullptr, nullptr);
        if (c < 0) { usleep(50000); continue; }
        fcntl(c, F_SETFL, fcntl(c, F_GETFL, 0) & ~O_NONBLOCK);
        timeval tv = {3, 0}; // el navegador abre conexiones de más y no las usa
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
        handle(c);
        shutdown(c, SHUT_WR);
        close(c);
    }
}
} // namespace

bool serve(const Report& r, std::string& url, std::string& err) {
    stop();
    std::string ip = local_ip();
    if (ip.empty()) { err = tr_ui("La consola no tiene Wi-Fi.", "Your Switch isn’t connected to Wi-Fi."); return false; }
    uint64_t key;
#ifdef __SWITCH__
    randomGet(&key, sizeof(key));
#else
    std::random_device rnd;
    key = (uint64_t)rnd() << 32 | rnd();
#endif
    char k[20];
    snprintf(k, sizeof(k), "/%012llx", (unsigned long long)(key & 0xFFFFFFFFFFFFull));
    g_path = k;
    g_name = r.name;
    g_zip = r.zip;
    g_downloads = 0;
    std::string issue = std::string(core::kRepo) + "/issues/new?title=" + url_part(r.title) +
                        "&body=" + url_part(r.summary + tr_ui("\nAdjunta aquí el archivo ", "\nPlease attach ") + r.name + tr_ui("\n", " to this issue.\n"));
    g_page = std::string(gd_en ? kHeadEn : kHead) + tr_ui("<h1>Reporte de GonDog</h1><p>", "<h1>GonDog report</h1><p>") + html(r.title) + tr_ui("</p><h2>1. Descarga el archivo</h2><a href=\"", "</p><h2>1. Download the report</h2><a href=\"") + g_path + "/" +
             g_name + tr_ui("\" download>Descargar (", "\" download>Download (") + std::to_string(std::max<size_t>(1, r.zip.size() >> 10)) +
             tr_ui(" KB)</a><h2>2. Envíalo</h2><p>Mándalo a sthifen por donde hablen, o crea el reporte en GitHub y adjunta ahí el archivo. ", " KB)</a><h2>2. Share the report</h2><p>Send the ZIP file to sthifen or attach it to a new GitHub issue. ") +
             tr_ui("En GitHub lo puede ver cualquiera.</p><a class=\"b\" href=\"", "Anyone can see reports posted on GitHub.</p><a class=\"b\" href=\"") + html(issue) + tr_ui("\" target=\"_blank\" rel=\"noreferrer\">Crear reporte en GitHub</a>", "\" target=\"_blank\" rel=\"noreferrer\">Open a GitHub issue</a>") +
             tr_ui("<h2>Qué lleva</h2><p>Los registros de las dos últimas partidas, los ajustes del juego y esto. No lleva partidas guardadas, ", "<h2>What’s in the report?</h2><p>The ZIP includes logs from your last two play sessions, game settings and the details below. It excludes save data, ") +
             tr_ui("capturas, cuentas ni archivos del juego.</p><pre>", "screenshots, account information and game files.</p><pre>") + html(r.summary) + "</pre></body></html>";

    g_listen = socket(AF_INET, SOCK_STREAM, 0);
    int one = 1;
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(kPort);
    a.sin_addr.s_addr = INADDR_ANY;
    if (g_listen >= 0) setsockopt(g_listen, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (g_listen < 0 || bind(g_listen, (sockaddr*)&a, sizeof(a)) || listen(g_listen, 4)) {
        if (g_listen >= 0) close(g_listen);
        g_listen = -1;
        err = tr_ui("No se pudo abrir la página en la red.", "GonDog couldn’t start the local web server.");
        return false;
    }
    fcntl(g_listen, F_SETFL, fcntl(g_listen, F_GETFL, 0) | O_NONBLOCK);
    g_run = true;
    g_thread = std::thread(loop);
    url = "http://" + ip + ":" + std::to_string(kPort) + g_path;
    return true;
}
void stop() {
    if (g_listen < 0) return;
    g_run = false;
    if (g_thread.joinable()) g_thread.join();
    close(g_listen);
    g_listen = -1;
}
int downloads() { return g_downloads; }
#endif
} // namespace report
