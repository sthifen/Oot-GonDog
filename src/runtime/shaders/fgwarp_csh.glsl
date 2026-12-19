#version 460
// Frame generation: the frame halfway between two real ones. Each pixel
// takes, of no motion and the motions of the blocks around it, the one under
// which the two frames agree best, and blends the two there. Where they do
// not agree under any (something came into view), it shows the newer frame,
// so a cut never blends two scenes.

layout (local_size_x = 8, local_size_y = 8) in;
layout (binding = 0) uniform sampler2D older;
layout (binding = 1) uniform sampler2D newer;
layout (binding = 2) uniform sampler2D flow;
layout (binding = 0, rgba8) uniform writeonly image2D dst;
layout (std140, binding = 0) uniform Fg {
    vec4 size; // xy: the target's size in texels, zw: 1 / it
    vec4 misc; // xy: 1 / the flow's size
};

vec2 g_uv;
vec3 g_a, g_b;
float g_e;

void try_motion(vec2 v, float bias)
{
    vec2 ua = g_uv - v * 0.5, ub = g_uv + v * 0.5;
    vec3 a = textureLod(older, ua, 0.0).rgb;
    vec3 b = textureLod(newer, ub, 0.0).rgb;
    vec3 d = abs(a - b);
    float e = d.r + d.g + d.b + bias;
    // Outside one of the frames: the other one alone.
    if (any(notEqual(ua, clamp(ua, vec2(0.0), vec2(1.0))))) {
        a = b;
        e = bias + 0.1;
    } else if (any(notEqual(ub, clamp(ub, vec2(0.0), vec2(1.0))))) {
        b = a;
        e = bias + 0.1;
    }
    if (e < g_e) {
        g_e = e;
        g_a = a;
        g_b = b;
    }
}

void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, ivec2(size.xy)))) {
        return;
    }
    g_uv = (vec2(p) + 0.5) * size.zw;
    g_e = 1000.0;
    try_motion(textureLod(flow, g_uv, 0.0).xy, 0.0);
    // Most pixels agree at once; only the others try more motions.
    if (g_e > 0.06) {
        try_motion(vec2(0.0), 0.02);
        if (g_e > 0.12) {
            try_motion(textureLod(flow, g_uv + vec2(misc.x, misc.y), 0.0).xy, 0.03);
            try_motion(textureLod(flow, g_uv - vec2(misc.x, misc.y), 0.0).xy, 0.03);
        }
    }
    float off = smoothstep(0.15, 0.45, g_e);
    vec3 c = mix(mix(g_a, g_b, 0.5), g_b, off);
    imageStore(dst, p, vec4(c, 1.0));
}
