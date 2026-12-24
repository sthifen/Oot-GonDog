# Oot GonDog: Zelda OoT (Switch 2) en Switch 1

Trabajo conjunto de sthifen y gonplop, basado en [Ounce2NX](https://github.com/arthur-moebios/Ounce2NX). Estado al 23/12/2026, prueba72.

| Carpeta | Qué tiene |
|---|---|
| la raíz del repo | Todo el código, con lo de la prueba72 |
| `gondog/banco-de-pruebas` | Pruebas en PC, revisor de `game.ini` y lectores de logs |
| `gondog/sthifen/prueba72` | `game.ini` y `settings.ini` de la 72 |
| Releases | NSP, `game.ini` y `settings.ini` de la 72. Los registros de consola (pruebas 44 a 77) no están aquí: pídelos a sthifen |
| `gondog/sthifen/historial` | `HISTORIA.md` (qué se probó, qué sirvió y qué no), ajustes de cada prueba, capturas y parches de diagnóstico |
| `gondog/gonplop` | Lo de gonplop (pendiente) |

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
./validar.sh ../.. ../sthifen/prueba72/game.ini    # debe acabar en "bad 0"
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
El NSP y los dos `.ini` van juntos: el `game.ini` de la 72 usa `memory_pack_pools`, que un NSP anterior no conoce. La prueba71 no se debe usar: se cierra.
Después de jugar, copia `switch/ounce2nx/games/oot-test/logs/last.log` antes de volver a abrir el juego.

## Lo que falta
- Llanuras: límite de GPU, unos 42 ms por cuadro (~22 FPS con 1785/614/1600).
- Castillo de Hyrule: unos 9 FPS.
- Cambio de zona: la memoria llega a 0–2 MiB libres. En el log de la 71, 25 esperas, 10,7 s en total.
- Ideas sin probar: `memory_game_budget_mib` 1792, quitar árboles lejanos y plantas (`ftrees`, `plants`).
- La 72 se jugó sin cierre, pero su log aún no se ha leído.
