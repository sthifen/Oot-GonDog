# GonDog

App de Switch para el port de prueba de [Oot-GonDog](https://github.com/sthifen/Oot-GonDog): actualiza, cambia de versión, agrega adicionales y comprime las texturas desde la consola. No trae nada del juego: hace falta tenerlo ya funcionando con una copia propia.

- **Versiones:** qué trae cada una (sale de las notas del release) y el botón para instalarla. Comprueba las descargas y, si algo falla, deja lo que había.
- **Preparar:** un solo botón. Si hace falta, primero instala la versión recomendada. Luego crea, con la copia del juego de cada quien, los paquetes de `mods/` (Malon, texturas altas de Link y suelo nítido), los pone en el menú + y −, **después** comprime, y al final hace `shaders.prekey` y los shaders. El orden importa: comprimir borra las texturas de las que salen.
  Comprimir quita los niveles que `texture_size` nunca dibuja y el más fino de la luz de 31 zonas. No se puede deshacer desde la app. Si cambia lo que hace, sube `kRecipe` en `source/core.hpp`.
  Si ya se comprimió, las texturas que faltan se piden a la PC: `source/lan.cpp` abre una página en la red local donde se sueltan solo los archivos que cambian al comprimir (3 y 4), y la app lee de ahí los trozos que necesita; lo demás lo lee de la SD. No se copian a la SD: comprimir también cambia tablas en las partes 0 y 2, y mezclarlas deja el juego sin abrir. Si pasó, `diet::repair` lo arregla (botón **Reparar**).
- **Shaders:** `source/rapidos.cpp` lee los del juego, los traduce a GLSL, les aplica la receta y los compila en la propia consola. `data/rapidos.bin` es la receta: los cambios de cada shader y la huella del resultado, no los shaders. Cada uno se compara con su huella; el que no sale igual se deja como estaba. Van en dos partes: los que se usan de verdad y el resto.
- **Mods:** `source/catalog.hpp` es la lista. Se bajan de la página de su autor en GameBanana y se convierten ahí mismo; no los repartimos. También se sube uno propio desde el celular o la PC, y los árboles completos desde la carpeta `romfs` de cada quien.
- **Portada:** cambia el icono de Zelda en el menú HOME.
- **Reportar:** junta en un `.zip` los registros de las dos últimas partidas, los ajustes y el contexto (qué pasó, dónde, versión, texturas, shaders y consola). La propia Switch lo sirve en la red local con un QR y una clave al azar; la app no lo manda a ningún sitio. Se guardan los cinco últimos en `/switch/gondog/reportes/`.
- **GitHub:** quiénes lo hacen y un QR al repositorio.

Copia `gondog.nro` a `/switch/gondog/`.

Un release aparece en la app si trae un solo `.nsp`, `game.ini` y `settings.ini`. Si además trae `gondog.nro`, la app ofrece actualizarse. Las notas que dicen «Versión vieja» o «No la uses» la marcan como vieja.

`./build.sh` compila con podman. `./build-pc.sh` hace la versión de prueba para PC.

Antes hace falta el motor de shaders, que no está en el repo por su tamaño: su código va en cada release como `gondog-motor-fuente.tar.xz`. Descomprímelo y ejecuta `./hacer.sh nx <ruta>/gondog/app` (o `pc`), que lo deja en `motor/`. Ahí mismo dice de dónde sale cada parte y su licencia.

Para probar una versión antes de publicarla, la de PC acepta otro servidor: `GONDOG_RELEASES` (la lista, como la de la API de GitHub) y `GONDOG_GITHUB` (en lugar de `https://github.com/`).

La interfaz viene de Lienzo y el registro en el HOME de Caldera. `texdiet` es de Ounce2NX (MIT).

El tema (`romfs/tema`) es dibujo propio, con las letras Almendra y Alegreya Sans (SIL OFL 1.1). `pc/personaje.cpp` es el programa viejo de Adicionales para la PC.

## GonDog para PC

Es esta misma app, con las mismas pantallas y el mismo motor; cambia de dónde salen los archivos. `pc/cable.cpp` guarda en la PC una copia de trabajo de lo pequeño de la tarjeta, trae lo grande a trozos cuando alguien lo pide (`cable::need`) y, cuando la app no está haciendo nada, pasa a la Switch lo que cambió. Con la Switch se habla por DBI: `pc/remoto_linux.cpp` (gvfs) y `pc/remoto_win.cpp` (WPD). También trabaja directo sobre la tarjeta SD.

El motor corre en procesos aparte, uno por núcleo (`pc/motor_pc.cpp`): si uno falla, se pierde ese shader y no la app. Cada shader se compara con su huella igual que en la consola.

Se compila dentro de dos imágenes de podman (recetas en `pc/imagen/`: poner en `fuentes/` curl 8.24.0, libarchive 3.8.12, SDL2 2.32.10, SDL2_ttf 2.24.0, xz 5.8.5, zlib 1.3.1 y zstd 1.5.7 con los nombres de `SHA256SUMS`, y `podman build -f Dockerfile.lin -t gondog-lin`, o `.win`), con `pc/app.sh lin|win <motor>` y `pc/appimage.sh`; el motor de cada una sale de `gondog-motor-fuente.tar.xz` (`hacer.sh pc`, `hacer-win.sh`). Para probar sin consola: `GONDOG_SWITCH=<carpeta>`, con la tarjeta en `<carpeta>/sd` y el juego instalado en `<carpeta>/instalado.nsp`.

Licencia: GPL-3.0.

Para sacar una versión de la app: sube el número en `VERSION`, compila y adjunta `gondog.nro` al release. `source/known.inc` tiene las huellas de las versiones anteriores, para reconocerlas aunque se instalaran con otro programa.
