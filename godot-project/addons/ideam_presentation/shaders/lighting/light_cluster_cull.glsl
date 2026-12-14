#[compute]
#version 450

// IdeamLighting — Clustered Light Sphere-vs-AABB Visibility Compute Shader
// Pairs directly with `LightGpuStd430POD` (64B std430) uploaded by `LightingDOD` or
// `LightStd430PackTransformLogic` + `RDStorageBufferSyncTransformLogic`.

layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

struct GpuLight {
    vec4 pos_range;    // xyz = world position, w = range
    vec4 color_energy; // rgb = linear color, w = effective energy
    vec4 dir_spot;     // xyz = forward direction, w = spot_angle_cos
    uvec4 meta_flags;  // x = (kind | flags << 8), y = (lod | shadow << 8), z = cluster32, w = atten_bits
};

struct ClusterAABB {
    vec4 min_bounds; // xyz = AABB min, w = unused
    vec4 max_bounds; // xyz = AABB max, w = unused
};

layout(set = 0, binding = 0, std430) readonly buffer LightBuffer {
    GpuLight lights[];
} u_lights;

layout(set = 0, binding = 1, std430) readonly buffer ClusterBuffer {
    ClusterAABB clusters[];
} u_clusters;

layout(set = 0, binding = 2, std430) buffer VisibilityMaskBuffer {
    uint cluster_light_masks[];
} u_masks;

layout(push_constant, std430) uniform CullPushConstants {
    uint light_count;
    uint cluster_count;
    uint words_per_cluster;
    uint pad0;
} pc;

bool sphere_intersects_aabb(vec3 center, float radius, vec3 bmin, vec3 bmax) {
    vec3 closest = clamp(center, bmin, bmax);
    vec3 delta = center - closest;
    return dot(delta, delta) <= (radius * radius);
}

void main() {
    uint idx = gl_GlobalInvocationID.x;
    uint total_clusters = pc.cluster_count;
    uint total_lights = min(pc.light_count, pc.words_per_cluster * 32u);
    if (idx >= total_clusters) {
        return;
    }

    ClusterAABB box = u_clusters.clusters[idx];
    uint base_word = idx * pc.words_per_cluster;

    for (uint w = 0u; w < pc.words_per_cluster; ++w) {
        u_masks.cluster_light_masks[base_word + w] = 0u;
    }

    for (uint li = 0u; li < total_lights; ++li) {
        GpuLight lt = u_lights.lights[li];
        uint kind = lt.meta_flags.x & 0xFFu;
        bool visible = (kind == 2u) || sphere_intersects_aabb(lt.pos_range.xyz, lt.pos_range.w, box.min_bounds.xyz, box.max_bounds.xyz);
        if (visible && lt.color_energy.w > 0.0) {
            uint word_idx = li >> 5u;
            uint bit_idx = li & 31u;
            u_masks.cluster_light_masks[base_word + word_idx] |= (1u << bit_idx);
        }
    }
}
