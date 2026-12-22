#include "godot/design/staged_cluster_node_3d.h"

#include "godot/utilities/ideam_resource_link.h"

#include <godot_cpp/variant/dictionary.hpp>

#include <algorithm>
#include <vector>

namespace ideam::godot_ext {

void StagedClusterNode3D::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;

    ClassDB::bind_method(D_METHOD("set_cluster_resource", "resource"), &StagedClusterNode3D::set_cluster_resource);
    ClassDB::bind_method(D_METHOD("get_cluster_resource"), &StagedClusterNode3D::get_cluster_resource);
    ADD_PROPERTY(
            PropertyInfo(Variant::OBJECT, "cluster_resource", godot::PROPERTY_HINT_RESOURCE_TYPE, "StagedClusterResource"),
            "set_cluster_resource",
            "get_cluster_resource");

    ClassDB::bind_method(D_METHOD("set_active_phase_index", "index"), &StagedClusterNode3D::set_active_phase_index);
    ClassDB::bind_method(D_METHOD("get_active_phase_index"), &StagedClusterNode3D::get_active_phase_index);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "active_phase_index"), "set_active_phase_index", "get_active_phase_index");

    ClassDB::bind_method(D_METHOD("set_auto_sync_sockets", "sync"), &StagedClusterNode3D::set_auto_sync_sockets);
    ClassDB::bind_method(D_METHOD("is_auto_sync_sockets"), &StagedClusterNode3D::is_auto_sync_sockets);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_sync_sockets"), "set_auto_sync_sockets", "is_auto_sync_sockets");

    ClassDB::bind_method(D_METHOD("get_phase_count"), &StagedClusterNode3D::get_phase_count);
    ClassDB::bind_method(D_METHOD("get_active_phase_name"), &StagedClusterNode3D::get_active_phase_name);
    ClassDB::bind_method(D_METHOD("set_active_phase_by_name", "phase_name"), &StagedClusterNode3D::set_active_phase_by_name);
    ClassDB::bind_method(D_METHOD("advance_phase", "wrap"), &StagedClusterNode3D::advance_phase, DEFVAL(false));
    ClassDB::bind_method(D_METHOD("reset_cluster"), &StagedClusterNode3D::reset_cluster);

    ClassDB::bind_method(D_METHOD("find_phase_socket", "phase_index"), &StagedClusterNode3D::find_phase_socket);
    ClassDB::bind_method(D_METHOD("get_phase_payload", "phase_index"), &StagedClusterNode3D::get_phase_payload);
    ClassDB::bind_method(D_METHOD("get_world_spatial_zone"), &StagedClusterNode3D::get_world_spatial_zone);
    ClassDB::bind_method(D_METHOD("apply_phase_visibility"), &StagedClusterNode3D::apply_phase_visibility);

    ADD_SIGNAL(godot::MethodInfo(
            "phase_changed",
            PropertyInfo(Variant::INT, "from_index"),
            PropertyInfo(Variant::INT, "to_index"),
            PropertyInfo(Variant::STRING_NAME, "phase_name")));
    ADD_SIGNAL(godot::MethodInfo("cluster_completed"));
}

void StagedClusterNode3D::set_cluster_resource(const godot::Ref<StagedClusterResource> &p_resource) {
    cluster_resource_ = p_resource;
    const int count = get_phase_count();
    active_phase_index_ = (count > 0) ? std::clamp(active_phase_index_, 0, count - 1) : 0;
    if (auto_sync_sockets_) {
        apply_phase_visibility();
    }
}

void StagedClusterNode3D::set_active_phase_index(int p_index) {
    const int count = get_phase_count();
    if (count <= 0) {
        active_phase_index_ = 0;
        return;
    }
    const int next = std::clamp(p_index, 0, count - 1);
    const int prev = active_phase_index_;
    active_phase_index_ = next;
    if (auto_sync_sockets_) {
        apply_phase_visibility();
    }
    if (next != prev) {
        emit_signal("phase_changed", prev, next, get_active_phase_name());
    }
}

int StagedClusterNode3D::get_phase_count() const {
    return cluster_resource_.is_valid() ? cluster_resource_->get_phase_count() : 0;
}

godot::StringName StagedClusterNode3D::get_active_phase_name() const {
    if (cluster_resource_.is_null()) {
        return godot::StringName();
    }
    const godot::Dictionary data = cluster_resource_->get_phase_data(active_phase_index_);
    return godot::StringName(data.get("name", godot::StringName()));
}

bool StagedClusterNode3D::set_active_phase_by_name(const godot::StringName &p_phase_name) {
    if (cluster_resource_.is_null()) {
        return false;
    }
    const int idx = cluster_resource_->get_phase_index(p_phase_name);
    if (idx < 0) {
        return false;
    }
    set_active_phase_index(idx);
    return true;
}

bool StagedClusterNode3D::advance_phase(bool p_wrap) {
    const int count = get_phase_count();
    if (count <= 0) {
        return false;
    }
    if (active_phase_index_ + 1 < count) {
        set_active_phase_index(active_phase_index_ + 1);
        return true;
    }
    if (p_wrap) {
        set_active_phase_index(0);
        return true;
    }
    emit_signal("cluster_completed");
    return false;
}

void StagedClusterNode3D::reset_cluster() {
    set_active_phase_index(0);
}

Socket3D *StagedClusterNode3D::find_phase_socket(int p_phase_index) const {
    if (cluster_resource_.is_null() || p_phase_index < 0 || p_phase_index >= cluster_resource_->get_phase_count()) {
        return nullptr;
    }
    const godot::Dictionary data = cluster_resource_->get_phase_data(p_phase_index);
    const godot::StringName target_name = data.get("socket_name", godot::StringName());

    if (!target_name.is_empty()) {
        if (godot::Node *found = get_node_or_null(godot::NodePath(target_name))) {
            if (Socket3D *sock = godot::Object::cast_to<Socket3D>(found)) {
                return sock;
            }
        }
    }

    int sock_idx = 0;
    const int32_t child_count = get_child_count();
    for (int32_t i = 0; i < child_count; ++i) {
        if (Socket3D *sock = godot::Object::cast_to<Socket3D>(get_child(i))) {
            if (!target_name.is_empty() && sock->get_name() == target_name) {
                return sock;
            }
            if (sock_idx == p_phase_index) {
                return sock;
            }
            ++sock_idx;
        }
    }
    return nullptr;
}

godot::Ref<godot::Resource> StagedClusterNode3D::get_phase_payload(int p_phase_index) const {
    if (cluster_resource_.is_null()) {
        return godot::Ref<godot::Resource>();
    }
    const godot::Dictionary data = cluster_resource_->get_phase_data(p_phase_index);
    const godot::Ref<IdeamResourceLink> link = data.get("payload_link", godot::Ref<IdeamResourceLink>());
    if (link.is_null() || link->is_empty()) {
        return godot::Ref<godot::Resource>();
    }
    return link->resolve();
}

godot::Ref<SpatialZone> StagedClusterNode3D::get_world_spatial_zone() const {
    if (cluster_resource_.is_null()) {
        return godot::Ref<SpatialZone>();
    }
    const godot::Ref<SpatialZone> src = cluster_resource_->get_spatial_zone();
    if (src.is_null()) {
        return godot::Ref<SpatialZone>();
    }
    godot::Ref<SpatialZone> world_zone = src->duplicate();
    const godot::Vector3 world_offset = is_inside_tree() ? get_global_position() : get_position();
    world_zone->set_center(src->get_center() + world_offset);
    return world_zone;
}

void StagedClusterNode3D::apply_phase_visibility() {
    const int count = get_phase_count();
    if (count <= 0) {
        return;
    }

    const godot::Dictionary active_data = cluster_resource_->get_phase_data(active_phase_index_);
    const bool hide_prev = static_cast<bool>(active_data.get("hide_previous", true));

    for (int i = 0; i < count; ++i) {
        Socket3D *sock = find_phase_socket(i);
        if (!sock) {
            continue;
        }
        const bool should_show = (i == active_phase_index_) || (!hide_prev && i < active_phase_index_);
        sock->set_visible(should_show);
    }
}

} // namespace ideam::godot_ext
