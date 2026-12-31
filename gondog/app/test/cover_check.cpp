// Portadas: arma el archivo del ícono y lo deja para compararlo con hactool (tools de PC).
// GONDOG_HEADER_KEY=… cover_check base.nca control.nacp imagen salida.nca
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include "cover.hpp"
namespace plat { void sleep_ms(int) {} }
int main(int n, char** v) {
    core::Bytes base, nacp, img, jpg, out;
    std::string err;
    if (n != 5 || !core::read_file(v[1], base) || !core::read_file(v[2], nacp) || !core::read_file(v[3], img)) return 2;
    if (!cover::to_icon(img, jpg)) { puts("imagen no valida"); return 1; }
    if (!cover::build(base, nacp, jpg, out, err)) { puts(err.c_str()); return 1; }
    core::write_file(std::string(v[4]) + ".jpg", jpg);
    printf("jpg %zu, nca %zu\n", jpg.size(), out.size());
    return core::write_file(v[4], out) ? 0 : 1;
}
