#include "core/design/metamorphic_core.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <mutex>
#include <unordered_map>

namespace ideam::core {

namespace {

std::mutex &preset_registry_mutex() {
    static std::mutex m;
    return m;
}

std::unordered_map<std::string, MetamorphicCore::PresetFactoryFn> &preset_registry_map() {
    static std::unordered_map<std::string, MetamorphicCore::PresetFactoryFn> reg;
    return reg;
}

inline uint32_t splitmix32(uint32_t p_x) noexcept {
    uint32_t z = p_x + 0x9E3779B9u;
    z = (z ^ (z >> 16u)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13u)) * 0xC2B2AE35u;
    return z ^ (z >> 16u);
}

inline float hash_signed_unit(uint32_t p_seed, uint32_t p_idx) noexcept {
    const uint32_t h = splitmix32(p_seed ^ (p_idx * 0x27D4EB2Du));
    return (static_cast<float>(h & 0x00FFFFFFu) / static_cast<float>(0x00FFFFFFu)) * 2.0f - 1.0f;
}

inline glm::vec3 hash_vec3(uint32_t p_seed, uint32_t p_idx) noexcept {
    return glm::vec3(
        hash_signed_unit(p_seed, p_idx * 3u + 0u),
        hash_signed_unit(p_seed, p_idx * 3u + 1u),
        hash_signed_unit(p_seed, p_idx * 3u + 2u)
    );
}

} // namespace

void MetamorphicCore::register_preset_factory(std::string_view p_preset_id, PresetFactoryFn p_fn) {
    if (p_preset_id.empty() || !p_fn) {
        return;
    }
    std::lock_guard<std::mutex> lock(preset_registry_mutex());
    preset_registry_map()[std::string(p_preset_id)] = p_fn;
}

void MetamorphicCore::unregister_preset_factory(std::string_view p_preset_id) {
    if (p_preset_id.empty()) {
        return;
    }
    std::lock_guard<std::mutex> lock(preset_registry_mutex());
    preset_registry_map().erase(std::string(p_preset_id));
}

bool MetamorphicCore::has_preset_factory(std::string_view p_preset_id) {
    if (p_preset_id.empty()) {
        return false;
    }
    std::lock_guard<std::mutex> lock(preset_registry_mutex());
    return preset_registry_map().contains(std::string(p_preset_id));
}

bool MetamorphicCore::try_create_preset(std::string_view p_preset_id, MetamorphicCore &r_out) {
    PresetFactoryFn fn = nullptr;
    {
        std::lock_guard<std::mutex> lock(preset_registry_mutex());
        auto &reg = preset_registry_map();
        if (auto it = reg.find(std::string(p_preset_id)); it != reg.end()) {
            fn = it->second;
        }
    }
    if (!fn) {
        return false;
    }
    r_out = fn();
    return true;
}

std::vector<std::string> MetamorphicCore::list_registered_presets() {
    std::lock_guard<std::mutex> lock(preset_registry_mutex());
    const auto &reg = preset_registry_map();
    std::vector<std::string> out;
    out.reserve(reg.size());
    for (const auto &kv : reg) {
        out.push_back(kv.first);
    }
    std::sort(out.begin(), out.end());
    return out;
}

bool MetamorphicCore::remove_rule(size_t p_index) {
    if (p_index >= rules_.size()) return false;
    rules_.erase(rules_.begin() + static_cast<ptrdiff_t>(p_index));
    return true;
}

bool MetamorphicCore::breaks_bilateral_symmetry() const noexcept {
    if (mutation_phase_ <= 1e-5f) return false;
    for (const auto &r : rules_) {
        if (r.evaluate_weight(mutation_phase_) > 1e-4f &&
            (r.force_break_symmetry || r.op == MetamorphicOp::META_OP_BREAK_SYMMETRY)) {
            return true;
        }
    }
    return false;
}

std::vector<EvaluatedMetamorphicNodeDelta> MetamorphicCore::evaluate_deltas() const {
    std::vector<EvaluatedMetamorphicNodeDelta> out;
    if (mutation_phase_ <= 1e-5f || rules_.empty()) {
        return out;
    }

    std::unordered_map<std::string, size_t> index_by_target;
    for (const auto &r : rules_) {
        const float w = r.evaluate_weight(mutation_phase_);
        if (w <= 1e-5f) continue;

        const std::string key = r.target_name.empty() ? std::string("*") : r.target_name;
        size_t idx = 0u;
        if (auto it = index_by_target.find(key); it != index_by_target.end()) {
            idx = it->second;
        } else {
            idx = out.size();
            index_by_target[key] = idx;
            EvaluatedMetamorphicNodeDelta d{};
            d.target_name = key;
            d.seed        = r.seed ^ global_seed_;
            out.push_back(std::move(d));
        }

        EvaluatedMetamorphicNodeDelta &d = out[idx];
        d.offset_delta       += r.offset_delta * w;
        d.rotation_delta_deg += r.rotation_delta_deg * w;

        const glm::vec3 s_lerp = glm::mix(glm::vec3(1.0f), r.scale_multiplier, std::clamp(w, 0.0f, 2.0f));
        d.scale_factor *= glm::max(s_lerp, glm::vec3(0.05f));

        if (r.force_break_symmetry || r.op == MetamorphicOp::META_OP_BREAK_SYMMETRY) {
            d.break_symmetry = true;
        }
        if (r.op == MetamorphicOp::META_OP_RADIAL_PROLIFERATION) {
            d.promote_radial       = true;
            d.radial_arc_delta_deg += r.radial_arc_delta_deg * w;
            d.radial_radius_delta  += r.radial_radius_delta * w;
        } else if (r.op == MetamorphicOp::META_OP_CHAIN_EXTRUSION) {
            d.promote_chain = true;
        } else if (r.op == MetamorphicOp::META_OP_BRANCH_ERUPTION) {
            d.promote_branching  = true;
            d.branch_generations = std::max(d.branch_generations, r.branch_generations);
        } else if (r.op == MetamorphicOp::META_OP_SPLINE_CAGE_DISTORTION) {
            d.cage_noise_amp += 0.06f * w;
        } else if (r.op == MetamorphicOp::META_OP_CSG_BIOMASS_GRAFT) {
            d.csg_graft_weight += w;
            d.csg_smooth_k      = std::max(d.csg_smooth_k, r.csg_smooth_k);
        }
    }
    return out;
}

void MetamorphicCore::apply_to_scaffold(
    FormScaffoldCore &r_target_scaffold,
    const FormScaffoldCore &p_baseline_scaffold
) const {
    r_target_scaffold = p_baseline_scaffold;
    if (mutation_phase_ <= 1e-5f || rules_.empty()) {
        r_target_scaffold.evaluate();
        return;
    }

    const auto deltas = evaluate_deltas();
    if (deltas.empty()) {
        r_target_scaffold.evaluate();
        return;
    }

    bool any_symmetry_broken = false;
    for (const auto &d : deltas) {
        if (d.break_symmetry) any_symmetry_broken = true;
    }
    if (any_symmetry_broken) {
        r_target_scaffold.set_bilateral_symmetry_enabled(false);
    }

    const size_t n_count = r_target_scaffold.nodes().size();
    for (size_t ni = 0u; ni < n_count; ++ni) {
        ScaffoldNodeEntry *node = r_target_scaffold.get_node_mut(static_cast<uint32_t>(ni));
        if (!node) continue;

        for (const auto &d : deltas) {
            const bool matches = (d.target_name == "*") || (d.target_name == node->name);
            if (!matches) continue;

            node->local_offset       += d.offset_delta;
            node->local_rotation_deg += d.rotation_delta_deg;
            node->half_extents       = glm::max(node->half_extents * d.scale_factor, glm::vec3(0.01f));
            node->ruler_mult_x       = std::max(0.02f, node->ruler_mult_x * d.scale_factor.x);
            node->ruler_mult_y       = std::max(0.02f, node->ruler_mult_y * d.scale_factor.y);
            node->ruler_mult_z       = std::max(0.02f, node->ruler_mult_z * d.scale_factor.z);

            if (d.promote_radial) {
                node->container_role = ScaffoldContainerRole::CONTAINER_ROLE_RADIAL;
                node->radial_arc_deg = std::clamp(node->radial_arc_deg + d.radial_arc_delta_deg, 15.0f, 360.0f);
                node->radial_radius  = std::max(0.02f, node->radial_radius + d.radial_radius_delta);
            } else if (d.promote_chain) {
                node->container_role = ScaffoldContainerRole::CONTAINER_ROLE_CHAIN;
            } else if (d.promote_branching) {
                node->container_role = ScaffoldContainerRole::CONTAINER_ROLE_BRANCHING;
            }

            if (d.cage_noise_amp > 1e-5f &&
                node->type == ScaffoldPrimitiveType::PRIMITIVE_SPLINE_CAGE &&
                node->spline_cage.is_valid()) {
                uint32_t pt_counter = static_cast<uint32_t>(ni * 97u + 1u);
                auto perturb_spline = [&](Spline3D<float> &sp) {
                    const auto pts = sp.get_points();
                    for (size_t pi = 0u; pi < pts.size(); ++pi) {
                        SplinePoint<3, float> pt = pts[pi];
                        const glm::vec3 jitter = hash_vec3(d.seed, pt_counter++) * d.cage_noise_amp;
                        pt.point += jitter;
                        sp.set_point(pi, pt);
                    }
                };
                for (auto &m : node->spline_cage.meridians_mut()) perturb_spline(m);
                for (auto &l : node->spline_cage.latitudes_mut()) perturb_spline(l);
                node->spline_cage.rebuild_junction_pins();
            }
        }
    }

    r_target_scaffold.evaluate();
}

MetamorphicCore MetamorphicCore::create_asymmetric_hypertrophy_preset() {
    MetamorphicCore mc;
    mc.set_profile_name("Asymmetric Hypertrophy (Stage 1-3)");
    mc.set_global_seed(1998u);

    MetamorphicRule r1{};
    r1.rule_name            = "Thorax_Asymmetric_Hunch";
    r1.target_name          = "Thorax";
    r1.op                   = MetamorphicOp::META_OP_BREAK_SYMMETRY;
    r1.phase_start          = 0.0f;
    r1.phase_end            = 0.55f;
    r1.offset_delta         = glm::vec3(0.03f, -0.02f, 0.04f);
    r1.rotation_delta_deg   = glm::vec3(12.0f, -8.0f, -10.0f);
    r1.scale_multiplier     = glm::vec3(1.18f, 1.08f, 1.22f);
    r1.force_break_symmetry = true;
    mc.add_rule(r1);

    MetamorphicRule r2{};
    r2.rule_name            = "Right_UpperArm_Hypertrophy";
    r2.target_name          = "UpperArm_R";
    r2.op                   = MetamorphicOp::META_OP_HYPERTROPHY;
    r2.phase_start          = 0.15f;
    r2.phase_end            = 0.85f;
    r2.offset_delta         = glm::vec3(-0.07f, 0.04f, 0.03f);
    r2.rotation_delta_deg   = glm::vec3(0.0f, 0.0f, -14.0f);
    r2.scale_multiplier     = glm::vec3(1.95f, 1.32f, 1.95f);
    r2.csg_smooth_k         = 0.18f;
    r2.force_break_symmetry = true;
    mc.add_rule(r2);

    MetamorphicRule r3{};
    r3.rule_name            = "Right_Forearm_Claw_Growth";
    r3.target_name          = "Forearm_R";
    r3.op                   = MetamorphicOp::META_OP_HYPERTROPHY;
    r3.phase_start          = 0.25f;
    r3.phase_end            = 0.95f;
    r3.offset_delta         = glm::vec3(-0.04f, -0.06f, 0.05f);
    r3.scale_multiplier     = glm::vec3(1.75f, 1.40f, 1.75f);
    r3.force_break_symmetry = true;
    mc.add_rule(r3);

    MetamorphicRule r4{};
    r4.rule_name            = "Right_Hand_Radial_Claw";
    r4.target_name          = "Hand_R";
    r4.op                   = MetamorphicOp::META_OP_RADIAL_PROLIFERATION;
    r4.phase_start          = 0.45f;
    r4.phase_end            = 1.0f;
    r4.scale_multiplier     = glm::vec3(1.85f, 1.65f, 1.85f);
    r4.radial_arc_delta_deg = 140.0f;
    r4.radial_radius_delta  = 0.08f;
    r4.force_break_symmetry = true;
    mc.add_rule(r4);

    MetamorphicRule r5{};
    r5.rule_name            = "Global_Cage_Organic_Distortion";
    r5.target_name          = "*";
    r5.op                   = MetamorphicOp::META_OP_SPLINE_CAGE_DISTORTION;
    r5.phase_start          = 0.35f;
    r5.phase_end            = 1.0f;
    r5.intensity            = 0.65f;
    r5.seed                 = 4041u;
    mc.add_rule(r5);

    return mc;
}

MetamorphicCore MetamorphicCore::create_radial_bloom_preset() {
    MetamorphicCore mc;
    mc.set_profile_name("Radial Bloom & Tendril Eruption");
    mc.set_global_seed(2026u);

    MetamorphicRule head_bloom{};
    head_bloom.rule_name            = "Cranium_Radial_Split";
    head_bloom.target_name          = "Head";
    head_bloom.op                   = MetamorphicOp::META_OP_RADIAL_PROLIFERATION;
    head_bloom.phase_start          = 0.10f;
    head_bloom.phase_end            = 0.85f;
    head_bloom.scale_multiplier     = glm::vec3(1.35f, 1.20f, 1.35f);
    head_bloom.radial_arc_delta_deg = 250.0f;
    head_bloom.radial_radius_delta  = 0.14f;
    head_bloom.force_break_symmetry = false;
    mc.add_rule(head_bloom);

    MetamorphicRule spine_ext{};
    spine_ext.rule_name            = "Neck_Chain_Extrusion";
    spine_ext.target_name          = "Neck";
    spine_ext.op                   = MetamorphicOp::META_OP_CHAIN_EXTRUSION;
    spine_ext.phase_start          = 0.05f;
    spine_ext.phase_end            = 0.75f;
    spine_ext.offset_delta         = glm::vec3(0.0f, 0.08f, 0.05f);
    spine_ext.scale_multiplier     = glm::vec3(0.85f, 1.65f, 0.85f);
    spine_ext.force_break_symmetry = false;
    mc.add_rule(spine_ext);

    MetamorphicRule thorax_branch{};
    thorax_branch.rule_name            = "Thorax_Tendril_Eruption";
    thorax_branch.target_name          = "Thorax";
    thorax_branch.op                   = MetamorphicOp::META_OP_BRANCH_ERUPTION;
    thorax_branch.phase_start          = 0.35f;
    thorax_branch.phase_end            = 1.0f;
    thorax_branch.scale_multiplier     = glm::vec3(1.25f, 1.12f, 1.30f);
    thorax_branch.branch_generations   = 3u;
    thorax_branch.force_break_symmetry = true;
    mc.add_rule(thorax_branch);

    return mc;
}

MetamorphicCore MetamorphicCore::create_sporadic_mutation_preset(uint32_t p_seed) {
    MetamorphicCore mc;
    mc.set_profile_name("Sporadic Bio-Mutation");
    mc.set_global_seed(p_seed);

    static constexpr std::array<const char *, 8> kTargets = {
        "UpperArm_L", "UpperArm_R", "Forearm_L", "Forearm_R",
        "Hand_L", "Hand_R", "Thorax", "Head"
    };

    const uint32_t rule_count = 3u + (splitmix32(p_seed) % 3u);
    for (uint32_t i = 0u; i < rule_count; ++i) {
        const uint32_t h = splitmix32(p_seed + i * 7919u);
        MetamorphicRule r{};
        r.target_name = kTargets[h % kTargets.size()];
        r.rule_name   = "Sporadic_" + r.target_name + "_" + std::to_string(i);
        r.op          = static_cast<MetamorphicOp>(1u + ((h >> 4u) % 6u));
        r.phase_start = 0.05f + 0.30f * (static_cast<float>((h >> 8u) & 0xFFu) / 255.0f);
        r.phase_end   = std::min(1.0f, r.phase_start + 0.45f + 0.25f * (static_cast<float>((h >> 16u) & 0xFFu) / 255.0f));
        r.intensity   = 0.75f + 0.50f * (static_cast<float>((h >> 24u) & 0xFFu) / 255.0f);
        r.offset_delta       = hash_vec3(p_seed + i * 31u, 1u) * 0.06f;
        r.rotation_delta_deg = hash_vec3(p_seed + i * 31u, 2u) * 22.0f;
        r.scale_multiplier   = glm::vec3(
            1.0f + std::abs(hash_signed_unit(p_seed + i * 31u, 3u)) * 0.75f,
            1.0f + std::abs(hash_signed_unit(p_seed + i * 31u, 4u)) * 0.45f,
            1.0f + std::abs(hash_signed_unit(p_seed + i * 31u, 5u)) * 0.75f
        );
        r.radial_arc_delta_deg = 90.0f + std::abs(hash_signed_unit(p_seed, i + 10u)) * 180.0f;
        r.radial_radius_delta  = 0.04f + std::abs(hash_signed_unit(p_seed, i + 20u)) * 0.08f;
        r.branch_generations   = 2u + (h % 2u);
        r.seed                 = h;
        r.force_break_symmetry = true;
        mc.add_rule(r);
    }

    return mc;
}

} // namespace ideam::core
