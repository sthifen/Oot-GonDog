<p align="center"><img src="docs/gondog/banner.webp" alt="Oot GonDog: Ocarina of Time de Switch 2, en una Switch 1"></p>

<p align="center">
<a href="../../releases/latest"><img alt="Última versión" src="https://img.shields.io/github/v/release/sthifen/Oot-GonDog?label=versi%C3%B3n&color=7d1f14&labelColor=2c1d11&style=for-the-badge"></a>
<a href="../../releases"><img alt="Descargas" src="https://img.shields.io/github/downloads/sthifen/Oot-GonDog/total?label=descargas&color=86541a&labelColor=2c1d11&style=for-the-badge"></a>
<a href="../../issues"><img alt="Reportes" src="https://img.shields.io/github/issues/sthifen/Oot-GonDog?label=reportes&color=3a2110&labelColor=2c1d11&style=for-the-badge"></a>
</p>

<p align="center"><b><a href="https://sthifen.github.io/Oot-GonDog/">Tutorial con animaciones y descargas</a></b></p>

<p align="center"><b><a href="../../releases/latest">Descargar</a> · <a href="#instalar">Instalar</a> · <a href="#calidad-gráfica-pulsa--y--a-la-vez">Calidad: + y −</a> · <a href="#las-técnicas">Las técnicas</a> · <a href="gondog/LEEME.md">Para desarrollar</a></b></p>

Un juego hecho para una consola con unas 4 veces más gráficos y el triple de RAM, corriendo **de forma nativa** en una Switch 1. Sin streaming: el código del juego corre en tu consola. Lo hacemos sthifen y gonplop sobre [Ounce2NX](OUNCE2NX.md).

> [!IMPORTANT]
> Es un experimento, no una copia fiel. Se recortan vegetación, sombras y niebla, y hay bajones al cargar zonas. Necesitas **tu propia copia del juego** y tus propios shaders: aquí no hay ninguno.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Cómo va

La versión actual es la **202**. En nuestra consola, jugando:

| Dónde | FPS |
|---|---|
| En la mano, calidad **Rendimiento** | **27 a 30** |
| En la mano, calidad **Aventura**, la recomendada | **26 a 29** |
| En la mano, calidad **Extremo** | 15 a 20 |
| En el dock, calidad **Tele** | 27 a 30 en zonas normales, medido con la 130 |

Medido con las texturas comprimidas y con todos los shaders rápidos, que son los mismos que hace [GonDog](#gondog-la-app) en tu consola. Sin ellos puede ir bastante más lento, y al cargar zonas siempre baja.

> [!WARNING]
> **El juego sube los relojes solo mientras juegas:** CPU a 1785 MHz, y GPU a 614 en la mano o 921 en el dock. Gasta más batería y calienta más. Para quitarlo, borra las líneas `cpu_mhz`, `gpu_mhz` y `gpu_mhz_docked` de `game.ini`.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Calidad gráfica: pulsa + y − a la vez

<p align="center"><img src="docs/gondog/menu-mas-menos.webp" width="760" alt="Dibujo de una Switch con los botones − y + marcados y el menú de gráficos abierto: un pergamino con las secciones Imagen y Paisaje"></p>

1. **Entra a tu partida.** El menú solo existe dentro del juego.
2. **Pulsa + y − al mismo tiempo.** El − está a la izquierda y el + a la derecha.
3. **Cambia la calidad con izquierda y derecha** de la cruceta. Se nota al momento, sin reiniciar. Con arriba y abajo vas a las otras filas.
4. **Cierra con B**, o con + y − otra vez. Queda guardado.

| Calidad | Para qué | Resolución | Plantas |
|---|---|---|---|
| **Mínimo** | Solo velocidad | La más pequeña | Ninguna |
| **Rendimiento** | La más estable | 546×307 o más | Pocas |
| **Medio** | Un poco más bonita | Cambia según la zona | Medias |
| **Aventura** (empieza aquí) | Se ajusta sola en cada zona | Cambia según la zona | Todas |
| **Extremo** | Todo al máximo, la más pesada | 1024×576 | Todas |
| **Tele** | Para el dock | 640×360 o más | Medias |

- **Aventura** mira cuánto trabajo da la zona y cambia la imagen poco a poco: bajo el agua y en interiores se ve mejor, y en los campos grandes cuida los FPS.
- **Ajustes finos:** ábrelos para cambiar cada cosa por separado. Cada opción dice para qué sirve.
- **El dock y la mano guardan cada uno su calidad.** La primera vez, ponla en el dock, abre el menú y elige **Tele**.
- **El juego no se pausa** con el menú abierto. Link se queda quieto, pero los enemigos no.
- Los FPS salen arriba del menú.
- **¿Se cierra o ya no abre después de subir la calidad?** Borra `menu.txt` y `menu-dock.txt` de `switch/ounce2nx/games/oot-test/` y vuelve a Aventura.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Shaders rápidos: un botón

**Es lo que más FPS da, y no viene en la descarga:** los shaders salen de tu copia del juego. Desde GonDog 1.4 los hace la propia Switch, sin PC.

1. Abre GonDog con Zelda cerrado y la consola enchufada.
2. Entra a **Preparar** y pulsa **Preparar todo**. La primera parte tarda alrededor de hora y media, y con ella ya puedes jugar.
3. Sigue sola con los demás, más o menos lo mismo: son de lugares a los que casi no se entra. Pausa con **B** cuando quieras y otro día sigue donde quedó.

**¿Más rápido?** Con [GonDog para PC](#gondog-para-pc-más-rápido) los hace tu computadora en menos de una hora y los pasa a la Switch por el cable.

Son los mismos que usamos nosotros, comprobados uno por uno. **Si los hiciste con una versión anterior o con el programa de PC,** GonDog hace solo los que cambiaron.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## GonDog, la app

Un botón deja el juego listo. Todo sale de tu copia, en la propia consola.

| Preparar | Mods | Portada |
|---|---|---|
| <img src="docs/gondog/app-preparar.png" alt="Pantalla Preparar de GonDog, con todo listo"> | <img src="docs/gondog/app-mods.png" alt="Lista de mods de GonDog"> | <img src="docs/gondog/app-portada.png" alt="Pantalla para elegir la portada del juego"> |

- **Preparar:** instala la versión recomendada, aligera las texturas, agrega el suelo nítido y las texturas altas de Link, y hace los shaders rápidos. Si falta algo, lo pide: lo sueltas desde la PC en la página que abre la Switch.
- **Mods:** 13 mods de [GameBanana](https://gamebanana.com) con un botón: otros Links, espadas, escudos y enemigos. Se bajan de la página de su autor. También puedes subir el tuyo desde el celular o la PC, y usarlos o apagarlos ahí mismo.
- **Árboles completos:** al preparar el juego en la PC, los pinos y setos de cerca quedan en un triángulo. En **Mods** los recuperas con la carpeta `romfs` de tu copia.
- **Portada:** cambia el icono de Zelda en el menú HOME, con las nuestras o con una imagen tuya.
- **Versiones:** instala la que quieras, con respaldo de la anterior.
- **Reportar:** junta los registros y los bajas al celular con un QR.
- **Avisos:** te dice cuando sale algo nuevo, también de la app.

### GonDog para PC, más rápido

La misma app, para Windows y Linux. Hace el trabajo con tu computadora y lo pasa a la Switch por el cable USB. No hay que instalarla.

1. Baja de la [última versión](../../releases/latest) `GonDog-Windows.exe` (Windows 10 u 11) o `GonDog-Linux-x86_64.AppImage`. En Linux, márcalo como ejecutable.
2. En la Switch, con Zelda cerrado, abre **DBI** y elige **Run MTP responder**. Conecta el cable. No abras DBI con el icono de Zelda: al instalar se cerraría.
3. Abre GonDog en la PC: la encuentra sola. Entra a **Preparar** y pulsa **Preparar todo**.

- **Sin cable:** mete la tarjeta SD en la PC y elígela al abrir.
- **¿Se soltó el cable?** Lo hecho queda en la PC. Al volver a conectarla, sigue donde iba. No abras Zelda hasta que termine.
- Hacen falta 20 GB libres en la PC mientras aligera el juego; al terminar se borran. Con la tarjeta metida en la PC, no.
- La **portada** se cambia desde la consola.
- Windows puede avisar que no conoce el programa: **Más información** y **Ejecutar de todas formas**.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Instalar

Paso a paso, con animaciones: **[sthifen.github.io/Oot-GonDog](https://sthifen.github.io/Oot-GonDog/)**

1. Ten el juego funcionando con [Ounce2NX para Zelda](OUNCE2NX.md) y tu propia copia.
2. Baja `gondog.nro` de la [última versión](../../releases/latest) y ponlo en `switch/gondog/` de la SD.
3. Ábrelo desde el menú homebrew, con Zelda cerrado, internet y la consola enchufada.
4. Entra a **Preparar** y pulsa **Preparar todo**: instala la versión, aligera el juego y hace los [shaders rápidos](#shaders-rápidos-un-botón).
5. Ya dentro del juego, pulsa **+ y − a la vez** para [elegir la calidad](#calidad-gráfica-pulsa--y--a-la-vez). Empieza con **Aventura**.

Antes de comprimir texturas, guarda una copia de `romfs.o2n-image`: no se puede deshacer desde la app.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Las técnicas

<p align="center"><img src="docs/gondog/medidas.webp" alt="Reducción medida de seis técnicas"></p>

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
| 🎚️ | **Menú + y −** | Cambia resolución, distancia y plantas con el juego abierto | 6 calidades | sthifen |
| 🧺 | **Mallas en lotes** | Agrupa mallas pequeñas en un solo envío | Sin medir por separado | WhiteCoreWebUI, sthifen |

Las medidas salen de pruebas distintas, así que no se suman. Lo que se probó, lo que sirvió y lo que no está en la [historia completa](gondog/sthifen/historial/HISTORIA.md).

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Ayuda a mejorarlo

- **¿Se cerró o se ve mal?** Entra a **Reportar** en GonDog antes de volver a jugar y [abre un reporte](../../issues/new).
- **¿Programas?** Empieza por [gondog/LEEME.md](gondog/LEEME.md). El motor gráfico está en `src/runtime/nvn_dk.c`.
- **¿Te gustó?** Deja una ⭐ para que más gente lo encuentre.

<p align="center"><img src="docs/gondog/adorno.svg" width="320" alt=""></p>

## Créditos y licencias

[traumzip](https://github.com/traumzip/Ounce2NX) creó Ounce2NX. [arthur-moebios](https://github.com/arthur-moebios/Ounce2NX) hizo el port de Zelda en el que nos basamos, y [WhiteCoreWebUI](https://github.com/WhiteCoreWebUI/Ounce2NX) lo continúa. La lista completa está en [OUNCE2NX.md](OUNCE2NX.md#credits).

El código es MIT, salvo la app GonDog (`gondog/app`), que es GPL-3.0.

Proyecto de fans sin relación con Nintendo; los nombres de juegos y consolas son de sus dueños. No incluye juegos, claves ni shaders, y no ayudamos a conseguirlos. No compartas los archivos que generes de tu copia.
