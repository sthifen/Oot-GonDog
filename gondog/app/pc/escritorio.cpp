// Lo que GonDog le pide al escritorio: elegir archivos, abrir una página, cuánta memoria hay, dónde guardar.
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "core.hpp"
#include "language.hpp"
#include "pc.hpp"

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
extern "C" char** environ;
#endif

struct Recurso { const char* nombre; const unsigned char *a, *z; };
extern "C" const Recurso kRecursos[];
extern "C" const unsigned kRecursosN;

namespace gdpc {
std::vector<uint8_t> recurso(const std::string& n) {
    for (unsigned i = 0; i < kRecursosN; i++) if (n == kRecursos[i].nombre) return {kRecursos[i].a, kRecursos[i].z};
    return {};
}
bool hay_recurso(const std::string& n) { for (unsigned i = 0; i < kRecursosN; i++) if (n == kRecursos[i].nombre) return true; return false; }

static std::mutex sm;
static std::string suelto;
void pon_soltado(const std::string& p) { std::lock_guard<std::mutex> l(sm); suelto = p; }
bool soltado(std::string& p) { std::lock_guard<std::mutex> l(sm); p.swap(suelto); suelto.clear(); return !p.empty(); }

static bool es_tarjeta(const std::string& d) {
    struct stat s;
    auto hay = [&](const char* n) { return !stat((d + "/" + n).c_str(), &s) && S_ISDIR(s.st_mode); };
    return hay("switch") && (hay("atmosphere") || hay("Nintendo") || hay("switch/ounce2nx") || hay("bootloader"));
}

#ifdef _WIN32
static std::wstring w(const std::string& s) { std::wstring o(MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0), 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, o.data(), (int)o.size()); o.pop_back(); return o; }
static std::string u(const wchar_t* s) { std::string o(WideCharToMultiByte(CP_UTF8, 0, s, -1, nullptr, 0, nullptr, nullptr), 0); WideCharToMultiByte(CP_UTF8, 0, s, -1, o.data(), (int)o.size(), nullptr, nullptr); o.pop_back(); return o; }
uint64_t free_ram() {
    if (const char* e = getenv("GONDOG_RAM")) return strtoull(e, nullptr, 10) << 20; // pruebas

    MEMORYSTATUSEX m = {};
    m.dwLength = sizeof(m);
    GlobalMemoryStatusEx(&m);
    return std::min<uint64_t>(m.ullAvailPhys, m.ullAvailPageFile) * 8 / 10;
}
void abre_web(const std::string& url) { ShellExecuteW(nullptr, L"open", w(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
void abre_carpeta(const std::string& d) { ShellExecuteW(nullptr, L"explore", w(d).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }
static std::string elige(const std::string& t, bool carpeta) {
    if (const char* e = getenv(carpeta ? "GONDOG_CARPETA" : "GONDOG_ARCHIVO")) return e; // para probar
    std::string r;
    const bool co = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
    IFileOpenDialog* d = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_IFileOpenDialog, (void**)&d))) {
        DWORD o = 0;
        d->GetOptions(&o);
        d->SetOptions(o | FOS_FORCEFILESYSTEM | (carpeta ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
        d->SetTitle(w(t).c_str());
        IShellItem* i = nullptr;
        PWSTR p = nullptr;
        if (SUCCEEDED(d->Show(GetActiveWindow())) && SUCCEEDED(d->GetResult(&i))) {
            if (SUCCEEDED(i->GetDisplayName(SIGDN_FILESYSPATH, &p))) { r = u(p); CoTaskMemFree(p); }
            i->Release();
        }
        d->Release();
    }
    if (co) CoUninitialize();
    std::replace(r.begin(), r.end(), '\\', '/');
    return r;
}
std::string casa() {
    if (const char* e = getenv("GONDOG_CASA")) { core::make_dirs(e); return e; } // pruebas
    PWSTR p = nullptr;
    std::string r = ".";
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p))) r = u(p);
    CoTaskMemFree(p);
    std::replace(r.begin(), r.end(), '\\', '/');
    r += "/GonDog";
    core::make_dirs(r);
    return r;
}
std::vector<std::string> tarjetas() {
    std::vector<std::string> v;
    const DWORD q = GetLogicalDrives();
    const UINT antes = SetErrorMode(SEM_FAILCRITICALERRORS);
    for (int i = 2; i < 26; i++) {
        if (!(q >> i & 1)) continue;
        const std::string d = std::string(1, (char)('A' + i)) + ":";
        if (GetDriveTypeA((d + "\\").c_str()) != DRIVE_REMOTE && es_tarjeta(d + "/.")) v.push_back(d + "/");
    }
    SetErrorMode(antes);
    return v;
}
#else
uint64_t free_ram() {
    if (const char* e = getenv("GONDOG_RAM")) return strtoull(e, nullptr, 10) << 20; // pruebas
    uint64_t kb = 0;
    if (FILE* f = fopen("/proc/meminfo", "r")) {
        char b[128];
        while (fgets(b, sizeof(b), f)) if (sscanf(b, "MemAvailable: %llu", (unsigned long long*)&kb) == 1) break;
        fclose(f);
    }
    return kb * 1024 * 8 / 10;
}
// Corre un programa del sistema; si pide, devuelve lo que escribió. -1 si no existe.
static int corre(std::vector<std::string> a, std::string* sale) {
    int p[2] = {-1, -1};
    if (sale && pipe2(p, O_CLOEXEC)) return -1;
    std::vector<char*> v;
    for (auto& s : a) v.push_back(s.data());
    v.push_back(nullptr);
    posix_spawn_file_actions_t f;
    posix_spawn_file_actions_init(&f);
    posix_spawn_file_actions_addopen(&f, 2, "/dev/null", O_WRONLY, 0);
    if (sale) posix_spawn_file_actions_adddup2(&f, p[1], 1);
    else posix_spawn_file_actions_addopen(&f, 1, "/dev/null", O_WRONLY, 0);
    pid_t k;
    const int rc = posix_spawnp(&k, v[0], &f, nullptr, v.data(), environ);
    posix_spawn_file_actions_destroy(&f);
    if (sale) close(p[1]);
    if (rc) { if (sale) close(p[0]); return -1; }
    if (sale) {
        char b[4096];
        ssize_t n;
        while ((n = read(p[0], b, sizeof(b))) > 0) sale->append(b, n);
        close(p[0]);
    }
    int st = 0;
    waitpid(k, &st, 0);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}
void abre_web(const std::string& url) { corre({"xdg-open", url}, nullptr); }
void abre_carpeta(const std::string& d) { corre({"xdg-open", d}, nullptr); }
static std::string elige(const std::string& t, bool carpeta) {
    if (const char* e = getenv(carpeta ? "GONDOG_CARPETA" : "GONDOG_ARCHIVO")) return e; // para probar
    const char* h = getenv("HOME");
    const std::string casa = h ? h : "/";
    const char* de = getenv("XDG_CURRENT_DESKTOP");
    std::vector<std::string> z = {"zenity", "--file-selection", "--title=" + t}, k = {"kdialog", "--title", t, carpeta ? "--getexistingdirectory" : "--getopenfilename", casa}, y = {"yad", "--file", "--title=" + t};
    if (carpeta) { z.push_back("--directory"); y.push_back("--directory"); }
    std::vector<std::vector<std::string>> v = {z, k, y};
    if (de && strstr(de, "KDE")) std::swap(v[0], v[1]);
    for (auto& c : v) {
        std::string o;
        const int rc = corre(c, &o);
        if (rc == -1 || rc == 127) continue;
        while (!o.empty() && (o.back() == '\n' || o.back() == '\r')) o.pop_back();
        return rc ? "" : o;
    }
    return "?"; // no hay con qué elegir: se arrastra a la ventana
}
std::string casa() {
    const char *d = getenv("XDG_DATA_HOME"), *h = getenv("HOME"), *p = getenv("GONDOG_CASA");
    const std::string r = p ? p : (d && *d ? std::string(d) : std::string(h ? h : ".") + "/.local/share") + "/GonDog";
    core::make_dirs(r);
    return r;
}
std::vector<std::string> tarjetas() {
    std::vector<std::string> v;
    const char* q = getenv("USER");
    const std::string yo = q ? q : "";
    for (std::string b : {"/run/media/" + yo, "/media/" + yo, std::string("/media"), std::string("/mnt")}) {
        DIR* d = opendir(b.c_str());
        if (!d) continue;
        while (dirent* e = readdir(d)) if (e->d_name[0] != '.' && es_tarjeta(b + "/" + e->d_name)) v.push_back(b + "/" + e->d_name);
        closedir(d);
    }
    return v;
}
#endif
std::string elige_archivo(const std::string& t) { return elige(t, false); }
std::string elige_carpeta(const std::string& t) { return elige(t, true); }
} // namespace gdpc
