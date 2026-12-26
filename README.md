<p align="center"><img src="docs/gondog/banner.png" alt="Oot GonDog: Ocarina of Time de Switch 2, en una Switch 1"></p>

<p align="center">
<a href="../../releases/latest"><img alt="Última versión" src="https://img.shields.io/github/v/release/sthifen/Oot-GonDog?label=versi%C3%B3n&color=047857&style=for-the-badge"></a>
<a href="../../releases"><img alt="Descargas" src="https://img.shields.io/github/downloads/sthifen/Oot-GonDog/total?label=descargas&color=0f766e&style=for-the-badge"></a>
<a href="../../issues"><img alt="Reportes" src="https://img.shields.io/github/issues/sthifen/Oot-GonDog?label=reportes&color=b45309&style=for-the-badge"></a>
</p>

<p align="center"><b><a href="https://sthifen.github.io/Oot-GonDog/">Tutorial con animaciones y descargas</a></b></p>

<p align="center"><b><a href="../../releases/latest">Descargar</a> · <a href="#instalar">Instalar</a> · <a href="#las-técnicas">Las técnicas</a> · <a href="gondog/LEEME.md">Para desarrollar</a></b></p>

Un juego hecho para una consola con unas 4 veces más gráficos y el triple de RAM, corriendo **de forma nativa** en una Switch 1. Sin streaming: el código del juego corre en tu consola. Lo hacemos sthifen y gonplop sobre [Ounce2NX](OUNCE2NX.md).

> [!IMPORTANT]
> Es un experimento, no una copia fiel. Se recortan vegetación, sombras y niebla, y hay bajones al cargar zonas. Necesitas **tu propia copia del juego** y tus propios shaders: aquí no hay ninguno.

## Cómo va

| Prueba 80, en portátil | FPS |
|---|---|
| Sin overclock | **15 a 20** en casi todo |
| Con overclock (CPU 1785, GPU 614 MHz) | **20 a 24** en casi todo |
| Al cargar zonas | 9 a 14 |

La versión actual es la **90**: arregla el agua roja y libera más RAM, con FPS parecidos. La tabla se midió en una Switch 1, en una partida, con las texturas recortadas y shaders arreglados que no se incluyen. El tuyo puede dar menos.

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
| 🎞️ | **Cuadros generados** | Crea una imagen intermedia entre dos reales | Su costo bajó de 8,6 a 4,4 ms | sthifen |
| ⏱️ | **Velocidad real** | El juego avanza según el tiempo que pasó, hasta 30 FPS | Emulado en PC: con 37 ms por cuadro da 27 FPS a velocidad normal | sthifen |
| 🔁 | **Menos órdenes repetidas** | No vuelve a enviar a la GPU lo que ya tiene puesto | 4000 → 1700 llamadas por cuadro | Ounce2NX |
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
