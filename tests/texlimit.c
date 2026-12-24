#include "o2n/texlimit.h"
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main(void)
{
    CHECK(o2n_tex_limit(128, 256, 0x7b, 682, 682) == 256); /* ASTC: never under 256 */
    CHECK(o2n_tex_limit(128, 256, 0x79, 512, 512) == 256 && o2n_tex_limit(128, 256, 0x94, 512, 512) == 256);
    CHECK(o2n_tex_limit(128, 256, 0x78, 512, 512) == 128 && o2n_tex_limit(128, 256, 0x95, 512, 512) == 128);
    CHECK(o2n_tex_limit(128, 256, 0x49, 1024, 1024) == 128); /* BC: as set */
    CHECK(o2n_tex_limit(256, 256, 0x7b, 682, 682) == 256 && o2n_tex_limit(512, 256, 0x7b, 682, 682) == 512);
    CHECK(o2n_tex_limit(0, 256, 0x7b, 682, 682) == 0); /* full stays full */
    CHECK(o2n_tex_limit(128, 256, 0x49, 1024, 128) == 512 && o2n_tex_limit(128, 256, 0x7b, 1024, 128) == 512);
    /* texture_astc_min = 128: ASTC as the rest; never a raise over the size */
    CHECK(o2n_tex_limit(128, 128, 0x7b, 682, 682) == 128);
    CHECK(o2n_tex_limit(256, 128, 0x7b, 682, 682) == 256 && o2n_tex_limit(0, 128, 0x7b, 682, 682) == 0);
    return 0;
}
