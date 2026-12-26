# Shaders rápidos: los mismos que se usan en las pruebas

Genera en tu PC, **desde tu propia copia del juego**, el `shaders.fix.pack` con el que se prueba este port: misma velocidad y mismo aspecto. Aquí no hay nada del juego, solo la receta (qué pasos lleva cada shader y la huella del resultado).

## Qué necesitas
- Linux (o WSL en Windows, sin probar) y unos 3 GB libres.
- `git meson ninja bison flex`, un compilador de C++, Python 3 con `mako`, y el SDK de [.NET 10](https://dotnet.microsoft.com/download/dotnet/10.0) (con el 8 no sirve). `preparar.sh` te dice si falta algo.
- La **extracción** de tu juego: la carpeta con `shaders.tsv` y `parts/` que se crea al hacer tu `shaders.pack`. Si ya no la tienes, mira «Extract the shaders» en `docs/usage.md`.

## Pasos
```sh
./preparar.sh          # una sola vez, 1 o 2 minutos
python3 rapidos.py --extraccion CARPETA_DE_LA_EXTRACCION --salida nuevo
```
Tardó 7 min y medio en un PC de 12 hilos; en uno más lento, más. Copia `nuevo/shaders.fix.pack` junto a tu `shaders.pack` en la consola, y **guarda antes el que tenías**.

## Qué debe decir al final
`distintos: 0`, `no salieron: 0` y `dañados: 0`. Si dice que tu copia no tiene los shaders de la receta, es otra versión del juego.

## Qué cambia
- Shaders recompilados con mejor orden de instrucciones, unos con el compilador de este repo y otros con el de [Ounce2NX-Boost](https://github.com/RalphElMurr/Ounce2NX-Boost) (MIT).
- Una sonda de luz en vez de ocho en modelos y follaje; plantas lejanas quietas y con menos hojas.

**No compartas el `.pack` que salga: es contenido de tu juego.**
