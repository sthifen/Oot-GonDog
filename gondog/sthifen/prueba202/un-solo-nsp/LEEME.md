# Prueba 202 para un solo NSP

Cambios para que el programa lea el juego desde los datos del propio NSP, en vez de las carpetas de la SD. Es lo que lleva `prueba202-un-solo-nsp.bin`, que GonDog baja e instala solo cuando hace falta.

- `bundle.c` va en `src/runtime/` y `bundle.h` en `include/o2n/`.
- `un-solo-nsp.patch` se aplica en la raíz del repo con `patch -p1`.

El programa publicado se compiló con el menú solo en español, igual que la 202 de carpetas.
