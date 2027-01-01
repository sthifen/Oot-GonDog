// El compilador de shaders en la PC: cada uno de los hilos tiene el suyo en otro proceso (esta misma app con «--motor»).
// Así usa todos los núcleos, y si uno revienta o pide demasiada memoria solo se pierde ese. En Linux cada proceso hace
// muchos, porque el motor sabe volver a empezar limpio; en Windows, uno por shader.
#include "motor_pc.hpp"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "motor.h"
#ifdef _WIN32
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

// El motor de verdad, el que corre dentro del hijo.
bool hijo_inicia(size_t memoria);
int hijo_compila(char lib, int etapa, int opt, const char* const* env, const char* glsl, unsigned char** sale);
bool hijo_falto();
size_t hijo_pico();

namespace {
struct Pide { uint32_t lib, etapa, opt, nenv, texto; uint64_t memoria; }; // detrás: las variables y el texto, cada uno con su 0
struct Da { int32_t n; uint32_t falto; uint64_t pico; };                 // detrás: n bytes

#ifdef _WIN32
typedef HANDLE Fd;
const Fd kNada = nullptr;
bool lee(Fd f, void* b, size_t n) { for (char* p = (char*)b; n;) { DWORD k = 0; if (!ReadFile(f, p, (DWORD)(n < (1u << 20) ? n : 1u << 20), &k, nullptr) || !k) return false; p += k; n -= k; } return true; }
bool pon(Fd f, const void* b, size_t n) { for (const char* p = (const char*)b; n;) { DWORD k = 0; if (!WriteFile(f, p, (DWORD)(n < (1u << 20) ? n : 1u << 20), &k, nullptr) || !k) return false; p += k; n -= k; } return true; }
void cierra(Fd& f) { if (f) CloseHandle(f); f = nullptr; }
#else
typedef int Fd;
const Fd kNada = -1;
bool lee(Fd f, void* b, size_t n) { for (char* p = (char*)b; n;) { ssize_t k = read(f, p, n); if (k < 0 && errno == EINTR) continue; if (k <= 0) return false; p += k; n -= k; } return true; }
bool pon(Fd f, const void* b, size_t n) { for (const char* p = (const char*)b; n;) { ssize_t k = write(f, p, n); if (k < 0 && errno == EINTR) continue; if (k <= 0) return false; p += k; n -= k; } return true; }
void cierra(Fd& f) { if (f >= 0) close(f); f = -1; }
#endif

struct Hijo {
    Fd in = kNada, out = kNada; // por donde se le pide y por donde contesta
#ifdef _WIN32
    HANDLE p = nullptr;
#else
    pid_t p = -1;
#endif
    bool vivo = false;
    std::vector<unsigned char> sale;
    bool falto = false;
    size_t pico = 0;
};
constexpr int kMax = 64;
Hijo H[kMax];
size_t g_memoria = 0;

#ifdef _WIN32
HANDLE trabajo() { // al cerrar la app se van con ella
    static HANDLE j = [] {
        HANDLE h = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION i = {};
        i.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(h, JobObjectExtendedLimitInformation, &i, sizeof(i));
        return h;
    }();
    return j;
}
bool arranca(Hijo& h) {
    static std::vector<wchar_t> exe = [] { std::vector<wchar_t> b(32768); GetModuleFileNameW(nullptr, b.data(), (DWORD)b.size()); return b; }();
    SECURITY_ATTRIBUTES sa = {sizeof(sa), nullptr, TRUE};
    HANDLE ir = nullptr, iw = nullptr, orr = nullptr, ow = nullptr;
    if (!CreatePipe(&ir, &iw, &sa, 1 << 16)) return false;
    if (!CreatePipe(&orr, &ow, &sa, 1 << 16)) { CloseHandle(ir); CloseHandle(iw); return false; }
    SetHandleInformation(iw, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(orr, HANDLE_FLAG_INHERIT, 0);
    // Solo se heredan estos dos: si no, los hijos de los otros hilos dejarían los tubos abiertos.
    STARTUPINFOEXW si = {};
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = ir;
    si.StartupInfo.hStdOutput = ow;
    SIZE_T z = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &z);
    std::vector<char> at(z);
    si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)at.data();
    HANDLE dan[2] = {ir, ow};
    bool ok = InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &z) && UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, dan, sizeof(dan), nullptr, nullptr);
    std::vector<wchar_t> cmd;
    for (const wchar_t* c = L"\""; *c; c++) cmd.push_back(*c);
    for (const wchar_t* c = exe.data(); *c; c++) cmd.push_back(*c);
    for (const wchar_t* c = L"\" --motor"; *c; c++) cmd.push_back(*c);
    cmd.push_back(0);
    PROCESS_INFORMATION pi = {};
    ok = ok && CreateProcessW(exe.data(), cmd.data(), nullptr, nullptr, TRUE, EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si.StartupInfo, &pi);
    if (si.lpAttributeList && z) DeleteProcThreadAttributeList(si.lpAttributeList);
    CloseHandle(ir);
    CloseHandle(ow);
    if (!ok) { CloseHandle(iw); CloseHandle(orr); return false; }
    AssignProcessToJobObject(trabajo(), pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    h.in = iw; h.out = orr; h.p = pi.hProcess; h.vivo = true;
    return true;
}
void acaba(Hijo& h) {
    if (!h.vivo) return;
    cierra(h.in);
    cierra(h.out);
    if (WaitForSingleObject(h.p, 3000) != WAIT_OBJECT_0) TerminateProcess(h.p, 1);
    CloseHandle(h.p);
    h.p = nullptr;
    h.vivo = false;
}
#else
extern "C" char** environ;
bool arranca(Hijo& h) {
    int a[2], b[2];
    if (pipe2(a, O_CLOEXEC)) return false;
    if (pipe2(b, O_CLOEXEC)) { close(a[0]); close(a[1]); return false; }
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, a[0], 0);
    posix_spawn_file_actions_adddup2(&fa, b[1], 1);
    char exe[] = "/proc/self/exe", m[] = "--motor";
    char* av[] = {exe, m, nullptr};
    int rc = posix_spawn(&h.p, exe, &fa, nullptr, av, environ);
    posix_spawn_file_actions_destroy(&fa);
    close(a[0]);
    close(b[1]);
    if (rc) { close(a[1]); close(b[0]); return false; }
    h.in = a[1]; h.out = b[0]; h.vivo = true;
    return true;
}
void acaba(Hijo& h) {
    if (!h.vivo) return;
    cierra(h.in);
    cierra(h.out);
    kill(h.p, SIGKILL); // ya contestó, o reventó: no tiene nada que guardar
    waitpid(h.p, nullptr, 0);
    h.vivo = false;
}
#endif
} // namespace

bool motor_inicia(int hilos, size_t memoria) {
    if (hilos > kMax) return false;
    g_memoria = memoria;
#ifndef _WIN32
    signal(SIGPIPE, SIG_IGN);
#endif
    return true;
}
void motor_cierra(void) { for (auto& h : H) { acaba(h); h.sale.clear(); h.sale.shrink_to_fit(); } }
bool motor_falto(int n) { return H[n].falto; }
size_t motor_pico(int n) { return H[n].pico; }
int motor_compila(int n, char lib, int etapa, int opt, const char* const* env, const char* glsl, unsigned char** sale) {
    Hijo& h = H[n];
    h.falto = false;
    h.pico = 0;
    std::vector<char> b(sizeof(Pide));
    Pide p = {(uint32_t)lib, (uint32_t)etapa, (uint32_t)opt, 0, (uint32_t)strlen(glsl) + 1, g_memoria};
    for (; env[p.nenv]; p.nenv++) b.insert(b.end(), env[p.nenv], env[p.nenv] + strlen(env[p.nenv]) + 1);
    memcpy(b.data(), &p, sizeof(p));
    const size_t k = b.size();
    b.insert(b.end(), glsl, glsl + p.texto);
    const uint32_t vars = k - sizeof(Pide);
    Da d = {};
    for (int vez = 0; vez < 2; vez++) { // si el proceso se había ido antes de pedirle nada, se prueba con uno nuevo
        const bool nuevo = !h.vivo;
        if (nuevo && !arranca(h)) return 0;
        if (pon(h.in, &vars, 4) && pon(h.in, b.data(), b.size()) && lee(h.out, &d, sizeof(d)) && d.n >= 0 && d.n < (64 << 20)) {
            h.sale.resize(d.n);
            if (!d.n || lee(h.out, h.sale.data(), d.n)) {
                h.falto = d.falto;
                h.pico = d.pico;
#ifdef _WIN32
                acaba(h);
                arranca(h); // el del siguiente, mientras se traduce
#endif
                *sale = h.sale.data();
                return d.n;
            }
        }
        acaba(h);
        if (nuevo) break;
    }
    h.falto = true; // reventó: se vuelve a intentar al final, solo y con más memoria
    return 0;
}

int motor_hijo() {
#ifdef _WIN32
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE), out = GetStdHandle(STD_OUTPUT_HANDLE);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX); // sin ventana si revienta
#else
    const int in = dup(0), out = dup(1);
    if (!freopen("/dev/null", "r", stdin)) {}
    if (!freopen("/dev/null", "w", stdout)) {} // lo que escriba el compilador no se mezcla con la respuesta
    if (!freopen("/dev/null", "w", stderr)) {}
    if (nice(10)) {}
#endif
    std::vector<char> b;
    uint32_t vars;
    size_t tengo = 0;
    while (lee(in, &vars, 4)) {
        Pide p;
        if (!lee(in, &p, sizeof(p)) || vars > 65536 || p.nenv > 64) return 1;
        b.resize((size_t)vars + p.texto);
        if (!lee(in, b.data(), b.size()) || b.empty() || b.back()) return 1;
        std::vector<const char*> env;
        const char* s = b.data();
        for (uint32_t i = 0; i < p.nenv; i++) { env.push_back(s); s += strlen(s) + 1; }
        env.push_back(nullptr);
        if (tengo != p.memoria) { if (!hijo_inicia(p.memoria)) { Da d = {0, 1, 0}; if (!pon(out, &d, sizeof(d))) return 1; continue; } tengo = p.memoria; }
        unsigned char* sale = nullptr;
        Da d = {};
        d.n = hijo_compila((char)p.lib, p.etapa, p.opt, env.data(), b.data() + vars, &sale);
        if (d.n < 0) d.n = 0;
        d.falto = hijo_falto();
        d.pico = hijo_pico();
        if (!pon(out, &d, sizeof(d)) || (d.n && !pon(out, sale, d.n))) return 1;
    }
    return 0;
}
