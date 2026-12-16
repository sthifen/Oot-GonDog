// Ocarina of Time: the Hide small models row. Source of
// patches/86-hide-small-models.ini: run scripts/o2n_cave.py on this file
// after a change.
//
// Three copies of the game's model visibility code work out how large each
// model's bounding sphere shows (its radius by the projection over its
// distance: the float at +0x5c of the model's view record, the largest float
// when the sphere's centre is not in front of the camera), pick a level of
// detail, and drop the model from the camera's draws when that level is not
// below the limit at +0x4c (`cmp w9, w10; b.cs`). Each site is the load
// between the two. For a model that shows smaller than the limit of the
// chosen row, w9 is made the largest value, so the game takes its own path
// for a model with no level left. Only drawing changes: actors and collision
// are not touched. Terrain and foliage have their own draw code.
//
// The size is never negative, so its top 16 bits compare as an integer and
// no register but w8 (about to be written) is needed: 0x3cf5, 0x3d75 and
// 0x3df5 are 0.03, 0.06 and 0.12, less 0x3000 to fit the compare.
//! base = 0x120
//! option = hide:off on Hide small models: Off
//! option = hide:small off Hide small models: Small
//! option = hide:medium off Hide small models: Medium
//! option = hide:large off Hide small models: Large
//! note = hide:small Models smaller than about 3% of half the screen are not drawn
//! note = hide:medium Models smaller than about 6% of half the screen are not drawn
//! note = hide:large Models smaller than about 12% of half the screen are not drawn
//! patch = @hide:small main+0x7e2cc 0xb9405b48 b:{a_small} Models: hide the small ones
//! patch = @hide:medium main+0x7e2cc 0xb9405b48 b:{a_medium} Models: hide the small ones
//! patch = @hide:large main+0x7e2cc 0xb9405b48 b:{a_large} Models: hide the small ones
//! patch = @hide:small main+0x84ff0 0xb9405b88 b:{b_small} Models: hide the small ones
//! patch = @hide:medium main+0x84ff0 0xb9405b88 b:{b_medium} Models: hide the small ones
//! patch = @hide:large main+0x84ff0 0xb9405b88 b:{b_large} Models: hide the small ones
//! patch = @hide:small main+0x867ec 0xb9405b48 b:{c_small} Models: hide the small ones
//! patch = @hide:medium main+0x867ec 0xb9405b48 b:{c_medium} Models: hide the small ones
//! patch = @hide:large main+0x867ec 0xb9405b48 b:{c_large} Models: hide the small ones
    .text
    .p2align 4
a_small:
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xcf5            // 0.03
    csinv   w9, w9, wzr, ge
    ldr     w8, [x26, #0x58]       // the replaced instruction
    b       main_7e2d0
a_medium:
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xd75            // 0.06
    csinv   w9, w9, wzr, ge
    ldr     w8, [x26, #0x58]       // the replaced instruction
    b       main_7e2d0
a_large:
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xdf5            // 0.12
    csinv   w9, w9, wzr, ge
    ldr     w8, [x26, #0x58]       // the replaced instruction
    b       main_7e2d0
b_small:
    ldr     w8, [x28, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xcf5            // 0.03
    csinv   w9, w9, wzr, ge
    ldr     w8, [x28, #0x58]       // the replaced instruction
    b       main_84ff4
b_medium:
    ldr     w8, [x28, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xd75            // 0.06
    csinv   w9, w9, wzr, ge
    ldr     w8, [x28, #0x58]       // the replaced instruction
    b       main_84ff4
b_large:
    ldr     w8, [x28, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xdf5            // 0.12
    csinv   w9, w9, wzr, ge
    ldr     w8, [x28, #0x58]       // the replaced instruction
    b       main_84ff4
c_small:
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xcf5            // 0.03
    csinv   w9, w9, wzr, ge
    ldr     w8, [x26, #0x58]       // the replaced instruction
    b       main_867f0
c_medium:
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xd75            // 0.06
    csinv   w9, w9, wzr, ge
    ldr     w8, [x26, #0x58]       // the replaced instruction
    b       main_867f0
c_large:
    ldr     w8, [x26, #0x5c]
    lsr     w8, w8, #16
    sub     w8, w8, #3, lsl #12
    cmp     w8, #0xdf5            // 0.12
    csinv   w9, w9, wzr, ge
    ldr     w8, [x26, #0x58]       // the replaced instruction
    b       main_867f0
