# GonDog

App de Switch para el port de prueba de [Oot-GonDog](https://github.com/sthifen/Oot-GonDog): actualiza, cambia de versión y comprime las texturas desde la consola. No trae nada del juego: hace falta tenerlo ya funcionando con una copia propia.

- **Versiones:** qué trae cada una (sale de las notas del release) y el botón para instalarla. Comprueba las descargas y, si algo falla, deja lo que había.
- **Texturas:** quita los niveles que `texture_size` nunca dibuja. No se puede deshacer desde la app. Si cambia lo que hace, sube `kRecipe` en `source/core.hpp` y a la gente le sale «Actualizar».
  Si ya se recortaron con otra herramienta (el `comprimir-texturas` de PC, el NSP 81), lo reconoce mirando una muestra de las texturas.
- **GitHub:** quiénes lo hacen y un QR al repositorio.

Copia `gondog.nro` a `/switch/gondog/`.

Un release aparece en la app si trae un solo `.nsp`, `game.ini` y `settings.ini`. Si además trae `gondog.nro`, la app ofrece actualizarse. Las notas que dicen «Versión vieja» o «No la uses» la marcan como vieja.

`./build.sh` compila con podman. `./build-pc.sh` hace la versión de prueba para PC.

La interfaz viene de Lienzo y el registro en el HOME de Caldera. `texdiet` es de Ounce2NX (MIT).

Licencia: GPL-3.0.

Para sacar una versión de la app: sube el número en `VERSION`, compila y adjunta `gondog.nro` al release. `source/known.inc` tiene las huellas de las versiones anteriores, para reconocerlas aunque se instalaran con otro programa.
