<p align="center"><img src="docs/gondog/banner.png" alt="Oot GonDog: Ocarina of Time de Switch 2, en una Switch 1"></p>

<p align="center">
<a href="../../releases/latest"><img alt="Última versión" src="https://img.shields.io/github/v/release/sthifen/Oot-GonDog?label=versi%C3%B3n&color=047857&style=for-the-badge"></a>
<a href="../../releases"><img alt="Descargas" src="https://img.shields.io/github/downloads/sthifen/Oot-GonDog/total?label=descargas&color=0f766e&style=for-the-badge"></a>
<a href="../../issues"><img alt="Reportes" src="https://img.shields.io/github/issues/sthifen/Oot-GonDog?label=reportes&color=b45309&style=for-the-badge"></a>
</p>

<p align="center"><b><a href="https://sthifen.github.io/Oot-GonDog/">Tutorial con animaciones y descargas</a></b></p>

<p align="center"><b><a href="../../releases/latest">Descargar</a> · <a href="#instalar">Instalar</a> · <a href="#calidad-gráfica-pulsa--y--a-la-vez">Calidad: + y −</a> · <a href="#las-técnicas">Las técnicas</a> · <a href="gondog/LEEME.md">Para desarrollar</a></b></p>

Un juego hecho para una consola con unas 4 veces más gráficos y el triple de RAM, corriendo **de forma nativa** en una Switch 1. Sin streaming: el código del juego corre en tu consola. Lo hacemos sthifen y gonplop sobre [Ounce2NX](OUNCE2NX.md).

> [!IMPORTANT]
> Es un experimento, no una copia fiel. Se recortan vegetación, sombras y niebla, y hay bajones al cargar zonas. Necesitas **tu propia copia del juego** y tus propios shaders: aquí no hay ninguno.

## Cómo va

| En nuestra consola | FPS de media |
|---|---|
| Con overclock (CPU 1785, GPU 614 MHz) | **28,8** |
| Sin overclock | unos **20** |

Medido jugando, con calidad **Rendimiento**, las texturas comprimidas y los [shaders rápidos](gondog/sthifen/shaders-rapidos/LEEME.md) que generas tú. Sin ellos puede ir bastante más lento, y al cargar zonas siempre baja. La versión actual es la **100**.

## Calidad gráfica: pulsa + y − a la vez

<p align="center"><img src="docs/gondog/menu-mas-menos.png" width="760" alt="Dibujo de una Switch con los botones − y + marcados y el menú de gráficos abierto"></p>

1. **Entra a tu partida.** El menú solo existe dentro del juego.
2. **Pulsa + y − al mismo tiempo.** El − está a la izquierda y el + a la derecha.
3. **Cambia la calidad con izquierda y derecha** de la cruceta. Se nota al momento, sin reiniciar. Con arriba y abajo vas a las otras filas.
4. **Cierra con B**, o con + y − otra vez. Queda guardado.

| Calidad | Resolución | Objetos y árboles | Plantas | Sombra de hojas |
|---|---|---|---|---|
| **Rendimiento** (empieza aquí) | 546×307 | Cerca | Pocas | No |
| **Medio** | 640×360 | Media | Medias | No |
| **Calidad** | 768×432 | Lejos | Muchas | Sí |
| **Extremo** (el más pesado) | 1024×576 | Máxima | Todas | Sí |

- **El juego no se pausa** con el menú abierto. Link se queda quieto, pero los enemigos no.
- Sube de una en una y mira los FPS arriba del menú. Extremo bajó a 19 FPS en una zona, con overclock.
- **¿Se cierra o ya no abre después de subir la calidad?** Borra `menu.txt` de `switch/ounce2nx/games/oot-test/` y vuelve a Rendimiento.

## Shaders rápidos: para que te vaya igual que a nosotros

**Es lo que más FPS da, y no viene en la descarga:** los shaders salen de tu copia del juego, así que los generas tú. Hace falta una PC con Linux y la carpeta de extracción que quedó al hacer tu `shaders.pack`.

```sh
git clone --depth 1 https://github.com/sthifen/Oot-GonDog
cd Oot-GonDog/gondog/sthifen/shaders-rapidos
./preparar.sh
python3 rapidos.py --extraccion CARPETA_DE_LA_EXTRACCION --salida nuevo
```

Tarda unos 7 minutos en un PC de 12 hilos. Copia `nuevo/shaders.fix.pack` a `switch/ounce2nx/games/oot-test/`, y **guarda antes el que tenías**. Con la misma copia del juego sale un archivo idéntico al que usamos nosotros. [Requisitos y detalles](gondog/sthifen/shaders-rapidos/LEEME.md).

## GonDog, la app

Actualizar ya no es copiar archivos a mano.

| Cambia de versión | Reporta un problema |
|---|---|
| <img src="docs/gondog/app-versiones.png" alt="Pantalla de versiones de GonDog"> | <img src="docs/gondog/app-reportar.png" alt="Pantalla para reportar un problema"> |

- **Versiones:** instala la que quieras, con respaldo de la anterior.
- **Texturas:** las recorta en la propia consola, aligera la luz de los exteriores y reconoce si ya lo hiciste.
- **Reportar:** junta los registros y los bajas al celular con un QR.
- **Avisos:** te dice cuando sale algo nuevo, también de la app.

## Instalar

Paso a paso, con animaciones: **[sthifen.github.io/Oot-GonDog](https://sthifen.github.io/Oot-GonDog/)**

1. Ten el juego funcionando con [Ounce2NX para Zelda](OUNCE2NX.md) y tu propia copia.
2. Baja `gondog.nro` de la [última versión](../../releases/latest) y ponlo en `switch/gondog/` de la SD.
3. Ábrelo desde el menú homebrew, con Zelda cerrado, y en **Versiones** instala la recomendada.
4. **No te saltes este:** genera los [shaders rápidos](#shaders-rápidos-para-que-te-vaya-igual-que-a-nosotros) en una PC con Linux. Son lo que más FPS da.
5. Ya dentro del juego, pulsa **+ y − a la vez** para [elegir la calidad](#calidad-gráfica-pulsa--y--a-la-vez).

Antes de comprimir texturas, guarda una copia de `romfs.o2n-image`: no se puede deshacer desde la app.

## Las técnicas

<p align="center"><img src="docs/gondog/medidas.png" alt="Reducción medida de seis técnicas"></p>

| | Técnica | Qué hace | Qué medimos | De quién |
|---|---|---|---|---|
| 🧩 | **Shaders traducidos** | Convierte en PC los shaders de Switch 2 a código de la Switch 1 | Sin esto no se dibuja nada | Ounce2NX |
| 🕸️ | **Mallas emuladas** | La Switch 1 no tiene *mesh shaders*: se calculan con cómputo | Sin esto falta buena parte del mundo | arthur-moebios |
| 💡 | **Una luz en vez de ocho** | Cada vértice lee una sola sonda de luz, la que más pesa | 0,486 → 0,068 µs por vértice, 7 veces menos | sthifen |
| 🖼️ | **Texturas recortadas** | Quita del juego los niveles que nunca se dibujan | 18 045 texturas: 2231 → 213 MiB | sthifen |
| 🎥 | **Solo lo que ve la cámara** | Lo que queda fuera de la vista no se dibuja, ni su sombra | Sin medir por separado | sthifen |
| 🏔️ | **Lejos y pequeño, fuera** | Los objetos lejanos que casi no se ven no se dibujan | Sin medir por separado | sthifen |
| 🌿 | **Plantas quietas** | Pasto y hojas sin viento, y menos cuanto más lejos | Pasto 6,3 → 3,9 ms; hojas 3,45 → 2,46 ms | sthifen |
| 📦 | **RAM comprimida** | Guarda comprimida la memoria que no se usa | Unos 890 MiB empaquetados, a cerca del 40 % de su tamaño, en una partida | Ounce2NX, arthur-moebios, WhiteCoreWebUI |
| 🎞️ | **Cuadros generados** | Crea una imagen intermedia entre dos reales | Su costo bajó de 8,6 a 4,4 ms. Apagado desde la 100: sin él queda más GPU para el juego | sthifen |
| ⏱️ | **Velocidad real** | El juego avanza según el tiempo que pasó, hasta 30 FPS | Emulado en PC: con 37 ms por cuadro da 27 FPS a velocidad normal | sthifen |
| 🔁 | **Menos órdenes repetidas** | No vuelve a enviar a la GPU lo que ya tiene puesto | 4000 → 1700 llamadas por cuadro | Ounce2NX |
| 🎚️ | **Menú + y −** | Cambia resolución, distancia y plantas con el juego abierto | 4 calidades; Rendimiento es la de la tabla de arriba | sthifen |
| 🧺 | **Mallas en lotes** | Agrupa mallas pequeñas en un solo envío | Sin medir por separado | WhiteCoreWebUI, sthifen |

Las medidas salen de pruebas distintas, así que no se suman. Lo que se probó, lo que sirvió y lo que no está en la [historia completa](gondog/sthifen/historial/HISTORIA.md).

## Ayuda a mejorarlo

- **¿Se cerró o se ve mal?** Entra a **Reportar** en GonDog antes de volver a jugar y [abre un reporte](../../issues/new).
- **¿Programas?** Empieza por [gondog/LEEME.md](gondog/LEEME.md). El motor gráfico está en `src/runtime/nvn_dk.c`.
- **¿Te gustó?** Deja una ⭐ para que más gente lo encuentre.

## Créditos y licencias

[traumzip](https://github.com/traumzip/Ounce2NX) creó Ounce2NX. [arthur-moebios](https://github.com/arthur-moebios/Ounce2NX) hizo el port de Zelda en el que nos basamos, y [WhiteCoreWebUI](https://github.com/WhiteCoreWebUI/Ounce2NX) lo continúa. La lista completa está en [OUNCE2NX.md](OUNCE2NX.md#credits).

El código es MIT, salvo la app GonDog (`gondog/app`), que es GPL-3.0.

Proyecto de fans sin relación con Nintendo; los nombres de juegos y consolas son de sus dueños. No incluye juegos, claves ni shaders, y no ayudamos a conseguirlos. No compartas los archivos que generes de tu copia.
