#include "godot/utilities/ideam_resource_registry.h"

#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/resource_uid.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/string.hpp>

#include <atomic>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

using namespace godot;

namespace ideam::godot_ext {

namespace {

struct RegistryState {
    std::mutex mutex;
    std::unordered_map<uint64_t, uint64_t> id_to_object_id;
    std::unordered_map<std::string, StringName> property_link_types;
    std::atomic<uint64_t> next_generated_id{0x10000001u};
};

RegistryState &registry_state() {
    static RegistryState state;
    return state;
}

uint64_t fnv1a_64(const std::string &p_bytes) noexcept {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : p_bytes) {
        hash ^= static_cast<uint64_t>(c);
        hash *= 1099511628211ULL;
    }
    // Reserve 0 as invalid and stay within IEEE-754 53-bit exact int range (2^53 - 1)
    // so Godot's Inspector, JSON, and GDScript float/double conversions never lose precision.
    hash &= 0x001FFFFFFFFFFFFFULL;
    return (hash == 0u) ? 1u : hash;
}

std::string make_property_key(const StringName &p_owner_class, const StringName &p_property_name) {
    const String s = String(p_owner_class) + String("::") + String(p_property_name);
    return std::string(s.utf8().get_data());
}

} // namespace

String IdeamResourceRegistry::format_stable_id_hex(uint64_t p_stable_id) {
    const uint64_t masked = p_stable_id & 0x001FFFFFFFFFFFFFULL;
    if (masked == 0u) {
        return String();
    }
    return String("0x") + String::num_uint64(masked, 16);
}

uint64_t IdeamResourceRegistry::parse_stable_id_variant(const Variant &p_value) {
    if (p_value.get_type() == Variant::INT) {
        return static_cast<uint64_t>(static_cast<int64_t>(p_value)) & 0x001FFFFFFFFFFFFFULL;
    }
    if (p_value.get_type() == Variant::STRING || p_value.get_type() == Variant::STRING_NAME) {
        const String s = String(p_value).strip_edges();
        if (s.begins_with("0x") || s.begins_with("0X")) {
            const String hex_part = s.substr(2);
            if (hex_part.is_valid_hex_number(false)) {
                return static_cast<uint64_t>(hex_part.hex_to_int()) & 0x001FFFFFFFFFFFFFULL;
            }
        } else if (s.is_valid_int()) {
            return static_cast<uint64_t>(s.to_int()) & 0x001FFFFFFFFFFFFFULL;
        }
    }
    return 0u;
}

uint64_t IdeamResourceRegistry::read_stable_id_meta(const Resource *p_resource) {
    if (!p_resource) {
        return 0u;
    }
    if (p_resource->has_meta(STABLE_ID_META_KEY)) {
        const uint64_t parsed = parse_stable_id_variant(p_resource->get_meta(STABLE_ID_META_KEY));
        if (parsed != 0u) {
            return parsed;
        }
    }
    if (p_resource->has_meta(LEGACY_STABLE_ID_META_KEY)) {
        return parse_stable_id_variant(p_resource->get_meta(LEGACY_STABLE_ID_META_KEY));
    }
    return 0u;
}

uint64_t IdeamResourceRegistry::ensure_stable_id(Resource *p_resource, uint64_t p_preferred_id) {
    if (!p_resource) {
        return 0u;
    }

    auto &state = registry_state();
    uint64_t stable_id = p_preferred_id & 0x001FFFFFFFFFFFFFULL;

    if (stable_id == 0u) {
        stable_id = read_stable_id_meta(p_resource);
    }

    if (stable_id == 0u) {
        const String path = p_resource->get_path();
        if (!path.is_empty() && !path.contains("::")) {
            ResourceLoader *loader = ResourceLoader::get_singleton();
            ResourceUID *uid_srv = ResourceUID::get_singleton();
            if (loader && uid_srv) {
                const int64_t uid_num = loader->get_resource_uid(path);
                if (uid_num != ResourceUID::INVALID_ID) {
                    const String uid_text = uid_srv->id_to_text(uid_num);
                    stable_id = fnv1a_64(std::string(uid_text.utf8().get_data()));
                }
            }
            if (stable_id == 0u) {
                stable_id = fnv1a_64(std::string(path.utf8().get_data()));
            }
        }
    }

    if (stable_id == 0u) {
        stable_id = state.next_generated_id.fetch_add(1u, std::memory_order_relaxed) & 0x001FFFFFFFFFFFFFULL;
        if (stable_id == 0u) {
            stable_id = 1u;
        }
    }

    const String hex_str = format_stable_id_hex(stable_id);
    if (!p_resource->has_meta(STABLE_ID_META_KEY)
            || p_resource->get_meta(STABLE_ID_META_KEY) != Variant(hex_str)) {
        p_resource->set_meta(STABLE_ID_META_KEY, hex_str);
    }
    if (p_resource->has_meta(LEGACY_STABLE_ID_META_KEY)) {
        p_resource->remove_meta(LEGACY_STABLE_ID_META_KEY);
    }

    {
        std::lock_guard<std::mutex> lock(state.mutex);
        state.id_to_object_id[stable_id] = static_cast<uint64_t>(p_resource->get_instance_id());
    }
    return stable_id;
}

uint64_t IdeamResourceRegistry::register_resource(const Ref<Resource> &p_resource, uint64_t p_preferred_id) {
    return ensure_stable_id(p_resource.ptr(), p_preferred_id);
}

void IdeamResourceRegistry::unregister_id(uint64_t p_stable_id) {
    if (p_stable_id == 0u) {
        return;
    }
    auto &state = registry_state();
    std::lock_guard<std::mutex> lock(state.mutex);
    state.id_to_object_id.erase(p_stable_id);
}

Ref<Resource> IdeamResourceRegistry::find_by_id(uint64_t p_stable_id) {
    if (p_stable_id == 0u) {
        return Ref<Resource>();
    }

    auto &state = registry_state();
    uint64_t raw_obj_id = 0u;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        auto it = state.id_to_object_id.find(p_stable_id);
        if (it == state.id_to_object_id.end()) {
            return Ref<Resource>();
        }
        raw_obj_id = it->second;
    }

    if (Object *obj = ObjectDB::get_instance(ObjectID(raw_obj_id))) {
        if (Resource *res = Object::cast_to<Resource>(obj)) {
            return Ref<Resource>(res);
        }
    }

    std::lock_guard<std::mutex> lock(state.mutex);
    auto it = state.id_to_object_id.find(p_stable_id);
    if (it != state.id_to_object_id.end() && it->second == raw_obj_id) {
        state.id_to_object_id.erase(it);
    }
    return Ref<Resource>();
}

TypedArray<Resource> IdeamResourceRegistry::list_live_resources(const StringName &p_expected_class) {
    auto &state = registry_state();
    std::vector<std::pair<uint64_t, uint64_t>> snapshot;
    {
        std::lock_guard<std::mutex> lock(state.mutex);
        snapshot.reserve(state.id_to_object_id.size());
        for (const auto &kv : state.id_to_object_id) {
            snapshot.push_back(kv);
        }
    }

    TypedArray<Resource> out;
    std::vector<uint64_t> stale_ids;
    const String expected_str(p_expected_class);

    for (const auto &[stable_id, raw_obj_id] : snapshot) {
        Object *obj = ObjectDB::get_instance(ObjectID(raw_obj_id));
        Resource *res = obj ? Object::cast_to<Resource>(obj) : nullptr;
        if (!res) {
            stale_ids.push_back(stable_id);
            continue;
        }
        if (expected_str.is_empty() || res->is_class(expected_str)) {
            out.append(Ref<Resource>(res));
        }
    }

    if (!stale_ids.empty()) {
        std::lock_guard<std::mutex> lock(state.mutex);
        for (uint64_t dead_id : stale_ids) {
            state.id_to_object_id.erase(dead_id);
        }
    }
    return out;
}

void IdeamResourceRegistry::register_property_link_type(
        const StringName &p_owner_class,
        const StringName &p_property_name,
        const StringName &p_expected_class) {
    if (String(p_owner_class).is_empty() || String(p_property_name).is_empty()) {
        return;
    }
    auto &state = registry_state();
    std::lock_guard<std::mutex> lock(state.mutex);
    state.property_link_types[make_property_key(p_owner_class, p_property_name)] = p_expected_class;
}

StringName IdeamResourceRegistry::get_property_link_type(
        const StringName &p_owner_class,
        const StringName &p_property_name) {
    if (String(p_owner_class).is_empty() || String(p_property_name).is_empty()) {
        return StringName();
    }

    auto &state = registry_state();
    std::lock_guard<std::mutex> lock(state.mutex);

    StringName cursor = p_owner_class;
    while (!String(cursor).is_empty()) {
        const std::string key = make_property_key(cursor, p_property_name);
        if (auto it = state.property_link_types.find(key); it != state.property_link_types.end()) {
            return it->second;
        }
        if (!ClassDB::class_exists(cursor)) {
            break;
        }
        cursor = ClassDB::get_parent_class(cursor);
    }
    return StringName();
}

void IdeamResourceRegistry::clear() {
    auto &state = registry_state();
    std::lock_guard<std::mutex> lock(state.mutex);
    state.id_to_object_id.clear();
    state.property_link_types.clear();
}

} // namespace ideam::godot_ext
