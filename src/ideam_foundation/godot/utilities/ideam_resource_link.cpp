#include "godot/utilities/ideam_resource_link.h"

#include "godot/utilities/ideam_resource_registry.h"

#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/resource_uid.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace ideam::godot_ext {

namespace {

String extract_friendly_name(const Ref<Resource> &p_res, const String &p_path) {
    if (p_res.is_null()) {
        return String();
    }
    const Variant official = p_res->get("official_name");
    if (official.get_type() == Variant::STRING) {
        const String official_str = official;
        if (!official_str.is_empty()) {
            return official_str;
        }
    }
    if (!p_res->get_name().is_empty()) {
        return p_res->get_name();
    }
    if (!p_path.is_empty() && !p_path.contains("::")) {
        return p_path.get_file().get_basename();
    }
    return p_res->get_class();
}

} // namespace

void IdeamResourceLink::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_resource_uid", "uid"), &IdeamResourceLink::set_resource_uid);
    ClassDB::bind_method(D_METHOD("get_resource_uid"), &IdeamResourceLink::get_resource_uid);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "resource_uid"), "set_resource_uid", "get_resource_uid");

    ClassDB::bind_method(D_METHOD("set_stable_id", "id"), &IdeamResourceLink::set_stable_id);
    ClassDB::bind_method(D_METHOD("get_stable_id"), &IdeamResourceLink::get_stable_id);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "stable_id", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_STORAGE), "set_stable_id", "get_stable_id");

    ClassDB::bind_method(D_METHOD("get_stable_id_hex"), &IdeamResourceLink::get_stable_id_hex);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "stable_id_hex", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_EDITOR | PROPERTY_USAGE_READ_ONLY), "", "get_stable_id_hex");

    ClassDB::bind_method(D_METHOD("set_fallback_path", "path"), &IdeamResourceLink::set_fallback_path);
    ClassDB::bind_method(D_METHOD("get_fallback_path"), &IdeamResourceLink::get_fallback_path);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "fallback_path"), "set_fallback_path", "get_fallback_path");

    ClassDB::bind_method(D_METHOD("set_expected_class", "expected_class"), &IdeamResourceLink::set_expected_class);
    ClassDB::bind_method(D_METHOD("get_expected_class"), &IdeamResourceLink::get_expected_class);
    ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "expected_class"), "set_expected_class", "get_expected_class");

    ClassDB::bind_method(D_METHOD("set_display_name", "name"), &IdeamResourceLink::set_display_name);
    ClassDB::bind_method(D_METHOD("get_display_name"), &IdeamResourceLink::get_display_name);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "display_name"), "set_display_name", "get_display_name");

    ClassDB::bind_method(
            D_METHOD("bind_resource", "resource", "expected_class"),
            &IdeamResourceLink::bind_resource,
            DEFVAL(StringName()));
    ClassDB::bind_method(D_METHOD("clear_link"), &IdeamResourceLink::clear_link);
    ClassDB::bind_method(D_METHOD("is_empty"), &IdeamResourceLink::is_empty);
    ClassDB::bind_method(D_METHOD("resolve"), &IdeamResourceLink::resolve);
    ClassDB::bind_method(D_METHOD("matches_resource", "resource"), &IdeamResourceLink::matches_resource);
    ClassDB::bind_method(D_METHOD("get_badge_text"), &IdeamResourceLink::get_badge_text);
    ClassDB::bind_method(D_METHOD("is_disk_backed"), &IdeamResourceLink::is_disk_backed);
    ClassDB::bind_method(D_METHOD("to_dictionary"), &IdeamResourceLink::to_dictionary);

    ClassDB::bind_static_method(
            "IdeamResourceLink",
            D_METHOD("from_dictionary", "dict"),
            &IdeamResourceLink::from_dictionary);
    ClassDB::bind_static_method(
            "IdeamResourceLink",
            D_METHOD("from_resource", "resource", "expected_class"),
            &IdeamResourceLink::from_resource,
            DEFVAL(StringName()));
    ClassDB::bind_static_method(
            "IdeamResourceLink",
            D_METHOD("register_runtime_resource", "resource", "preferred_id"),
            &IdeamResourceLink::register_runtime_resource,
            DEFVAL(int64_t(0)));
    ClassDB::bind_static_method(
            "IdeamResourceLink",
            D_METHOD("list_runtime_resources", "expected_class"),
            &IdeamResourceLink::list_runtime_resources,
            DEFVAL(StringName()));
}

void IdeamResourceLink::set_resource_uid(const String &p_uid) {
    if (resource_uid == p_uid) {
        return;
    }
    resource_uid = p_uid;
    cached_object_id_ = 0u;
    emit_changed();
}

void IdeamResourceLink::set_stable_id(int64_t p_id) {
    const uint64_t normalized = static_cast<uint64_t>(p_id) & 0x001FFFFFFFFFFFFFULL;
    if (stable_id == normalized) {
        return;
    }
    stable_id = normalized;
    cached_object_id_ = 0u;
    emit_changed();
}

String IdeamResourceLink::get_stable_id_hex() const {
    return IdeamResourceRegistry::format_stable_id_hex(stable_id);
}

void IdeamResourceLink::set_fallback_path(const String &p_path) {
    if (fallback_path == p_path) {
        return;
    }
    fallback_path = p_path;
    cached_object_id_ = 0u;
    emit_changed();
}

void IdeamResourceLink::set_expected_class(const StringName &p_class) {
    if (expected_class == p_class) {
        return;
    }
    expected_class = p_class;
    emit_changed();
}

void IdeamResourceLink::set_display_name(const String &p_name) {
    if (display_name == p_name) {
        return;
    }
    display_name = p_name;
    emit_changed();
}

void IdeamResourceLink::bind_resource(const Ref<Resource> &p_resource, const StringName &p_expected_class) {
    if (!String(p_expected_class).is_empty()) {
        expected_class = p_expected_class;
    }

    if (p_resource.is_null()) {
        clear_link();
        return;
    }

    const String expected_str(expected_class);
    if (!expected_str.is_empty() && !p_resource->is_class(expected_str)) {
        UtilityFunctions::push_warning(
                String("IdeamResourceLink: Resource of type '") + p_resource->get_class() +
                String("' does not match expected class '") + expected_str + String("'."));
        return;
    }

    stable_id = IdeamResourceRegistry::register_resource(p_resource);
    cached_object_id_ = static_cast<uint64_t>(p_resource->get_instance_id());

    const String path = p_resource->get_path();
    if (!path.is_empty() && !path.contains("::")) {
        fallback_path = path;
        ResourceLoader *loader = ResourceLoader::get_singleton();
        ResourceUID *uid_srv = ResourceUID::get_singleton();
        if (loader && uid_srv) {
            const int64_t uid_num = loader->get_resource_uid(path);
            resource_uid = (uid_num != ResourceUID::INVALID_ID) ? uid_srv->id_to_text(uid_num) : String();
        } else {
            resource_uid = String();
        }
    } else {
        fallback_path = String();
        resource_uid = String();
    }

    display_name = extract_friendly_name(p_resource, path);
    emit_changed();
}

void IdeamResourceLink::clear_link() {
    resource_uid = String();
    stable_id = 0u;
    fallback_path = String();
    display_name = String();
    cached_object_id_ = 0u;
    emit_changed();
}

bool IdeamResourceLink::is_empty() const {
    return resource_uid.is_empty() && stable_id == 0u && fallback_path.is_empty() && cached_object_id_ == 0u;
}

Ref<Resource> IdeamResourceLink::resolve() const {
    Ref<Resource> found;

    // 1. Weak ObjectDB cache (O(1) runtime/editor hit)
    if (cached_object_id_ != 0u) {
        if (Object *obj = ObjectDB::get_instance(ObjectID(cached_object_id_))) {
            found = Ref<Resource>(Object::cast_to<Resource>(obj));
        }
        if (found.is_null()) {
            cached_object_id_ = 0u;
        }
    }

    // 2. IdeamResourceRegistry lookup (runtime-spawned & JSON-loaded objects)
    if (found.is_null() && stable_id != 0u) {
        found = IdeamResourceRegistry::find_by_id(stable_id);
    }

    // 3. Godot UID lookup (rename-proof disk .tres/.res assets)
    if (found.is_null() && !resource_uid.is_empty()) {
        if (ResourceLoader *loader = ResourceLoader::get_singleton()) {
            if (loader->exists(resource_uid)) {
                found = loader->load(resource_uid);
            }
        }
    }

    // 4. Fallback path lookup (res:// or user://)
    if (found.is_null() && !fallback_path.is_empty()) {
        if (ResourceLoader *loader = ResourceLoader::get_singleton()) {
            if (loader->exists(fallback_path)) {
                found = loader->load(fallback_path);
            }
        }
    }

    if (found.is_null()) {
        return Ref<Resource>();
    }

    const String expected_str(expected_class);
    if (!expected_str.is_empty() && !found->is_class(expected_str)) {
        return Ref<Resource>();
    }

    cached_object_id_ = static_cast<uint64_t>(found->get_instance_id());
    if (stable_id != 0u) {
        IdeamResourceRegistry::ensure_stable_id(found.ptr(), stable_id);
    }
    return found;
}

bool IdeamResourceLink::matches_resource(const Ref<Resource> &p_resource) const {
    if (p_resource.is_null()) {
        return false;
    }

    if (cached_object_id_ != 0u && cached_object_id_ == static_cast<uint64_t>(p_resource->get_instance_id())) {
        return true;
    }

    if (stable_id != 0u) {
        const uint64_t res_id = IdeamResourceRegistry::read_stable_id_meta(p_resource.ptr());
        if (res_id != 0u && res_id == stable_id) {
            return true;
        }
    }

    const String res_path = p_resource->get_path();
    if (!res_path.is_empty() && !res_path.contains("::")) {
        if (!fallback_path.is_empty() && fallback_path == res_path) {
            return true;
        }
        if (!resource_uid.is_empty()) {
            ResourceLoader *loader = ResourceLoader::get_singleton();
            ResourceUID *uid_srv = ResourceUID::get_singleton();
            if (loader && uid_srv) {
                const int64_t uid_num = loader->get_resource_uid(res_path);
                if (uid_num != ResourceUID::INVALID_ID && uid_srv->id_to_text(uid_num) == resource_uid) {
                    return true;
                }
            }
        }
    }

    const Ref<Resource> resolved = resolve();
    return resolved.is_valid() && resolved.ptr() == p_resource.ptr();
}

String IdeamResourceLink::get_badge_text() const {
    if (!resource_uid.is_empty()) {
        return resource_uid;
    }
    if (stable_id != 0u) {
        return String("#0x") + String::num_int64(static_cast<int64_t>(stable_id), 16);
    }
    if (!fallback_path.is_empty()) {
        return fallback_path.get_file();
    }
    return String();
}

bool IdeamResourceLink::is_disk_backed() const {
    return !resource_uid.is_empty() || !fallback_path.is_empty();
}

Dictionary IdeamResourceLink::to_dictionary() const {
    Dictionary d;
    d["uid"]   = resource_uid;
    d["id"]    = static_cast<int64_t>(stable_id);
    d["path"]  = fallback_path;
    d["class"] = String(expected_class);
    d["name"]  = display_name;
    return d;
}

Ref<IdeamResourceLink> IdeamResourceLink::from_dictionary(const Dictionary &p_dict) {
    Ref<IdeamResourceLink> link;
    link.instantiate();
    if (p_dict.has("uid")) {
        link->set_resource_uid(String(p_dict["uid"]));
    }
    if (p_dict.has("id")) {
        link->set_stable_id(static_cast<int64_t>(p_dict["id"]));
    }
    if (p_dict.has("path")) {
        link->set_fallback_path(String(p_dict["path"]));
    }
    if (p_dict.has("class")) {
        link->set_expected_class(StringName(String(p_dict["class"])));
    }
    if (p_dict.has("name")) {
        link->set_display_name(String(p_dict["name"]));
    }
    return link;
}

Ref<IdeamResourceLink> IdeamResourceLink::from_resource(
        const Ref<Resource> &p_resource,
        const StringName &p_expected_class) {
    Ref<IdeamResourceLink> link;
    link.instantiate();
    link->bind_resource(p_resource, p_expected_class);
    return link;
}

int64_t IdeamResourceLink::register_runtime_resource(const Ref<Resource> &p_resource, int64_t p_preferred_id) {
    return static_cast<int64_t>(IdeamResourceRegistry::register_resource(
            p_resource,
            static_cast<uint64_t>(p_preferred_id)));
}

TypedArray<Resource> IdeamResourceLink::list_runtime_resources(const StringName &p_expected_class) {
    return IdeamResourceRegistry::list_live_resources(p_expected_class);
}

} // namespace ideam::godot_ext
