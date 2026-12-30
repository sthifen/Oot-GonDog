#pragma once
#include "o2n/gd_language.h"
#include <atomic>
#include <string>

inline GdLanguage gd_mode = GD_AUTO;
inline bool gd_system_es = false;
inline std::atomic<bool> gd_en{true};
inline const char* tr_ui(const char* es, const char* en) { return gd_en ? en : es; }

// Localize display text only. Keep persisted IDs and labels interoperable.
inline std::string gd_label(std::string s) {
    const char* pairs[][2] = {{"Prueba ", "Build "}, {"Otra versión", "Another version"}, {"Versión sin reconocer", "Unrecognized version"},
        {"Sin instalar", "Not installed"}, {"Zelda en un NSP", "Zelda (single NSP)"},
        {" (ajustes propios)", " (custom settings)"}};
    for (const auto& pair : pairs) {
        std::string from = pair[gd_en ? 0 : 1];
        auto pos = s.find(from);
        if (pos != std::string::npos) s.replace(pos, from.size(), pair[gd_en ? 1 : 0]);
    }
    return s;
}
