#version 460
// Frame generation: the motion through each block of the picture between the
// two real frames. A block at p of the frame halfway compares the older
// picture at p - v / 2 with the newer one at p + v / 2, so there is one
// motion for every block and no holes. The first level tries a whole grid of
// motions; the next ones start from the level before and go finer.
// Motions are in parts of the picture's size.

layout (local_size_x = 8, local_size_y = 8) in;
layout (binding = 0) uniform sampler2D older;
layout (binding = 1) uniform sampler2D newer;
layout (binding = 2) uniform sampler2D before; // the level before: xy motion, z cost
layout (binding = 0, rgba16f) uniform writeonly image2D dst;
layout (std140, binding = 0) uniform Fg {
    vec4 size; // xy: the target's size in blocks, zw: 1 / it
    vec4 misc; // xy: 1 / the pictures' size, z: 1 first level, w: cost of a texel away
};

vec2 g_uv;

float cost(vec2 v)
{
    float s = 0.0;
    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            vec2 q = g_uv + vec2(float(x), float(y)) * misc.xy;
            vec3 d = abs(textureLod(older, q - v * 0.5, 0.0).rgb -
                         textureLod(newer, q + v * 0.5, 0.0).rgb);
            s += d.r + d.g + d.b;
        }
    }
    return s;
}

void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, ivec2(size.xy)))) {
        return;
    }
    g_uv = (vec2(p) + 0.5) * size.zw;
    vec2 best = vec2(0.0);
    float bc = cost(best);
    if (misc.z > 0.5) {
        for (int y = -4; y <= 4; y++) {
            for (int x = -7; x <= 7; x++) {
                vec2 v = vec2(float(x), float(y)) * misc.xy;
                float c = cost(v) + misc.w * length(vec2(float(x), float(y)));
                if (c < bc) {
                    bc = c;
                    best = v;
                }
            }
        }
    } else {
        // The block's own motion in the level before, and its neighbours'.
        for (int i = 0; i < 5; i++) {
            vec2 o = i == 0 ? vec2(0.0) : i == 1 ? vec2(1.5, 0.0) : i == 2 ? vec2(-1.5, 0.0)
                                      : i == 3 ? vec2(0.0, 1.5) : vec2(0.0, -1.5);
            vec2 v = textureLod(before, g_uv + o * size.zw, 0.0).xy;
            float c = cost(v) + (i == 0 ? 0.0 : misc.w);
            if (c < bc) {
                bc = c;
                best = v;
            }
        }
        for (int r = 0; r < 3; r++) {
            float st = r == 0 ? 1.0 : r == 1 ? 0.5 : 0.25;
            vec2 mid = best;
            for (int i = 0; i < 4; i++) {
                vec2 o = i == 0 ? vec2(st, 0.0) : i == 1 ? vec2(-st, 0.0)
                                : i == 2 ? vec2(0.0, st) : vec2(0.0, -st);
                vec2 v = mid + o * misc.xy;
                float c = cost(v) + misc.w * 0.5 * st;
                if (c < bc) {
                    bc = c;
                    best = v;
                }
            }
        }
    }
    imageStore(dst, p, vec4(best, bc, 1.0));
}
