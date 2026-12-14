#include "godot/materials/data_oriented_materials.h"

#include <godot_cpp/core/object.hpp>

#include <algorithm>

namespace ideam::godot_ext {

void DataOrientedMaterials::_bind_methods() {
    using namespace godot;

    ClassDB::bind_method(D_METHOD("set_auto_process", "enabled"), &DataOrientedMaterials::set_auto_process);
    ClassDB::bind_method(D_METHOD("get_auto_process"), &DataOrientedMaterials::get_auto_process);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_process"), "set_auto_process", "get_auto_process");

    ClassDB::bind_method(D_METHOD("register_material_fx", "fx"), &DataOrientedMaterials::register_material_fx);
    ClassDB::bind_method(D_METHOD("unregister_material_fx", "fx"), &DataOrientedMaterials::unregister_material_fx);
    ClassDB::bind_method(D_METHOD("get_registered_fx_count"), &DataOrientedMaterials::get_registered_fx_count);
    ClassDB::bind_method(D_METHOD("step_batch", "delta"), &DataOrientedMaterials::step_batch);
    ClassDB::bind_method(
        D_METHOD("record_materializer_stats", "materialized_count", "packed_orm_count"),
        &DataOrientedMaterials::record_materializer_stats
    );
    ClassDB::bind_method(D_METHOD("get_telemetry"), &DataOrientedMaterials::get_telemetry);

    ADD_SIGNAL(MethodInfo("batch_stepped", PropertyInfo(Variant::INT, "total_dirty_writes")));
}

void DataOrientedMaterials::_ready() {
    if (is_ready_) {
        return;
    }
    is_ready_ = true;
    set_process(auto_process_);
}

void DataOrientedMaterials::_process(double p_delta) {
    if (!auto_process_) {
        return;
    }
    step_batch(static_cast<float>(p_delta));
}

void DataOrientedMaterials::_prune_stale_ids() {
    registered_fx_ids_.erase(
        std::remove_if(
            registered_fx_ids_.begin(),
            registered_fx_ids_.end(),
            [](const godot::ObjectID &p_id) {
                return godot::Object::cast_to<MaterialFX>(godot::ObjectDB::get_instance(p_id)) == nullptr;
            }
        ),
        registered_fx_ids_.end()
    );
}

void DataOrientedMaterials::set_auto_process(bool p_enabled) {
    auto_process_ = p_enabled;
    if (is_ready_) {
        set_process(auto_process_);
    }
}

bool DataOrientedMaterials::register_material_fx(MaterialFX *p_fx) {
    if (!p_fx) {
        return false;
    }
    const godot::ObjectID oid(p_fx->get_instance_id());
    if (std::find(registered_fx_ids_.begin(), registered_fx_ids_.end(), oid) != registered_fx_ids_.end()) {
        return true;
    }
    p_fx->set_auto_process(false);
    registered_fx_ids_.push_back(oid);
    return true;
}

void DataOrientedMaterials::unregister_material_fx(MaterialFX *p_fx) {
    if (!p_fx) {
        return;
    }
    const godot::ObjectID oid(p_fx->get_instance_id());
    registered_fx_ids_.erase(
        std::remove(registered_fx_ids_.begin(), registered_fx_ids_.end(), oid),
        registered_fx_ids_.end()
    );
}

int32_t DataOrientedMaterials::get_registered_fx_count() {
    _prune_stale_ids();
    return static_cast<int32_t>(registered_fx_ids_.size());
}

int32_t DataOrientedMaterials::step_batch(float p_delta) {
    _prune_stale_ids();
    coordinator_dod_.step_tracks(p_delta);

    int32_t total_writes = 0;
    for (const godot::ObjectID &oid : registered_fx_ids_) {
        if (auto *fx = godot::Object::cast_to<MaterialFX>(godot::ObjectDB::get_instance(oid))) {
            total_writes += fx->step_effects(p_delta);
        }
    }
    if (total_writes > 0) {
        coordinator_dod_.record_rid_syncs(static_cast<uint32_t>(total_writes));
        emit_signal("batch_stepped", total_writes);
    }
    return total_writes;
}

void DataOrientedMaterials::record_materializer_stats(int32_t p_materialized_count, int32_t p_packed_orm_count) {
    coordinator_dod_.record_materialized_batch(
        static_cast<uint32_t>(std::max<int32_t>(0, p_materialized_count)),
        static_cast<uint32_t>(std::max<int32_t>(0, p_packed_orm_count))
    );
}

godot::Dictionary DataOrientedMaterials::get_telemetry() {
    _prune_stale_ids();
    const core::MaterialBatchTelemetryPOD &t = coordinator_dod_.get_telemetry();
    godot::Dictionary d;
    d["registered_fx_count"]      = static_cast<int64_t>(registered_fx_ids_.size());
    d["frame_counter"]            = static_cast<int64_t>(t.frame_counter);
    d["rid_sync_count"]           = static_cast<int64_t>(t.rid_sync_count);
    d["materialized_asset_count"] = static_cast<int64_t>(t.materialized_asset_count);
    d["packed_orm_count"]         = static_cast<int64_t>(t.packed_orm_count);
    return d;
}

} // namespace ideam::godot_ext
