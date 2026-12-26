#pragma once
// Versiones, respaldos e instalación. Sin nada de pantalla: se prueba en la PC (test/).
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>


namespace core {
using Bytes = std::vector<uint8_t>;
constexpr uint64_t kTitleId = 0x01003b3f305ea000ULL;
constexpr const char* kReleases = "https://api.github.com/repos/sthifen/Oot-GonDog/releases?per_page=30";
// Copia de la lista en nuestra página: GitHub solo deja 60 consultas por hora por IP (da 403) y hay redes que comparten IP.
constexpr const char* kReleasesCopy = "https://sthifen.github.io/Oot-GonDog/releases.json";
constexpr const char* kPeople = "https://api.github.com/repos/sthifen/Oot-GonDog/contributors?per_page=50";
constexpr const char* kRepo = "https://github.com/sthifen/Oot-GonDog";
constexpr const char* kData = "sdmc:/switch/gondog";
constexpr const char* kGames = "sdmc:/switch/ounce2nx/games";

struct Asset {
    std::string url, sha; // sha256 en hexadecimal
    std::string when;     // cuándo se subió, "2026-12-24T19:40:00Z"
    uint64_t size = 0;
    explicit operator bool() const { return !url.empty(); }
};
struct Note {
    char kind; // 'p' párrafo, 'h' título, '-' punto de lista
    std::string text;
};
std::vector<Note> parse_notes(const std::string& tag, const std::string& body);
struct Release {
    std::string tag, name, date;
    std::vector<Note> notes; // qué trae, sin las instrucciones de instalar
    bool old = false; // el autor avisa que ya no se use
    Asset nsp, game, settings, app;
};
// Solo las que traen NSP, game.ini y settings.ini con su huella. Orden de GitHub: la más nueva primero.
bool parse_releases(const Bytes& json, std::vector<Release>& out, std::string& err);
const Release* newest(const std::vector<Release>& v);
extern const char* const kBuilt; // cuándo se compiló esta app, en el mismo formato
const Release* newest_app(const std::vector<Release>& v); // la más nueva que trae gondog.nro

struct Person {
    std::string login, avatar;
    int commits = 0;
    bool team = false; // de Oot-GonDog; el resto viene de Ounce2NX, la base
};
bool parse_people(const Bytes& json, std::vector<Person>& out);

struct File {
    std::string name;
    Bytes data;
};
// Separa un NSP y comprueba cada archivo contra su nombre (su propia huella).
bool parse_nsp(const Bytes& nsp, std::vector<File>& out, std::string& err);

struct Backup {
    std::string id, label, tag, cnmt, game_sha, settings_sha;
    std::vector<std::string> files; // del título
};
struct Status {
    std::string folder;       // carpeta del juego; "" si no está
    std::string label, tag;   // versión instalada
    bool installed = false;   // el título está en el HOME
    bool edited = false;      // los .ini no son los de esa versión
    std::string was, was_tag; // la que puso esta app, si otro programa la cambió
    bool new_packs = false;   // shaders hechos con Ounce2NX 0.1.7 o posterior: este port no los lee
    std::string pending;      // respaldo de un cambio que quedó a medias
};
Status status();
void accept_change(); // dejar lo que puso el otro programa y no volver a preguntar
std::vector<Backup> backups(); // el más nuevo primero

using Say = std::function<void(const std::string&)>;
bool download(const Asset& a, Bytes& out, const std::atomic<bool>& cancel, std::string& err);
bool install_release(const Release& r, const std::atomic<bool>& cancel, const Say& say, std::string& err);
bool restore(const std::string& backup_id, const Say& say, std::string& err);

void trace(const char* step); // último paso, en gondog/pasos.txt: dice dónde se quedó si se cuelga
std::string sha_hex(const void* p, size_t n);
bool read_file(const std::string& path, Bytes& out);
bool write_file(const std::string& path, const Bytes& data); // entera y comprobada, o no cambia
bool exists(const std::string& path);
bool make_dirs(const std::string& path);
} // namespace core

// Número de versión de la app (VERSION).
namespace core { extern const char* const kVersion; }

// El título instalado en la consola (title_switch.cpp) o uno de mentira en la PC (title_pc.cpp).
namespace title {
void sha256(const void* p, size_t n, uint8_t out[32]);
std::string installed_cnmt(); // id del .cnmt.nca, "" si no está
enum Running { No, Game, Self }; // Self: esta app se abrió desde el icono del juego
Running running();
bool read(std::vector<core::File>& out, std::string& err);
// Pone estos archivos en lugar de los actuales. Si falla, deja lo que había.
bool install(const std::vector<core::File>& files, std::string& err);
void begin_work(); // sin suspensión ni cierre mientras se escribe
void end_work();
} // namespace title

// Compresión de texturas (o2n/texdiet.h) sobre la imagen del juego en la SD.
namespace diet {
// Sube este número cuando cambie lo que hace la compresión: quien ya comprimió verá «Actualizar».
// 1 texturas; 2 además la luz precalculada de los exteriores.
constexpr int kRecipe = 2;
bool found(); // ya venían recortadas de otra herramienta: se reconoció por las texturas mismas
enum State { Unknown, NoImage, NotNeeded, Ready, Halfway, Done, Outdated };
State check(const std::string& game_folder);
struct Result {
    int rc = -1; // 0 lista, 1 en pausa, -1 error
    uint32_t cut = 0, lights = 0, lights_left = 0;
    uint64_t before = 0, after = 0;
    std::string err;
};
Result run(const std::string& game_folder, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total,
           const std::atomic<bool>& stop);
} // namespace diet
