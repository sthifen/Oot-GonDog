// Ocarina of Time: the Hide far models row. Source of
// patches/88-hide-far-models.ini: run scripts/o2n_cave.py on this file
// after a change.
//
// Same three sites as Hide small models (86): one of the two rows at a time.
// The model's view record has, besides its size on screen (+0x5c, its sphere's
// radius, 1 being half the screen's height), the view-space z of its sphere's
// centre (+0x60), negative in front of the camera, and the mask of the views
// it is drawn in (+0x58: bits 0 and 1 the camera's, 5 to 8 the sun's shadow).
//
// A model with no level of detail left (w9 -1) only loses the shadow bits
// (main+0x7f6b0): up to prueba79 that was all this row did, and every far model
// was still drawn. Two steps now:
//   past   gone (no view at all)   without a shadow
//   30     under 0.025             under 0.12
//   60     under 0.07              under 0.3
//   120    under 0.10              under 0.55
// And without a shadow whatever its size when all of it is past 42 units (the
// draw record's z of its sphere's nearest point, x23 + 0x1c; it starts as
// -FLT_MAX, so nothing past 32768 units counts).
// Gone: the mask is 0 and the game goes on where it stores it, a case it has a
// branch for. Near models are never touched, nor large ones (castle, mountains).
// Terrain and foliage have their own draw code.
//
// Only the top 16 bits compare. A negative float's grow with its size, so
// 0xc1f0 (-30), 0xc270 (-60) and 0xc2f0 (-120) less 0xc000 fit the compare,
// and a z in front of them, or positive, is below. The sizes (0x3ccc, 0x3d8f,
// 0x3dcc; 0x3df5, 0x3e99, 0x3f0c) are less 0x3000. w8 is written by the
// replaced load.
//! base = 0x4400
//! option = farhide:off off Hide far models: Off
//! option = farhide:on on Hide far models: On
//! note = farhide:on Small models far away are not drawn, nor the shadows of larger ones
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
