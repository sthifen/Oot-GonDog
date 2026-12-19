// Ocarina of Time: the Hide far models row. Source of
// patches/88-hide-far-models.ini: run scripts/o2n_cave.py on this file
// after a change.
//
// Same three sites as Hide small models (86): one of the two rows at a time.
// The model's view record has, besides its size on screen (+0x5c), the
// view-space z of its sphere's centre (+0x60), negative in front of the
// camera. A model more than 30 units away that shows smaller than 0.12, more
// than 60 away and smaller than 0.3, or more than 112 away whatever its size,
// is given no level of detail left, and the game drops it: mountains and
// castles too. Only what is twice the picture stays (the sky). The ground goes
// at the same distance (tools/shaders/o2n_farcut.py), behind the haze
// (o2n_farfog.py). Near models are never touched, whatever their size.
//
// Only the top 16 bits compare. A negative float's grow with its size, so
// 0xc1f0 (-30), 0xc270 (-60) and 0xc2e0 (-112) less 0xc000 fit the compare,
// and a z in front of them, or positive, is below. The sizes are as in row
// 86: 0x3df5 (0.12), 0x3e99 (0.3) and 0x3fff (2) less 0x3000. w8 is
// written by the replaced load.
//! base = 0x260
//! option = farhide:off off Hide far models: Off
//! option = farhide:on on Hide far models: On
//! note = farhide:on Small models far away, behind the haze, are not drawn
//! patch = @farhide:on main+0x7e2cc 0xb9405b48 b:{a} Models: hide the small ones far away
//! patch = @farhide:on main+0x84ff0 0xb9405b88 b:{b} Models: hide the small ones far away
//! patch = @farhide:on main+0x867ec 0xb9405b48 b:{c} Models: hide the small ones far away
    .text
    .p2align 4
a:
    ldr     w8, [x26, #0x60]
    lsr     w8, w8, #16
    sub     w8, w8, #12, lsl #12
    cmp     w8, #0x1f0            // 30 units
    b.lt    a_out
    cmp     w8, #0x2e0            // 112 units
    b.ge    a_far
    cmp     w8, #0x270            // 60 units
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    b.ge    a_mid
    cmp     w8, #0xdf5            // 0.12
    b       a_set
a_mid:
    cmp     w8, #0xe99            // 0.3
    b       a_set
a_far:
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xfff            // 2: all of them
a_set:
    csinv   w9, w9, wzr, ge
a_out:
    ldr     w8, [x26, #0x58]       // the replaced instruction
    b       main_7e2d0
b:
    ldr     w8, [x28, #0x60]
    lsr     w8, w8, #16
    sub     w8, w8, #12, lsl #12
    cmp     w8, #0x1f0            // 30 units
    b.lt    b_out
    cmp     w8, #0x2e0            // 112 units
    b.ge    b_far
    cmp     w8, #0x270            // 60 units
    ldr     w8, [x28, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    b.ge    b_mid
    cmp     w8, #0xdf5            // 0.12
    b       b_set
b_mid:
    cmp     w8, #0xe99            // 0.3
    b       b_set
b_far:
    ldr     w8, [x28, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xfff            // 2: all of them
b_set:
    csinv   w9, w9, wzr, ge
b_out:
    ldr     w8, [x28, #0x58]       // the replaced instruction
    b       main_84ff4
c:
    ldr     w8, [x26, #0x60]
    lsr     w8, w8, #16
    sub     w8, w8, #12, lsl #12
    cmp     w8, #0x1f0            // 30 units
    b.lt    c_out
    cmp     w8, #0x2e0            // 112 units
    b.ge    c_far
    cmp     w8, #0x270            // 60 units
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    b.ge    c_mid
    cmp     w8, #0xdf5            // 0.12
    b       c_set
c_mid:
    cmp     w8, #0xe99            // 0.3
    b       c_set
c_far:
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xfff            // 2: all of them
c_set:
    csinv   w9, w9, wzr, ge
c_out:
    ldr     w8, [x26, #0x58]       // the replaced instruction
    b       main_867f0
