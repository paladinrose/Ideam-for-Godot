#[compute]
#version 450

// IdeamLighting — Compute Shader Lightmap Texture Cross-Fade Blend
// Dispatched optionally by `LightmapSwapper::blend_lightmap_textures_rd()`.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(set = 0, binding = 0, rgba16f) readonly uniform image2D u_tex_a;
layout(set = 0, binding = 1, rgba16f) readonly uniform image2D u_tex_b;
layout(set = 0, binding = 2, rgba16f) writeonly uniform image2D u_tex_out;

layout(push_constant, std430) uniform BlendPushConstants {
    float weight;
    uint width;
    uint height;
    uint pad0;
} pc;

void main() {
    uvec2 gid = gl_GlobalInvocationID.xy;
    if (gid.x >= pc.width || gid.y >= pc.height) {
        return;
    }

    ivec2 coord = ivec2(gid);
    vec4 a = imageLoad(u_tex_a, coord);
    vec4 b = imageLoad(u_tex_b, coord);
    vec4 blended = mix(a, b, clamp(pc.weight, 0.0, 1.0));
    imageStore(u_tex_out, coord, blended);
}
