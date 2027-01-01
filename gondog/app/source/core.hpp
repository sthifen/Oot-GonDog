#pragma once
// Versiones, respaldos e instalación. Sin nada de pantalla: se prueba en la PC (test/).
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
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
#ifdef GONDOG_PC // el programa de PC (pc/): se para en la raíz de la tarjeta
constexpr const char* kData = "switch/gondog";
constexpr const char* kGames = "switch/ounce2nx/games";
#else
constexpr const char* kData = "sdmc:/switch/gondog";
constexpr const char* kGames = "sdmc:/switch/ounce2nx/games";
#endif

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
    Asset one; // el mismo programa, para quien tiene el juego en un solo NSP
};
// Solo las que traen NSP, game.ini y settings.ini con su huella. Orden de GitHub: la más nueva primero.
bool parse_releases(const Bytes& json, std::vector<Release>& out, std::string& err);
const Release* newest(const std::vector<Release>& v);
bool newer(const std::string& tag, const std::string& than); // por el número: prueba202 es más nueva que prueba130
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
// La copia del juego que arrancaría el NSP. Los parches son para una sola versión (kGameUpdate).
constexpr unsigned kGameUpdate = 131072;
struct GameCopy {
    enum State { Missing, Good, Other, Broken } state = Missing;
    unsigned update = 0;      // 0: el juego sin actualizar
    std::string id;           // de su exefs/main
    std::string exefs; // de dónde arranca: su carpeta
};
extern const uint8_t kGameMain[16]; // id de exefs/main de esa versión
GameCopy game_copy(const std::string& game_folder);

struct Status {
    GameCopy game;
    std::string folder;       // carpeta del juego; "" si no está
    std::string label, tag;   // versión instalada
    bool installed = false;   // el título está en el HOME
    bool edited = false;      // los .ini no son los de esa versión
    std::string was, was_tag; // la que puso esta app, si otro programa la cambió
    bool title_data = false;  // el juego entero viene en el título (un solo NSP) y es de ahí de donde lee
    bool from_title = false;  // lee el juego del NSP, pero sus shaders, ajustes y adicionales se hacen en la SD
    bool only_title = false;  // y no hay otra copia en carpetas: una versión que no sepa leerlo no abriría
    bool behind = false;      // el programa es anterior a la 202, diga lo que diga game.ini: con ajustes más nuevos que él no abre
    std::string new_pack;     // cuál archivo
    bool new_packs = false;   // shaders hechos con Ounce2NX 0.1.7 o posterior: este port no los lee
    std::string pending;      // respaldo de un cambio que quedó a medias
};
Status status();
extern const char* const kUnknown; // etiqueta de una versión que no está en la lista ni publicada
// La lista de versiones va dentro de la app: una publicada después no estaría. Se busca entre las de GitHub y se recuerda.
void recognize(const std::vector<Release>& rel, const std::atomic<bool>& cancel);
const char* needs_nsp(); // por qué no se cambia de versión con only_title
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
bool fan_tool(); // NX-FanControl encendido: cierra Zelda al abrirlo. Sí, una sola vez
bool make_dirs(const std::string& path);
bool update_ini(const std::string& folder); // pone o quita la sección Personaje según lo que haya en mods/
} // namespace core

// Número de versión de la app (VERSION).
namespace core { extern const char* const kVersion; }

// El título instalado en la consola (title_switch.cpp) o uno de mentira en la PC (title_pc.cpp).
namespace title {
void sha256(const void* p, size_t n, uint8_t out[32]);
std::string installed_cnmt(); // id del .cnmt.nca, "" si no está
std::string data_root();   // ese juego como carpeta, solo para leer; "" si no se puede
std::string extra_root();  // y los shaders y adicionales que trae, con su build.txt: de qué programa son
void read_data(bool yes);  // lo decide core::status()
std::string reading();     // data_root() si el juego instalado lee de ahí; si no, ""
bool has_data(int which); // contenido adicional del NSP único: 1 el juego, 2 shaders, ajustes y adicionales
enum Running { No, Game, Self }; // Self: esta app se abrió desde el icono del juego
Running running();
bool read(std::vector<core::File>& out, std::string& err);
// Pone estos archivos en lugar de los actuales. Si falla, deja lo que había.
bool install(const std::vector<core::File>& files, std::string& err);
void begin_work(); // sin suspensión ni cierre mientras se escribe
void end_work();
} // namespace title

extern "C" {
#include "o2n/texdiet.h"
}
// Compresión de texturas (o2n/texdiet.h) sobre la imagen del juego en la SD.
namespace diet {
// Sube este número cuando cambie lo que hace la compresión: quien ya comprimió verá «Actualizar».
// 1 texturas; 2 además la luz precalculada de los exteriores.
constexpr int kRecipe = 2;
// La imagen del juego, solo para leer (rapidos.cpp).
void* image_open(const std::string& game_folder); // nullptr si no hay imagen
bool image_read(void* image, uint64_t off, void* b, size_t n);
void image_close(void* image);
bool found(); // ya venían recortadas de otra herramienta: se reconoció por las texturas mismas
enum State { Unknown, NoImage, NotNeeded, Ready, Halfway, Done, Outdated, InTitle, Mixed }; // Mixed: partes de antes y de después de comprimir, revueltas
State check(const std::string& game_folder);
struct Opened { const O2nDietIo* io = nullptr; std::vector<uint64_t> parts; virtual ~Opened() {} };
std::string image_dir(const std::string& game); // la que el juego leería: updates/N, base o la raíz; "" si no hay
bool on_card(const std::string& game_folder); // hay imagen en la SD
std::shared_ptr<Opened> open_image(const std::string& game_folder); // nullptr si no está
std::shared_ptr<Opened> open_parts(const std::string& image_folder); // la carpeta con 0, 1, 2…; solo para leer
uint32_t limit(const std::string& game_folder);                     // texture_size
struct Result {
    int rc = -1; // 0 lista, 1 en pausa, -1 error
    uint32_t cut = 0, lights = 0, lights_left = 0;
    uint64_t before = 0, after = 0;
    std::string err;
};
// Mixed: anota otra vez lo que ocupa cada archivo, leído de los datos mismos. No toca los datos. rc como run().
Result repair(const std::string& game_folder, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total, const std::atomic<bool>& stop);
Result run(const std::string& game_folder, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total,
           const std::atomic<bool>& stop);
// Mixed: anota otra vez lo que ocupa cada archivo, leído de los datos mismos. No toca los datos. rc como run().
Result repair(const std::string& game_folder, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total, const std::atomic<bool>& stop);
} // namespace diet

// Personaje: Malon, texturas completas y suelo nítido (mods.cpp).
namespace mods {
enum : unsigned { Malon = 1, Hd = 2, Floor = 4 };
struct Info {
    bool image = false;     // está la imagen del juego, y sin nada a medias
    bool version = false;   // el NSP instalado sabe usarlos
    bool shaders = false;   // y es de la Prueba 202 o más nueva: los shaders rápidos de ahora son para ella
    bool originals = false; // las texturas de la SD están sin comprimir: se pueden hacer Hd y Floor
    bool fresh = true;      // hechos sobre la tabla de tamaños que tiene el juego ahora
    bool listed = true;     // salen en el menú del juego
    bool keys = false;      // está shaders.prekey
    bool inside = false;    // Hd y Floor vienen en el NSP instalado y se copian de ahí
    bool trees_here = false; // y los enteros ya están en algún lado de la consola: se ponen sin preguntar
    bool trees = false;     // al preparar la imagen en la PC se recortaron los árboles, y siguen así
    unsigned have = 0;
};
unsigned have(const std::string& game_folder);
Info check(const std::string& game_folder, diet::State d);
bool ini_ok(const core::Bytes& game_ini);
// Un mod que trajo la persona: mods/<id>.pack y su nombre en mods/<id>.txt. Los de Modelo cambian a Link y se usa uno a la
// vez; los extra (espadas, escudos, enemigos…) van todos juntos, se elija el Link que se elija.
struct Extra {
    std::string id, name;
    uint64_t size = 0;
    bool extra = false;
    int page = 0;       // el de GameBanana, si GonDog lo bajó
    bool off = false;   // de Extras, apagado desde GonDog: no va en game.ini
    bool on = false;    // se verá al abrir el juego, contando lo elegido en su menú
    bool fixed = false; // del juego o de Adicionales: no se quita desde Mods
};
std::vector<Extra> extras(const std::string& game_folder);
std::vector<Extra> shelf(const std::string& game_folder); // esos, y con ellos el Link del juego y Malon
std::string use(const std::string& game_folder, const std::string& id, bool on); // ponerlo o apagarlo; "" si salió bien
core::Bytes ini(const core::Bytes& game_ini, unsigned have, const std::vector<Extra>& own = {});
std::string reseal(const std::string& game_folder); // después de comprimir; "" si salió bien
struct Result {
    int rc = -1; // 0 listo, 1 en pausa, -1 error
    unsigned have = 0;
    std::string err;
};
// originals: la imagen sin comprimir, cuando la del juego ya lo está (vacío = la del juego).
Result run(const std::string& game_folder, diet::State d, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total,
           const std::atomic<bool>& stop, std::shared_ptr<diet::Opened> originals = nullptr);
// Un mod como se descarga (.zip, .rar, .7z): solo se usan los archivos de Model y Tex que el juego ya tiene.
struct Added {
    std::string id, err;    // err: "" si quedó puesto
    uint32_t files = 0, left = 0; // los que se usan, y los que traía de otras carpetas
    bool extra = false;           // quedó en Extras, no en Modelo
};
enum class Kind { Any, Model, Extra }; // Any: según lo que cambie
// Los árboles y setos que la herramienta de PC deja en un par de triángulos: su archivo original, de la copia de cada quien.
struct Tree { const char* file; uint32_t size; }; // en Model/, y lo que pesa el original
extern const Tree kTrees[];
extern const size_t kTreesCount;
constexpr int kTreesPage = 1; // el «número de página» con que se anotan
Added add(const std::string& game_folder, const std::string& archive, const std::string& name, std::atomic<uint64_t>& done, const std::atomic<bool>& stop, Kind kind = Kind::Any, int page = 0);
// Los árboles enteros: de otra carpeta de juego de la SD, del NSP instalado o, con dir, de un romfs suelto.
Added add_trees(const std::string& game, const std::string& name, const std::atomic<bool>& stop, const std::string& dir = "");
bool remove(const std::string& game_folder, const std::string& id);
// shaders.prekey: dónde está cada shader en los archivos del juego y con qué nombre lo busca el NSP. Con ella el juego
// suelta al cargar el código que no usa, unos 250 MB. Se hace aquí con la copia de cada quien. "" si salió bien.
bool keyed(const std::string& game_folder);
std::string key_shaders(const std::string& game_folder, std::atomic<uint64_t>& done, std::atomic<uint64_t>& total, const std::atomic<bool>& stop);
} // namespace mods
