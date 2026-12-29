// core_test <orden> ...: las mismas funciones que usa la app, sin pantalla.
#include <cstdio>
#include <cstring>
#include "core.hpp"
#include "net.hpp"
#include <chrono>
#include <thread>
namespace plat { void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); } }
int main(int c, char** v) {
    std::string cmd = c > 1 ? v[1] : "", err;
    std::atomic<bool> no{false};
    auto say = [](const std::string& s) { printf("  %s\n", s.c_str()); };
    bool ok = true;
    if (cmd == "install") {
        std::vector<core::Release> rel;
        auto r = http_get(core::kReleases);
        ok = r.ok && core::parse_releases(r.body, rel, err);
        for (auto& x : rel) printf("  %s %s %s old=%d\n", x.tag.c_str(), x.name.c_str(), x.date.c_str(), x.old);
        const core::Release* w = nullptr;
        for (auto& x : rel) if (x.tag == v[2]) w = &x;
        ok = ok && w && core::install_release(*w, no, say, err);
    } else if (cmd == "restore") ok = core::restore(v[2], say, err);
    else if (cmd == "nsp") { core::Bytes b; std::vector<core::File> f; ok = core::read_file(v[2], b) && core::parse_nsp(b, f, err); printf("  %zu\n", f.size()); }
    else if (cmd == "diet") {
        std::atomic<uint64_t> d{0}, t{0}; std::string g = core::status().folder;
        printf("  estado %d\n", diet::check(g));
        auto r = diet::run(g, d, t, no); ok = r.rc == 0; err = r.err;
        printf("  rc %d cut %u luces %u (sin sitio %u) %lu -> %lu MiB; estado %d\n", r.rc, r.cut, r.lights, r.lights_left, r.before >> 20, r.after >> 20, diet::check(g));
    }
    auto s = core::status();
    printf("juego: estado %d, actualización %u, %s\n", s.game.state, s.game.update, s.game.id.c_str());
    printf("%s %s | %s [%s] edited=%d pending=%s\n", ok ? "OK" : "FALLO", err.c_str(), s.label.c_str(), s.tag.c_str(), s.edited, s.pending.c_str());
    for (auto& b : core::backups()) printf("   respaldo %s: %s\n", b.id.c_str(), b.label.c_str());
    return !ok;
}
