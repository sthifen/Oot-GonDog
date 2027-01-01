#!/bin/bash
# pc/app.sh lin|win MOTOR: GonDog para PC. Se corre dentro de la imagen gondog-lin o gondog-win (ver pc/LEEME.md).
# MOTOR es la carpeta con los objetos del motor para ese sistema (motor-fuente/hacer.sh).
set -e
cd "$(dirname "$0")/.."; Q=$1; M=$2; P=/p; O=build-app/$Q; mkdir -p $O
if [ $Q = win ]; then X=x86_64-w64-mingw32-; CC=${X}gcc-posix; CXX=${X}g++-posix; else X=; CC=gcc; CXX=g++; fi
date -u +'"%Y-%m-%dT%H:%M:%SZ"' > source/built.inc; echo "\"$(cat VERSION)\"" > source/version.inc
python3 pc/recursos.py romfs $O/recursos.s $Q
I="-Iinclude -Isource -Imotor -I$P/include -I$P/include/SDL2 -I$P/include"
D="-DGONDOG_PC -DGD_PC -D_FILE_OFFSET_BITS=64 -DCURL_STATICLIB -DLIBARCHIVE_STATIC"
[ $Q = win ] && D="$D -Ipc/win -include pc/win.h -D_WIN32_WINNT=0x0A00 -DSDL_MAIN_HANDLED" || D="$D -D_GNU_SOURCE"
F="-std=gnu++20 -O2 -g1 -Wall -Wno-unused-function -ffunction-sections -fdata-sections $D $I"
SRC="$(ls source/*.cpp | grep -v 'title_\|/lan.cpp') pc/cable.cpp pc/escritorio.cpp pc/motor_pc.cpp pc/pantalla.cpp pc/titulo.cpp pc/remoto_carpeta.cpp"
[ $Q = win ] && SRC="$SRC pc/remoto_win.cpp pc/hijo_win.cpp pc/gl_win.cpp pc/windows.cpp" || SRC="$SRC pc/remoto_linux.cpp pc/hijo_linux.cpp"
$CC -O2 $D $I -c source/texdiet.c -o $O/texdiet.o & $CC -O2 $D $I -c source/qrcodegen.c -o $O/qrcodegen.o & $CC -c $O/recursos.s -o $O/recursos.o & { [ $Q = win ] && sed '/GNU-stack/d; /^\.section/s/.*/.section .rdata,"dr"/; /^\.type/d; /^\.size/d; /^\.hidden/d' source/receta.s > $O/receta.s || cp source/receta.s $O/receta.s; $CC -Wa,-Idata -Wa,-I. -c $O/receta.s -o $O/receta.o; } &
wait
# Solo lo que cambió
cat > $O/Makefile <<M
OBJ=$(for f in $SRC; do printf '%s ' $O/$(basename $f .cpp).o; done)
all: \$(OBJ)
$(for f in $SRC; do o=$O/$(basename $f .cpp); printf '%s.o: %s\n\t%s %s -MMD -c %s -o %s.o\n-include %s.d\n' $o $f $CXX "$F" $f $o $o; done)
M
make -k -s -j${J:-8} -f $O/Makefile all
OBJ="$(for f in $SRC; do printf '%s ' $O/$(basename $f .cpp).o; done) $O/texdiet.o $O/qrcodegen.o $O/recursos.o $O/receta.o"
export PKG_CONFIG_PATH=$P/lib/pkgconfig
if [ $Q = lin ]; then
  $CXX -O2 -Wl,--gc-sections -static-libstdc++ -static-libgcc $OBJ $M/uam_a0.o $M/uam_b0.o $M/arena.o $M/libtraductor.a \
    $P/lib/libSDL2_ttf.a $P/lib/libSDL2.a $P/lib/libarchive.a $P/lib/libcurl.a $P/lib/liblzma.a $P/lib/libzstd.a $P/lib/libz.a \
    -Wl,-Bstatic -lssl -lcrypto -Wl,-Bdynamic -lGL -lm -ldl -lpthread -o $O/GonDog
  objcopy --only-keep-debug $O/GonDog $O/GonDog.debug; strip $O/GonDog
else
  ${X}windres -Ipc pc/app.rc $O/rc.o
  $CXX -O2 -static -mwindows -Wl,--gc-sections $OBJ $O/rc.o $M/arena.o $M/libuam.a $M/libtraductor.a \
    $P/lib/libSDL2_ttf.a $P/lib/libSDL2.a $P/lib/libarchive.a $P/lib/libcurl.a $P/lib/liblzma.a $P/lib/libzstd.a $P/lib/libz.a \
    -lopengl32 -lws2_32 -lcrypt32 -lbcrypt -lsecur32 -liphlpapi -lole32 -loleaut32 -luuid -lshell32 -lshlwapi -lsetupapi -limm32 -lversion -lwinmm -lgdi32 -luser32 -ladvapi32 -lportabledeviceguids -lpropsys -o $O/GonDog.exe
  ${X}strip $O/GonDog.exe
fi
ls -la $O/GonDog*
