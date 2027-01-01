#version 460
// Frame generation with the game's camera and distances: a frame between two
// real ones, at misc.z of the way from the older to the newer one. What
// stands still in the world is moved to its exact place: the distance
// picture of each frame and the two cameras give, for a point of one frame,
// its place in the other. Only what moves by itself (characters, leaves in
// the wind, the screen's own signs) takes the motion guessed from the
// pictures, as in fgwarp. A pixel shows one of the two frames, or both when
// they say the same: never a mix of different things.

layout (local_size_x = 8, local_size_y = 8) in;
layout (binding = 0) uniform sampler2D older;
layout (binding = 1) uniform sampler2D newer;
layout (binding = 2) uniform sampler2D flow; // fgnear
layout (binding = 3) uniform sampler2D zolder;
layout (binding = 4) uniform sampler2D znewer;
layout (binding = 5) uniform sampler2D shown; // the frame nearer in time with the game's signs on it
layout (binding = 0, rgba8) uniform writeonly image2D dst;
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

#ifndef RA
#define RA 1.0
#define RB 3.0
#endif
#define GUESS 40.0
#define NEAR_Z(z) (0.03 * (z) + 0.02)
#define AHEAD 1.01
#define SAME 0.08
#define WHOLE 0.2
#define REACH 1.25
vec2 g_uv;

float far_of(float d)
{
    return d >= dist.z ? 1.0e6 : d * dist.x + dist.y;
}

// A sharper sample than the bilinear one, which softens every made frame:
// Catmull-Rom in five taps.
vec3 crisp(sampler2D t, vec2 uv)
{
    vec2 p = uv * size.xy, c = floor(p - 0.5) + 0.5, f = p - c;
    vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    vec2 w3 = f * f * (-0.5 + 0.5 * f);
    vec2 w = w1 + w2, m = (c + w2 / w) * size.zw;
    vec2 a = (c - 1.0) * size.zw, b = (c + 2.0) * size.zw;
    vec3 mid = textureLod(t, m, 0.0).rgb;
    vec3 s = mid * (w.x * w.y);
    s += textureLod(t, vec2(a.x, m.y), 0.0).rgb * (w0.x * w.y);
    s += textureLod(t, vec2(b.x, m.y), 0.0).rgb * (w3.x * w.y);
    s += textureLod(t, vec2(m.x, a.y), 0.0).rgb * (w.x * w0.y);
    s += textureLod(t, vec2(m.x, b.y), 0.0).rgb * (w.x * w3.y);
    float n = w.x * w.y + (w0.x + w3.x) * w.y + w.x * (w0.y + w3.y);
    return clamp(s / n, vec3(0.0), vec3(1.0));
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

// The distance of the nearest thing around a place, some texels each side.
float near_z(sampler2D s, vec2 uv)
{
    vec2 o = size.zw * 6.0;
    float d = textureLod(s, uv + vec2(o.x, 0.0), 0.0).r;
    d = min(d, textureLod(s, uv - vec2(o.x, 0.0), 0.0).r);
    return far_of(min(d, textureLod(s, uv, 0.0).r));
}

void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, ivec2(size.xy)))) {
        return;
    }
    g_uv = (vec2(p) + 0.5) * size.zw;
    float t = misc.z;
    // The screen's signs (hearts, map, buttons) stay as the game drew them.
    vec3 sign = textureLod(shown, g_uv, 0.0).rgb;
    vec3 bare = t < 0.5 ? textureLod(older, g_uv, 0.0).rgb : textureLod(newer, g_uv, 0.0).rgb;
    bool as_is = differ(sign, bare) > 0.04;
    if (misc.w > 0.5) {
        // No picture without signs: what is the same in both frames stays.
        vec2 o = size.zw * 2.0;
        as_is = differ(textureLod(older, g_uv, 0.0).rgb, textureLod(newer, g_uv, 0.0).rgb) < 0.012 &&
                differ(textureLod(older, g_uv + o, 0.0).rgb, textureLod(newer, g_uv + o, 0.0).rgb) < 0.012 &&
                differ(textureLod(older, g_uv - o, 0.0).rgb, textureLod(newer, g_uv - o, 0.0).rgb) < 0.012;
    }
    if (as_is) {
        imageStore(dst, p, vec4(sign, 1.0));
        return;
    }

    // The point of a frame that stands at this pixel halfway: a few steps of a
    // search. It starts at the place of what is nearest around there, or thin
    // things before a far background get lost. First from the newer frame;
    // where that explains the pixel in both, the older one has no say.
    vec2 un = g_uv + (1.0 - t) * (g_uv - to(back, g_uv, GUESS).xy);
    un = clamp(g_uv + (1.0 - t) * (g_uv - to(back, g_uv, near_z(znewer, un)).xy), vec2(0.0), vec2(1.0));
    vec3 no = vec3(0.0);
    float zn = 0.0;
    vec2 e = vec2(0.0);
    for (int i = 0; i < ends.x; i++) {
        un = clamp(un + e, vec2(0.0), vec2(1.0));
        zn = far_of(textureLod(znewer, un, 0.0).r);
        no = to(back, un, zn);
        e = g_uv - mix(no.xy, un, t);
    }
    bool hn = dot(abs(e * size.xy), vec2(1.0)) <= look.z;
    // What the still world says of the pixel: where, how far, in which frames.
    vec2 ua = no.xy, ub = un;
    float z = mix(no.z, zn, t);
    bool sa = false, sb = false, edge = false;
    if (hn) {
        edge = !inside(ua);
        float zz = far_of(textureLod(zolder, ua, 0.0).r);
        // Nearer than it should be: covered there. Farther: this point was not
        // there, so it moves by itself and the still world says nothing.
        sa = !edge && abs(zz - no.z) < NEAR_Z(no.z);
        sb = edge || sa || zz < no.z;
    }
    vec2 uo = g_uv + t * (g_uv - to(ahead, g_uv, GUESS).xy);
    if (!sa) {
        uo = clamp(g_uv + t * (g_uv - to(ahead, g_uv, near_z(zolder, uo)).xy), vec2(0.0), vec2(1.0));
        vec3 on = vec3(0.0);
        float zo = 0.0;
        e = vec2(0.0);
        for (int i = 0; i < ends.x; i++) {
            uo = clamp(uo + e, vec2(0.0), vec2(1.0));
            zo = far_of(textureLod(zolder, uo, 0.0).r);
            on = to(ahead, uo, zo);
            e = g_uv - mix(uo, on.xy, t);
        }
        float zm = mix(zo, on.z, t);
        if (dot(abs(e * size.xy), vec2(1.0)) <= look.z && (!sb || zm * 1.02 < z)) {
            bool ed = !inside(on.xy);
            float zz = far_of(textureLod(znewer, on.xy, 0.0).r);
            bool both = !ed && abs(zz - on.z) < NEAR_Z(on.z);
            if (ed || both || zz < on.z) {
                ua = uo;
                ub = on.xy;
                z = zm;
                sa = true;
                sb = both;
                edge = ed;
            }
        }
    }
    if (!sa && !sb) {
        z = 1.0e6;
    }
    // What moves by itself: a motion of the blocks around that leads to the
    // same distance in both frames, before the still world's point. Distances
    // decide, not colours: neighbours then agree and nothing breaks up.
    float front = z * AHEAD;
    vec2 best = vec2(0.0);
    bool moves = false;
    vec4 one = textureLod(flow, g_uv, 0.0);
    if (one.w > 1.5) {
        // As one: the frame nearer in time alone says where it is.
        vec2 a = g_uv - one.xy * t, b = g_uv + one.xy * (1.0 - t);
        float zs = t < 0.5 ? far_of(textureLod(zolder, a, 0.0).r) : far_of(textureLod(znewer, b, 0.0).r);
        moves = inside(a) && inside(b) && abs(zs - one.z) < WHOLE * one.z && zs < z * AHEAD;
        best = one.xy;
    }
    for (int i = 0; i < 9 && one.z > 0.0 && one.w < 1.5; i++) {
        vec2 o = i == 0 ? vec2(0.0) : vec2(float((i < 5 ? i - 1 : i) % 3 - 1), float((i < 5 ? i - 1 : i) / 3 - 1));
        vec4 v = textureLod(flow, g_uv + o * REACH * misc.xy, 0.0);
        if (v.w < 0.5 || v.w > 1.5) {
            continue;
        }
        vec2 a = g_uv - v.xy * t, b = g_uv + v.xy * (1.0 - t);
        if (!inside(a) || !inside(b)) {
            continue;
        }
        float za = far_of(textureLod(zolder, a, 0.0).r), zb = far_of(textureLod(znewer, b, 0.0).r);
        float zm = mix(za, zb, t);
        if (abs(za - zb) < SAME * zm && zm < front) {
            front = zm * 0.99;
            best = v.xy;
            moves = true;
        }
    }
    if (moves) {
        ua = g_uv - best * t;
        ub = g_uv + best * (1.0 - t);
        sa = sb = true;
    } else if (!sa && !sb) {
        ua = ub = g_uv;
    }
    bool ua_only = sa && !sb, ub_only = sb && !sa;
    // One of the two frames, the nearer in time: a mix of both is what made
    // the pictures look painted over.
    bool old = ua_only || (!ub_only && t < 0.5);
    vec3 c = old ? crisp(older, ua) : crisp(newer, ub);
    imageStore(dst, p, vec4(c, 1.0));
}
