#version 460
// Frame generation, "sharp": what moves by itself, for each block of 8x8
// texels of the newer frame. The nearest thing in the block is followed to the
// older frame twice: as part of the still world (the two cameras) and along
// the motions guessed around there. xy: the motion if one explains it better,
// w: 1 then.

layout (local_size_x = 8, local_size_y = 8) in;
layout (binding = 0) uniform sampler2D older;
layout (binding = 1) uniform sampler2D newer;
layout (binding = 2) uniform sampler2D flow;
layout (binding = 3) uniform sampler2D zolder;
layout (binding = 4) uniform sampler2D znewer;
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


#define BETTER 0.75
#define LEAST 0.035
vec2 g_uv;

float far_of(float d)
{
    return d >= dist.z ? 1.0e6 : d * dist.x + dist.y;
}

vec3 to(vec4 m[3], vec2 uv, float z)
{
    vec4 h = vec4(uv * z, z, 1.0);
    float w = dot(m[2], h);
    return vec3(vec2(dot(m[0], h), dot(m[1], h)) / max(w, 1.0e-3), w);
}

bool inside(vec2 uv)
{
    return all(equal(uv, clamp(uv, vec2(0.0), vec2(1.0))));
}

float differ(vec3 a, vec3 b)
{
    vec3 d = abs(a - b);
    return d.r + d.g + d.b;
}


// One of the block's 16 points. (No arrays: they need scratch memory the
// queue does not have, and dkCmdBufDispatchCompute then fails.)
vec2 spot(ivec2 p, int i)
{
    return (vec2(p) + (vec2(float(i & 3), float(i >> 2)) + 0.5) * 0.25) * size.zw;
}

void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, ivec2(size.xy)))) {
        return;
    }
    float zmin = 1.0e9;
    for (int i = 0; i < 16; i++) {
        zmin = min(zmin, far_of(textureLod(znewer, spot(p, i), 0.0).r));
    }
    if (zmin > 1.0e5) {
        imageStore(dst, p, vec4(0.0));
        return;
    }
    float n = 0.0, still = 0.0;
    for (int i = 0; i < 16; i++) {
        vec2 at = spot(p, i);
        float z = far_of(textureLod(znewer, at, 0.0).r);
        if (z > zmin * 1.12) {
            continue;
        }
        vec3 o = to(back, at, z);
        float zz = far_of(textureLod(zolder, o.xy, 0.0).r);
        float c = min(differ(textureLod(newer, at, 0.0).rgb, textureLod(older, o.xy, 0.0).rgb), 0.5);
        still += inside(o.xy) ? c + (abs(zz - o.z) > 0.06 * o.z ? 0.2 : 0.0) : 0.0;
        n += 1.0;
    }
    vec4 best = vec4(0.0);
    float least = still * BETTER;
    if (still > LEAST * n) {
        for (int k = 0; k < 9; k++) {
            vec2 f = (vec2(p) + 0.5 + vec2(k % 3 - 1, k / 3 - 1) * 1.5) * size.zw;
            vec2 v = textureLod(flow, f, 0.0).xy;
            float d = 0.0;
            for (int i = 0; i < 16; i++) {
                vec2 at = spot(p, i);
                float z = far_of(textureLod(znewer, at, 0.0).r);
                if (z > zmin * 1.12) {
                    continue;
                }
                vec2 o = at - v;
                float zz = far_of(textureLod(zolder, o, 0.0).r);
                d += min(differ(textureLod(newer, at, 0.0).rgb, textureLod(older, o, 0.0).rgb), 0.5) +
                     (abs(zz - z) > 0.10 * z ? 0.2 : 0.0);
            }
            if (d < least) {
                least = d;
                best = vec4(v, zmin, 1.0);
            }
        }
    }
    imageStore(dst, p, best);
}
