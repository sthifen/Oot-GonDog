// Ocarina of Time: what is at the edge of the view goes too, and the D-pad's
// frozen view.
//
// The game keeps a model, or a list of them, when its bounding sphere reaches into
// the view at all: the largest of its distances to the four side planes is below
// the radius (fcmp sN, s0). Spheres are far larger than their models. Here the
// distance is multiplied by 8 first: a model stays only when its sphere reaches
// seven eighths of its radius into the view. sN is not read again on either path
// (checked at each site). The 115 sites are the tests in front of the offcam:on
// patches (91-camera-only).
//
// Frozen view: before the test, 106 sites (those where a register holds the view's
// culling record) call freeze with that record. The cave's data page (o2n/patch.h)
// holds the mode the runtime sets from the D-pad's left and right: 1, the record
// of the main view (view index 0 in w8, at the 3 sites that have it) is copied to
// the page and the mode becomes 2; 2, the copy is put back into every record
// tested, so the game culls by where the camera was when it froze, and turning
// the camera shows what it leaves out. The copied fields: the view-space planes
// (+8), the view rows (+168), the distances (+456) and the world planes and
// bounds (+496). Only x16, x17, x30 (saved) and the flags are used.
//
// Near models keep the game's own test: when the view-space depth of
// the sphere's centre is within 3 radii (z + 3r > 0, z negative in front), the
// 7/8 rule is not used, so rocks and trees next to Link stay. The depth is the
// register the game multiplied the third plane row by, or, where that register
// is the one compared, the memory it was loaded from (base unchanged since).
//
// Behind the camera (z > 0) that exception holds only for large models: one
// whose radius is under 10 and whose centre is more than half its radius behind
// the camera has the 7/8 rule again. Terrain and buildings (large spheres) keep
// the game's test, and so does everything whose centre is in front.
//! base = 0x1000
//! patch = @offcam:on main+0x7dfc0 0x1e2020a0 b:{e0} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x84214 0x1e2020a0 b:{e1} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x864e0 0x1e2020a0 b:{e2} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x1214e50 0x1e2020a0 b:{e3} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36189e4 0x1e202040 b:{e4} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3618a78 0x1e202020 b:{e5} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3618ef0 0x1e202040 b:{e6} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3618f84 0x1e202020 b:{e7} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3619408 0x1e202040 b:{e8} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361949c 0x1e202020 b:{e9} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3619924 0x1e202040 b:{e10} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36199b8 0x1e202020 b:{e11} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3619e34 0x1e202040 b:{e12} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3619ec8 0x1e202020 b:{e13} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361a340 0x1e202040 b:{e14} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361a3d4 0x1e202020 b:{e15} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361a85c 0x1e202040 b:{e16} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361ad8c 0x1e202040 b:{e17} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361b2a4 0x1e202040 b:{e18} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361b338 0x1e202020 b:{e19} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361b7b0 0x1e202040 b:{e20} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361b844 0x1e202020 b:{e21} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361bd04 0x1e202040 b:{e22} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361bd98 0x1e202020 b:{e23} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361c25c 0x1e202040 b:{e24} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361c2f0 0x1e202020 b:{e25} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361c764 0x1e202040 b:{e26} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361c7f8 0x1e202020 b:{e27} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361cc70 0x1e202040 b:{e28} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361cd04 0x1e202020 b:{e29} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361d18c 0x1e202040 b:{e30} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361d694 0x1e202040 b:{e31} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361d72c 0x1e202020 b:{e32} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361dc10 0x1e202040 b:{e33} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361dca4 0x1e202020 b:{e34} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361e1a8 0x1e202040 b:{e35} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361e240 0x1e202020 b:{e36} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361e744 0x1e202040 b:{e37} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361e7d8 0x1e202020 b:{e38} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361ecc4 0x1e202040 b:{e39} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361ed5c 0x1e202020 b:{e40} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361f240 0x1e202040 b:{e41} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361f2d4 0x1e202020 b:{e42} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361f7dc 0x1e202040 b:{e43} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x361fd94 0x1e202040 b:{e44} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3620324 0x1e202040 b:{e45} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36203bc 0x1e202020 b:{e46} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36208a0 0x1e202040 b:{e47} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3620934 0x1e202020 b:{e48} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3620e74 0x1e202040 b:{e49} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3620f08 0x1e202020 b:{e50} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362144c 0x1e202040 b:{e51} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36214e0 0x1e202020 b:{e52} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36219d4 0x1e202040 b:{e53} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3621a6c 0x1e202020 b:{e54} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3621f50 0x1e202040 b:{e55} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3621fe4 0x1e202020 b:{e56} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36224ec 0x1e202040 b:{e57} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3622aa4 0x1e202040 b:{e58} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3623030 0x1e202040 b:{e59} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36230c4 0x1e202020 b:{e60} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362354c 0x1e202040 b:{e61} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36235e0 0x1e202020 b:{e62} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3623a74 0x1e202040 b:{e63} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3623b08 0x1e202020 b:{e64} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3623fa0 0x1e202040 b:{e65} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3624034 0x1e202020 b:{e66} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36244c0 0x1e202040 b:{e67} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3624554 0x1e202020 b:{e68} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36249dc 0x1e202040 b:{e69} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3624a70 0x1e202020 b:{e70} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3624f08 0x1e202040 b:{e71} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3625454 0x1e202040 b:{e72} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3625990 0x1e202040 b:{e73} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3625a24 0x1e202020 b:{e74} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3625eac 0x1e202040 b:{e75} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3625f40 0x1e202020 b:{e76} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3626414 0x1e202040 b:{e77} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36264a8 0x1e202020 b:{e78} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362697c 0x1e202040 b:{e79} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3626a10 0x1e202020 b:{e80} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3626e90 0x1e202040 b:{e81} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3626f24 0x1e202020 b:{e82} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36273ac 0x1e202040 b:{e83} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3627440 0x1e202020 b:{e84} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x36278d8 0x1e202040 b:{e85} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362842c 0x1e2020a0 b:{e86} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3629d3c 0x1e202040 b:{e87} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x3629dd4 0x1e202020 b:{e88} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362a2ec 0x1e202040 b:{e89} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362a380 0x1e202020 b:{e90} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362a880 0x1e202040 b:{e91} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362a918 0x1e202020 b:{e92} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362ae40 0x1e202040 b:{e93} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362aed4 0x1e202020 b:{e94} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362b3cc 0x1e202040 b:{e95} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362b464 0x1e202020 b:{e96} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362b97c 0x1e202040 b:{e97} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362ba10 0x1e202020 b:{e98} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362bf2c 0x1e202040 b:{e99} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362c508 0x1e202040 b:{e100} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362cabc 0x1e202040 b:{e101} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362cb54 0x1e202020 b:{e102} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362d06c 0x1e202040 b:{e103} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362d100 0x1e202020 b:{e104} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362d654 0x1e202040 b:{e105} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362d6e8 0x1e202020 b:{e106} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362dc3c 0x1e202040 b:{e107} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362dcd0 0x1e202020 b:{e108} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362e1bc 0x1e202040 b:{e109} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362e254 0x1e202020 b:{e110} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362e76c 0x1e202040 b:{e111} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362e800 0x1e202020 b:{e112} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362ed1c 0x1e202040 b:{e113} View edge: 7/8 of the sphere inside
//! patch = @offcam:on main+0x362f2f8 0x1e202040 b:{e114} View edge: 7/8 of the sphere inside
    .text
    .p2align 4
e0:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    sub     x16, x9, #8
    mov     w17, w8
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s5, s0
    b.pl    2f
    fadd    s5, s5, s5
    fadd    s5, s5, s5
    fadd    s5, s5, s5
    fcmp    s5, s0
    b.mi    3f
    fadd    s5, s1, s1
    fcmp    s5, s0
    b.mi    4f
    fmov    s5, #10.0
    fcmp    s0, s5
    b.mi    2f
4:
    fadd    s5, s1, s0
    fadd    s5, s5, s0
    fadd    s5, s5, s0
    fcmp    s5, #0.0
    b.gt    3f
2:  b       main_7dfc8
3:  b       main_7ed8c
e1:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    sub     x16, x9, #8
    mov     w17, w8
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s5, s0
    b.pl    2f
    fadd    s5, s5, s5
    fadd    s5, s5, s5
    fadd    s5, s5, s5
    fcmp    s5, s0
    b.mi    3f
    fadd    s5, s1, s1
    fcmp    s5, s0
    b.mi    4f
    fmov    s5, #10.0
    fcmp    s0, s5
    b.mi    2f
4:
    fadd    s5, s1, s0
    fadd    s5, s5, s0
    fadd    s5, s5, s0
    fcmp    s5, #0.0
    b.gt    3f
2:  b       main_8421c
3:  b       main_84ac4
e2:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    sub     x16, x9, #8
    mov     w17, w8
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s5, s0
    b.pl    2f
    fadd    s5, s5, s5
    fadd    s5, s5, s5
    fadd    s5, s5, s5
    fcmp    s5, s0
    b.mi    3f
    fadd    s5, s1, s1
    fcmp    s5, s0
    b.mi    4f
    fmov    s5, #10.0
    fcmp    s0, s5
    b.mi    2f
4:
    fadd    s5, s1, s0
    fadd    s5, s5, s0
    fadd    s5, s5, s0
    fcmp    s5, #0.0
    b.gt    3f
2:  b       main_864e8
3:  b       main_872b0
e3:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x26
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s5, s0
    b.pl    2f
    fadd    s5, s5, s5
    fadd    s5, s5, s5
    fadd    s5, s5, s5
    fcmp    s5, s0
    b.mi    3f
    fadd    s5, s4, s4
    fcmp    s5, s0
    b.mi    4f
    fmov    s5, #10.0
    fcmp    s0, s5
    b.mi    2f
4:
    fadd    s5, s4, s0
    fadd    s5, s5, s0
    fadd    s5, s5, s0
    fcmp    s5, #0.0
    b.gt    3f
2:  b       main_1214e58
3:  b       main_1215148
e4:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3618af8
3:  b       main_36189ec
e5:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3618af8
3:  b       main_3618a80
e6:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361900c
3:  b       main_3618ef8
e7:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361900c
3:  b       main_3618f8c
e8:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361951c
3:  b       main_3619410
e9:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361951c
3:  b       main_36194a4
e10:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3619a40
3:  b       main_361992c
e11:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3619a40
3:  b       main_36199c0
e12:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3619f48
3:  b       main_3619e3c
e13:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3619f48
3:  b       main_3619ed0
e14:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361a45c
3:  b       main_361a348
e15:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361a45c
3:  b       main_361a3dc
e16:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x9
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361a864
3:  b       main_361a9b8
e17:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x11
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361ad94
3:  b       main_361aee4
e18:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361b3b8
3:  b       main_361b2ac
e19:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361b3b8
3:  b       main_361b340
e20:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361b8cc
3:  b       main_361b7b8
e21:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361b8cc
3:  b       main_361b84c
e22:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x20
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361be18
3:  b       main_361bd0c
e23:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x20
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x21, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x21, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361be18
3:  b       main_361bda0
e24:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x20
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361c378
3:  b       main_361c264
e25:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x20
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x21, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x21, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361c378
3:  b       main_361c2f8
e26:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361c878
3:  b       main_361c76c
e27:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361c878
3:  b       main_361c800
e28:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361cd8c
3:  b       main_361cc78
e29:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361cd8c
3:  b       main_361cd0c
e30:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x9
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361d194
3:  b       main_361d2e8
e31:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361d734
3:  b       main_361d69c
e32:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361d734
3:  b       main_361d758
e33:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361dcac
3:  b       main_361dc18
e34:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361dcac
3:  b       main_361dcd4
e35:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361e248
3:  b       main_361e1b0
e36:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361e248
3:  b       main_361e26c
e37:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361e7e0
3:  b       main_361e74c
e38:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361e7e0
3:  b       main_361e808
e39:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361ed64
3:  b       main_361eccc
e40:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361ed64
3:  b       main_361ed88
e41:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361f2dc
3:  b       main_361f248
e42:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_361f2dc
3:  b       main_361f304
e43:
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361f7e4
3:  b       main_361f988
e44:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x11
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_361fd9c
3:  b       main_361ff44
e45:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_36203c4
3:  b       main_362032c
e46:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_36203c4
3:  b       main_36203e8
e47:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362093c
3:  b       main_36208a8
e48:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362093c
3:  b       main_3620964
e49:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x20
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3620f10
3:  b       main_3620e7c
e50:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x20
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x21, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x21, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3620f10
3:  b       main_3620f38
e51:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x20
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_36214e8
3:  b       main_3621454
e52:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x20
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x21, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x21, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_36214e8
3:  b       main_3621510
e53:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3621a74
3:  b       main_36219dc
e54:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3621a74
3:  b       main_3621a98
e55:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3621fec
3:  b       main_3621f58
e56:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3621fec
3:  b       main_3622014
e57:
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_36224f4
3:  b       main_3622698
e58:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x11
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3622aac
3:  b       main_3622c54
e59:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_36230cc
3:  b       main_3623038
e60:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_36230cc
3:  b       main_36230f4
e61:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_36235e8
3:  b       main_3623554
e62:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_36235e8
3:  b       main_3623610
e63:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3623b10
3:  b       main_3623a7c
e64:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3623b10
3:  b       main_3623b38
e65:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362403c
3:  b       main_3623fa8
e66:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362403c
3:  b       main_3624064
e67:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362455c
3:  b       main_36244c8
e68:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362455c
3:  b       main_3624584
e69:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3624a78
3:  b       main_36249e4
e70:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3624a78
3:  b       main_3624aa0
e71:
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3624f10
3:  b       main_3625088
e72:
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362545c
3:  b       main_36255dc
e73:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3625a2c
3:  b       main_3625998
e74:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3625a2c
3:  b       main_3625a54
e75:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3625f48
3:  b       main_3625eb4
e76:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3625f48
3:  b       main_3625f70
e77:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x25
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_36264b0
3:  b       main_362641c
e78:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x25
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x20, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x20, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_36264b0
3:  b       main_36264d8
e79:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x25
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3626a18
3:  b       main_3626984
e80:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x25
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x20, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x20, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3626a18
3:  b       main_3626a40
e81:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3626f2c
3:  b       main_3626e98
e82:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3626f2c
3:  b       main_3626f54
e83:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3627448
3:  b       main_36273b4
e84:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3627448
3:  b       main_3627470
e85:
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_36278e0
3:  b       main_3627a58
e86:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x10
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s5, s0
    b.pl    2f
    fadd    s5, s5, s5
    fadd    s5, s5, s5
    fadd    s5, s5, s5
    fcmp    s5, s0
    b.mi    3f
    fadd    s5, s1, s1
    fcmp    s5, s0
    b.mi    4f
    fmov    s5, #10.0
    fcmp    s0, s5
    b.mi    2f
4:
    fadd    s5, s1, s0
    fadd    s5, s5, s0
    fadd    s5, s5, s0
    fcmp    s5, #0.0
    b.gt    3f
2:  b       main_3628434
3:  b       main_3628840
e87:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_3629ddc
3:  b       main_3629d44
e88:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_3629ddc
3:  b       main_3629e00
e89:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362a388
3:  b       main_362a2f4
e90:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362a388
3:  b       main_362a3b0
e91:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362a920
3:  b       main_362a888
e92:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362a920
3:  b       main_362a944
e93:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362aedc
3:  b       main_362ae48
e94:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362aedc
3:  b       main_362af04
e95:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362b46c
3:  b       main_362b3d4
e96:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362b46c
3:  b       main_362b490
e97:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362ba18
3:  b       main_362b984
e98:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362ba18
3:  b       main_362ba40
e99:
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362bf34
3:  b       main_362c110
e100:
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362c510
3:  b       main_362c6f4
e101:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362cb5c
3:  b       main_362cac4
e102:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362cb5c
3:  b       main_362cb80
e103:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362d108
3:  b       main_362d074
e104:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362d108
3:  b       main_362d130
e105:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x25
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362d6f0
3:  b       main_362d65c
e106:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x25
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x20, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x20, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362d6f0
3:  b       main_362d718
e107:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x25
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362dcd8
3:  b       main_362dc44
e108:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x25
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x20, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x20, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362dcd8
3:  b       main_362dd00
e109:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362e25c
3:  b       main_362e1c4
e110:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362e25c
3:  b       main_362e280
e111:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362e808
3:  b       main_362e774
e112:
    stp     x16, x17, [sp, #-32]!
    str     x30, [sp, #16]
    mov     x16, x21
    mov     w17, #1
    bl      freeze
    ldr     x30, [sp, #16]
    ldp     x16, x17, [sp], #32
    fcmp    s1, s0
    b.pl    2f
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    3f
    ldr     s1, [x28, #16]
    fadd    s1, s1, s1
    fcmp    s1, s0
    b.mi    4f
    fmov    s1, #10.0
    fcmp    s0, s1
    b.mi    2f
4:
    ldr     s1, [x28, #16]
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fadd    s1, s1, s0
    fcmp    s1, #0.0
    b.gt    3f
2:  b       main_362e808
3:  b       main_362e830
e113:
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362ed24
3:  b       main_362ef00
e114:
    fcmp    s2, s0
    b.pl    2f
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fadd    s2, s2, s2
    fcmp    s2, s0
    b.mi    3f
    fadd    s2, s1, s1
    fcmp    s2, s0
    b.mi    4f
    fmov    s2, #10.0
    fcmp    s0, s2
    b.mi    2f
4:
    fadd    s2, s1, s0
    fadd    s2, s2, s0
    fadd    s2, s2, s0
    fcmp    s2, #0.0
    b.gt    3f
2:  b       main_362f300
3:  b       main_362f4e4

freeze:
    stp     x0, x1, [sp, #-16]!
    .inst   0x0da7a000            // adrp x0, <the data page> (page aligned)
    ldr     w1, [x0]
    cbz     w1, 9f
    cmp     w1, #1
    b.ne    5f
    cbnz    w17, 9f
    add     x0, x0, #0x100
    ldr     x1, [x16, #8]
    str     x1, [x0, #8]
    ldr     x1, [x16, #16]
    str     x1, [x0, #16]
    ldr     x1, [x16, #24]
    str     x1, [x0, #24]
    ldr     x1, [x16, #32]
    str     x1, [x0, #32]
    ldr     x1, [x16, #40]
    str     x1, [x0, #40]
    ldr     x1, [x16, #48]
    str     x1, [x0, #48]
    ldr     x1, [x16, #56]
    str     x1, [x0, #56]
    ldr     x1, [x16, #64]
    str     x1, [x0, #64]
    ldr     x1, [x16, #168]
    str     x1, [x0, #168]
    ldr     x1, [x16, #176]
    str     x1, [x0, #176]
    ldr     x1, [x16, #184]
    str     x1, [x0, #184]
    ldr     x1, [x16, #192]
    str     x1, [x0, #192]
    ldr     x1, [x16, #200]
    str     x1, [x0, #200]
    ldr     x1, [x16, #208]
    str     x1, [x0, #208]
    ldr     x1, [x16, #456]
    str     x1, [x0, #456]
    ldr     x1, [x16, #464]
    str     x1, [x0, #464]
    ldr     x1, [x16, #472]
    str     x1, [x0, #472]
    ldr     x1, [x16, #480]
    str     x1, [x0, #480]
    ldr     x1, [x16, #496]
    str     x1, [x0, #496]
    ldr     x1, [x16, #504]
    str     x1, [x0, #504]
    ldr     x1, [x16, #512]
    str     x1, [x0, #512]
    ldr     x1, [x16, #520]
    str     x1, [x0, #520]
    ldr     x1, [x16, #528]
    str     x1, [x0, #528]
    ldr     x1, [x16, #536]
    str     x1, [x0, #536]
    ldr     x1, [x16, #544]
    str     x1, [x0, #544]
    ldr     x1, [x16, #552]
    str     x1, [x0, #552]
    ldr     x1, [x16, #560]
    str     x1, [x0, #560]
    ldr     x1, [x16, #568]
    str     x1, [x0, #568]
    ldr     x1, [x16, #576]
    str     x1, [x0, #576]
    ldr     x1, [x16, #584]
    str     x1, [x0, #584]
    ldr     x1, [x16, #592]
    str     x1, [x0, #592]
    ldr     x1, [x16, #600]
    str     x1, [x0, #600]
    ldr     x1, [x16, #608]
    str     x1, [x0, #608]
    ldr     x1, [x16, #616]
    str     x1, [x0, #616]
    sub     x0, x0, #0x100
    mov     w1, #2
    str     w1, [x0]
    b       9f
5:  add     x0, x0, #0x100
    ldr     x1, [x0, #8]
    str     x1, [x16, #8]
    ldr     x1, [x0, #16]
    str     x1, [x16, #16]
    ldr     x1, [x0, #24]
    str     x1, [x16, #24]
    ldr     x1, [x0, #32]
    str     x1, [x16, #32]
    ldr     x1, [x0, #40]
    str     x1, [x16, #40]
    ldr     x1, [x0, #48]
    str     x1, [x16, #48]
    ldr     x1, [x0, #56]
    str     x1, [x16, #56]
    ldr     x1, [x0, #64]
    str     x1, [x16, #64]
    ldr     x1, [x0, #168]
    str     x1, [x16, #168]
    ldr     x1, [x0, #176]
    str     x1, [x16, #176]
    ldr     x1, [x0, #184]
    str     x1, [x16, #184]
    ldr     x1, [x0, #192]
    str     x1, [x16, #192]
    ldr     x1, [x0, #200]
    str     x1, [x16, #200]
    ldr     x1, [x0, #208]
    str     x1, [x16, #208]
    ldr     x1, [x0, #456]
    str     x1, [x16, #456]
    ldr     x1, [x0, #464]
    str     x1, [x16, #464]
    ldr     x1, [x0, #472]
    str     x1, [x16, #472]
    ldr     x1, [x0, #480]
    str     x1, [x16, #480]
    ldr     x1, [x0, #496]
    str     x1, [x16, #496]
    ldr     x1, [x0, #504]
    str     x1, [x16, #504]
    ldr     x1, [x0, #512]
    str     x1, [x16, #512]
    ldr     x1, [x0, #520]
    str     x1, [x16, #520]
    ldr     x1, [x0, #528]
    str     x1, [x16, #528]
    ldr     x1, [x0, #536]
    str     x1, [x16, #536]
    ldr     x1, [x0, #544]
    str     x1, [x16, #544]
    ldr     x1, [x0, #552]
    str     x1, [x16, #552]
    ldr     x1, [x0, #560]
    str     x1, [x16, #560]
    ldr     x1, [x0, #568]
    str     x1, [x16, #568]
    ldr     x1, [x0, #576]
    str     x1, [x16, #576]
    ldr     x1, [x0, #584]
    str     x1, [x16, #584]
    ldr     x1, [x0, #592]
    str     x1, [x16, #592]
    ldr     x1, [x0, #600]
    str     x1, [x16, #600]
    ldr     x1, [x0, #608]
    str     x1, [x16, #608]
    ldr     x1, [x0, #616]
    str     x1, [x16, #616]
9:  ldp     x0, x1, [sp], #16
    ret
