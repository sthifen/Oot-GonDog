#!/bin/bash
# Revisa un game.ini con el mismo lector que usa la consola. Uso: validar.sh <carpeta Ounce2NX> <game.ini>
aqui=$(cd "$(dirname "$0")" && pwd); src=${1:?folder of Ounce2NX}; ini=${2:?game.ini}; t=$(mktemp -d); trap 'rm -r "$t"' EXIT
f=(); for x in config util pgate upscale bisect patch peek log; do f+=("$src/src/common/$x.c"); done
gcc -w -I"$src/include" -o "$t/v" "$aqui/validar-game-ini/v.c" "${f[@]}" -lm && "$t/v" "$ini"
