# Shaders rápidos: un comando

> **Desde GonDog 1.4 no hace falta esto:** la propia Switch hace los shaders, todos y más nuevos. Abre GonDog, entra a **Preparar** y pulsa **Preparar todo**. Este programa hace los de la Prueba 130; si ya los tienes, GonDog completa los que cambiaron.

Hace en tu PC, **desde tu propia copia del juego**, el `shaders.fix.pack` que más FPS da. Aquí no hay nada del juego, solo la receta: qué pasos lleva cada shader y la huella del resultado.

## Qué necesitas
- Una PC con **Windows o Linux de 64 bits** (x86_64), 8 GB de RAM y unos 4 GB libres.
- [Python 3.10 o más nuevo](https://www.python.org/downloads/). En Windows, marca «Add python.exe to PATH» al instalarlo.
- El juego ya funcionando en la tarjeta de tu Switch.

## Pasos
1. Baja [`hacer_shaders.py`](https://github.com/sthifen/Oot-GonDog/releases/latest/download/hacer_shaders.py).
2. Apaga la Switch y mete su tarjeta en la PC.
3. Abre una terminal en la carpeta donde lo bajaste y escribe:

```sh
python hacer_shaders.py
```

En Linux es `python3`. Busca el juego solo, baja las herramientas la primera vez (unos 40 MB) y hace los shaders. Al final pregunta si los copia a la tarjeta; el archivo que tenías queda como `shaders.fix.pack.antes`.

Tarda de 10 a 15 minutos en un PC de 12 hilos; en uno más lento, bastante más. No escribe nada en la tarjeta sin preguntar.

## Si no encuentra el juego
Dile dónde está la carpeta `oot-test` (la que tiene `game.ini` y `updates`):
```sh
python hacer_shaders.py "E:\switch\ounce2nx\games\oot-test"
```
Si conectas la consola por cable (MTP), copia antes esa carpeta a la PC: pesa unos 20 GB. Otras opciones: `python hacer_shaders.py --help`.

## Qué debe decir al final
`distintos: 0`, `no salieron: 0` y `dañados: 0`. Si dice que tu copia no tiene los shaders de la receta, es otra versión del juego.

## Qué cambia
- Shaders recompilados con mejor orden de instrucciones, unos con el compilador de este repo y otros con el de [Ounce2NX-Boost](https://github.com/RalphElMurr/Ounce2NX-Boost) (MIT).
- Una sonda de luz en vez de ocho en modelos y follaje; plantas lejanas quietas y con menos hojas.
- Desde la prueba130, un tope en diez shaders que suman en memoria compartida: uno que no terminaba bajaba la Caverna de los Dodongos a 6 FPS.

**No compartas el `.pack` que salga: es contenido de tu juego.**

## Para desarrollar
- `hacer_shaders.py` baja `herramientas-shaders-{windows,linux}.zip` del release y comprueba su SHA-256. Dentro van los dos compiladores (uam, con los parches de este repo y de Ounce2NX-Boost), el traductor con .NET, una biblioteca zstd, este repo en lo que hace falta y las licencias. `empaquetar/` los arma.
- Para compilarlo todo tú en Linux: `./preparar.sh` y luego `python3 rapidos.py --extraccion CARPETA --salida nuevo`. Pide `git meson ninja bison flex`, un compilador de C++, `mako` y el SDK de .NET 10.
