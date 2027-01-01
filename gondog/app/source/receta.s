/* La receta de los shaders rapidos (data/rapidos.bin), dentro del programa. */
    .section .rodata
    .global kReceta, kRecetaSize
    .balign 16
kReceta:
    .incbin "rapidos.bin"
1:
    .balign 4
kRecetaSize:
    .long 1b - kReceta
    /* Que shaders se usaron y en que orden, en muchas partidas: solo sus numeros (data/listas.bin). */
    .global kListas, kListasSize
    .balign 16
kListas:
    .incbin "listas.bin"
2:
    .balign 4
kListasSize:
    .long 2b - kListas
    .section .note.GNU-stack,"",%progbits
