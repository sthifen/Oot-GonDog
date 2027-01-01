# Oot GonDog: Zelda OoT (Switch 2) en Switch 1

Trabajo conjunto de sthifen y gonplop, basado en [Ounce2NX](https://github.com/arthur-moebios/Ounce2NX). Estado al 1/1/2027, **prueba202**.

> **Usa la 202.** Es un solo NSP, un `game.ini` y un `settings.ini`. No uses la 71 ni la 72: pueden cerrarse por un fallo de GPU.

| Carpeta | Qué tiene |
|---|---|
| la raíz del repo | Todo el código, con lo de la prueba202 |
| `gondog/app` | **GonDog**, la app de Switch que instala las versiones, prepara el juego, hace los shaders y pone mods (GPL-3.0; el resto del repo es MIT) |
| `gondog/banco-de-pruebas` | Pruebas en PC, revisor de `game.ini` y lectores de logs |
| `gondog/sthifen/shaders-rapidos` | `hacer_shaders.py`: un comando que hace los shaders de la 130 en Windows o Linux. Desde GonDog 1.4 los hace la consola |
| `gondog/sthifen/prueba202` | `game.ini` y `settings.ini` de la 202 |
| `gondog/sthifen/prueba130` | `game.ini` y `settings.ini` de la 130 |
| `gondog/sthifen/prueba100` | `game.ini` y `settings.ini` de la 100 |
| `gondog/sthifen/prueba90` | `game.ini` y `settings.ini` de la 90 |
| `gondog/sthifen/prueba80` | `game.ini`, `settings.ini` y `one-probe-80.txt` (mallas con una sola sonda de luz) |
| `gondog/sthifen/comprimir-texturas` | Recorta las texturas de tu copia a lo que se dibuja: lo que más RAM libera |
| `gondog/sthifen/prueba74` | `settings.ini` y tres `game.ini`: normal, `-fps` (mitad de pasto) y `-paredes` (para saber por qué faltan paredes) |
| `gondog/sthifen/prueba72` | Los ajustes de la 72, como referencia |
| Releases | NSP y ajustes de la 202, y el código del motor de shaders de GonDog. Los registros de consola no están aquí: pídelos a sthifen |
| `gondog/sthifen/historial` | `HISTORIA.md` (qué se probó, qué sirvió y qué no), ajustes de cada prueba, capturas y parches de diagnóstico |
| `gondog/gonplop` | Revisión de los parches de gonplop; su zip está pendiente |

No hay archivos del juego, claves ni paquetes de shaders (`.pack`): cada quien genera los suyos con su copia.

## Por dónde empezar
1. `gondog/sthifen/historial/HISTORIA.md`.
2. `games/oot-test/`: `README.md`, `STOCK-CLOCKS.md`, `PROGRESS.md`, `profile.ini` y `patches/`.
3. `docs/engine-switches.md`: qué hace cada clave.
4. El motor gráfico: `src/runtime/nvn_dk.c`. Memoria: `src/runtime/pack.c`. Lectura de `game.ini`: `src/common/config.c`.

## Usar el banco (Linux)
```
cd gondog/banco-de-pruebas
./probar.sh ../..                                  # pruebas del repo
./validar.sh ../.. ../sthifen/prueba202/game.ini    # debe acabar en "bad 0"
python3 comparar-ini.py uno.ini otro.ini
python3 analizar-logs/jugando.py <logs>/logs77-prueba71/last.log   # FPS y GPU solo jugando
python3 analizar-logs/tramos.py  <logs>/logs77-prueba71/last.log   # por tramo: FPS, GPU, tarjeta SD, memoria, relojes
```
Otros lectores: `hist.py` (reparto de tiempos), `reloj.py` (por frecuencia), `tir.py` (tirones), `ajuste.py` (costo por pasada, pide numpy). `costo.py` y `mesh.py` piden el `shaders.tsv` que sale de extraer tu propio juego; cambia la ruta en su línea 2.

Fallan 3 pruebas desde antes, no por estos cambios: 1 en `test_mesh_hidden` y 2 en `test_uam_omap` (estas solo si están las herramientas de shaders).

## Compilar
```
export DEVKITPRO=<tu devkitpro>
PATH=$DEVKITPRO/devkitA64/bin:$DEVKITPRO/tools/bin:$PATH make -C app FRONT=game -j8
python3 -I scripts/pack-game.py pack games/oot-test     # el NSP; pide tus claves
```

Para HOME, el empaquetador usa el icono de GonDog salvo que indiques otro en
`games/oot-test/local.ini`. La versión visible (p. ej. `Build 130`) se toma de
la etiqueta `pruebaNNN` de GitHub Actions o del commit actual. Sin etiqueta,
se usa la carpeta numerada más alta con ambos INI en `gondog/sthifen/`.
Para empaquetar otra versión, define `GONDOG_RELEASE_TAG=prueba130` con la
etiqueta correspondiente. Cada cambio requiere generar e instalar el NSP.

## Probar en consola
El NSP y los `.ini` van juntos: el cierre se arregla en el NSP, no en el `game.ini`. Para usar un `game-….ini`, renómbralo a `game.ini`.
Después de jugar, copia `switch/ounce2nx/games/oot-test/logs/last.log` antes de volver a abrir el juego.

## Qué trae la 100
- **Menú dentro del juego: + y − a la vez.** Cuatro calidades y cinco filas (resolución, objetos, árboles, plantas y sombra de hojas) que cambian en vivo. Se guarda en `menu.txt`, junto a `game.ini`; si se borra, vuelve a Rendimiento.
  - Código: `include/o2n/livemenu.h`, `src/common/livemenu.c` (lógica, con `tests/test_livemenu.py`), `src/runtime/modeprof.c` (aplicar y guardar), `menu_record` en `nvn_dk.c` (dibujo) y `games/oot-test/asm/98-live-menu.s` (lo que lee el juego).
  - En `game.ini`: `live = @opción 0xLUGAR 0xVALOR` pone un valor en la página de datos y `quality = Nombre opción…` arma una calidad.
  - Sustituye a las opciones `detail`, `foliage`, `trees`, `farhide`, `grass`, `ftrees` y `lshadow`.
  - `O2N_CODE_BRANCH_MAX` sube de 256 a 384: con el tope viejo este `game.ini` no arranca, así que **el NSP va primero**.
- **`frame_generation = off`:** deja unos 3,5 ms de GPU por cuadro para el juego.
- **Shaders rápidos:** `gondog/sthifen/shaders-rapidos`.
- Medido con overclock (1785/614) y calidad Rendimiento: 28,8 FPS de media en 32 822 cuadros, GPU 29,7 ms (prueba99, los mismos recortes sin menú). En Extremo, 19 FPS en una zona. Medio y Calidad no se midieron por separado.

## Qué trae la 90
- **Agua roja.** `gpu_barrier_l2 = on` y `gpu_l2_wait = lists`: la GPU lee lo que otro trabajo acaba de escribir. No los apagues por FPS. El modo nuevo `gpu_barrier_l2 = writes` (limpiar solo tras escrituras) devuelve el agua roja y no dio ganancia medible: no lo uses.
- **Luz de exteriores.** `comprimir-texturas` y GonDog cambian en `Bake/Probe/Scene/*/meta.bkprmb` el nivel más fino de 0 a 1 en 31 zonas. Fondo de sondas: 213 a 115 MiB. RAM libre mínima en juego: 53 a 135 MiB (una partida cada una).
- **`gpu_dispatch_hold`** acepta ahora 192 sombreadores. Con el follaje no se activó ninguna vez, así que va apagado.
- FPS: sin cambio claro frente a la 80 (17,8 contra 17,4 en movimiento, sin overclock).
- Shaders propios: recompilarlos con las opciones `--fast --flat-raw` de `o2n_shbuild.py` ayudó a la GPU en la consola de prueba. Cada quien los hace con su copia.

## Qué trajo la 80
- **Texturas.** Con `texture_size = 128` el juego cargaba niveles de hasta 1024 que nunca se dibujan. `comprimir-texturas` los quita del romfs: 18 045 texturas, de 2231 a 213 MiB. El pool 129 pasó de unos 690 a 384 MiB (en partidas distintas).
- **Luz de modelos.** Los sombreadores de vértices de `Model.Product` leían 8 sondas de luz por vértice; con una sola (`o2n_vsprobe.py`, `one_probe largest`) son 628 más y 52 mallas (`o2n_meshbuild.py --one-probe=one-probe-80.txt`). En el coliseo, dos de ellos costaban unos 20 ms por cuadro. El paquete no se publica: cada quien lo genera.
- **`farhide`.** Hasta la 79 solo quitaba la sombra de los modelos lejanos; ahora los pequeños no se dibujan (hoy en `asm/98-live-menu.s`).
- **Árboles lejanos fuera:** `gpu_skip = 73dc0b90c4082e43 25c4a740753e7d7a`.
- **`texture_astc_min`** (nueva, 128 o 256): con 128 un jugador vio bordes morados.
- **`gpu_trails = mesh`** marca ahora cada trabajo de las colas de cómputo sin esperar, para saber cuál cuelga la cola 2.

Medido (una partida, sin cierres, unos 10 200 cuadros): 15 a 20 FPS a 1020/461 y 20 a 24 a 1785/614; 9 a 14 al cargar zonas. La GPU sigue siendo el límite: 46 a 57 ms sin overclock.

## Lo que falta
- Cierre al cargar zonas: en la 77 y la 79 se colgó la cola 2 (cómputo) con unos 70 MiB libres. En la 80 no ha pasado, pero la causa no está confirmada. Si pasa, busca `compute trail q2` en `last.log`.
- La RAM libre aún bajó a 5 MiB en una carga.
- Quedan unos 2 GB de texturas sin recortar (capas agrupadas y las que no tienen niveles).
- Coliseo: `484d5d14` y `821d024c` ya usan una sonda y siguen en 3 a 4,5 ms.
- Paredes que faltan: sospecha en `offcam:on` o `gpu_hide_pieces` (`prueba74/game-paredes.ini` apaga las dos).
