# GonDog

App de Switch para el port de prueba de [Oot-GonDog](https://github.com/sthifen/Oot-GonDog): actualiza, cambia de versión, agrega adicionales y comprime las texturas desde la consola. No trae nada del juego: hace falta tenerlo ya funcionando con una copia propia.

- **Versiones:** qué trae cada una (sale de las notas del release) y el botón para instalarla. Comprueba las descargas y, si algo falla, deja lo que había.
- **Adicionales:** un solo botón que crea, con la copia del juego de cada quien, los paquetes de `mods/` (Malon, texturas altas de Link y suelo nítido), los pone en el menú + y − y **después** comprime. El orden importa: comprimir borra las texturas de las que salen.
  Comprimir quita los niveles que `texture_size` nunca dibuja y el más fino de la luz de 31 zonas. No se puede deshacer desde la app. Si cambia lo que hace, sube `kRecipe` en `source/core.hpp`.
  Si ya se comprimió, las texturas que faltan se piden a la PC: `source/lan.cpp` abre una página en la red local donde se sueltan solo los archivos que cambian al comprimir (3 y 4), y la app lee de ahí los trozos que necesita; lo demás lo lee de la SD. No se copian a la SD: comprimir también cambia tablas en las partes 0 y 2, y mezclarlas deja el juego sin abrir. Si pasó, `diet::repair` lo arregla (botón **Reparar**).
- **Reportar:** junta en un `.zip` los registros de las dos últimas partidas, los ajustes y el contexto (qué pasó, dónde, versión, texturas, shaders y consola). La propia Switch lo sirve en la red local con un QR y una clave al azar; la app no lo manda a ningún sitio. Se guardan los cinco últimos en `/switch/gondog/reportes/`.
- **GitHub:** quiénes lo hacen y un QR al repositorio.

Copia `gondog.nro` a `/switch/gondog/`.

Un release aparece en la app si trae un solo `.nsp`, `game.ini` y `settings.ini`. Si además trae `gondog.nro`, la app ofrece actualizarse. Las notas que dicen «Versión vieja» o «No la uses» la marcan como vieja.

`./build.sh` compila con podman. `./build-pc.sh` hace la versión de prueba para PC.

La interfaz viene de Lienzo y el registro en el HOME de Caldera. `texdiet` es de Ounce2NX (MIT).

El tema (`romfs/tema`) es dibujo propio, con las letras Almendra y Alegreya Sans (SIL OFL 1.1). `pc/` hace lo mismo que Adicionales desde Windows o Linux, por si no hay Wi-Fi.

Licencia: GPL-3.0.

Para sacar una versión de la app: sube el número en `VERSION`, compila y adjunta `gondog.nro` al release. `source/known.inc` tiene las huellas de las versiones anteriores, para reconocerlas aunque se instalaran con otro programa.
