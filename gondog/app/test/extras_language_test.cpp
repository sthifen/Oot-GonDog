// Link with mods.cpp and zstd, discarding unused functions. Simulate the SD
// directory so we can check the startup menu listing without a game image.
#include "../source/core.hpp"
#include "../source/language.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>

static core::Bytes saved;
static bool missing_floor;
namespace core {
bool read_file(const std::string& path, Bytes& out) {
    assert(path == "game/game.ini");
    out = saved;
    return true;
}
bool exists(const std::string& path) {
    return path.find("game/mods/") == 0 && !(missing_floor && path == "game/mods/suelo-5.pack");
}
}
namespace diet {
std::shared_ptr<Opened> open_image(const std::string&) { std::abort(); }
}

int main() {
    const std::string base = "menu = Imagen res\nlive = @res:auto 0x100 0x1\n";
    const core::Bytes original(base.begin(), base.end());
    constexpr unsigned all = mods::Malon | mods::Hd | mods::Floor;
    // NoImage skips only the pack freshness check here. Check listing separately.
    auto listed = [] { return mods::check("game", diet::NoImage).listed; };
    for (bool prepare_en : {false, true}) {
        gd_en = prepare_en;
        saved = mods::ini(original, all);
        assert(std::string(saved.begin(), saved.end()).find("menu = Personaje mod tex sue") != std::string::npos);
        for (bool boot_en : {false, true}) {
            gd_en = boot_en;
            bool ok = listed();
            std::printf("%s -> %s: %s\n", prepare_en ? "EN" : "ES", boot_en ? "EN" : "ES", ok ? "listed" : "missing");
            assert(ok);
        }
    }
    // Older bilingual builds also wrote English labels to game.ini.
    const std::string english =
        "option = mod:link on Model: Link\noption = mod:malon off Model: Malon\n"
        "option = tex:normal on Textures: Normal\noption = tex:alta off Textures: High\n"
        "option = sue:normal on Ground detail: Normal\noption = sue:nitido off Ground detail: Enhanced\n"
        "mod = @sue:nitido suelo-1\nmod = @sue:nitido suelo-2\nmod = @sue:nitido suelo-3\n"
        "mod = @sue:nitido suelo-4\nmod = @sue:nitido suelo-5\n"
        "mod = @mod:malon malon\nmod = @tex:alta personajes-alta\n"
        "menu = Imagen res\nmenu = Character mod tex sue\nlive = @res:auto 0x100 0x1\n";
    saved.assign(english.begin(), english.end());
    for (bool en : {false, true}) {
        gd_en = en;
        assert(listed());
        missing_floor = true;
        assert(!listed());
        missing_floor = false;
    }
    saved = original;
    assert(!listed());
}
