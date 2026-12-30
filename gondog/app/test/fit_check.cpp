// fit_check: volver a una versión vieja aparta los shaders nuevos, y al actualizar regresan. Desde una carpeta con sdmc:.
#include <chrono>
#include <cstdio>
#include <sys/stat.h>
#include <thread>
#include "core.hpp"
#include "rapidos.hpp"
namespace plat { void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); } }
static const std::string g = "sdmc:/switch/ounce2nx/games/oot-test", fix = g + "/shaders.fix.pack", d = "sdmc:/switch/gondog/shaders-de-gondog.pack";
static long long z(const std::string& p) { struct stat s; return stat(p.c_str(), &s) ? -1 : (long long)s.st_size; }
static int mal = 0;
static void es(const char* q, bool b) { printf("%s %s (%lld, %lld)\n", b ? "bien" : "MAL ", q, z(fix), z(d)); mal += !b; }
int main() {
    const long long n = z(fix);
    rapidos::fit(g, true); es("version nueva: no toca", z(fix) == n && z(d) < 0);
    rapidos::fit(g, false); es("version vieja: aparta", z(fix) < 0 && z(d) == n);
    rapidos::fit(g, false); es("otra vez: igual", z(fix) < 0 && z(d) == n);
    rapidos::fit(g, true); es("actualiza: regresan", z(fix) == n && z(d) < 0 && rapidos::check(g).state == rapidos::Done);
    rapidos::fit(g, false); core::write_file(fix, core::Bytes{'x', 'y'});
    rapidos::fit(g, false); es("otros puestos en la vieja: no se tocan", z(fix) == 2 && z(d) == n);
    rapidos::fit(g, true); es("actualiza: regresan y se guardan los otros", z(fix) == n && z(d) < 0 && z("sdmc:/switch/gondog/shaders-propios.pack") == 2);
    return mal != 0;
}
