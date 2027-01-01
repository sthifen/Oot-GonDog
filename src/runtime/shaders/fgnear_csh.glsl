#version 460
// Frame generation, "sharp": cleans fgmove's blocks. A block that moves alone
// among still ones is grass or noise and stays with the still world. xy: the
// motion, z: the distance of a moving thing near (0: none), w: 1 if this block
// moves, 2 if the thing is to be moved as one.

layout (local_size_x = 8, local_size_y = 8) in;
layout (binding = 0) uniform sampler2D moved;
layout (binding = 0, rgba16f) uniform writeonly image2D dst;
layout (std140, binding = 0) uniform Fg {
    vec4 size;  // xy: the target's size in texels, zw: 1 / it
    vec4 misc;  // xy: 1 / the flow's size, z: the way from older to newer
    ivec4 ends;
    vec4 look;
    // (u z, v z, z, 1) of a point of the newer frame to (u z, v z, z) in the
    // older one, and back.
    vec4 back[3];
    vec4 ahead[3];
    vec4 dist;  // distance = x * the picture's value + y; from z on: the sky
};



#define MANY 4.0
#define NEARBY 5
#define ALIKE 0.25
#define APART 10.0

ivec2 held(ivec2 p)
{
    return clamp(p, ivec2(0), ivec2(size.xy) - 1);
}

void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, ivec2(size.xy)))) {
        return;
    }
    vec4 own = texelFetch(moved, p, 0);
    float n = 0.0, z = 1.0e9;
    for (int i = 0; i < 9; i++) {
        vec4 m = texelFetch(moved, held(p + ivec2(i % 3 - 1, i / 3 - 1)), 0);
        n += m.w;
        z = m.w > 0.5 ? min(z, m.z) : z;
    }
    if (n < MANY - 0.5) {
        imageStore(dst, p, vec4(0.0));
        return;
    }
    // How the nearest moving thing here moves as a whole, and whether its
    // blocks agree. Those of a character that rolls do not: each would tear
    // its own piece out, so it is moved as one.
    vec4 sum = vec4(0.0);
    float apart = 0.0;
    for (int y = -NEARBY; y <= NEARBY; y++) {
        for (int x = -NEARBY; x <= NEARBY; x++) {
            vec4 m = texelFetch(moved, held(p + ivec2(x, y)), 0);
            if (m.w > 0.5 && abs(m.z - z) < ALIKE * z) {
                sum += vec4(m.xy, dot(m.xy, m.xy), 1.0);
            }
        }
    }
    vec3 mean = sum.xyz / max(sum.w, 1.0);
    apart = sqrt(max(mean.z - dot(mean.xy, mean.xy), 0.0)) * 1024.0;
    if (sum.w > 11.5 && apart > APART) {
        imageStore(dst, p, vec4(mean.xy, z, 2.0));
    } else {
        imageStore(dst, p, vec4(own.xy, z, own.w));
    }
}
