/* Prints the RomFS that o2n_dump_discover finds in the game folder argv[1], and its version. */
#include <stdio.h>

#include "o2n/dump.h"

int main(int argc, char **argv)
{
    static O2nDump dump;
    char err[256] = "";
    if (argc != 2 || o2n_dump_discover(argv[1], &dump, err, sizeof(err)) != 0) {
        fprintf(stderr, "%s\n", err);
        return 1;
    }
    printf("%s\n%u\n", dump.romfs, dump.romfs_version);
    return 0;
}
