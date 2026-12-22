#include "godot/geometry/sdf_gpu_bridge.h"

#include "core/compute/rd_storage_buffer_sync_transform_logic.h"
#include "core/compute/rd_texture_2drd_bridge_transform_logic.h"
#include "core/design/design_common.h"
#include "core/geometry/transform_logic/sdf_delta_compact_transform_logic.h"
#include "core/tasks/i_native_task.h"

#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/rd_texture_format.hpp>
#include <godot_cpp/classes/rd_texture_view.hpp>
#include <godot_cpp/classes/rendering_device.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector4.hpp>

#include <algorithm>
#include <cstring>

namespace ideam::godot_ext {

namespace {

[[nodiscard]] godot::RenderingDevice *get_active_rd() {
    auto *rs = godot::RenderingServer::get_singleton();
    return rs ? rs->get_rendering_device() : nullptr;
}

} // namespace

SDFGpuBridge::~SDFGpuBridge() {
    release_gpu_resources();
}

void SDFGpuBridge::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("is_rendering_device_available"), &SDFGpuBridge::is_rendering_device_available);
    ClassDB::bind_method(D_METHOD("sync_sdf_field_ssbo", "field"), &SDFGpuBridge::sync_sdf_field_ssbo);
    ClassDB::bind_method(D_METHOD("sync_vector_graphic_ssbo", "graphic"), &SDFGpuBridge::sync_vector_graphic_ssbo);
    ClassDB::bind_method(D_METHOD("sync_sdf_instruction_texture_2d", "field"), &SDFGpuBridge::sync_sdf_instruction_texture_2d);
    ClassDB::bind_method(D_METHOD("sync_sdf_payload_texture_2d", "field"), &SDFGpuBridge::sync_sdf_payload_texture_2d);
    ClassDB::bind_method(
        D_METHOD("sync_sdf_volume_texture_3d", "field", "resolution", "bounds"),
        &SDFGpuBridge::sync_sdf_volume_texture_3d,
        DEFVAL(Vector3i(16, 16, 16)),
        DEFVAL(AABB(Vector3(-1, -1, -1), Vector3(2, 2, 2)))
    );
    ClassDB::bind_method(
        D_METHOD("sync_vector_graphic_texture_2d", "graphic", "resolution"),
        &SDFGpuBridge::sync_vector_graphic_texture_2d,
        DEFVAL(Vector2i(128, 128))
    );
    ClassDB::bind_method(
        D_METHOD("bind_sdf_to_shader_material", "material", "field", "weathering", "palette", "focus_tier"),
        &SDFGpuBridge::bind_sdf_to_shader_material,
        DEFVAL(Ref<SurfaceAccumulationProfile>()),
        DEFVAL(Ref<PaletteBudgetResource>()),
        DEFVAL(0)
    );
    ClassDB::bind_method(D_METHOD("get_instruction_ssbo_rid"), &SDFGpuBridge::get_instruction_ssbo_rid);
    ClassDB::bind_method(
        D_METHOD("bind_theme_3d_to_shader_material", "material", "theme", "palette", "focus_tier"),
        &SDFGpuBridge::bind_theme_3d_to_shader_material,
        DEFVAL(Ref<PaletteBudgetResource>()), DEFVAL(0)
    );
    ClassDB::bind_method(D_METHOD("get_payload_ssbo_rid"), &SDFGpuBridge::get_payload_ssbo_rid);
    ClassDB::bind_method(D_METHOD("get_vector_ssbo_rid"), &SDFGpuBridge::get_vector_ssbo_rid);
    ClassDB::bind_method(D_METHOD("get_last_synced_revision"), &SDFGpuBridge::get_last_synced_revision);
    ClassDB::bind_method(
        D_METHOD("compact_dirty_delta_batch", "fields", "group_masks"),
        &SDFGpuBridge::compact_dirty_delta_batch
    );
    ClassDB::bind_method(D_METHOD("release_gpu_resources"), &SDFGpuBridge::release_gpu_resources);
}

bool SDFGpuBridge::is_rendering_device_available() const {
    return get_active_rd() != nullptr;
}

void SDFGpuBridge::_ensure_rd_ssbo(godot::RID &r_rid, uint32_t &r_alloc_bytes, const godot::PackedByteArray &p_bytes) {
    godot::RenderingDevice *rd = get_active_rd();
    if (!rd || p_bytes.is_empty()) {
        return;
    }
    const uint32_t need = static_cast<uint32_t>(std::max<int64_t>(16, p_bytes.size()));
    if (!r_rid.is_valid() || need > r_alloc_bytes) {
        if (r_rid.is_valid()) {
            rd->free_rid(r_rid);
        }
        r_alloc_bytes = std::max(need, 256u);
        godot::PackedByteArray init_data;
        init_data.resize(static_cast<int64_t>(r_alloc_bytes));
        std::memcpy(init_data.ptrw(), p_bytes.ptr(), static_cast<size_t>(p_bytes.size()));
        r_rid = rd->storage_buffer_create(r_alloc_bytes, init_data);
    } else {
        _upload_via_rd_ssbo_task(r_rid, p_bytes);
    }
}

void SDFGpuBridge::_upload_via_rd_ssbo_task(const godot::RID &p_rid, const godot::PackedByteArray &p_bytes) {
    if (!p_rid.is_valid() || p_bytes.is_empty()) {
        return;
    }
    core::MemoryGrantPOD grant{};
    grant.parts[0].buffer_id      = 1u;
    grant.parts[0].raw_base_ptr   = const_cast<uint8_t *>(p_bytes.ptr());
    grant.parts[0].capacity_bytes = static_cast<uint32_t>(p_bytes.size());
    grant.parts[0].element_stride = 1u;
    grant.parts[0].access_mode    = core::BufferAccessMode::READ;
    grant.parts[0].is_contiguous  = true;
    grant.part_count              = 1u;
    grant.active                  = true;

    core::TaskContextPOD ctx{};
    ctx.grant = &grant;

    core::RDStorageBufferSyncTransformLogic<> sync;
    sync.cpu_buffer_id      = 1u;
    sync.storage_buffer_rid = p_rid;
    sync.sync_direction     = core::RDStorageSyncDirection::UPLOAD_CPU_TO_SSBO;
    sync.byte_offset        = 0;
    sync.byte_count         = static_cast<int32_t>(p_bytes.size());

    core::FlatStrategy strat{};
    core::SingleElementView<float, core::FlatStrategy> dummy_view{};
    sync.execute<decltype(dummy_view), core::FlatStrategy>(ctx, dummy_view);
}

void SDFGpuBridge::_upload_via_rd_texture_task(
    const godot::RID &p_tex_rid,
    const godot::PackedByteArray &p_bytes,
    int32_t p_width,
    int32_t p_layer
) {
    if (!p_tex_rid.is_valid() || p_bytes.is_empty()) {
        return;
    }
    core::MemoryGrantPOD grant{};
    grant.parts[0].buffer_id      = 1u;
    grant.parts[0].raw_base_ptr   = const_cast<uint8_t *>(p_bytes.ptr());
    grant.parts[0].capacity_bytes = static_cast<uint32_t>(p_bytes.size());
    grant.parts[0].element_stride = sizeof(godot::Color);
    grant.parts[0].access_mode    = core::BufferAccessMode::READ;
    grant.parts[0].is_contiguous  = true;
    grant.part_count              = 1u;
    grant.active                  = true;

    core::TaskContextPOD ctx{};
    ctx.grant = &grant;

    core::RDTexture2DRDBridgeTransformLogic<> bridge;
    bridge.texture_buffer_id = 1u;
    bridge.rd_texture_rid    = p_tex_rid;
    bridge.texture_layer     = p_layer;
    bridge.buffer_width      = std::max<int32_t>(1, p_width);
    bridge.sync_direction    = core::RDTextureSyncDirection::UPLOAD_CPU_TO_TEXTURE;

    core::Spatial2DStrategy strat{};
    core::SingleElementView<godot::Color, core::Spatial2DStrategy> dummy_view{};
    bridge.execute<decltype(dummy_view), core::Spatial2DStrategy>(ctx, dummy_view);
}

bool SDFGpuBridge::sync_sdf_field_ssbo(const godot::Ref<SDFFieldResource> &p_field) {
    if (p_field.is_null()) {
        return false;
    }
    const godot::PackedByteArray inst_bytes = p_field->pack_instructions_ssbo();
    const godot::PackedByteArray pay_bytes  = p_field->pack_payloads_ssbo();
    last_synced_revision_ = static_cast<int64_t>(p_field->get_revision());

    if (!get_active_rd()) {
        return false;
    }
    _ensure_rd_ssbo(instruction_ssbo_rid_, instruction_ssbo_bytes_, inst_bytes);
    if (!pay_bytes.is_empty()) {
        _ensure_rd_ssbo(payload_ssbo_rid_, payload_ssbo_bytes_, pay_bytes);
    }
    return instruction_ssbo_rid_.is_valid();
}

bool SDFGpuBridge::sync_vector_graphic_ssbo(const godot::Ref<VectorGraphicResource> &p_graphic) {
    if (p_graphic.is_null()) {
        return false;
    }
    const godot::PackedByteArray ops_bytes = p_graphic->pack_ops_ssbo();
    last_synced_revision_ = static_cast<int64_t>(p_graphic->get_revision());

    if (!get_active_rd()) {
        return false;
    }
    _ensure_rd_ssbo(vector_ssbo_rid_, vector_ssbo_bytes_, ops_bytes);
    return vector_ssbo_rid_.is_valid();
}

godot::Ref<godot::Texture2D> SDFGpuBridge::sync_sdf_instruction_texture_2d(const godot::Ref<SDFFieldResource> &p_field) {
    if (p_field.is_null()) {
        return {};
    }
    const godot::Ref<godot::Image> img = p_field->build_instruction_texture_image();
    if (img.is_null()) {
        return {};
    }
    last_synced_revision_ = static_cast<int64_t>(p_field->get_revision());

    godot::RenderingDevice *rd = get_active_rd();
    if (!rd) {
        if (inst_texture_fallback_.is_null() || inst_texture_fallback_->get_size() != img->get_size()) {
            inst_texture_fallback_ = godot::ImageTexture::create_from_image(img);
        } else {
            inst_texture_fallback_->update(img);
        }
        return inst_texture_fallback_;
    }

    const godot::Vector2i sz(img->get_width(), img->get_height());
    const godot::PackedByteArray data = img->get_data();
    if (!inst_tex_rid_.is_valid() || inst_tex_size_ != sz) {
        if (inst_tex_rid_.is_valid()) {
            rd->free_rid(inst_tex_rid_);
        }
        godot::Ref<godot::RDTextureFormat> fmt;
        fmt.instantiate();
        fmt->set_texture_type(godot::RenderingDevice::TEXTURE_TYPE_2D);
        fmt->set_format(godot::RenderingDevice::DATA_FORMAT_R32G32B32A32_SFLOAT);
        fmt->set_width(static_cast<uint32_t>(sz.x));
        fmt->set_height(static_cast<uint32_t>(sz.y));
        fmt->set_usage_bits(
            godot::RenderingDevice::TEXTURE_USAGE_SAMPLING_BIT |
            godot::RenderingDevice::TEXTURE_USAGE_CAN_UPDATE_BIT |
            godot::RenderingDevice::TEXTURE_USAGE_CAN_COPY_TO_BIT
        );
        godot::Ref<godot::RDTextureView> view;
        view.instantiate();
        godot::TypedArray<godot::PackedByteArray> init_arr;
        init_arr.push_back(data);
        inst_tex_rid_  = rd->texture_create(fmt, view, init_arr);
        inst_tex_size_ = sz;
        if (inst_texture_rd_.is_null()) {
            inst_texture_rd_.instantiate();
        }
        inst_texture_rd_->set_texture_rd_rid(inst_tex_rid_);
    } else {
        _upload_via_rd_texture_task(inst_tex_rid_, data, sz.x, 0);
    }
    return inst_texture_rd_;
}

godot::Ref<godot::Texture2D> SDFGpuBridge::sync_sdf_payload_texture_2d(const godot::Ref<SDFFieldResource> &p_field) {
    if (p_field.is_null()) {
        return {};
    }
    const godot::Ref<godot::Image> img = p_field->build_payload_texture_image();
    if (img.is_null()) {
        return {};
    }

    godot::RenderingDevice *rd = get_active_rd();
    if (!rd) {
        if (payload_texture_fallback_.is_null() || payload_texture_fallback_->get_size() != img->get_size()) {
            payload_texture_fallback_ = godot::ImageTexture::create_from_image(img);
        } else {
            payload_texture_fallback_->update(img);
        }
        return payload_texture_fallback_;
    }

    const godot::Vector2i sz(img->get_width(), img->get_height());
    const godot::PackedByteArray data = img->get_data();
    if (!payload_tex_rid_.is_valid() || payload_tex_size_ != sz) {
        if (payload_tex_rid_.is_valid()) {
            rd->free_rid(payload_tex_rid_);
        }
        godot::Ref<godot::RDTextureFormat> fmt;
        fmt.instantiate();
        fmt->set_texture_type(godot::RenderingDevice::TEXTURE_TYPE_2D);
        fmt->set_format(godot::RenderingDevice::DATA_FORMAT_R32G32B32A32_SFLOAT);
        fmt->set_width(static_cast<uint32_t>(sz.x));
        fmt->set_height(static_cast<uint32_t>(sz.y));
        fmt->set_usage_bits(
            godot::RenderingDevice::TEXTURE_USAGE_SAMPLING_BIT |
            godot::RenderingDevice::TEXTURE_USAGE_CAN_UPDATE_BIT |
            godot::RenderingDevice::TEXTURE_USAGE_CAN_COPY_TO_BIT
        );
        godot::Ref<godot::RDTextureView> view;
        view.instantiate();
        godot::TypedArray<godot::PackedByteArray> init_arr;
        init_arr.push_back(data);
        payload_tex_rid_  = rd->texture_create(fmt, view, init_arr);
        payload_tex_size_ = sz;
        if (payload_texture_rd_.is_null()) {
            payload_texture_rd_.instantiate();
        }
        payload_texture_rd_->set_texture_rd_rid(payload_tex_rid_);
    } else {
        _upload_via_rd_texture_task(payload_tex_rid_, data, sz.x, 0);
    }
    return payload_texture_rd_;
}

godot::Ref<godot::Texture3D> SDFGpuBridge::sync_sdf_volume_texture_3d(
    const godot::Ref<SDFFieldResource> &p_field,
    const godot::Vector3i &p_resolution,
    const godot::AABB &p_bounds
) {
    if (p_field.is_null()) {
        return {};
    }
    godot::RenderingDevice *rd = get_active_rd();
    if (!rd) {
        return {};
    }
    const godot::Vector3i sz(
        std::max(2, p_resolution.x),
        std::max(2, p_resolution.y),
        std::max(2, p_resolution.z)
    );
    const godot::PackedByteArray bytes = p_field->bake_3d_distance_field_bytes(sz, p_bounds);
    if (bytes.is_empty()) {
        return {};
    }

    if (!volume_tex_3d_rid_.is_valid() || volume_tex_3d_size_ != sz) {
        if (volume_tex_3d_rid_.is_valid()) {
            rd->free_rid(volume_tex_3d_rid_);
        }
        godot::Ref<godot::RDTextureFormat> fmt;
        fmt.instantiate();
        fmt->set_texture_type(godot::RenderingDevice::TEXTURE_TYPE_3D);
        fmt->set_format(godot::RenderingDevice::DATA_FORMAT_R32_SFLOAT);
        fmt->set_width(static_cast<uint32_t>(sz.x));
        fmt->set_height(static_cast<uint32_t>(sz.y));
        fmt->set_depth(static_cast<uint32_t>(sz.z));
        fmt->set_usage_bits(
            godot::RenderingDevice::TEXTURE_USAGE_SAMPLING_BIT |
            godot::RenderingDevice::TEXTURE_USAGE_CAN_UPDATE_BIT |
            godot::RenderingDevice::TEXTURE_USAGE_CAN_COPY_TO_BIT
        );
        godot::Ref<godot::RDTextureView> view;
        view.instantiate();
        godot::TypedArray<godot::PackedByteArray> init_arr;
        init_arr.push_back(bytes);
        volume_tex_3d_rid_  = rd->texture_create(fmt, view, init_arr);
        volume_tex_3d_size_ = sz;
        if (volume_texture_3d_rd_.is_null()) {
            volume_texture_3d_rd_.instantiate();
        }
        volume_texture_3d_rd_->set_texture_rd_rid(volume_tex_3d_rid_);
    } else {
        _upload_via_rd_texture_task(volume_tex_3d_rid_, bytes, sz.x, 0);
    }
    return volume_texture_3d_rd_;
}

godot::Ref<godot::Texture2D> SDFGpuBridge::sync_vector_graphic_texture_2d(
    const godot::Ref<VectorGraphicResource> &p_graphic,
    const godot::Vector2i &p_resolution
) {
    if (p_graphic.is_null()) {
        return {};
    }
    const godot::Ref<godot::Image> img = p_graphic->rasterize_to_image(p_resolution);
    if (img.is_null()) {
        return {};
    }
    last_synced_revision_ = static_cast<int64_t>(p_graphic->get_revision());

    godot::RenderingDevice *rd = get_active_rd();
    if (!rd) {
        if (vector_texture_fallback_.is_null() || vector_texture_fallback_->get_size() != img->get_size()) {
            vector_texture_fallback_ = godot::ImageTexture::create_from_image(img);
        } else {
            vector_texture_fallback_->update(img);
        }
        return vector_texture_fallback_;
    }

    const godot::Vector2i sz(img->get_width(), img->get_height());
    const godot::PackedByteArray data = img->get_data();
    if (!vector_tex_rid_.is_valid() || vector_tex_size_ != sz) {
        if (vector_tex_rid_.is_valid()) {
            rd->free_rid(vector_tex_rid_);
        }
        godot::Ref<godot::RDTextureFormat> fmt;
        fmt.instantiate();
        fmt->set_texture_type(godot::RenderingDevice::TEXTURE_TYPE_2D);
        fmt->set_format(godot::RenderingDevice::DATA_FORMAT_R32G32B32A32_SFLOAT);
        fmt->set_width(static_cast<uint32_t>(sz.x));
        fmt->set_height(static_cast<uint32_t>(sz.y));
        fmt->set_usage_bits(
            godot::RenderingDevice::TEXTURE_USAGE_SAMPLING_BIT |
            godot::RenderingDevice::TEXTURE_USAGE_CAN_UPDATE_BIT |
            godot::RenderingDevice::TEXTURE_USAGE_CAN_COPY_TO_BIT
        );
        godot::Ref<godot::RDTextureView> view;
        view.instantiate();
        godot::TypedArray<godot::PackedByteArray> init_arr;
        init_arr.push_back(data);
        vector_tex_rid_  = rd->texture_create(fmt, view, init_arr);
        vector_tex_size_ = sz;
        if (vector_texture_rd_.is_null()) {
            vector_texture_rd_.instantiate();
        }
        vector_texture_rd_->set_texture_rd_rid(vector_tex_rid_);
    } else {
        _upload_via_rd_texture_task(vector_tex_rid_, data, sz.x, 0);
    }
    return vector_texture_rd_;
}

bool SDFGpuBridge::bind_sdf_to_shader_material(
    const godot::Ref<godot::ShaderMaterial> &p_material,
    const godot::Ref<SDFFieldResource> &p_field,
    const godot::Ref<SurfaceAccumulationProfile> &p_weathering,
    const godot::Ref<PaletteBudgetResource> &p_palette,
    int p_focus_tier
) {
    if (p_material.is_null() || p_field.is_null()) {
        return false;
    }

    const godot::Ref<godot::Texture2D> inst_tex = sync_sdf_instruction_texture_2d(p_field);
    const godot::Ref<godot::Texture2D> pay_tex  = sync_sdf_payload_texture_2d(p_field);
    const godot::AABB bounds = p_field->get_bounds_3d();

    p_material->set_shader_parameter("sdf_inst_tex", inst_tex);
    p_material->set_shader_parameter("sdf_payload_tex", pay_tex);
    p_material->set_shader_parameter("sdf_inst_tex_width", inst_tex.is_valid() ? inst_tex->get_width() : 2);
    p_material->set_shader_parameter("sdf_payload_tex_width", pay_tex.is_valid() ? pay_tex->get_width() : 1);
    p_material->set_shader_parameter("sdf_base_op_count", p_field->get_base_op_count());
    p_material->set_shader_parameter("sdf_delta_op_count", p_field->get_delta_op_count());
    p_material->set_shader_parameter("sdf_aabb_min", bounds.position);
    p_material->set_shader_parameter("sdf_aabb_max", bounds.position + bounds.size);

    if (p_weathering.is_valid()) {
        const auto pods = p_weathering->compile_pods();
        if (!pods.empty()) {
            const auto &layer = pods[0];
            p_material->set_shader_parameter("weathering_dir", godot::Vector3(layer.direction[0], layer.direction[1], layer.direction[2]));
            p_material->set_shader_parameter("weathering_dir_power", layer.directional_power);
            p_material->set_shader_parameter("weathering_height_max", layer.contact_height_max);
            p_material->set_shader_parameter("weathering_height_falloff", layer.contact_height_falloff);
            p_material->set_shader_parameter("weathering_crevice_bias", layer.crevice_bias);
            p_material->set_shader_parameter("weathering_edge_bias", layer.edge_wear_bias);
            p_material->set_shader_parameter("weathering_intensity", layer.intensity);
        }
    }

    if (p_palette.is_valid()) {
        const auto clamp = p_palette->get_tier_clamp_pod(static_cast<uint8_t>(std::clamp(p_focus_tier, 0, 255)));
        p_material->set_shader_parameter(
            "palette_clamp_sat_val",
            godot::Vector4(clamp.min_saturation, clamp.max_saturation, clamp.min_value, clamp.max_value)
        );
        p_material->set_shader_parameter("palette_contrast_scale", clamp.contrast_scale);
        p_material->set_shader_parameter("palette_bypass_clamp", clamp.bypass_clamp != 0u);
    }

    return true;
}

godot::Dictionary SDFGpuBridge::compact_dirty_delta_batch(
    const godot::TypedArray<SDFFieldResource> &p_fields,
    const godot::PackedInt32Array &p_group_masks
) const {
    using namespace ideam::core;

    const int64_t n_fields = p_fields.size();
    godot::PackedByteArray out_bytes;
    godot::PackedInt32Array out_masks = p_group_masks;
    godot::Dictionary result;

    if (n_fields <= 0) {
        result["compacted_bytes"] = out_bytes;
        result["compacted_op_count"] = 0;
        result["updated_group_masks"] = out_masks;
        return result;
    }

    std::vector<SDFOpSliceHeaderPOD> in_hdrs(static_cast<size_t>(n_fields));
    std::vector<SDFOpSliceHeaderPOD> out_hdrs(static_cast<size_t>(n_fields));
    std::vector<SDFInstructionPOD> all_deltas;
    std::vector<uint32_t> mask_u32(static_cast<size_t>(n_fields), 0u);

    for (int64_t i = 0; i < n_fields; ++i) {
        if (i < p_group_masks.size()) {
            mask_u32[static_cast<size_t>(i)] = static_cast<uint32_t>(p_group_masks[i]);
        }
        godot::Ref<SDFFieldResource> f = p_fields[i];
        if (f.is_null()) {
            continue;
        }
        SDFOpSliceHeaderPOD hdr = f->get_stream().make_slice_header();
        hdr.delta_op_offset = static_cast<uint32_t>(all_deltas.size());
        const auto &dops = f->get_stream().delta_ops();
        all_deltas.insert(all_deltas.end(), dops.begin(), dops.end());
        in_hdrs[static_cast<size_t>(i)] = hdr;
    }

    std::vector<SDFInstructionPOD> compacted(std::max<size_t>(1u, all_deltas.size()));
    std::vector<SDFInstructionPOD> safe_in(all_deltas.empty() ? 1u : all_deltas.size());
    if (!all_deltas.empty()) {
        std::memcpy(safe_in.data(), all_deltas.data(), all_deltas.size() * sizeof(SDFInstructionPOD));
    }

    MemoryGrantPOD grant{};
    grant.parts[0].buffer_id      = 1u;
    grant.parts[0].raw_base_ptr   = reinterpret_cast<uint8_t *>(compacted.data());
    grant.parts[0].capacity_bytes = static_cast<uint32_t>(compacted.size() * sizeof(SDFInstructionPOD));
    grant.parts[0].element_stride = sizeof(SDFInstructionPOD);
    grant.parts[0].access_mode    = BufferAccessMode::WRITE;

    grant.parts[1].buffer_id          = 2u;
    grant.parts[1].raw_base_ptr       = reinterpret_cast<uint8_t *>(in_hdrs.data());
    grant.parts[1].capacity_bytes     = static_cast<uint32_t>(in_hdrs.size() * sizeof(SDFOpSliceHeaderPOD));
    grant.parts[1].element_stride     = sizeof(SDFOpSliceHeaderPOD);
    grant.parts[1].access_mode        = BufferAccessMode::READ;
    grant.parts[1].selection.capacity = n_fields;
    grant.parts[1].selection.group_masks = mask_u32.data();

    grant.parts[2].buffer_id      = 3u;
    grant.parts[2].raw_base_ptr   = reinterpret_cast<uint8_t *>(safe_in.data());
    grant.parts[2].capacity_bytes = static_cast<uint32_t>(all_deltas.size() * sizeof(SDFInstructionPOD));
    grant.parts[2].element_stride = sizeof(SDFInstructionPOD);
    grant.parts[2].access_mode    = BufferAccessMode::READ;

    grant.parts[3].buffer_id      = 4u;
    grant.parts[3].raw_base_ptr   = reinterpret_cast<uint8_t *>(out_hdrs.data());
    grant.parts[3].capacity_bytes = static_cast<uint32_t>(out_hdrs.size() * sizeof(SDFOpSliceHeaderPOD));
    grant.parts[3].element_stride = sizeof(SDFOpSliceHeaderPOD);
    grant.parts[3].access_mode    = BufferAccessMode::WRITE;
    grant.part_count              = 4u;
    grant.active                  = true;

    TaskContextPOD ctx{};
    ctx.grant = &grant;

    SDFDeltaCompactTransformLogic<> compact;
    compact.target_compacted_ssbo_buffer_id = 1u;
    compact.source_slice_headers_buffer_id  = 2u;
    compact.source_delta_ops_buffer_id      = 3u;
    compact.output_slice_headers_buffer_id  = 4u;
    compact.clear_dirty_flag                = 1u;

    FlatStrategy strat{};
    SingleElementView<uint32_t, FlatStrategy> dummy_view{};
    compact.execute<decltype(dummy_view), FlatStrategy>(ctx, dummy_view);

    uint32_t total_compacted = 0u;
    for (const SDFOpSliceHeaderPOD &h : out_hdrs) {
        total_compacted += h.delta_op_count;
    }
    if (total_compacted > 0u) {
        out_bytes.resize(static_cast<int64_t>(total_compacted * sizeof(SDFInstructionPOD)));
        std::memcpy(out_bytes.ptrw(), compacted.data(), static_cast<size_t>(out_bytes.size()));
    }
    out_masks.resize(n_fields);
    for (int64_t i = 0; i < n_fields; ++i) {
        out_masks.set(i, static_cast<int32_t>(mask_u32[static_cast<size_t>(i)]));
    }

    result["compacted_bytes"]     = out_bytes;
    result["compacted_op_count"]  = static_cast<int>(total_compacted);
    result["updated_group_masks"] = out_masks;
    return result;
}

bool SDFGpuBridge::bind_theme_3d_to_shader_material(
    const godot::Ref<godot::ShaderMaterial> &p_material,
    const godot::Ref<Theme3DResource> &p_theme,
    const godot::Ref<PaletteBudgetResource> &p_palette,
    int p_focus_tier
) {
    if (p_material.is_null() || p_theme.is_null()) {
        return false;
    }

    static constexpr std::array<uint32_t, 8> kRoleProbes = {
        core::SEMANTIC_ROLE_SURFACE_WALL,
        core::SEMANTIC_ROLE_SURFACE_FLOOR,
        core::SEMANTIC_ROLE_ASSEMBLY_ORGANIC,
        core::SEMANTIC_ROLE_COMPONENT_FRAME_RAIL,
        core::SEMANTIC_ROLE_APERTURE_DOOR,
        core::SEMANTIC_ROLE_GEOLOGIC_BOULDER,
        core::SEMANTIC_ROLE_ORGANIC_TRUNK,
        core::SEMANTIC_ROLE_ASSEMBLY_PROP_TOOL
    };

    static const godot::Color kDefaults[8] = {
        godot::Color(0.82f, 0.78f, 0.72f, 1.0f),
        godot::Color(0.45f, 0.56f, 0.64f, 1.0f),
        godot::Color(0.70f, 0.42f, 0.34f, 1.0f),
        godot::Color(0.32f, 0.62f, 0.48f, 1.0f),
        godot::Color(0.62f, 0.54f, 0.68f, 1.0f),
        godot::Color(0.76f, 0.66f, 0.36f, 1.0f),
        godot::Color(0.38f, 0.40f, 0.44f, 1.0f),
        godot::Color(0.86f, 0.48f, 0.52f, 1.0f)
    };
    float roughs[8] = {0.55f, 0.45f, 0.65f, 0.50f, 0.60f, 0.40f, 0.75f, 0.35f};
    float metals[8] = {0.0f, 0.15f, 0.0f, 0.35f, 0.10f, 0.60f, 0.25f, 0.0f};

    for (int i = 0; i < 8; ++i) {
        godot::Ref<Style3DResource> style = p_theme->resolve_cascaded_style(static_cast<int>(kRoleProbes[i]));
        if (style.is_null()) {
            style = p_theme->resolve_cascaded_style(i);
        }
        godot::Color col = kDefaults[i];
        if (style.is_valid()) {
            godot::Ref<godot::BaseMaterial3D> bmat = style->get_material_override();
            if (bmat.is_valid()) {
                col       = bmat->get_albedo();
                roughs[i] = bmat->get_roughness();
                metals[i] = bmat->get_metallic();
            }
        }
        if (p_palette.is_valid()) {
            col = p_palette->clamp_color(col, p_focus_tier);
        }
        p_material->set_shader_parameter(godot::String("style_color_") + godot::String::num_int64(i), col);
    }

    p_material->set_shader_parameter("style_roughness",    godot::Vector4(roughs[0], roughs[1], roughs[2], roughs[3]));
    p_material->set_shader_parameter("style_roughness_hi", godot::Vector4(roughs[4], roughs[5], roughs[6], roughs[7]));
    p_material->set_shader_parameter("style_metallic",     godot::Vector4(metals[0], metals[1], metals[2], metals[3]));
    p_material->set_shader_parameter("style_metallic_hi",  godot::Vector4(metals[4], metals[5], metals[6], metals[7]));
    return true;
}

void SDFGpuBridge::release_gpu_resources() {
    godot::RenderingDevice *rd = get_active_rd();
    if (rd) {
        if (instruction_ssbo_rid_.is_valid()) rd->free_rid(instruction_ssbo_rid_);
        if (payload_ssbo_rid_.is_valid())     rd->free_rid(payload_ssbo_rid_);
        if (vector_ssbo_rid_.is_valid())      rd->free_rid(vector_ssbo_rid_);
        if (inst_tex_rid_.is_valid())         rd->free_rid(inst_tex_rid_);
        if (payload_tex_rid_.is_valid())      rd->free_rid(payload_tex_rid_);
        if (volume_tex_3d_rid_.is_valid())    rd->free_rid(volume_tex_3d_rid_);
        if (vector_tex_rid_.is_valid())       rd->free_rid(vector_tex_rid_);
    }
    instruction_ssbo_rid_ = godot::RID();
    payload_ssbo_rid_     = godot::RID();
    vector_ssbo_rid_      = godot::RID();
    inst_tex_rid_         = godot::RID();
    payload_tex_rid_      = godot::RID();
    volume_tex_3d_rid_    = godot::RID();
    vector_tex_rid_       = godot::RID();
    instruction_ssbo_bytes_ = 0u;
    payload_ssbo_bytes_     = 0u;
    vector_ssbo_bytes_      = 0u;

    if (inst_texture_rd_.is_valid())      inst_texture_rd_->set_texture_rd_rid(godot::RID());
    if (payload_texture_rd_.is_valid())   payload_texture_rd_->set_texture_rd_rid(godot::RID());
    if (volume_texture_3d_rd_.is_valid()) volume_texture_3d_rd_->set_texture_rd_rid(godot::RID());
    if (vector_texture_rd_.is_valid())    vector_texture_rd_->set_texture_rd_rid(godot::RID());
}

} // namespace ideam::godot_ext
