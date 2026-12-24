#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Íconos de los botones del menú HOME (y el de la pantalla de bloqueo), dibujados por GonDog.
struct IconSlot {
    const char* id;    // nombre del archivo dentro del .nxtheme (sin .png)
    const char* label;
    int w, h;          // tamaño que pide el instalador
};
extern const IconSlot kIconSlots[];
extern const int kIconSlotCount; // los últimos son de la pantalla de bloqueo

enum IconStyle { IS_ORIGINAL = 0, IS_LINEA, IS_RELLENO, IS_BURBUJA, IS_COUNT };
extern const char* kIconStyleNames[];

struct IconColor {
    const char* name;
    uint32_t a, b; // degradado de a -> b (iguales = color sólido)
};
extern const IconColor kIconColors[];
extern const int kIconColorCount;

// Dibuja el ícono `slot` (índice en kIconSlots) en RGBA w*h.
std::vector<uint8_t> draw_icon(int slot, IconStyle style, int color, int w, int h);
// PNG en memoria.
std::vector<uint8_t> encode_png(const std::vector<uint8_t>& rgba, int w, int h);

// Glifo blanco con alfa (para la interfaz). Ids 0-9 = íconos del menú, 20+ = interfaz.
std::vector<uint8_t> draw_glyph_mask(int id, int size, bool filled = false);
enum UiGlyph {
    UG_PHOTO = 0, UG_NEWS = 1, UG_GEAR = 4, UG_CARD = 7, UG_HOME = 9, UG_LOCK = 20, UG_GRID, UG_USER, UG_USERS,
    UG_SEARCH, UG_LINK, UG_PHONE, UG_PLUS, UG_TRASH, UG_CROP, UG_PALETTE, UG_CHECK, UG_SPARK, UG_BACK, UG_FOLDER
};
