// Ocarina of Time: the Frame rate row. Source of patches/90-adaptive-fps.ini:
// run scripts/o2n_cave.py on this file after a change.
//
// The function at main+0x3b4ef60 works out a frame interval from the frame times (with 60.0f as
// its base) unless bit 0 of byte +0x60 of its object is set, which keeps the interval fixed. The
// patch at main+0x3b4ef90 turns that test into a nop, so the interval follows the frame times: the
// game paces itself at 60, 30 or 20 fps (EVT204).
//
// Measured: the game moves by 60 / the rate at +0x58 (main+0x3b4eadc), not by the time a frame
// took, so at an interval of 3 refreshes a frame of 35 ms is held to 50, and an interval of 2 alone
// would play a frame of 50 ms in slow motion. Here the interval is at most 2, and the rate the game
// moves by is the one it had: 1 / the length of the frame before (its own measure, in ticks, at
// +0x100 of the system object), from 20 to 30 (60 at an interval of 1), half way there each frame.
// The swap interval is still set from the real interval. x21 to x23 are saved by the function.
// The rate it moved by last is read into w23 where the test was (ldr w23, [x0, #0x58]), before the
// function writes over it; its list of callbacks may change x23, and then there is no half way.
//! base = 0x400
//! option = fps:game off Frame rate: Game's choice
//! option = fps:adaptive off Frame rate: Adaptive 20/30/60
//! option = fps:measured on Frame rate: Up to 30, by the real time
//! note = fps:adaptive The game picks 60, 30 or 20 fps from its frame times
//! note = fps:measured Any rate from 20 to 30 fps, and the game moves by the time that passed
//! patch = @fps:adaptive main+0x3b4ef90 0x37000728 0xd503201f frame interval follows the frame times
//! patch = @fps:measured main+0x3b4ef90 0x37000728 0xb9405817 frame interval follows the frame times
//! patch = @fps:measured main+0x3b4f074 0xaa1403e0 b:{measured} the game moves by the time a frame took
    .text
    .p2align 4
measured:
    ldr     w8, [x20, #0x48]        // the interval
    cbz     w8, 1f
    cmp     w8, #2
    b.le    0f
    mov     w8, #2
    str     w8, [x20, #0x48]
0:  mov     w9, #60
    udiv    w9, w9, w8
    str     w9, [x20, #0x58]        // the rate of the interval, for the calls below
1:  mov     x0, x20                 // the replaced instructions
    mov     x1, x19
    bl      main_3b4f160
    ldr     w1, [x20, #0x48]
    mov     x0, x19
    bl      main_346c5c0
    ldr     w21, [x20, #0x58]       // the most: the rate of the interval
    ldr     x22, [x19, #0x100]      // ticks of the frame before
    cmp     w21, #20
    b.le    2f
    cmp     x22, #1
    b.lt    2f
    bl      main_e3a5c0             // ticks a second
    add     x8, x0, x22, lsr #1
    udiv    x8, x8, x22             // the rate measured
    mov     w9, #20
    cmp     x8, x9
    csel    x8, x8, x9, hi
    cmp     x8, x21
    csel    x8, x8, x21, lo
    sub     w9, w23, #20
    sub     w10, w21, #20
    cmp     w9, w10                 // unsigned: the last rate from 20 to the most
    b.hi    3f
    cmp     w8, w23
    add     w8, w8, w23
    cinc    w8, w8, hi              // rounded towards the measure
    lsr     w8, w8, #1
3:  str     w8, [x20, #0x58]
2:  b       main_3b4f08c
