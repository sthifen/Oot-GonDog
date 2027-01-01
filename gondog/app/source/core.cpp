#include "language.hpp"
#include "core.hpp"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "json.hpp"
#include "cable.hpp"
#include "net.hpp"

using nlohmann::json;

namespace core {
namespace {
// Versiones publicadas antes de que existiera esta app: así se reconocen aunque se instalaran con DBI.
struct Known { const char *cnmt, *tag, *name, *notes; };
const Known kKnown[] = {
#include "known.inc"
};

constexpr const char* kZones = "prueba202"; // la primera con las zonas de Aventura: los ajustes y los shaders de ahora son para ella
constexpr const char* kOneNsp = "un solo NSP"; // en known.inc: lee el juego desde el título
constexpr const char* kOneBuild = "b2338391c0acb097"; // el programa de la 202 que lee del NSP: con sus propios shaders ya viene todo hecho

std::string str(const json& j, const char* k) {
    auto it = j.find(k);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}
bool ends(const std::string& s, const char* e) {
    size_t n = strlen(e);
    return s.size() >= n && !s.compare(s.size() - n, n, e);
}
bool load_json(const std::string& p, json& j) {
    Bytes b;
    if (!read_file(p, b)) return false;
    j = json::parse(b.begin(), b.end(), nullptr, false);
    return j.is_object();
}
bool save_json(const std::string& p, const json& j) {
    std::string s = j.dump(1, ' ', false, json::error_handler_t::replace);
    return write_file(p, Bytes(s.begin(), s.end()));
}
std::string data(const std::string& rel) { return std::string(kData) + "/" + rel; }
std::string file_sha(const std::string& p) {
    Bytes b;
    return read_file(p, b) ? sha_hex(b.data(), b.size()) : "";
}
bool plain_name(const std::string& s) {
    return !s.empty() && s.size() < 100 && s[0] != '.' && s.find_first_of("/\\:") == std::string::npos;
}

// Carpeta de games/ cuyo game.ini tiene nuestro title_id (como lo busca el NSP).
std::string find_folder() {
    DIR* d = opendir(kGames);
    if (!d) return "";
    std::string found;
    while (dirent* e = readdir(d)) {
        if (e->d_name[0] == '.') continue;
        std::string dir = std::string(kGames) + "/" + e->d_name;
        Bytes b;
        if (!read_file(dir + "/game.ini", b)) continue;
        std::string s(b.begin(), b.end());
        for (size_t p = 0; p < s.size();) {
            size_t q = std::min(s.find('\n', p), s.size());
            std::string l = s.substr(p, q - p);
            p = q + 1;
            size_t i = l.find_first_not_of(" \t"), eq = l.find('=');
            if (i == std::string::npos || eq == std::string::npos || l.compare(i, 8, "title_id")) continue;
            if (strtoull(l.c_str() + eq + 1, nullptr, 0) == kTitleId) found = dir;
            break;
        }
        if (!found.empty()) break;
    }
    closedir(d);
    return found;
}

bool load_backup(const std::string& id, Backup& b) {
    json j;
    if (!plain_name(id) || !load_json(data("respaldos/" + id + "/info.json"), j)) return false;
    b = {id, str(j, "label"), str(j, "tag"), str(j, "cnmt"), str(j, "game_sha"), str(j, "settings_sha"), {}};
    if (j.contains("files") && j["files"].is_array())
        for (auto& f : j["files"])
            if (f.is_string() && plain_name(f.get<std::string>())) b.files.push_back(f.get<std::string>());
    return true;
}

void drop_backup(const Backup& b) {
    std::string dir = data("respaldos/" + b.id);
    unlink((dir + "/info.json").c_str()); // primero: sin él ya no cuenta como respaldo
    for (auto& f : b.files) unlink((dir + "/" + f).c_str());
    unlink((dir + "/game.ini").c_str());
    unlink((dir + "/settings.ini").c_str());
    rmdir(dir.c_str());
}

// Guarda lo instalado ahora. Si ya hay un respaldo igual, usa ese.
bool make_backup(const Status& st, std::string& id, std::string& err) {
    Backup b;
    Bytes game, settings;
    if (!read_file(st.folder + "/game.ini", game)) { err = tr_ui("No se pudo leer game.ini.", "Could not read game.ini."); return false; }
    bool has_settings = read_file(st.folder + "/settings.ini", settings);
    b.label = st.label + (st.edited ? " (ajustes propios)" : "");
    b.tag = st.tag;
    b.cnmt = title::installed_cnmt();
    b.game_sha = sha_hex(game.data(), game.size());
    b.settings_sha = has_settings ? sha_hex(settings.data(), settings.size()) : "";
    auto all = backups();
    for (auto& o : all)
        if (o.cnmt == b.cnmt && o.game_sha == b.game_sha && o.settings_sha == b.settings_sha) { id = o.id; return true; }
    std::vector<File> files;
    if (!b.cnmt.empty() && !title::read(files, err)) return false;
    char t[32];
    time_t now = time(nullptr);
    strftime(t, sizeof(t), "%Y-%m-%d %H.%M.%S", localtime(&now));
    id = t;
    for (int k = 2; exists(data("respaldos/" + id)); k++) id = std::string(t) + " " + std::to_string(k);
    std::string dir = data("respaldos/" + id);
    json names = json::array();
    bool ok = make_dirs(dir) && write_file(dir + "/game.ini", game) &&
              (!has_settings || write_file(dir + "/settings.ini", settings));
    for (auto& f : files) {
        ok = ok && write_file(dir + "/" + f.name, f.data);
        names.push_back(f.name);
    }
    json j = {{"label", b.label}, {"tag", b.tag}, {"cnmt", b.cnmt}, {"game_sha", b.game_sha},
              {"settings_sha", b.settings_sha}, {"files", names}};
    if (!ok || !save_json(dir + "/info.json", j)) {
        err = tr_ui("No se pudo guardar el respaldo. Revisa el espacio de la SD.", "Backup failed. Check how much space is available on the SD card.");
        return false;
    }
    // Quedan el primero (lo que había antes de usar la app) y los siete más nuevos.
    for (size_t i = 7; i + 1 < all.size(); i++) drop_backup(all[i]);
    return true;
}

bool put_ini(const std::string& folder, const Bytes& game, const Bytes& settings, bool has_settings) {
    return write_file(folder + "/game.ini", game) && (!has_settings || write_file(folder + "/settings.ini", settings));
}

bool load_backup_files(const Backup& b, std::vector<File>& files, Bytes& game, Bytes& settings, std::string& err) {
    std::string dir = data("respaldos/" + b.id);
    err = tr_ui("El respaldo está dañado.", "The backup is damaged.");
    if (!read_file(dir + "/game.ini", game) || sha_hex(game.data(), game.size()) != b.game_sha) return false;
    if (!b.settings_sha.empty() &&
        (!read_file(dir + "/settings.ini", settings) || sha_hex(settings.data(), settings.size()) != b.settings_sha))
        return false;
    for (auto& n : b.files) {
        File f{n, {}};
        if (!read_file(dir + "/" + n, f.data) || sha_hex(f.data.data(), f.data.size()).compare(0, 32, n, 0, 32)) return false;
        files.push_back(std::move(f));
    }
    err.clear();
    return true;
}

struct Working {
    Working() { title::begin_work(); }
    ~Working() { title::end_work(); }
};

// Cambia título e .ini juntos. Si algo falla vuelve a lo de antes; si se va la luz, queda anotado en pendiente.json.
bool apply(const std::vector<File>& files, const Bytes& game, const Bytes& settings, bool has_settings,
           const std::string& label, const std::string& tag, bool edited, const Say& say, std::string& err) {
    Working w;
    Status st = status();
    if (st.only_title && st.pending.empty()) { err = needs_nsp(); return false; }
    const bool fresh = st.folder.empty(); // la primera vez: todavía no hay ajustes que guardar
    if (fresh && !make_dirs(st.folder = std::string(kGames) + "/oot-test")) { err = tr_ui("No se pudo escribir en la SD.", "Could not write to the SD card."); return false; }
    if (title::running() == title::Game) { err = tr_ui("Zelda está abierto. Ciérralo desde el menú HOME.", "Close Zelda from the HOME Menu first."); return false; }
    std::string pend = data("pendiente.json"), id = st.pending;
    if (id.empty() && !fresh) {
        say(tr_ui("Guardando lo que tienes…", "Backing up your current version…"));
        if (!make_backup(st, id, err)) return false;
        if (!save_json(pend, {{"backup", id}})) { err = tr_ui("No se pudo escribir en la SD.", "Could not write to the SD card."); return false; }
    }
    say(tr_ui("Instalando…", "Installing…"));
    bool ok = files.empty() || title::install(files, err);
    // Los Personajes hechos aquí siguen en el menú al cambiar de versión.
    if (ok && !put_ini(st.folder, mods::ini(game, mods::have(st.folder), mods::extras(st.folder)), settings, has_settings)) {
        ok = false;
        err = tr_ui("No se pudieron escribir los ajustes.", "Could not save your settings.");
    }
    if (!ok && fresh) return false;
    if (!ok) {
        Backup b;
        std::vector<File> of;
        Bytes og, os;
        std::string e2;
        bool back = load_backup(id, b) && load_backup_files(b, of, og, os, e2) &&
                    (of.empty() || title::installed_cnmt() == b.cnmt || title::install(of, e2)) &&
                    put_ini(st.folder, og, os, !b.settings_sha.empty());
        if (back) unlink(pend.c_str());
        err += back ? tr_ui(" Dejé todo como estaba.", " GonDog restored your previous version.") : tr_ui(" Quedó a medias: abre la app otra vez para restaurar.", " Reopen GonDog to restore your previous version.");
        return false;
    }
    json j = {{"tag", tag}, {"label", label}, {"cnmt", title::installed_cnmt()}, {"edited", edited},
              {"game_sha", file_sha(st.folder + "/game.ini")}, {"settings_sha", file_sha(st.folder + "/settings.ini")}};
    save_json(data("estado.json"), j);
    unlink(pend.c_str());
    return true;
}
} // namespace

const char* needs_nsp() {
#ifdef GD_PC
    return tr_ui("Tienes el juego en un solo NSP. Actualízalo con GonDog en la consola: ahí no hay que copiar nada.", "Your copy of Zelda is packaged as a single NSP. Update it with GonDog on the console: nothing needs to be copied there.");
#else
    return tr_ui("Tienes el juego en un solo NSP, y esa versión no sabe leerlo: Zelda dejaría de abrir.", "Your copy of Zelda is packaged as a single NSP, and this build can’t load it.");
#endif
}

void trace(const char* step) {
    static bool first = true;
    std::string p = data("pasos.txt"), old = data("pasos-anterior.txt");
    if (first) {
        first = false;
        make_dirs(kData);
        unlink(old.c_str());
        rename(p.c_str(), old.c_str());
    }
    static const auto t0 = std::chrono::steady_clock::now();
    if (FILE* f = fopen(p.c_str(), "a")) {
        fprintf(f, "%6lld ms  %s\n",
                (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count(), step);
        fclose(f);
    }
}
bool exists(const std::string& p) {
    struct stat st;
    return stat(p.c_str(), &st) == 0;
}
bool fan_tool() {
#ifdef GD_PC
    const char* f = "atmosphere/contents/00FF0000B378D640/flags/boot2.flag";
#else
    const char* f = "sdmc:/atmosphere/contents/00FF0000B378D640/flags/boot2.flag";
#endif
    return exists(f) && !exists(data("aviso-ventilador.txt")) && write_file(data("aviso-ventilador.txt"), Bytes{1});
}
bool make_dirs(const std::string& p) {
    for (size_t i = p.find('/') + 1; i; i = p.find('/', i) + 1)
        mkdir(p.substr(0, i - 1).c_str(), 0777);
    mkdir(p.c_str(), 0777);
    return exists(p);
}
bool read_file(const std::string& p, Bytes& out) {
    out.clear();
    if (!cable::need(p)) return false;
    FILE* f = fopen(p.c_str(), "rb");
    if (!f) return false;
    uint8_t buf[16384];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.insert(out.end(), buf, buf + n);
    bool ok = !ferror(f);
    fclose(f);
    return ok;
}
bool write_file(const std::string& p, const Bytes& d) {
    std::string t = p + ".nuevo";
    FILE* f = fopen(t.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(d.data(), 1, d.size(), f) == d.size() && !fflush(f) && !fsync(fileno(f));
    ok = !fclose(f) && ok;
    Bytes back;
    ok = ok && read_file(t, back) && back == d;
    if (ok) {
        unlink(p.c_str()); // en la SD, rename no reemplaza
        ok = !rename(t.c_str(), p.c_str());
    } else {
        unlink(t.c_str());
    }
    return ok;
}
std::string sha_hex(const void* p, size_t n) {
    uint8_t h[32];
    title::sha256(p, n, h);
    char s[65];
    for (int i = 0; i < 32; i++) snprintf(s + i * 2, 3, "%02x", h[i]);
    return s;
}

bool parse_releases(const Bytes& b, std::vector<Release>& out, std::string& err) {
    out.clear();
    json j = json::parse(b.begin(), b.end(), nullptr, false);
    if (!j.is_array()) { err = tr_ui("GitHub respondió algo inesperado.", "GitHub returned an unexpected response."); return false; }
    for (auto& r : j) {
        if (!r.is_object() || r.value("draft", false)) continue;
        Release x;
        x.tag = str(r, "tag_name");
        x.name = str(r, "name");
        if (x.name.empty()) x.name = x.tag;
        size_t par = x.name.find(" (");
        if (par != std::string::npos) x.name.resize(par);
        x.date = str(r, "published_at").substr(0, 10);
        std::string all = str(r, "body"), body = all.substr(0, 400);
        x.notes = parse_notes(x.tag, all);
        x.old = body.find("Versión vieja") != std::string::npos || body.find("No la uses") != std::string::npos;
        if (!r.contains("assets") || !r["assets"].is_array()) continue;
        int nsps = 0;
        for (auto& a : r["assets"]) {
            if (!a.is_object()) continue;
            std::string n = str(a, "name"), dg = str(a, "digest");
            Asset s{str(a, "browser_download_url"), "", str(a, "updated_at"), 0};
            if (a.contains("size") && a["size"].is_number_unsigned()) s.size = a["size"].get<uint64_t>();
            if (dg.compare(0, 7, "sha256:") || dg.size() != 71 || s.url.compare(0, 19, "https://github.com/")) continue;
            s.sha = dg.substr(7);
            if (ends(n, "-un-solo-nsp.bin")) x.one = s; // no se llama .nsp: las apps de antes esperan uno solo
            else if (ends(n, ".nsp")) { x.nsp = s; nsps++; }
            else if (n == "game.ini") x.game = s;
            else if (n == "settings.ini") x.settings = s;
#if defined(GD_PC) && defined(_WIN32)
            else if (n == "GonDog-Windows.exe") x.app = s;
#elif defined(GD_PC)
            else if (n == "GonDog-Linux-x86_64.AppImage") x.app = s;
#else
            else if (n == "gondog.nro") x.app = s;
#endif
        }
        if (nsps == 1 && x.game && x.settings) out.push_back(x);
    }
    if (out.empty()) { err = tr_ui("No hay versiones publicadas.", "No releases are available yet."); return false; }
    return true;
}
const char* const kVersion =
#include "version.inc"
    ;
const char* const kBuilt =
#include "built.inc"
    ;
const Release* newest_app(const std::vector<Release>& v) {
    for (auto& r : v)
        if (r.app) return &r;
    return nullptr;
}
bool parse_people(const Bytes& b, std::vector<Person>& out) {
    json j = json::parse(b.begin(), b.end(), nullptr, false);
    if (!j.is_array()) return false;
    // gonplop trabaja en el proyecto aunque GitHub todavía no le cuente commits.
    out = {{"sthifen", "https://github.com/sthifen.png?size=96", 0, true}, {"gonplop", "https://github.com/gonplop.png?size=96", 0, true}};
    for (auto& p : j) {
        if (!p.is_object() || str(p, "login").empty()) continue;
        Person x{str(p, "login"), str(p, "avatar_url") + "&s=96", 0, false};
        if (p.contains("contributions") && p["contributions"].is_number_integer()) x.commits = p["contributions"].get<int>();
        bool known = false;
        for (auto& t : out)
            if (t.login == x.login) { t.commits = x.commits; known = true; }
        if (!known && x.avatar.compare(0, 8, "https://") == 0) out.push_back(x);
    }
    return true;
}

// Markdown de GitHub a texto: fuera adornos, enlaces y las secciones de instalar, que ya hace la app.
std::vector<Note> parse_notes(const std::string& tag, const std::string& body) {
    for (auto& k : kKnown)
        if (tag == k.tag && k.notes[0] && strcmp(k.notes, kOneNsp)) return {{'p', k.notes}};
    std::vector<Note> v;
    bool skip = false, para = false;
    auto clean = [](std::string s) {
        std::string o;
        for (size_t i = 0; i < s.size(); i++) {
            if (s[i] == '*' || s[i] == '`') continue;
            size_t m, e;
            if (s[i] == '[' && (m = s.find("](", i)) != std::string::npos && (e = s.find(')', m)) != std::string::npos) {
                s = s.substr(0, i) + s.substr(i + 1, m - i - 1) + s.substr(e + 1);
                i--;
                continue;
            }
            if (s[i] != '\r') o += s[i];
        }
        return o;
    };
    for (size_t p = 0; p < body.size();) {
        size_t q = std::min(body.find('\n', p), body.size());
        std::string l = body.substr(p, q - p);
        p = q + 1;
        while (!l.empty() && (l.back() == ' ' || l.back() == '\r')) l.pop_back();
        if (l.empty()) { para = false; continue; }
        if (l[0] == '>') continue; // los avisos: la app ya la marca como vieja
        size_t close = l.compare(0, 2, "**") ? std::string::npos : l.find("**", 2);
        bool bold_head = close != std::string::npos && (close + 2 == l.size() || l[close + 2] == ' ') && l.back() != '.' &&
                         (close + 2 == l.size() || l[close + 3] == '(') && l.size() < 80;
        if (l[0] == '#' || bold_head) {
            std::string h = clean(l.substr(l.find_first_not_of("# ") == std::string::npos ? 0 : l.find_first_not_of("# ")));
            skip = false;
            for (const char* w : {tr_ui("Instalar", "Install"), "Variantes", "Opcional"}) skip = skip || h.compare(0, strlen(w), w) == 0;
            if (!skip) v.push_back({'h', h});
            para = false;
            continue;
        }
        if (skip) continue;
        if (isdigit((unsigned char)l[0]) && l.find(". ") < 3) continue; // pasos
        if (!l.compare(0, 2, "- ")) { v.push_back({'-', clean(l.substr(2))}); para = false; }
        else if (para) v.back().text += " " + clean(l);
        else { v.push_back({'p', clean(l)}); para = true; }
    }
    return v;
}

bool newer(const std::string& tag, const std::string& than) {
    auto num = [](const std::string& s) { const size_t i = s.find_first_of("0123456789"); return i == std::string::npos ? -1 : atoi(s.c_str() + i); };
    return num(tag) < 0 || num(than) < 0 ? tag != than : num(tag) > num(than);
}
const Release* newest(const std::vector<Release>& v) {
    for (auto& r : v)
        if (!r.old) return &r;
    return nullptr;
}

bool parse_nsp(const Bytes& d, std::vector<File>& out, std::string& err) {
    out.clear();
    err = tr_ui("El NSP descargado no es válido.", "The downloaded NSP is invalid.");
    auto u32 = [&](size_t o) { uint32_t v; memcpy(&v, &d[o], 4); return v; };
    auto u64 = [&](size_t o) { uint64_t v; memcpy(&v, &d[o], 8); return v; };
    if (d.size() < 16 || memcmp(d.data(), "PFS0", 4)) return false;
    uint64_t n = u32(4), names = u32(8), st = 16 + n * 24, base = st + names;
    if (n < 1 || n > 16 || names > 4096 || base > d.size()) return false;
    int cnmts = 0;
    for (uint64_t i = 0; i < n; i++) {
        uint64_t off = u64(16 + i * 24), size = u64(24 + i * 24), no = u32(32 + i * 24);
        if (no >= names || size > d.size() - base || off > d.size() - base - size) return false;
        const char* s = (const char*)&d[st + no];
        std::string name(s, strnlen(s, names - no));
        if (!ends(name, ".nca")) continue;
        if (!plain_name(name) || name.size() < 36 || name.find_first_not_of("0123456789abcdef") < 32) return false;
        File f{name, Bytes(d.begin() + base + off, d.begin() + base + off + size)};
        if (sha_hex(f.data.data(), size).compare(0, 32, name, 0, 32)) return false;
        cnmts += ends(name, ".cnmt.nca");
        out.push_back(std::move(f));
    }
    if (cnmts != 1) return false;
    err.clear();
    return true;
}

// Los packs comprimidos (O2NSHPK2) llegaron con Ounce2NX 0.1.7; nuestro runtime parte de la 0.1.6.1.
std::string new_pack(const std::string& folder) {
    std::vector<std::string> names = {"shaders.pack", "shaders.fix.pack"};
    for (int i = 1; i < 8; i++) names.push_back("shaders." + std::to_string(i) + ".pack");
    for (auto& n : names) {
        char m[8] = {0};
        cable::need(folder + "/" + n, 0, 8);
        FILE* f = fopen((folder + "/" + n).c_str(), "rb");
        if (!f) continue;
        bool newer = fread(m, 1, 8, f) == 8 && !memcmp(m, "O2NSHPK", 7) && m[7] > '1';
        fclose(f);
        if (newer) return n;
    }
    return "";
}

bool update_ini(const std::string& folder) {
    std::string p = folder + "/game.ini";
    Bytes old;
    if (!read_file(p, old)) return false;
    Bytes now = mods::ini(old, mods::have(folder), mods::extras(folder));
    if (now == old) return true;
    std::string was = sha_hex(old.data(), old.size());
    if (!write_file(p, now)) return false;
    json e; // sigue siendo la misma versión, no «ajustes propios»
    if (load_json(data("estado.json"), e) && str(e, "game_sha") == was) {
        e["game_sha"] = sha_hex(now.data(), now.size());
        save_json(data("estado.json"), e);
    }
    return true;
}

// La misma regla que el NSP (src/common/dump.c): la actualización de número más alto que tenga exefs/main; si no, la base.
const uint8_t kGameMain[16] = {0xe0, 0xf3, 0xcc, 0xfa, 0xf5, 0x00, 0x65, 0xae, 0x4e, 0xa0, 0x1e, 0xb5, 0xae, 0xb1, 0x3b, 0x1a};
GameCopy game_copy(const std::string& folder) {
    GameCopy g;
    std::string path;
    if (const std::string t = title::reading(); !t.empty()) { path = t + "/updates/" + std::to_string(kGameUpdate) + "/exefs/main"; g.update = kGameUpdate; }
    else if (folder.empty()) return g;
    if (DIR* d = path.empty() ? opendir((folder + "/updates").c_str()) : nullptr) {
        while (dirent* e = readdir(d)) {
            std::string n = e->d_name;
            if (n.empty() || n.size() > 10 || n.find_first_not_of("0123456789") != std::string::npos) continue;
            unsigned long long v = strtoull(n.c_str(), nullptr, 10);
            std::string p = folder + "/updates/" + n + "/exefs/main";
            if (v > 0xffffffffull || (!path.empty() && v <= g.update) || !exists(p)) continue;
            path = p;
            g.update = (unsigned)v;
        }
        closedir(d);
    }
    for (const char* p : {"/base/exefs/main", "/exefs/main"})
        if (path.empty() && exists(folder + p)) path = folder + p;
    if (path.empty()) return g;
    g.exefs = path.substr(0, path.rfind('/') + 1);
    uint8_t h[0x50] = {0};
    FILE* f = fopen(path.c_str(), "rb");
    bool ok = f && fread(h, 1, sizeof(h), f) == sizeof(h) && !memcmp(h, "NSO0", 4);
    if (f) fclose(f);
    if (!ok) { g.state = GameCopy::Broken; return g; }
    char t[3];
    for (int i = 0; i < 16; i++) { snprintf(t, sizeof(t), "%02x", h[0x40 + i]); g.id += t; }
    g.state = memcmp(h + 0x40, kGameMain, 16) ? GameCopy::Other : GameCopy::Good;
    return g;
}

void accept_change() {
    std::string dir = find_folder();
    save_json(data("estado.json"), {{"tag", ""}, {"label", status().label}, {"cnmt", title::installed_cnmt()}, {"edited", false},
                                    {"game_sha", file_sha(dir + "/game.ini")}, {"settings_sha", file_sha(dir + "/settings.ini")}});
}

const char* const kUnknown = "Versión sin reconocer";
static const Known* known(const std::string& cnmt) {
    for (auto& k : kKnown)
        if (cnmt == k.cnmt) return &k;
    return nullptr;
}
// El nombre del .cnmt.nca está en la cabecera del NSP: bastan sus primeros bytes.
static std::string nsp_cnmt(const Bytes& d) {
    if (d.size() < 16 || memcmp(d.data(), "PFS0", 4)) return "";
    uint32_t n, len;
    memcpy(&n, &d[4], 4);
    memcpy(&len, &d[8], 4);
    if (n > 64 || len > 8192 || 16 + 24ull * n + len > d.size()) return "";
    std::string t((const char*)&d[16 + 24 * n], len);
    size_t p = t.find(".cnmt.nca");
    return p == std::string::npos || p < 32 ? "" : t.substr(p - 32, 32);
}
void recognize(const std::vector<Release>& rel, const std::atomic<bool>& cancel) {
    const std::string cnmt = title::installed_cnmt();
    json seen;
    load_json(data("vistas.json"), seen);
    if (cnmt.empty() || known(cnmt) || seen.contains(cnmt)) return;
    trace("buscar la version entre las publicadas");
    for (auto& r : rel) {
        if (cancel) return;
        HttpResult h = http_get(r.nsp.url, &cancel, 20, 4096);
        if (!h.ok || nsp_cnmt(h.body) != cnmt) continue;
        if (!seen.is_object()) seen = json::object();
        seen[cnmt] = {{"tag", r.tag}, {"label", r.name}};
        save_json(data("vistas.json"), seen);
        return;
    }
}

Status status() {
    Status s;
    s.folder = find_folder();
    if (!s.folder.empty()) s.new_pack = new_pack(s.folder);
    s.new_packs = !s.new_pack.empty();
    std::string cnmt = title::installed_cnmt();
    s.installed = !cnmt.empty();
    json j;
    if (load_json(data("pendiente.json"), j)) s.pending = str(j, "backup");
    if (!s.installed) { title::read_data(false); s.game = game_copy(s.folder); s.label = "Sin instalar"; return s; }
    const Known* const kn = known(cnmt);
    json seen;
    if (!kn && load_json(data("vistas.json"), seen) && seen.contains(cnmt)) s.behind = newer(kZones, str(seen[cnmt], "tag"));
    if (kn) s.behind = !strncmp(kn->name, "EVT", 3) || newer(kZones, kn->name); // las EVT son las primeras, con su propia cuenta
    bool from = false;
    if (title::has_data(1)) {
        const bool one = kn && !strcmp(kn->notes, kOneNsp), card = diet::on_card(s.folder), now = one && !s.behind;
        // Sin carpetas, el juego se lee del NSP y solo hace falta un programa que sepa hacerlo: no se copia nada.
        Bytes own;
        const std::string x = now ? title::extra_root() : "";
        if (!x.empty()) read_file(x + "/build.txt", own);
        from = kn && (now ? std::string(own.begin(), own.end()).compare(0, 16, kOneBuild) != 0 : !card) && core::exists(title::data_root() + "/romfs.img");
        if (from && !one) s.behind = true; // el de carpetas no lo encontraría
        // Uno viejo con el juego también en carpetas se atiende por las carpetas: de ahí va a leer la versión nueva.
        const bool reads = !from && (!kn || one);
        s.title_data = reads && !(s.behind && card);
        s.only_title = reads && !card;
    }
    s.from_title = from;
    title::read_data(from);
    s.game = game_copy(s.folder);
    json e;
    // Lo que quedó anotado sin reconocer se vuelve a mirar: puede que ahora sí esté en la lista.
    const bool same = load_json(data("estado.json"), e) && str(e, "cnmt") == cnmt;
    const bool vague = str(e, "label") == kUnknown || str(e, "label") == "Otra versión";
    if (same && !vague) {
        s.label = str(e, "label");
        s.tag = str(e, "tag");
        s.edited = e.value("edited", false) || file_sha(s.folder + "/game.ini") != str(e, "game_sha") ||
                   file_sha(s.folder + "/settings.ini") != str(e, "settings_sha");
        return s;
    }
    s.label = kUnknown;
    if (kn) { s.label = kn->name; s.tag = kn->tag; }
    else if (seen.is_object() && seen.contains(cnmt)) { s.label = str(seen[cnmt], "label"); s.tag = str(seen[cnmt], "tag"); }
    if (s.title_data) { // no es un cambio de otro programa: así se instala
        if (s.label == kUnknown) s.label = "Zelda en un NSP";
        return s;
    }
    if (!s.tag.empty() || same || vague) return s; // «vague»: antes tampoco se sabía cuál era
    s.was = str(e, "label");
    s.was_tag = str(e, "tag");
    return s;
}

std::vector<Backup> backups() {
    std::vector<Backup> v;
    if (DIR* d = opendir(data("respaldos").c_str())) {
        while (dirent* e = readdir(d)) {
            Backup b;
            if (load_backup(e->d_name, b)) v.push_back(b);
        }
        closedir(d);
    }
    std::sort(v.begin(), v.end(), [](const Backup& a, const Backup& b) { return a.id > b.id; });
    return v;
}

bool download(const Asset& a, Bytes& out, const std::atomic<bool>& cancel, std::string& err) {
    HttpResult r = http_get(a.url, &cancel, 300);
    if (!r.ok) { err = r.error; return false; }
    if ((a.size && r.body.size() != a.size) || sha_hex(r.body.data(), r.body.size()) != a.sha) {
        err = tr_ui("La descarga llegó dañada. Intenta otra vez.", "The download is corrupted. Try downloading it again.");
        return false;
    }
    out = std::move(r.body);
    return true;
}

bool install_release(const Release& r, const std::atomic<bool>& cancel, const Say& say, std::string& err) {
    Bytes nsp, game, settings;
    std::vector<File> files;
    const Asset& program = status().from_title ? r.one : r.nsp;
    if (!program) { err = needs_nsp(); return false; }
    say(tr_ui("Descargando ", "Downloading ") + gd_label(r.name) + "…");
    if (!download(r.game, game, cancel, err) || !download(r.settings, settings, cancel, err) ||
        !download(program, nsp, cancel, err) || !parse_nsp(nsp, files, err))
        return false;
    if (cancel) { err = tr_ui("Cancelado.", "Canceled."); return false; }
    return apply(files, game, settings, true, r.name, r.tag, false, say, err);
}

bool restore(const std::string& id, const Say& say, std::string& err) {
    Backup b;
    std::vector<File> files;
    Bytes game, settings;
    if (!load_backup(id, b)) { err = tr_ui("No encuentro ese respaldo.", "GonDog couldn’t find that backup."); return false; }
    if (!load_backup_files(b, files, game, settings, err)) return false;
    // La etiqueta ya dice si tenía ajustes propios: no repetirla.
    std::string label = b.label;
    const std::string own = " (ajustes propios)";
    bool edited = ends(label, own.c_str());
    if (edited) label.resize(label.size() - own.size());
    return apply(files, game, settings, !b.settings_sha.empty(), label, b.tag, edited, say, err);
}
} // namespace core

namespace title {
static std::atomic<bool> g_data{false};
void read_data(bool yes) { g_data = yes; }
std::string reading() { return g_data ? data_root() : ""; }
} // namespace title
