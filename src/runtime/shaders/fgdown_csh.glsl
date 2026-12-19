#version 460
// Frame generation (src/runtime/nvn_framegen.c): a smaller picture of the
// source. Each texel is the average of a block of the source, read with
// 2x2 bilinear taps.

layout (local_size_x = 8, local_size_y = 8) in;
layout (binding = 0) uniform sampler2D src;
layout (binding = 0, rgba8) uniform writeonly image2D dst;
layout (std140, binding = 0) uniform Fg {
    vec4 size; // xy: the target's size in texels, zw: 1 / it
    vec4 misc;
};

void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (any(greaterThanEqual(p, ivec2(size.xy)))) {
        return;
    }
    vec2 c = vec2(p) + 0.5;
    vec3 s = textureLod(src, (c + vec2(-0.25, -0.25)) * size.zw, 0.0).rgb;
    s += textureLod(src, (c + vec2(0.25, -0.25)) * size.zw, 0.0).rgb;
    s += textureLod(src, (c + vec2(-0.25, 0.25)) * size.zw, 0.0).rgb;
    s += textureLod(src, (c + vec2(0.25, 0.25)) * size.zw, 0.0).rgb;
    imageStore(dst, p, vec4(s * 0.25, 1.0));
}
