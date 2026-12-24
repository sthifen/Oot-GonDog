# Oot GonDog: Zelda OoT (Switch 2) en Switch 1

Trabajo conjunto de sthifen y gonplop, basado en [Ounce2NX](https://github.com/arthur-moebios/Ounce2NX). Estado al 23/12/2026, prueba74.

> **No uses la 71 ni la 72.** Pueden cerrarse por un fallo de GPU al cargar zonas con mucho follaje.

| Carpeta | Qué tiene |
|---|---|
| la raíz del repo | Todo el código, con lo de la prueba74 |
| `gondog/banco-de-pruebas` | Pruebas en PC, revisor de `game.ini` y lectores de logs |
| `gondog/sthifen/prueba74` | `settings.ini` y tres `game.ini`: normal, `-fps` (mitad de pasto) y `-paredes` (para saber por qué faltan paredes) |
| `gondog/sthifen/prueba72` | Los ajustes de la 72, como referencia |
| Releases | NSP y ajustes de la 74. Los registros de consola no están aquí: pídelos a sthifen |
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
./validar.sh ../.. ../sthifen/prueba74/game.ini    # debe acabar en "bad 0"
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

## Probar en consola
El NSP y los `.ini` van juntos: el cierre se arregla en el NSP, no en el `game.ini`. Para usar un `game-….ini`, renómbralo a `game.ini`.
Después de jugar, copia `switch/ounce2nx/games/oot-test/logs/last.log` antes de volver a abrir el juego.

## Lo que falta
- **Probar la 74 en consola.** El cierre está arreglado y con prueba en PC, pero nadie la ha jugado aún.
- Memoria: al cambiar de zona llega a 0 MiB libres (pasa en tres registros de la 72). Es otro problema: congela o cierra. `texheap:768` solo pone tope en sesiones largas.
- Zonas pesadas: 55–90 ms de GPU por cuadro. Ahí mandan los dibujos normales, no solo las mallas. No está confirmado que sea el Valle de las Sombras.
- Llanuras: ~42 ms de GPU (~22 FPS con 1785/614/1600). Castillo de Hyrule: unos 9 FPS.
- Paredes que faltan: sospecha en `offcam:on` o `gpu_hide_pieces`; `game-paredes.ini` apaga las dos.
- Ideas sin probar: `memory_game_budget_mib` 1792, quitar árboles lejanos y plantas (`ftrees`, `plants`).
