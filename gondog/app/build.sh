#!/bin/sh
# Compila GonDog con la imagen oficial de devkitPro (podman).
cd "$(dirname "$0")"
date -u +'"%Y-%m-%dT%H:%M:%SZ"' > source/built.inc
echo "\"$(cat VERSION)\"" > source/version.inc
exec podman run --rm -v "$PWD":/src:Z -w /src docker.io/devkitpro/devkita64 make -j4 "$@"
