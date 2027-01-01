#!/bin/sh
# Versión de PC, solo para probar. Se ejecuta desde una carpeta que tenga "sdmc:/switch/...".
cd "$(dirname "$0")" && mkdir -p build-pc || exit 1
date -u +'"%Y-%m-%dT%H:%M:%SZ"' > source/built.inc
echo "\"$(cat VERSION)\"" > source/version.inc
gcc -O2 -Iinclude -c source/texdiet.c -o build-pc/texdiet.o || exit 1
gcc -O2 -Iinclude -c source/qrcodegen.c -o build-pc/qrcodegen.o || exit 1
gcc -Wa,-Idata -c source/receta.s -o build-pc/receta.o || exit 1
F="-std=gnu++20 -O1 -g -Wall -Iinclude -Isource -Imotor"
M="build-pc/receta.o $(echo motor/pc/*.o) motor/pc/libtraductor.a -lm"
g++ $F source/*.cpp build-pc/texdiet.o build-pc/qrcodegen.o $M $(pkg-config --cflags --libs sdl2 SDL2_ttf libzstd libcrypto zlib) -l:libarchive.so.13 -lGL -lpthread -o build-pc/gondog || exit 1
g++ $F test/rapidos_check.cpp source/files.cpp source/core.cpp source/title_pc.cpp source/diet.cpp source/mods.cpp source/fres.cpp source/net.cpp source/rapidos.cpp build-pc/texdiet.o $M \
  $(pkg-config --cflags --libs libzstd libcrypto zlib) -l:libarchive.so.13 -lpthread -o build-pc/rapidos_check || exit 1
g++ $F test/core_test.cpp source/core.cpp source/title_pc.cpp source/diet.cpp source/mods.cpp source/fres.cpp source/net.cpp build-pc/texdiet.o \
  $(pkg-config --cflags --libs libzstd libcrypto zlib) -l:libarchive.so.13 -lpthread -o build-pc/core_test || exit 1
g++ $F test/diet_check.cpp source/core.cpp source/title_pc.cpp source/diet.cpp source/mods.cpp source/fres.cpp source/net.cpp build-pc/texdiet.o \
  $(pkg-config --cflags --libs libzstd libcrypto zlib) -l:libarchive.so.13 -lpthread -o build-pc/diet_check || exit 1
g++ $F test/mods_check.cpp source/core.cpp source/title_pc.cpp source/diet.cpp source/mods.cpp source/fres.cpp source/net.cpp build-pc/texdiet.o \
  $(pkg-config --cflags --libs libzstd libcrypto zlib) -l:libarchive.so.13 -lpthread -o build-pc/mods_check || exit 1
g++ $F test/fit_check.cpp source/files.cpp source/core.cpp source/title_pc.cpp source/diet.cpp source/mods.cpp source/fres.cpp source/net.cpp source/rapidos.cpp build-pc/texdiet.o $M \
  $(pkg-config --cflags --libs libzstd libcrypto zlib) -l:libarchive.so.13 -lpthread -o build-pc/fit_check
g++ $F test/cover_check.cpp source/cover.cpp source/core.cpp source/title_pc.cpp source/diet.cpp source/mods.cpp source/fres.cpp source/net.cpp build-pc/texdiet.o \
  $(pkg-config --cflags --libs libzstd libcrypto zlib) -l:libarchive.so.13 -lpthread -o build-pc/cover_check || exit 1
