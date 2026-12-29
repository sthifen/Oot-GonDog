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
    .section .note.GNU-stack,"",%progbits
