// mods_check crear|comprimir|ver [segundos hasta pausar]: Personaje sobre sdmc:/ de la carpeta actual.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include "core.hpp"
namespace plat { void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); } }
int main(int c, char** v) {
    std::string w = c > 1 ? v[1] : "ver", f = core::status().folder;
    std::atomic<uint64_t> done{0}, total{0};
    std::atomic<bool> stop{false};
    std::thread t;
    if (c > 2) t = std::thread([&] { std::this_thread::sleep_for(std::chrono::milliseconds((int)(atof(v[2]) * 1000))); stop = true; });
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
    if (t.joinable()) t.join();
    auto i = mods::check(f, diet::check(f));
    printf("imagen %d version %d originales %d al dia %d en menu %d tiene %u\n", i.image, i.version, i.originals, i.fresh, i.listed, i.have);
}
