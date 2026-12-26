// Ocarina of Time: what the in-game menu changes (o2n/livemenu.h). Source of
// patches/98-live-menu.ini: run scripts/o2n_cave.py on this file after a
// change. It takes the place of the rows 80 (object detail), 85 and 87 (tree
// distance) and 88 (hide far models): the same sites, but how much comes from
// a word of the cave's data page at each use instead of from the code.
//
//   0x800  1 while the menu is open: the game reads no buttons and no sticks
//   0x804  share of the 3D's size (float), 0: the game's own dynamic resolution
//   0x808  models' level distances, times (float)
//   0x80c  trees', leaves' and undergrowth's distances, times (float)
//   0x810  hide small far models: 1 or 0
//
// Resolution: main+0x31c3fe0 gives each frame's share from the level the game
// picked; here the share it loads is replaced. w10 and w11 are free there.
//
// Trees: the game's default distances (Dist_LowTree 135) take the factor
// twice, as rows 85 and 87 did together; a scene's own take it once.
// Undergrowth: only the defaults (Dist_Undergrowth0 40), as row 85.
//
// Buttons: the five nn::hid::GetNpadStates the game calls run as they are,
// then the states they gave lose their buttons (+8) and sticks (+16, +24).
// With the menu shut, plus and minus together are taken out too.
// 0xda7a0xx: adrp x<n>, the data page (o2n/patch.h O2N_CAVE_DATA_MAGIC).
//! base = 0x500
//! option = res:auto on Resolución: 546x307 (auto)
//! option = res:640 off Resolución: 640x360
//! option = res:768 off Resolución: 768x432
//! option = res:1024 off Resolución: 1024x576
//! option = obj:cerca on Objetos: Cerca
//! option = obj:media off Objetos: Media
//! option = obj:lejos off Objetos: Lejos
//! option = obj:max off Objetos: Máxima
//! option = arb:cerca on Árboles: Cerca
//! option = arb:media off Árboles: Media
//! option = arb:lejos off Árboles: Lejos
//! option = arb:max off Árboles: Máxima
//! option = pla:pocas on Plantas: Pocas
//! option = pla:medias off Plantas: Medias
//! option = pla:muchas off Plantas: Muchas
//! option = pla:todas off Plantas: Todas
//! option = hoj:off on Sombra de hojas: No
//! option = hoj:on off Sombra de hojas: Sí
//! quality = Rendimiento res:auto obj:cerca arb:cerca pla:pocas hoj:off
//! quality = Medio res:640 obj:media arb:media pla:medias hoj:off
//! quality = Calidad res:768 obj:lejos arb:lejos pla:muchas hoj:on
//! quality = Extremo res:1024 obj:max arb:max pla:todas hoj:on
//! live = @res:auto 0x804 0x0
//! live = @res:640 0x804 0x3f200000
//! live = @res:768 0x804 0x3f400000
//! live = @res:1024 0x804 0x3f800000
//! live = @obj:cerca 0x808 0x3e800000
//! live = @obj:cerca 0x810 0x1
//! live = @obj:cerca 0xf00 0x30
//! live = @obj:media 0x808 0x3f000000
//! live = @obj:media 0x810 0x1
//! live = @obj:media 0xf00 0x18
//! live = @obj:lejos 0x808 0x3f800000
//! live = @obj:lejos 0x810 0x0
//! live = @obj:lejos 0xf00 0xc
//! live = @obj:max 0x808 0x40000000
//! live = @obj:max 0x810 0x0
//! live = @obj:max 0xf00 0x0
//! live = @arb:cerca 0x80c 0x3e800000
//! live = @arb:media 0x80c 0x3f000000
//! live = @arb:lejos 0x80c 0x3f800000
//! live = @arb:max 0x80c 0x3fc00000
//! gpu_skip = @pla:pocas 73dc0b90c4082e43 25c4a740753e7d7a 3fa631a86435d3e8 a667b8bba94befa2 4c7d6be5a7717c8d eb021183bf9b0092 bc9d26e29a45e6b6 839241636fce850a 140a2125c2e3c9ce e6df2f14035e7be7 65a079a285d693a0
//! gpu_skip = @pla:medias 3fa631a86435d3e8 a667b8bba94befa2 4c7d6be5a7717c8d eb021183bf9b0092 bc9d26e29a45e6b6 839241636fce850a 140a2125c2e3c9ce e6df2f14035e7be7 65a079a285d693a0
//! gpu_skip = @pla:muchas 4c7d6be5a7717c8d eb021183bf9b0092 bc9d26e29a45e6b6 839241636fce850a 140a2125c2e3c9ce e6df2f14035e7be7 65a079a285d693a0
//! gpu_skip = @hoj:off a8df4b4354adef06 6a1ceebb6cff56dd
//! patch = main+0x31c4014 0xbc5f8121 b:{res} Menu: the 3D's share of its size
//! patch = main+0x7f0b8 0xbd404723 b:{d0} Menu: models' level distances
//! patch = main+0x84dd0 0xbd404703 b:{d1} Menu: models' level distances
//! patch = main+0x875dc 0xbd404723 b:{d2} Menu: models' level distances
//! patch = main+0x1215480 0xbd4046c1 b:{d3} Menu: models' level distances
//! patch = main+0x31d4b54 0xbd404503 b:{d4} Menu: models' level distances
//! patch = main+0x31d50ec 0xbd404683 b:{d5} Menu: models' level distances
//! patch = main+0x3628b8c 0xbd404683 b:{d6} Menu: models' level distances
//! patch = main+0x369881c 0xbd4046e1 b:{d7} Menu: models' level distances
//! patch = main+0x5692b8 0x39407788 b:{trees} Menu: trees' distances
//! patch = main+0x568c08 0x52800028 b:{under} Menu: undergrowth's distances
//! patch = main+0x7e2cc 0xb9405b48 b:{a} Menu: hide the small models far away
//! patch = main+0x84ff0 0xb9405b88 b:{b} Menu: hide the small models far away
//! patch = main+0x867ec 0xb9405b48 b:{c} Menu: hide the small models far away
//! patch = sdk+0x6cac30 0xd503237f b:{p0} Menu: no buttons to the game while it is open
//! patch = sdk+0x6cad20 0xd503237f b:{p1} Menu: no buttons to the game while it is open
//! patch = sdk+0x6cb410 0xd503237f b:{p2} Menu: no buttons to the game while it is open
//! patch = sdk+0x6cb500 0xd503237f b:{p3} Menu: no buttons to the game while it is open
//! patch = sdk+0x6cb5f0 0xd503237f b:{p4} Menu: no buttons to the game while it is open
    .text
    .p2align 4
    .macro page reg
    .word   0x0da7a000 + \reg
    .endm
res:
    page    10
    ldr     w11, [x10, #0x804]
    cbnz    w11, res_own
    ldur    s1, [x9, #-8]          // the replaced instruction
    b       main_31c4018
res_own:
    fmov    s1, w11
    b       main_31c4018
d0:
    stp     x16, x17, [sp, #-32]!
    str     d16, [sp, #16]
    page    17
    ldr     s16, [x17, #0x808]
    ldr     s3, [x25, #0x44]
    fmul    s3, s3, s16
    ldr     d16, [sp, #16]
    ldp     x16, x17, [sp], #32
    b       main_7f0bc
d1:
    stp     x16, x17, [sp, #-32]!
    str     d16, [sp, #16]
    page    17
    ldr     s16, [x17, #0x808]
    ldr     s3, [x24, #0x44]
    fmul    s3, s3, s16
    ldr     d16, [sp, #16]
    ldp     x16, x17, [sp], #32
    b       main_84dd4
d2:
    stp     x16, x17, [sp, #-32]!
    str     d16, [sp, #16]
    page    17
    ldr     s16, [x17, #0x808]
    ldr     s3, [x25, #0x44]
    fmul    s3, s3, s16
    ldr     d16, [sp, #16]
    ldp     x16, x17, [sp], #32
    b       main_875e0
d3:
    stp     x16, x17, [sp, #-32]!
    str     d16, [sp, #16]
    page    17
    ldr     s16, [x17, #0x808]
    ldr     s1, [x22, #0x44]
    fmul    s1, s1, s16
    ldr     d16, [sp, #16]
    ldp     x16, x17, [sp], #32
    b       main_1215484
d4:
    stp     x16, x17, [sp, #-32]!
    str     d16, [sp, #16]
    page    17
    ldr     s16, [x17, #0x808]
    ldr     s3, [x8, #0x44]
    fmul    s3, s3, s16
    ldr     d16, [sp, #16]
    ldp     x16, x17, [sp], #32
    b       main_31d4b58
d5:
    stp     x16, x17, [sp, #-32]!
    str     d16, [sp, #16]
    page    17
    ldr     s16, [x17, #0x808]
    ldr     s3, [x20, #0x44]
    fmul    s3, s3, s16
    ldr     d16, [sp, #16]
    ldp     x16, x17, [sp], #32
    b       main_31d50f0
d6:
    stp     x16, x17, [sp, #-32]!
    str     d16, [sp, #16]
    page    17
    ldr     s16, [x17, #0x808]
    ldr     s3, [x20, #0x44]
    fmul    s3, s3, s16
    ldr     d16, [sp, #16]
    ldp     x16, x17, [sp], #32
    b       main_3628b90
d7:
    stp     x16, x17, [sp, #-32]!
    str     d16, [sp, #16]
    page    17
    ldr     s16, [x17, #0x808]
    ldr     s1, [x23, #0x44]
    fmul    s1, s1, s16
    ldr     d16, [sp, #16]
    ldp     x16, x17, [sp], #32
    b       main_3698820
trees:
    page    8
    ldr     s1, [x8, #0x80c]
    fmov    w8, s11                // Dist_LowTree
    lsr     w8, w8, #16
    sub     w8, w8, #4, lsl #12
    cmp     w8, #0x307             // 135.0: the default setting
    b.ne    trees_own
    fmul    s1, s1, s1
trees_own:
    fmul    s0, s0, s1
    fmul    s8, s8, s1
    fmul    s9, s9, s1
    fmul    s11, s11, s1
    fmul    s12, s12, s1
    fmul    s13, s13, s1
    ldrb    w8, [x28, #29]         // the replaced instruction
    b       main_5692bc
under:
    fmov    w8, s8                 // Dist_Undergrowth0
    lsr     w8, w8, #16
    sub     w8, w8, #4, lsl #12
    cmp     w8, #0x220             // 40.0: the default setting
    b.ne    under_own
    page    8
    ldr     s1, [x8, #0x80c]
    fmul    s8, s8, s1
    fmul    s0, s0, s1
under_own:
    mov     w8, #1                 // the replaced instruction
    b       main_568c0c
a:
    page    8
    ldr     w8, [x8, #0x810]
    cbz     w8, a_out
    ldr     w8, [x26, #0x60]
    lsr     w8, w8, #16
    sub     w8, w8, #12, lsl #12
    cmp     w8, #0x1f0            // 30 units
    b.lt    a_out
    cmp     w8, #0x270            // 60 units
    b.lt    a_near
    cmp     w8, #0x2f0            // 120 units
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    b.ge    a_far
    cmp     w8, #0xd8f            // 0.07
    b.lt    a_gone
    cmp     w8, #0xe99            // 0.3
    b       a_shadow
a_near:
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xccc            // 0.025
    b.lt    a_gone
    cmp     w8, #0xdf5            // 0.12
    b       a_shadow
a_far:
    cmp     w8, #0xdcc            // 0.10
    b.lt    a_gone
    cmp     w8, #0xf0c            // 0.55
a_shadow:
    csinv   w9, w9, wzr, ge
    ldr     w8, [x23, #0x1c]
    lsr     w8, w8, #16
    sub     w8, w8, #12, lsl #12
    sub     w8, w8, #0x228        // 42 units, its nearest point
    cmp     w8, #0x4d8            // below it, or no distance yet (-FLT_MAX)
    csinv   w9, w9, wzr, hs
a_out:
    ldr     w8, [x26, #0x58]       // the replaced instruction
    b       main_7e2d0
a_gone:
    mov     w8, wzr
    str     w8, [x26, #0x58]
    b       main_7e2d8
b:
    page    8
    ldr     w8, [x8, #0x810]
    cbz     w8, b_out
    ldr     w8, [x28, #0x60]
    lsr     w8, w8, #16
    sub     w8, w8, #12, lsl #12
    cmp     w8, #0x1f0            // 30 units
    b.lt    b_out
    cmp     w8, #0x270            // 60 units
    b.lt    b_near
    cmp     w8, #0x2f0            // 120 units
    ldr     w8, [x28, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    b.ge    b_far
    cmp     w8, #0xd8f            // 0.07
    b.lt    b_gone
    cmp     w8, #0xe99            // 0.3
    b       b_shadow
b_near:
    ldr     w8, [x28, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xccc            // 0.025
    b.lt    b_gone
    cmp     w8, #0xdf5            // 0.12
    b       b_shadow
b_far:
    cmp     w8, #0xdcc            // 0.10
    b.lt    b_gone
    cmp     w8, #0xf0c            // 0.55
b_shadow:
    csinv   w9, w9, wzr, ge
    ldr     w8, [x23, #0x1c]
    lsr     w8, w8, #16
    sub     w8, w8, #12, lsl #12
    sub     w8, w8, #0x228        // 42 units, its nearest point
    cmp     w8, #0x4d8            // below it, or no distance yet (-FLT_MAX)
    csinv   w9, w9, wzr, hs
b_out:
    ldr     w8, [x28, #0x58]       // the replaced instruction
    b       main_84ff4
b_gone:
    mov     w8, wzr
    str     w8, [x28, #0x58]
    b       main_84ffc
c:
    page    8
    ldr     w8, [x8, #0x810]
    cbz     w8, c_out
    ldr     w8, [x26, #0x60]
    lsr     w8, w8, #16
    sub     w8, w8, #12, lsl #12
    cmp     w8, #0x1f0            // 30 units
    b.lt    c_out
    cmp     w8, #0x270            // 60 units
    b.lt    c_near
    cmp     w8, #0x2f0            // 120 units
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    b.ge    c_far
    cmp     w8, #0xd8f            // 0.07
    b.lt    c_gone
    cmp     w8, #0xe99            // 0.3
    b       c_shadow
c_near:
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xccc            // 0.025
    b.lt    c_gone
    cmp     w8, #0xdf5            // 0.12
    b       c_shadow
c_far:
    cmp     w8, #0xdcc            // 0.10
    b.lt    c_gone
    cmp     w8, #0xf0c            // 0.55
c_shadow:
    csinv   w9, w9, wzr, ge
    ldr     w8, [x23, #0x1c]
    lsr     w8, w8, #16
    sub     w8, w8, #12, lsl #12
    sub     w8, w8, #0x228        // 42 units, its nearest point
    cmp     w8, #0x4d8            // below it, or no distance yet (-FLT_MAX)
    csinv   w9, w9, wzr, hs
c_out:
    ldr     w8, [x26, #0x58]       // the replaced instruction
    b       main_867f0
c_gone:
    mov     w8, wzr
    str     w8, [x26, #0x58]
    b       main_867f8
p0:
    stp     x29, x30, [sp, #-32]!
    str     x0, [sp, #16]
    bl      p0_game
    b       pads
p0_game:
    nop                            // the replaced pacibsp
    b       sdk_6cac34
p1:
    stp     x29, x30, [sp, #-32]!
    str     x0, [sp, #16]
    bl      p1_game
    b       pads
p1_game:
    nop                            // the replaced pacibsp
    b       sdk_6cad24
p2:
    stp     x29, x30, [sp, #-32]!
    str     x0, [sp, #16]
    bl      p2_game
    b       pads
p2_game:
    nop                            // the replaced pacibsp
    b       sdk_6cb414
p3:
    stp     x29, x30, [sp, #-32]!
    str     x0, [sp, #16]
    bl      p3_game
    b       pads
p3_game:
    nop                            // the replaced pacibsp
    b       sdk_6cb504
p4:
    stp     x29, x30, [sp, #-32]!
    str     x0, [sp, #16]
    bl      p4_game
    b       pads
p4_game:
    nop                            // the replaced pacibsp
    b       sdk_6cb5f4
pads:
    ldr     x9, [sp, #16]
    ldp     x29, x30, [sp], #32
    page    10
    ldr     w10, [x10, #0x800]
    mov     w11, w0
pads_next:
    cmp     w11, #0
    b.le    pads_done
    sub     w11, w11, #1
    cbz     w10, pads_shut
    str     xzr, [x9, #8]
    stp     xzr, xzr, [x9, #16]
    add     x9, x9, #40
    b       pads_next
pads_shut:
    ldr     x12, [x9, #8]
    mvn     x13, x12
    tst     x13, #0xc00            // plus and minus
    b.ne    pads_keep
    and     x12, x12, #0xfffffffffffff3ff
    str     x12, [x9, #8]
pads_keep:
    add     x9, x9, #40
    b       pads_next
pads_done:
    ret
