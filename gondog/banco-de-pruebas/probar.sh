#!/bin/bash
# Corre las pruebas del repo en la PC, 5 archivos a la vez. Uso: probar.sh <carpeta Ounce2NX>
# If your gcc has no sanitizer libraries, the wrappers in cc-sin-sanitizer drop those flags.
aqui=$(cd "$(dirname "$0")" && pwd); cd "${1:?folder of Ounce2NX}" || exit 1
export PATH="$aqui/cc-sin-sanitizer:$PATH"
ls tests/test_*.py | xargs -n1 basename | xargs -P 5 -I{} sh -c \
 'o=$(python3 -m unittest discover -s tests -p {} 2>&1); r=$?; n=$(echo "$o" | sed -n "s/^Ran \([0-9]*\) .*/\1/p"); if [ $r = 0 ] || [ $r = 5 ]; then echo "ok    {} ($n)"; else echo "FALLA {} ($n)"; echo "$o" | grep "^\(FAIL\|ERROR\):"; fi'
