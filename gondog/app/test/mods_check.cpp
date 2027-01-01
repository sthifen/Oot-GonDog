// mods_check crear|comprimir|ver [segundos hasta pausar]: Personaje sobre sdmc:/ de la carpeta actual.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include "core.hpp"
#include "language.hpp"
namespace plat { void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); } }
int main(int c, char** v) {
    if (getenv("GONDOG_ES")) gd_en = false;
    std::string w = c > 1 ? v[1] : "ver", f = core::status().folder;
    std::atomic<uint64_t> done{0}, total{0};
    std::atomic<bool> stop{false};
    std::thread t;
    if (c == 3) t = std::thread([&] { std::this_thread::sleep_for(std::chrono::milliseconds((int)(atof(v[2]) * 1000))); stop = true; });
    if (w == "crear") {
        auto r = mods::run(f, diet::check(f), done, total, stop);
        printf("crear rc %d tiene %u %s; %llu de %llu\n", r.rc, r.have, r.err.c_str(), (unsigned long long)done, (unsigned long long)total);
    } else if (w == "reparar") {
        printf("estado antes %d\n", diet::check(f));
        auto r = diet::repair(f, done, total, stop);
        printf("reparar rc %d arreglados %u %s; estado %d\n", r.rc, r.cut, r.err.c_str(), diet::check(f));
    } else if (w == "comprimir") {
        auto r = diet::run(f, done, total, stop);
        printf("comprimir rc %d recortadas %u %s\n", r.rc, r.cut, r.err.c_str());
        if (v[1] && getenv("SELLAR")) printf("sellar: %s\n", mods::reseal(f).c_str());
    }
    else if (w == "agregar") {
        auto r = mods::add(f, v[3], v[4], done, stop, c > 5 ? (std::string(v[5]) == "extra" ? mods::Kind::Extra : mods::Kind::Model) : mods::Kind::Any);
        printf("agregar id «%s» %s archivos %u de mas %u %s\n", r.id.c_str(), r.extra ? "extra" : "modelo", r.files, r.left, r.err.c_str());
    } else if (w == "claves") {
        std::string e = mods::key_shaders(f, done, total, stop);
        printf("claves %llu de %llu %s esta %d\n", (unsigned long long)done, (unsigned long long)total, e.c_str(), mods::keyed(f));
    } else if (w == "quitar") printf("quitar %d\n", mods::remove(f, v[3]));
    else if (w == "usar" || w == "apagar") printf("%s %s: «%s»\n", v[1], v[3], mods::use(f, v[3], w == "usar").c_str());
    for (auto& x : mods::shelf(f)) printf("  mod %s «%s» %.1f MB%s %s\n", x.id.c_str(), x.name.c_str(), x.size / 1048576.0, x.extra ? " extra" : "", x.on ? "PUESTO" : "no");
    if (t.joinable()) t.join();
    auto i = mods::check(f, diet::check(f));
    printf("imagen %d version %d originales %d al dia %d en menu %d tiene %u\n", i.image, i.version, i.originals, i.fresh, i.listed, i.have);
}
