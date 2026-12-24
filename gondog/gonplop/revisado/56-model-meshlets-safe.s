//! base = 0x1000
//! option = meshlet:safe off Model meshlets: selective native VS/PS (test)
//! note = meshlet:safe 239 verified Model.Product.110 plain row twins; all other models stay mesh. Do not combine with meshlet:vs.
//! patch = @meshlet:safe main+0x42eb20 0xa940a029 b:{validate} Build the program from a verified plain twin
//! patch = @meshlet:safe main+0x14d21f0 0xb940e008 b:{index_override} Use the mapped plain variation index
//! patch = @meshlet:safe main+0x42ec44 0x2a1403e0 b:{return_clear} Clear the temporary variation tag on every return
//
// Model.Product.110 only. The material records at FSHA+0x80 (model, plain)
// and +0x180 (model_meshlet_taskmesh_override, mesh) have relative pointers
// that identify this exact pair. The hook runs before 42eb20 copies the
// material into the output object, so the object, code table and later caller
// all use the plain record. x17 carries a tagged plain FSHA row to
// 14d21f0; it is cleared there. No FSHA record is written.
//
// The table contains FSHA rows, not BNSH indices. Each pair has one plain
// candidate with the same pixel code/control (except variant ID 0x20..0x2f),
// the same SPH output mask, exactly VS+PS stages, and identical 21-word
// static key rows. The runtime checks that last condition again. Ambiguous
// and unmatched rows retain the original mesh path. Untested on a console;
// host assembly/check only.
    .text
    .p2align 4
validate:
    // Preserve every register used by the lookup. x1 is intentionally
    // replaced only on the verified plain-twin path.
    stp     x8, x9, [sp, #-16]!
    stp     x10, x11, [sp, #-16]!
    stp     x12, x13, [sp, #-16]!
    stp     x14, x15, [sp, #-16]!
    stp     x16, x17, [sp, #-16]!
    mov     x8, x1
    cbz     x8, fallback

    // Identify the exact mesh material record before touching x8-0x100.
    ldr     x9, [x8, #0x90]
    sub     x9, x9, x8
    mov     x10, #0x6d50
    movk    x10, #0xe1, lsl #16
    cmp     x9, x10
    b.ne    fallback
    ldr     x9, [x8, #0xa8]
    sub     x9, x9, x8
    mov     x10, #0x2e80
    movk    x10, #0x1154, lsl #16
    cmp     x9, x10
    b.ne    fallback
    ldr     w9, [x8, #0x98]
    cmp     w9, #0x38
    b.ne    fallback
    ldr     w9, [x8, #0xc0]
    cmp     w9, #8
    b.ne    fallback
    ldr     w9, [x8, #0xd8]
    cmp     w9, #0x19c
    b.ne    fallback
    ldr     x9, [x8, #0xa8]
    cbz     x9, fallback
    ldr     w10, [x9, #0x7c]
    cmp     w10, #1683
    b.ne    fallback

    // The preceding record is the plain model only after its own relative
    // pointers match the same FSHA layout.
    sub     x16, x8, #0x100
    ldr     x9, [x16, #0x90]
    sub     x9, x9, x16
    mov     x10, #0x1448
    movk    x10, #0x17, lsl #16
    cmp     x9, x10
    b.ne    fallback
    ldr     x9, [x16, #0xa8]
    sub     x9, x9, x16
    mov     x10, #0xcf80
    movk    x10, #0xf, lsl #16
    cmp     x9, x10
    b.ne    fallback
    ldr     w9, [x16, #0x98]
    cmp     w9, #0x38
    b.ne    fallback
    ldr     w9, [x16, #0xc0]
    cmp     w9, #8
    b.ne    fallback
    ldr     w9, [x16, #0xd8]
    cmp     w9, #0x19c
    b.ne    fallback
    ldr     x9, [x16, #0xa8]
    cbz     x9, fallback
    ldr     w10, [x9, #0x7c]
    mov     w11, #23346
    cmp     w10, w11
    b.ne    fallback

    ldrsw   x9, [x8, #0xe0]
    cmp     x9, #0
    b.lt    fallback
    cmp     x9, #1683
    b.hs    fallback

    // Binary search the sorted (mesh variation, plain variation) pairs.
    adr     x10, twin_table
    mov     w11, #239
    mov     w12, #0
    mov     w13, w11
search:
    cmp     w12, w13
    b.hs    fallback
    add     w14, w12, w13
    lsr     w14, w14, #1
    mov     w15, w14
    lsl     x15, x15, #3
    add     x14, x10, x15
    ldr     w15, [x14]
    cmp     w9, w15
    b.eq    found
    b.lo    set_high
    add     w12, w14, #1
    b       search
set_high:
    mov     w13, w14
    b       search
found:
    ldr     w15, [x14, #4]
    mov     w11, #23346
    cmp     w15, w11
    b.hs    fallback

    // Keep the plain row in x17 while checking the complete static key.
    // The key row stride is (21 static + 1 dynamic) words = 0x58.
    mov     x17, x15
    ldr     x10, [x8, #0x90]
    ldr     x11, [x16, #0x90]
    mov     x12, #88
    mul     x13, x9, x12
    add     x13, x10, x13
    mul     x14, x17, x12
    add     x14, x11, x14
    mov     w15, #21
compare_static:
    ldr     w10, [x13], #4
    ldr     w11, [x14], #4
    cmp     w10, w11
    b.ne    fallback
    subs    w15, w15, #1
    b.ne    compare_static

    // Tag x17 as 0x4e564f32_00000000 | (plain row + 1). The low word
    // is consumed and cleared by the 14d21f0 hook.
    add     w17, w17, #1
    movz    x9, #0x4f32
    movk    x9, #0x4e56, lsl #16
    mov     x9, x9, lsl #32
    orr     x17, x9, x17
    mov     x1, x16

    // Restore x8-x16 but keep the new x17 tag. The replaced LDP then reads
    // the selected plain record, just as the original instruction would.
    ldr     x16, [sp]
    ldp     x14, x15, [sp, #16]
    ldp     x12, x13, [sp, #32]
    ldp     x10, x11, [sp, #48]
    ldp     x8, x9, [sp, #64]
    add     sp, sp, #80
    ldp     x9, x8, [x1, #8]
    b       main_42eb24

fallback:
    ldp     x16, x17, [sp], #16
    ldp     x14, x15, [sp], #16
    ldp     x12, x13, [sp], #16
    ldp     x10, x11, [sp], #16
    ldp     x8, x9, [sp], #16
    ldp     x9, x8, [x1, #8]
    b       main_42eb24

    .p2align 4
return_clear:
    movz    x17, #0
    mov     w0, w20
    b       main_42ec48

    .p2align 4
index_override:
    // Only the tag written by validate overrides the record's index.
    movz    x9, #0x4f32
    movk    x9, #0x4e56, lsl #16
    mov     x9, x9, lsl #32
    mov     x10, x17
    lsr     x10, x10, #32
    cmp     x10, x9
    b.ne    original_index
    sub     w8, w17, #1
    movz    x17, #0
    b       main_14d21f4
original_index:
    ldr     w8, [x0, #224]
    b       main_14d21f4

    .p2align 4
twin_table:
    .word 0x00000009, 0x000002e2, 0x0000000a, 0x000002e3, 0x0000000d, 0x000002e6, 0x0000000e, 0x000002e7
    .word 0x0000000f, 0x000002e8, 0x00000010, 0x000002e9, 0x00000012, 0x000002fd, 0x00000013, 0x000002fe
    .word 0x00000016, 0x00000301, 0x00000017, 0x00000302, 0x00000018, 0x00000303, 0x00000019, 0x00000304
    .word 0x00000024, 0x000004ad, 0x00000025, 0x000004ae, 0x00000028, 0x000004b1, 0x00000029, 0x000004b2
    .word 0x0000002a, 0x000004b3, 0x0000002b, 0x000004b4, 0x00000036, 0x0000096c, 0x0000003a, 0x00000970
    .word 0x0000003b, 0x00000971, 0x0000003f, 0x000009a2, 0x00000043, 0x000009a6, 0x00000044, 0x000009a7
    .word 0x00000063, 0x00000a71, 0x00000067, 0x00000a75, 0x000000d0, 0x00000d03, 0x000000e2, 0x00000d8a
    .word 0x000000f3, 0x00000db6, 0x000000f4, 0x00000db7, 0x000000f7, 0x00000dba, 0x000000f8, 0x00000dbb
    .word 0x000000f9, 0x00000dbc, 0x000000fa, 0x00000dbd, 0x000000fc, 0x00000dbf, 0x000000fd, 0x00000dc0
    .word 0x00000100, 0x00000dc3, 0x00000101, 0x00000dc4, 0x00000103, 0x00000dc6, 0x00000129, 0x00000ebb
    .word 0x0000012d, 0x00000ebf, 0x0000012e, 0x00000ec0, 0x00000133, 0x00001051, 0x00000172, 0x0000122e
    .word 0x0000017a, 0x0000123f, 0x0000017e, 0x00001243, 0x0000017f, 0x00001244, 0x00000180, 0x00001245
    .word 0x00000181, 0x00001246, 0x00000183, 0x00001425, 0x00000184, 0x00001426, 0x00000187, 0x00001429
    .word 0x00000188, 0x0000142a, 0x0000018a, 0x0000142c, 0x0000019e, 0x0000177c, 0x000001a2, 0x00001780
    .word 0x000001ac, 0x00001808, 0x000001ae, 0x0000180a, 0x000001b0, 0x0000180c, 0x000001b4, 0x00001810
    .word 0x000001b5, 0x00001811, 0x000001be, 0x000018ce, 0x000001c0, 0x000018d0, 0x000001e6, 0x000019fb
    .word 0x000001e7, 0x000019fc, 0x000001ea, 0x000019ff, 0x000001eb, 0x00001a00, 0x000001ed, 0x00001a02
    .word 0x00000225, 0x000028b6, 0x00000229, 0x000028ba, 0x00000240, 0x00002934, 0x00000241, 0x00002935
    .word 0x00000244, 0x00002938, 0x00000245, 0x00002939, 0x00000247, 0x0000293b, 0x00000288, 0x00002cca
    .word 0x0000028c, 0x00002cce, 0x0000028d, 0x00002ccf, 0x000002a3, 0x00002fd0, 0x000002a4, 0x00002fd1
    .word 0x000002a7, 0x00002fd4, 0x000002a8, 0x00002fd5, 0x000002a9, 0x00002fd6, 0x000002aa, 0x00002fd7
    .word 0x000002b5, 0x0000331e, 0x000002b9, 0x00003322, 0x000002be, 0x00003378, 0x000002bf, 0x00003379
    .word 0x000002c2, 0x0000337c, 0x000002c3, 0x0000337d, 0x000002c5, 0x0000337f, 0x000002d0, 0x0000341a
    .word 0x000002d4, 0x0000341e, 0x000002d5, 0x0000341f, 0x000002d6, 0x00003420, 0x000002d7, 0x00003421
    .word 0x000002f4, 0x00003ada, 0x000002f5, 0x00003adb, 0x000002f8, 0x00003ade, 0x000002f9, 0x00003adf
    .word 0x000002fb, 0x00003ae1, 0x00000333, 0x00003eaf, 0x00000337, 0x00003eb3, 0x00000338, 0x00003eb4
    .word 0x0000037b, 0x00004686, 0x0000037c, 0x00004687, 0x0000037f, 0x0000468a, 0x00000380, 0x0000468b
    .word 0x00000381, 0x0000468c, 0x00000382, 0x0000468d, 0x00000384, 0x000046aa, 0x00000385, 0x000046ab
    .word 0x00000388, 0x000046ae, 0x00000389, 0x000046af, 0x0000038a, 0x000046b0, 0x0000038b, 0x000046b1
    .word 0x00000396, 0x00004728, 0x0000039b, 0x0000472d, 0x0000039f, 0x00004731, 0x000003a0, 0x00004732
    .word 0x000003a3, 0x00004735, 0x000003a4, 0x00004736, 0x000003a5, 0x00004737, 0x000003a6, 0x00004738
    .word 0x000003a8, 0x0000475e, 0x000003a9, 0x0000475f, 0x000003ac, 0x00004762, 0x000003ad, 0x00004763
    .word 0x000003af, 0x00004765, 0x000003e7, 0x00004944, 0x000003ec, 0x00004949, 0x000003f0, 0x0000494d
    .word 0x000003f5, 0x00004952, 0x000003f9, 0x00004956, 0x000003fe, 0x0000495b, 0x00000402, 0x0000495f
    .word 0x00000407, 0x00004964, 0x00000426, 0x00004a2e, 0x0000042a, 0x00004a32, 0x0000042b, 0x00004a33
    .word 0x0000042f, 0x00004a52, 0x00000433, 0x00004a56, 0x00000434, 0x00004a57, 0x00000438, 0x00004a6d
    .word 0x0000043c, 0x00004a71, 0x0000043d, 0x00004a72, 0x0000046e, 0x00004c26, 0x00000472, 0x00004c2a
    .word 0x00000473, 0x00004c2b, 0x00000477, 0x00004ec9, 0x0000047b, 0x00004ecd, 0x0000047c, 0x00004ece
    .word 0x00000480, 0x00004f11, 0x00000484, 0x00004f15, 0x00000485, 0x00004f16, 0x00000492, 0x00004f7d
    .word 0x00000496, 0x00004f81, 0x000004c8, 0x00005082, 0x000004c9, 0x00005083, 0x000004cc, 0x00005086
    .word 0x000004cd, 0x00005087, 0x000004ce, 0x00005088, 0x000004cf, 0x00005089, 0x000004ec, 0x00005349
    .word 0x000004ed, 0x0000534a, 0x000004f0, 0x0000534d, 0x000004f1, 0x0000534e, 0x000004f2, 0x0000534f
    .word 0x000004f3, 0x00005350, 0x000004fe, 0x000054ba, 0x000004ff, 0x000054bb, 0x00000502, 0x000054be
    .word 0x00000503, 0x000054bf, 0x00000504, 0x000054c0, 0x00000505, 0x000054c1, 0x0000052b, 0x00005619
    .word 0x0000052c, 0x0000561a, 0x0000052f, 0x0000561d, 0x00000530, 0x0000561e, 0x00000531, 0x0000561f
    .word 0x00000532, 0x00005620, 0x0000053d, 0x0000566a, 0x00000541, 0x0000566e, 0x00000542, 0x0000566f
    .word 0x00000546, 0x0000567c, 0x0000054a, 0x00005680, 0x0000054b, 0x00005681, 0x00000558, 0x000056c4
    .word 0x0000055c, 0x000056c8, 0x0000055d, 0x000056c9, 0x00000561, 0x000056cd, 0x00000565, 0x000056d1
    .word 0x00000566, 0x000056d2, 0x00000573, 0x000056f1, 0x00000577, 0x000056f5, 0x00000578, 0x000056f6
    .word 0x000005a0, 0x0000571e, 0x000005a5, 0x00005723, 0x000005a9, 0x00005730, 0x000005ad, 0x00005734
    .word 0x000005ae, 0x00005735, 0x000005cd, 0x00005781, 0x000005ce, 0x00005782, 0x000005d1, 0x00005785
    .word 0x000005d2, 0x00005786, 0x000005d3, 0x00005787, 0x000005d4, 0x00005788, 0x000005df, 0x0000579c
    .word 0x000005e3, 0x000057a0, 0x000005e4, 0x000057a1, 0x000005e8, 0x000057ae, 0x000005ec, 0x000057b2
    .word 0x000005ed, 0x000057b3, 0x00000603, 0x000057e4, 0x00000607, 0x000057e8, 0x00000608, 0x000057e9
    .word 0x0000061e, 0x00005823, 0x00000623, 0x00005828, 0x00000630, 0x00005835, 0x00000631, 0x00005836
    .word 0x00000634, 0x00005839, 0x00000635, 0x0000583a, 0x00000636, 0x0000583b, 0x00000637, 0x0000583c
    .word 0x00000639, 0x00005847, 0x0000063a, 0x00005848, 0x0000063d, 0x0000584b, 0x0000063e, 0x0000584c
    .word 0x0000063f, 0x0000584d, 0x00000640, 0x0000584e, 0x0000066f, 0x00005a75, 0x00000670, 0x00005a76
    .word 0x00000673, 0x00005a79, 0x00000674, 0x00005a7a, 0x00000675, 0x00005a7b, 0x00000676, 0x00005a7c
    .word 0x00000678, 0x00005aa2, 0x0000067c, 0x00005aa6, 0x0000067d, 0x00005aa7
