# Lo de gonplop
Aquí va tu zip, ordenado: `game.ini`, `settings.ini`, notas y arreglos de shaders. Los cambios de código van en su propia rama. Nunca subir `.pack` ni otros archivos del juego.

## Revisión de tus parches (sthifen, 23/12, en PC, sin probar en consola)

**`56-model-meshlets-safe` no hace nada tal como está.** El gancho `validate` lee la fila en `[x8, #0xe0]`, que es la variación *por defecto* del modelo de shading, no la del material. En `Model.Product.110` (actualización 131072) vale `-1` en los dos registros, `model` (0x80) y `model_meshlet_taskmesh_override` (0x180), así que `cmp x9, #0; b.lt fallback` sale siempre.
- La tabla de 239 parejas no la revisé una por una. Los ganchos sí caen donde dicen, y `x17` sobrevive entre ellos.
- La fila del material se conoce después: `main+0x42ed60` arma el objeto por cada candidato de `main+0x42f5d0..0x42f80c`, y las opciones del material se ponen más tarde. Habría que engancharse donde ya se buscó la variación.
- Ojo: `56-model-meshlets` (todo a vertex shaders) se cierra al arrancar, `far 0x10`, `lr main+0xa618`: parece un búfer nulo. Puede que haya modelos sin índices normales.
- Choca con `92-offcam-edges` (los dos usan `cave+0x1000`). Hay sitio libre en `cave+0x600..0x1000`.

**Cuánto se puede ganar.** En la zona más pesada del log de la 72: 29 dibujos de malla cuestan ~24 ms y los ~1400 normales ~39 ms. Sin mallas seguiría lejos de 30 FPS.

| Parche | Estado |
|---|---|
| `97-grass-density` | La palabra coincide con el juego. Integrado en `games/oot-test/patches`, apagado |
| `98-postfx-skip` | `f8965bffbdf51d78` cuesta 0,3–0,9 ms. Sin integrar |
| `93-actor-culling` | La palabra coincide, pero no está claro que el efecto sea el que dice. Sin integrar |
