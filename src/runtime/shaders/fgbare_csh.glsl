#version 460
// Frame generation, "sharp": the picture under the game's signs, kept in the
// window's encoding. misc.x: 1 if the source holds linear light.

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
    vec3 c = clamp(texelFetch(src, p, 0).rgb, vec3(0.0), vec3(1.0));
    if (misc.x > 0.5) {
        c = mix(1.055 * pow(max(c, vec3(1.0e-6)), vec3(1.0 / 2.4)) - 0.055, 12.92 * c, lessThanEqual(c, vec3(0.0031308)));
    }
    imageStore(dst, p, vec4(c, 1.0));
}
