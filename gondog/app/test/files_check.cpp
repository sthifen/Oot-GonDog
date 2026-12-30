#include <cstdio>
#include <thread>
#include <chrono>
#include <filesystem>
#include "core.hpp"
#include "files.hpp"
#include "platform.hpp"
namespace plat { void sleep_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); } }
namespace fs = std::filesystem;
int main() {
  const std::string g = "sdmc:/switch/ounce2nx/games/oot-test"; int mal = 0;
  auto ver = [&](const char* q, const std::string& f, bool espera) {
    auto v = files::check(g); std::string s; bool este = false;
    for (auto& p : v) if (p.state != files::Ok) { s += " [" + p.path + (p.why.empty() ? ": falta" : ": " + p.why) + "]"; este |= p.path == f; }
    bool ok = espera ? este : s.empty(); mal += !ok; printf("%s %-9s %s ->%s\n", ok ? "bien" : "MAL ", q, f.c_str(), s.empty() ? " todo completo" : s.c_str()); };
  ver("completo", "", false);
  std::vector<std::string> F; for (auto& p : files::check(g)) F.push_back(p.path);
  for (auto& f : F) { fs::path p = g + "/" + f, b = "guardado"; fs::rename(p, b);
    ver("falta", f, f != "movies.pack");
    { FILE* z = fopen(p.c_str(), "wb"); fclose(z); } ver("vacio", f, f != "movies.pack"); fs::remove(p);
    std::string c = "cp --reflink=always guardado '" + p.string() + "'"; if (system(c.c_str())) return 9; fs::resize_file(p, fs::file_size(b) / 2); ver("cortado", f, true); fs::remove(p);
    fs::rename(b, p); }
  ver("al final", "", false); printf("fallos %d\n", mal);
}
