#include "godot/mesh/surface_mesh_upload.h"

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/packed_color_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector3_array.hpp>

#include <algorithm>
#include <vector>

namespace ideam::godot_ext {

namespace {

template <core::FloatingPointScalar T>
godot::Transform3D frame_to_transform_impl(const core::SurfaceFrame3DPOD<T> &p_frame) noexcept {
    godot::Basis basis;
    basis.set_column(0, SurfaceMeshUpload::to_godot(p_frame.tangent_u));
    basis.set_column(1, SurfaceMeshUpload::to_godot(p_frame.normal));
    basis.set_column(2, SurfaceMeshUpload::to_godot(p_frame.tangent_v));
    return godot::Transform3D(basis, SurfaceMeshUpload::to_godot(p_frame.position));
}

template <core::FloatingPointScalar T>
godot::AABB bounds_to_aabb_impl(const core::SurfaceMeshBoundsPOD<T> &p_bounds) noexcept {
    if (!p_bounds.is_valid()) {
        return godot::AABB();
    }
    const godot::Vector3 min_v = SurfaceMeshUpload::to_godot(p_bounds.min_bounds);
    const godot::Vector3 size_v = SurfaceMeshUpload::to_godot(p_bounds.size());
    return godot::AABB(min_v, size_v);
}

template <core::FloatingPointScalar T>
godot::Array build_surface_arrays_impl(
    const core::SurfaceQuadMesh3D<T> &p_mesh,
    const SurfaceMeshUploadConfig &p_config
) {
    godot::Array arrays;
    const size_t vcount = p_mesh.positions.size();
    if (vcount == 0u || p_mesh.quads.empty()) {
        return arrays;
    }

    const std::vector<uint32_t> raw_tris = p_mesh.build_triangle_indices();
    if (raw_tris.empty()) {
        return arrays;
    }

    std::vector<uint32_t> valid_tris;
    valid_tris.reserve(raw_tris.size());
    for (size_t i = 0; i + 2u < raw_tris.size(); i += 3u) {
        const uint32_t a = raw_tris[i + 0u];
        const uint32_t b = raw_tris[i + 1u];
        const uint32_t c = raw_tris[i + 2u];
        if (a < vcount && b < vcount && c < vcount) {
            valid_tris.push_back(a);
            valid_tris.push_back(b);
            valid_tris.push_back(c);
        }
    }
    if (valid_tris.empty()) {
        return arrays;
    }

    const int64_t vc = static_cast<int64_t>(vcount);

    godot::PackedVector3Array verts;
    verts.resize(vc);
    {
        godot::Vector3 *dst = verts.ptrw();
        for (size_t i = 0; i < vcount; ++i) {
            dst[i] = SurfaceMeshUpload::to_godot(p_mesh.positions[i]);
        }
    }

    arrays.resize(godot::Mesh::ARRAY_MAX);
    arrays[godot::Mesh::ARRAY_VERTEX] = verts;

    if (p_config.include_normals && !p_mesh.normals.empty()) {
        godot::PackedVector3Array norms;
        norms.resize(vc);
        godot::Vector3 *dst = norms.ptrw();
        const size_t ncount = p_mesh.normals.size();
        for (size_t i = 0; i < vcount; ++i) {
            dst[i] = (i < ncount)
                ? SurfaceMeshUpload::to_godot(p_mesh.normals[i])
                : godot::Vector3(0.0f, 1.0f, 0.0f);
        }
        arrays[godot::Mesh::ARRAY_NORMAL] = norms;
    }

    if (p_config.include_tangents && !p_mesh.tangents.empty()) {
        godot::PackedFloat32Array tans;
        tans.resize(vc * 4);
        float *dst = tans.ptrw();
        const size_t tcount = p_mesh.tangents.size();
        for (size_t i = 0; i < vcount; ++i) {
            const size_t base = i * 4u;
            if (i < tcount) {
                const auto &t = p_mesh.tangents[i];
                dst[base + 0u] = static_cast<float>(t.x);
                dst[base + 1u] = static_cast<float>(t.y);
                dst[base + 2u] = static_cast<float>(t.z);
                dst[base + 3u] = static_cast<float>(t.w);
            } else {
                dst[base + 0u] = 1.0f;
                dst[base + 1u] = 0.0f;
                dst[base + 2u] = 0.0f;
                dst[base + 3u] = 1.0f;
            }
        }
        arrays[godot::Mesh::ARRAY_TANGENT] = tans;
    }

    if (p_config.include_uvs && !p_mesh.uvs.empty()) {
        godot::PackedVector2Array uvs;
        uvs.resize(vc);
        godot::Vector2 *dst = uvs.ptrw();
        const size_t ucount = p_mesh.uvs.size();
        for (size_t i = 0; i < vcount; ++i) {
            if (i < ucount) {
                const auto &uv = p_mesh.uvs[i];
                dst[i] = godot::Vector2(
                    static_cast<real_t>(uv.x) * p_config.uv_scale.x,
                    static_cast<real_t>(uv.y) * p_config.uv_scale.y
                );
            } else {
                dst[i] = godot::Vector2(0.0f, 0.0f);
            }
        }
        arrays[godot::Mesh::ARRAY_TEX_UV] = uvs;
    }

    if (p_config.include_colors) {
        godot::PackedColorArray cols;
        cols.resize(vc);
        godot::Color *dst = cols.ptrw();
        if (p_config.use_vertex_colors && !p_mesh.colors.empty()) {
            const size_t ccount = p_mesh.colors.size();
            for (size_t i = 0; i < vcount; ++i) {
                dst[i] = (i < ccount)
                    ? SurfaceMeshUpload::to_godot_color(p_mesh.colors[i])
                    : p_config.base_color;
            }
        } else {
            for (size_t i = 0; i < vcount; ++i) {
                dst[i] = p_config.base_color;
            }
        }
        arrays[godot::Mesh::ARRAY_COLOR] = cols;
    }

    godot::PackedInt32Array indices;
    indices.resize(static_cast<int64_t>(valid_tris.size()));
    {
        int32_t *dst = indices.ptrw();
        for (size_t i = 0; i < valid_tris.size(); ++i) {
            dst[i] = static_cast<int32_t>(valid_tris[i]);
        }
    }
    arrays[godot::Mesh::ARRAY_INDEX] = indices;

    return arrays;
}

template <core::FloatingPointScalar T>
bool upload_to_array_mesh_impl(
    const godot::Ref<godot::ArrayMesh> &p_target_mesh,
    const core::SurfaceQuadMesh3D<T> &p_mesh,
    const SurfaceMeshUploadConfig &p_config
) {
    if (p_target_mesh.is_null()) {
        return false;
    }
    if (p_config.clear_existing_surfaces) {
        p_target_mesh->clear_surfaces();
    }
    const godot::Array arrays = build_surface_arrays_impl(p_mesh, p_config);
    if (arrays.is_empty()) {
        return false;
    }
    p_target_mesh->add_surface_from_arrays(godot::Mesh::PRIMITIVE_TRIANGLES, arrays);
    return true;
}

template <core::FloatingPointScalar T>
godot::Dictionary export_quad_mesh_dictionary_impl(
    const core::SurfaceQuadMesh3D<T> &p_mesh,
    bool p_include_manifold_stats
) {
    godot::Dictionary d;
    const size_t vcount = p_mesh.positions.size();
    const size_t qcount = p_mesh.quads.size();
    const int64_t vc = static_cast<int64_t>(vcount);
    const int64_t qc = static_cast<int64_t>(qcount);

    godot::PackedVector3Array verts;
    godot::PackedVector3Array norms;
    godot::PackedVector2Array uvs;
    godot::PackedInt32Array quad_indices;
    godot::PackedInt32Array patch_ids;
    godot::PackedInt32Array ring_indices;

    verts.resize(vc);
    norms.resize(vc);
    uvs.resize(vc);
    patch_ids.resize(vc);
    ring_indices.resize(vc);

    godot::Vector3 *verts_w = verts.ptrw();
    godot::Vector3 *norms_w = norms.ptrw();
    godot::Vector2 *uvs_w   = uvs.ptrw();
    int32_t *patch_w        = patch_ids.ptrw();
    int32_t *ring_w         = ring_indices.ptrw();

    const size_t ncount = p_mesh.normals.size();
    const size_t ucount = p_mesh.uvs.size();
    const size_t pcount = p_mesh.vertex_patch_ids.size();
    const size_t rcount = p_mesh.vertex_ring_indices.size();

    for (size_t i = 0; i < vcount; ++i) {
        verts_w[i] = SurfaceMeshUpload::to_godot(p_mesh.positions[i]);
        norms_w[i] = (i < ncount) ? SurfaceMeshUpload::to_godot(p_mesh.normals[i]) : godot::Vector3(0.0f, 1.0f, 0.0f);
        uvs_w[i]   = (i < ucount) ? SurfaceMeshUpload::to_godot_vec2(p_mesh.uvs[i]) : godot::Vector2(0.0f, 0.0f);
        patch_w[i] = (i < pcount) ? static_cast<int32_t>(p_mesh.vertex_patch_ids[i]) : 0;
        ring_w[i]  = (i < rcount) ? static_cast<int32_t>(p_mesh.vertex_ring_indices[i]) : 0;
    }

    if (!p_mesh.tangents.empty()) {
        godot::PackedFloat32Array tans;
        tans.resize(vc * 4);
        float *tans_w = tans.ptrw();
        const size_t tcount = p_mesh.tangents.size();
        for (size_t i = 0; i < vcount; ++i) {
            const size_t base = i * 4u;
            if (i < tcount) {
                const auto &t = p_mesh.tangents[i];
                tans_w[base + 0u] = static_cast<float>(t.x);
                tans_w[base + 1u] = static_cast<float>(t.y);
                tans_w[base + 2u] = static_cast<float>(t.z);
                tans_w[base + 3u] = static_cast<float>(t.w);
            } else {
                tans_w[base + 0u] = 1.0f;
                tans_w[base + 1u] = 0.0f;
                tans_w[base + 2u] = 0.0f;
                tans_w[base + 3u] = 1.0f;
            }
        }
        d["tangents"] = tans;
    }

    if (!p_mesh.colors.empty()) {
        godot::PackedColorArray cols;
        cols.resize(vc);
        godot::Color *cols_w = cols.ptrw();
        const size_t ccount = p_mesh.colors.size();
        for (size_t i = 0; i < vcount; ++i) {
            cols_w[i] = (i < ccount)
                ? SurfaceMeshUpload::to_godot_color(p_mesh.colors[i])
                : godot::Color(1.0f, 1.0f, 1.0f, 1.0f);
        }
        d["colors"] = cols;
    }

    quad_indices.resize(qc * 4);
    int32_t *q_w = quad_indices.ptrw();
    for (size_t q = 0; q < qcount; ++q) {
        const size_t base = q * 4u;
        q_w[base + 0u] = static_cast<int32_t>(p_mesh.quads[q][0]);
        q_w[base + 1u] = static_cast<int32_t>(p_mesh.quads[q][1]);
        q_w[base + 2u] = static_cast<int32_t>(p_mesh.quads[q][2]);
        q_w[base + 3u] = static_cast<int32_t>(p_mesh.quads[q][3]);
    }

    d["positions"]    = verts;
    d["normals"]      = norms;
    d["uvs"]          = uvs;
    d["quad_indices"] = quad_indices;
    d["patch_ids"]    = patch_ids;
    d["ring_indices"] = ring_indices;
    d["vertex_count"] = static_cast<int64_t>(vcount);
    d["quad_count"]   = static_cast<int64_t>(qcount);

    if (p_include_manifold_stats) {
        d["manifold_stats"] = SurfaceMeshUpload::manifold_stats_to_dictionary(p_mesh.compute_manifold_stats());
    }

    return d;
}

[[nodiscard]] core::SurfaceQuadMesh3D<float> quad_mesh_from_dictionary(const godot::Dictionary &p_quad_data) {
    core::SurfaceQuadMesh3D<float> mesh;

    const godot::PackedVector3Array verts = p_quad_data.get("positions", godot::PackedVector3Array());
    const godot::PackedInt32Array quad_indices = p_quad_data.get("quad_indices", godot::PackedInt32Array());
    const int64_t vcount = verts.size();
    const int64_t qcount = quad_indices.size() / 4;
    if (vcount <= 0 || qcount <= 0) {
        return mesh;
    }

    mesh.positions.resize(static_cast<size_t>(vcount));
    const godot::Vector3 *verts_r = verts.ptr();
    for (int64_t i = 0; i < vcount; ++i) {
        mesh.positions[static_cast<size_t>(i)] = SurfaceMeshUpload::to_glm<float>(verts_r[i]);
    }

    if (p_quad_data.has("normals")) {
        const godot::PackedVector3Array norms = p_quad_data["normals"];
        if (norms.size() == vcount) {
            mesh.normals.resize(static_cast<size_t>(vcount));
            const godot::Vector3 *norms_r = norms.ptr();
            for (int64_t i = 0; i < vcount; ++i) {
                mesh.normals[static_cast<size_t>(i)] = SurfaceMeshUpload::to_glm<float>(norms_r[i]);
            }
        }
    }

    if (p_quad_data.has("tangents")) {
        const godot::PackedFloat32Array tans = p_quad_data["tangents"];
        if (tans.size() == vcount * 4) {
            mesh.tangents.resize(static_cast<size_t>(vcount));
            const float *tans_r = tans.ptr();
            for (int64_t i = 0; i < vcount; ++i) {
                const int64_t base = i * 4;
                mesh.tangents[static_cast<size_t>(i)] = glm::vec4(
                    tans_r[base + 0],
                    tans_r[base + 1],
                    tans_r[base + 2],
                    tans_r[base + 3]
                );
            }
        }
    }

    if (p_quad_data.has("uvs")) {
        const godot::PackedVector2Array uvs = p_quad_data["uvs"];
        if (uvs.size() == vcount) {
            mesh.uvs.resize(static_cast<size_t>(vcount));
            const godot::Vector2 *uvs_r = uvs.ptr();
            for (int64_t i = 0; i < vcount; ++i) {
                mesh.uvs[static_cast<size_t>(i)] = glm::vec2(
                    static_cast<float>(uvs_r[i].x),
                    static_cast<float>(uvs_r[i].y)
                );
            }
        }
    }

    if (p_quad_data.has("colors")) {
        const godot::PackedColorArray cols = p_quad_data["colors"];
        if (cols.size() == vcount) {
            mesh.colors.resize(static_cast<size_t>(vcount));
            const godot::Color *cols_r = cols.ptr();
            for (int64_t i = 0; i < vcount; ++i) {
                mesh.colors[static_cast<size_t>(i)] = glm::vec4(
                    cols_r[i].r,
                    cols_r[i].g,
                    cols_r[i].b,
                    cols_r[i].a
                );
            }
        }
    }

    mesh.quads.reserve(static_cast<size_t>(qcount));
    const int32_t *q_r = quad_indices.ptr();
    for (int64_t q = 0; q < qcount; ++q) {
        const int64_t base = q * 4;
        const int32_t i0 = q_r[base + 0];
        const int32_t i1 = q_r[base + 1];
        const int32_t i2 = q_r[base + 2];
        const int32_t i3 = q_r[base + 3];
        if (i0 < 0 || i1 < 0 || i2 < 0 || i3 < 0 ||
            i0 >= vcount || i1 >= vcount || i2 >= vcount || i3 >= vcount) {
            continue;
        }
        mesh.quads.emplace_back(
            static_cast<uint32_t>(i0),
            static_cast<uint32_t>(i1),
            static_cast<uint32_t>(i2),
            static_cast<uint32_t>(i3)
        );
    }

    if (mesh.normals.empty() && !mesh.quads.empty()) {
        mesh.recompute_smooth_normals();
    }

    return mesh;
}

} // namespace

void SurfaceMeshUpload::_bind_methods() {
    godot::ClassDB::bind_static_method(
        "SurfaceMeshUpload",
        godot::D_METHOD("build_array_mesh_from_quad_data", "quad_data", "uv_scale", "base_color", "include_tangents"),
        &SurfaceMeshUpload::build_array_mesh_from_quad_data,
        DEFVAL(godot::Vector2(1.0f, 1.0f)),
        DEFVAL(godot::Color(1.0f, 1.0f, 1.0f, 1.0f)),
        DEFVAL(true)
    );
    godot::ClassDB::bind_static_method(
        "SurfaceMeshUpload",
        godot::D_METHOD("upload_quad_data_to_array_mesh", "target_mesh", "quad_data", "uv_scale", "base_color", "clear_existing", "include_tangents"),
        &SurfaceMeshUpload::upload_quad_data_to_array_mesh,
        DEFVAL(godot::Vector2(1.0f, 1.0f)),
        DEFVAL(godot::Color(1.0f, 1.0f, 1.0f, 1.0f)),
        DEFVAL(true),
        DEFVAL(true)
    );
    godot::ClassDB::bind_static_method(
        "SurfaceMeshUpload",
        godot::D_METHOD("triangulate_quad_indices", "quad_indices"),
        &SurfaceMeshUpload::triangulate_quad_indices
    );
    godot::ClassDB::bind_static_method(
        "SurfaceMeshUpload",
        godot::D_METHOD("compute_quad_manifold_stats", "vertex_count", "quad_indices"),
        &SurfaceMeshUpload::compute_quad_manifold_stats
    );
    godot::ClassDB::bind_static_method(
        "SurfaceMeshUpload",
        godot::D_METHOD("resolve_lod_subdivisions", "base_divs", "lod_level"),
        &SurfaceMeshUpload::resolve_lod_subdivisions
    );
}

godot::Transform3D SurfaceMeshUpload::frame_to_transform(const core::SurfaceFrame3DPOD<float> &p_frame) noexcept {
    return frame_to_transform_impl(p_frame);
}

godot::Transform3D SurfaceMeshUpload::frame_to_transform(const core::SurfaceFrame3DPOD<double> &p_frame) noexcept {
    return frame_to_transform_impl(p_frame);
}

godot::AABB SurfaceMeshUpload::bounds_to_aabb(const core::SurfaceMeshBoundsPOD<float> &p_bounds) noexcept {
    return bounds_to_aabb_impl(p_bounds);
}

godot::AABB SurfaceMeshUpload::bounds_to_aabb(const core::SurfaceMeshBoundsPOD<double> &p_bounds) noexcept {
    return bounds_to_aabb_impl(p_bounds);
}

godot::Dictionary SurfaceMeshUpload::manifold_stats_to_dictionary(const core::SurfaceManifoldStats &p_stats) {
    godot::Dictionary d;
    d["vertex_count"]       = static_cast<int64_t>(p_stats.vertex_count);
    d["quad_count"]         = static_cast<int64_t>(p_stats.quad_count);
    d["triangle_count"]     = static_cast<int64_t>(p_stats.triangle_count);
    d["boundary_edges"]     = static_cast<int64_t>(p_stats.boundary_edges);
    d["manifold_edges"]     = static_cast<int64_t>(p_stats.manifold_edges);
    d["non_manifold_edges"] = static_cast<int64_t>(p_stats.non_manifold_edges);
    d["is_manifold"]        = p_stats.is_manifold();
    d["is_watertight"]      = p_stats.is_watertight();
    return d;
}

godot::Array SurfaceMeshUpload::build_surface_arrays(
    const core::SurfaceQuadMesh3D<float> &p_mesh,
    const SurfaceMeshUploadConfig &p_config
) {
    return build_surface_arrays_impl(p_mesh, p_config);
}

godot::Array SurfaceMeshUpload::build_surface_arrays(
    const core::SurfaceQuadMesh3D<double> &p_mesh,
    const SurfaceMeshUploadConfig &p_config
) {
    return build_surface_arrays_impl(p_mesh, p_config);
}

bool SurfaceMeshUpload::upload_to_array_mesh(
    const godot::Ref<godot::ArrayMesh> &p_target_mesh,
    const core::SurfaceQuadMesh3D<float> &p_mesh,
    const SurfaceMeshUploadConfig &p_config
) {
    return upload_to_array_mesh_impl(p_target_mesh, p_mesh, p_config);
}

bool SurfaceMeshUpload::upload_to_array_mesh(
    const godot::Ref<godot::ArrayMesh> &p_target_mesh,
    const core::SurfaceQuadMesh3D<double> &p_mesh,
    const SurfaceMeshUploadConfig &p_config
) {
    return upload_to_array_mesh_impl(p_target_mesh, p_mesh, p_config);
}

godot::Ref<godot::ArrayMesh> SurfaceMeshUpload::build_array_mesh(
    const core::SurfaceQuadMesh3D<float> &p_mesh,
    const SurfaceMeshUploadConfig &p_config
) {
    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();
    upload_to_array_mesh_impl(mesh, p_mesh, p_config);
    return mesh;
}

godot::Ref<godot::ArrayMesh> SurfaceMeshUpload::build_array_mesh(
    const core::SurfaceQuadMesh3D<double> &p_mesh,
    const SurfaceMeshUploadConfig &p_config
) {
    godot::Ref<godot::ArrayMesh> mesh;
    mesh.instantiate();
    upload_to_array_mesh_impl(mesh, p_mesh, p_config);
    return mesh;
}

godot::Dictionary SurfaceMeshUpload::export_quad_mesh_dictionary(
    const core::SurfaceQuadMesh3D<float> &p_mesh,
    bool p_include_manifold_stats
) {
    return export_quad_mesh_dictionary_impl(p_mesh, p_include_manifold_stats);
}

godot::Dictionary SurfaceMeshUpload::export_quad_mesh_dictionary(
    const core::SurfaceQuadMesh3D<double> &p_mesh,
    bool p_include_manifold_stats
) {
    return export_quad_mesh_dictionary_impl(p_mesh, p_include_manifold_stats);
}

godot::Ref<godot::ArrayMesh> SurfaceMeshUpload::build_array_mesh_from_quad_data(
    const godot::Dictionary &p_quad_data,
    const godot::Vector2 &p_uv_scale,
    const godot::Color &p_base_color,
    bool p_include_tangents
) {
    SurfaceMeshUploadConfig config;
    config.uv_scale         = p_uv_scale;
    config.base_color       = p_base_color;
    config.include_tangents = p_include_tangents;
    const core::SurfaceQuadMesh3D<float> mesh = quad_mesh_from_dictionary(p_quad_data);
    return build_array_mesh(mesh, config);
}

bool SurfaceMeshUpload::upload_quad_data_to_array_mesh(
    const godot::Ref<godot::ArrayMesh> &p_target_mesh,
    const godot::Dictionary &p_quad_data,
    const godot::Vector2 &p_uv_scale,
    const godot::Color &p_base_color,
    bool p_clear_existing,
    bool p_include_tangents
) {
    SurfaceMeshUploadConfig config;
    config.uv_scale                = p_uv_scale;
    config.base_color              = p_base_color;
    config.clear_existing_surfaces = p_clear_existing;
    config.include_tangents        = p_include_tangents;
    const core::SurfaceQuadMesh3D<float> mesh = quad_mesh_from_dictionary(p_quad_data);
    return upload_to_array_mesh(p_target_mesh, mesh, config);
}

godot::PackedInt32Array SurfaceMeshUpload::triangulate_quad_indices(const godot::PackedInt32Array &p_quad_indices) {
    const int64_t qcount = p_quad_indices.size() / 4;
    if (qcount <= 0) {
        return godot::PackedInt32Array();
    }

    const int32_t *q_r = p_quad_indices.ptr();
    std::vector<int32_t> tris;
    tris.reserve(static_cast<size_t>(qcount) * 6u);

    for (int64_t q = 0; q < qcount; ++q) {
        const int64_t base = q * 4;
        const int32_t i0 = q_r[base + 0];
        const int32_t i1 = q_r[base + 1];
        const int32_t i2 = q_r[base + 2];
        const int32_t i3 = q_r[base + 3];
        if (i0 < 0 || i1 < 0 || i2 < 0 || i3 < 0) {
            continue;
        }
        if (i0 != i1 && i1 != i2 && i2 != i0) {
            tris.push_back(i0);
            tris.push_back(i1);
            tris.push_back(i2);
        }
        if (i0 != i2 && i2 != i3 && i3 != i0) {
            tris.push_back(i0);
            tris.push_back(i2);
            tris.push_back(i3);
        }
    }

    godot::PackedInt32Array out;
    out.resize(static_cast<int64_t>(tris.size()));
    int32_t *out_w = out.ptrw();
    for (size_t i = 0; i < tris.size(); ++i) {
        out_w[i] = tris[i];
    }
    return out;
}

godot::Dictionary SurfaceMeshUpload::compute_quad_manifold_stats(
    int64_t p_vertex_count,
    const godot::PackedInt32Array &p_quad_indices
) {
    core::SurfaceQuadMesh3D<float> mesh;
    const int64_t clamped_vc = std::max<int64_t>(0, p_vertex_count);
    mesh.positions.resize(static_cast<size_t>(clamped_vc), glm::vec3(0.0f));

    const int64_t qcount = p_quad_indices.size() / 4;
    const int32_t *q_r = p_quad_indices.ptr();
    mesh.quads.reserve(static_cast<size_t>(std::max<int64_t>(0, qcount)));
    for (int64_t q = 0; q < qcount; ++q) {
        const int64_t base = q * 4;
        const int32_t i0 = q_r[base + 0];
        const int32_t i1 = q_r[base + 1];
        const int32_t i2 = q_r[base + 2];
        const int32_t i3 = q_r[base + 3];
        if (i0 < 0 || i1 < 0 || i2 < 0 || i3 < 0) {
            continue;
        }
        mesh.quads.emplace_back(
            static_cast<uint32_t>(i0),
            static_cast<uint32_t>(i1),
            static_cast<uint32_t>(i2),
            static_cast<uint32_t>(i3)
        );
    }

    return manifold_stats_to_dictionary(mesh.compute_manifold_stats());
}

int64_t SurfaceMeshUpload::resolve_lod_subdivisions(int64_t p_base_divs, int64_t p_lod_level) {
    const uint32_t clamped_base = static_cast<uint32_t>(std::max<int64_t>(2, p_base_divs));
    const uint8_t clamped_lod   = static_cast<uint8_t>(std::clamp<int64_t>(p_lod_level, 0, 3));
    return static_cast<int64_t>(core::resolve_surface_lod_divs(clamped_base, clamped_lod));
}

} // namespace ideam::godot_ext
