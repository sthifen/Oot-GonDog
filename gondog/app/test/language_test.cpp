#include <cassert>
#include "../source/language.hpp"
#include "../source/core.hpp"
#include "../source/notes.inc"

int main() {
    assert(gd_preference(nullptr, 0) == GD_AUTO);
    assert(gd_preference("auto", 4) == GD_AUTO);
    assert(gd_preference("invalid", 7) == GD_AUTO);
    assert(gd_preference("es", 2) == GD_SPANISH);
    assert(gd_preference("en\r\n", 4) == GD_ENGLISH);
    for (bool system_es : {true, false}) {
        assert(gd_use_spanish(GD_AUTO, system_es) == system_es);
        assert(gd_use_spanish(GD_SPANISH, system_es));
        assert(!gd_use_spanish(GD_ENGLISH, system_es));
    }
    std::vector<core::Note> notes{{'p', "Original"}};
    for (bool en : {true, false, true}) {
        gd_en = en;
        assert(gd_label("Prueba 130") == (en ? "Build 130" : "Prueba 130"));
        assert(gd_label("Build 130") == (en ? "Build 130" : "Prueba 130"));
        assert(gd_label("Sin instalar") == (en ? "Not installed" : "Sin instalar"));
        assert(gd_label("EVT 220") == "EVT 220");
        for (auto tag : {"prueba72", "prueba74", "prueba80", "prueba090", "prueba100", "prueba130"})
            assert((english_notes(tag, notes).at(0).text != "Original") == en);
        assert(english_notes("future", notes).at(0).text == "Original");
    }
}
