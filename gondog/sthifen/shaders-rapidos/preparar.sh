#!/usr/bin/env bash
# Compila las herramientas que usa rapidos.py: el traductor y el compilador de este repo, y el
# compilador de Ounce2NX-Boost (MIT), fijado al commit con el que se hizo la receta.
# Pide: git meson ninja bison flex c++ python3 con mako, y el SDK de .NET 10.
set -euo pipefail
AQUI="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO="$(cd "$AQUI/../../.." && pwd)"
BOOST_URL=https://github.com/RalphElMurr/Ounce2NX-Boost
BOOST_COMMIT=005e4c71d48fa26041e0f9975d10f919e0163889

falta=""
for x in git meson ninja bison flex c++ python3 dotnet; do command -v "$x" >/dev/null || falta="$falta $x"; done
python3 -c 'import mako' 2>/dev/null || falta="$falta mako(python)"
[ -z "$falta" ] || { echo "Falta instalar:$falta" >&2; exit 1; }
dotnet --list-sdks | grep -q '^10\.' || {
    echo "Hace falta el SDK de .NET 10; el que se encuentra es: $(dotnet --list-sdks | cut -d' ' -f1 | tr '\n' ' ')" >&2
    echo "Bajalo de https://dotnet.microsoft.com/download/dotnet/10.0 y ponlo primero en el PATH." >&2
    exit 1; }

bash "$REPO/scripts/build-shader-tools.sh"
if [ ! -d "$AQUI/boost/.git" ]; then
    git init --quiet "$AQUI/boost"
fi
if [ "$(git -C "$AQUI/boost" rev-parse HEAD 2>/dev/null || true)" != "$BOOST_COMMIT" ]; then
    git -C "$AQUI/boost" fetch --quiet --depth 1 "$BOOST_URL" "$BOOST_COMMIT"
    git -C "$AQUI/boost" -c advice.detachedHead=false checkout --quiet FETCH_HEAD
fi
bash "$AQUI/boost/scripts/build-shader-tools.sh" --uam-only
echo "Listo. Ahora: python3 rapidos.py --help"
