shader_type spatial;
render_mode cull_front, depth_draw_opaque;

// Forward+ proxy-box SDF raymarcher emitting full PBR (ALBEDO, NORMAL, ROUGHNESS, METALLIC, AO)
// and projected reverse-Z DEPTH so raymarched SDFs clip, shadow, and light identically with polygons.

#include "res://addons/ideam/shaders/sdf/ideam_sdf_core.gdshaderinc"
#include "res://addons/ideam/shaders/sdf/ideam_weathering.gdshaderinc"

uniform sampler2D sdf_inst_tex : filter_nearest, repeat_disable;
uniform sampler2D sdf_payload_tex : filter_nearest, repeat_disable;
uniform int sdf_inst_tex_width = 2;
uniform int sdf_payload_tex_width = 1;
uniform int sdf_base_op_count = 0;
uniform int sdf_delta_op_count = 0;

uniform vec3 sdf_aabb_min = vec3(-1.0);
uniform vec3 sdf_aabb_max = vec3(1.0);
uniform int max_ray_steps = 96;
uniform float hit_epsilon = 0.0015;

// Style slots (8 semantic material slots driven by Theme3DResource / Style3DResource / PaletteBudgetResource)
uniform vec4 style_color_0 : source_color = vec4(0.82, 0.78, 0.72, 1.0);
uniform vec4 style_color_1 : source_color = vec4(0.45, 0.56, 0.64, 1.0);
uniform vec4 style_color_2 : source_color = vec4(0.70, 0.42, 0.34, 1.0);
uniform vec4 style_color_3 : source_color = vec4(0.32, 0.62, 0.48, 1.0);
uniform vec4 style_color_4 : source_color = vec4(0.62, 0.54, 0.68, 1.0);
uniform vec4 style_color_5 : source_color = vec4(0.76, 0.66, 0.36, 1.0);
uniform vec4 style_color_6 : source_color = vec4(0.38, 0.40, 0.44, 1.0);
uniform vec4 style_color_7 : source_color = vec4(0.86, 0.48, 0.52, 1.0);
uniform vec4 style_roughness = vec4(0.55, 0.45, 0.65, 0.50);
uniform vec4 style_roughness_hi = vec4(0.60, 0.40, 0.75, 0.35);
uniform vec4 style_metallic = vec4(0.0, 0.15, 0.0, 0.35);
uniform vec4 style_metallic_hi = vec4(0.10, 0.60, 0.25, 0.0);

// M1 SurfaceAccumulationProfile weathering uniforms
uniform vec3 weathering_dir = vec3(0.0, -1.0, 0.0);
uniform float weathering_dir_power = 1.5;
uniform float weathering_height_max = 0.5;
uniform float weathering_height_falloff = 1.2;
uniform float weathering_crevice_bias = 0.6;
uniform float weathering_edge_bias = 0.25;
uniform float weathering_intensity = 0.35;
uniform vec4 weathering_tint : source_color = vec4(0.18, 0.16, 0.14, 1.0);

// M1 PaletteBudgetResource clamp envelope
uniform vec4 palette_clamp_sat_val = vec4(0.0, 0.75, 0.08, 0.92);
uniform float palette_contrast_scale = 1.0;
uniform bool palette_bypass_clamp = true;

varying vec3 v_world_pos;

vec3 lookup_style_albedo(uint slot) {
	uint s = slot & 7u;
	if (s == 0u) { return style_color_0.rgb; }
	if (s == 1u) { return style_color_1.rgb; }
	if (s == 2u) { return style_color_2.rgb; }
	if (s == 3u) { return style_color_3.rgb; }
	if (s == 4u) { return style_color_4.rgb; }
	if (s == 5u) { return style_color_5.rgb; }
	if (s == 6u) { return style_color_6.rgb; }
	return style_color_7.rgb;
}

float lookup_style_roughness(uint slot) {
	uint s = slot & 7u;
	if (s == 0u) { return style_roughness.x; }
	if (s == 1u) { return style_roughness.y; }
	if (s == 2u) { return style_roughness.z; }
	if (s == 3u) { return style_roughness.w; }
	if (s == 4u) { return style_roughness_hi.x; }
	if (s == 5u) { return style_roughness_hi.y; }
	if (s == 6u) { return style_roughness_hi.z; }
	return style_roughness_hi.w;
}

float lookup_style_metallic(uint slot) {
	uint s = slot & 7u;
	if (s == 0u) { return style_metallic.x; }
	if (s == 1u) { return style_metallic.y; }
	if (s == 2u) { return style_metallic.z; }
	if (s == 3u) { return style_metallic.w; }
	if (s == 4u) { return style_metallic_hi.x; }
	if (s == 5u) { return style_metallic_hi.y; }
	if (s == 6u) { return style_metallic_hi.z; }
	return style_metallic_hi.w;
}

void vertex() {
	v_world_pos = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}

void fragment() {
	if (sdf_base_op_count + sdf_delta_op_count <= 0) {
		discard;
	}

	mat4 inv_model = inverse(MODEL_MATRIX);
	vec3 cam_world = INV_VIEW_MATRIX[3].xyz;
	vec3 ro = (inv_model * vec4(cam_world, 1.0)).xyz;
	vec3 rd_world = normalize(v_world_pos - cam_world);
	vec3 rd = normalize((inv_model * vec4(rd_world, 0.0)).xyz);

	vec2 box_t = ideam_intersect_aabb(ro, rd, sdf_aabb_min, sdf_aabb_max);
	if (box_t.y <= box_t.x) {
		discard;
	}

	float t = box_t.x;
	bool hit = false;
	IdeamSDFSample s = IdeamSDFSample(1e6, 0u, 0u, 0.0);

	for (int i = 0; i < 128; i++) {
		if (i >= max_ray_steps || t > box_t.y) { break; }
		vec3 p = ro + rd * t;
		s = ideam_eval_sdf_stream(
			p,
			sdf_inst_tex,
			sdf_payload_tex,
			sdf_inst_tex_width,
			sdf_payload_tex_width,
			sdf_base_op_count,
			sdf_delta_op_count
		);
		if (s.d < hit_epsilon) {
			hit = true;
			break;
		}
		t += max(s.d, hit_epsilon * 0.5);
	}

	if (!hit) {
		discard;
	}

	vec3 hit_local = ro + rd * t;
	vec3 hit_world = (MODEL_MATRIX * vec4(hit_local, 1.0)).xyz;
	vec3 n_local = ideam_calc_sdf_normal(
		hit_local,
		max(hit_epsilon * 0.75, 0.001),
		sdf_inst_tex,
		sdf_payload_tex,
		sdf_inst_tex_width,
		sdf_payload_tex_width,
		sdf_base_op_count,
		sdf_delta_op_count
	);
	vec3 n_world = normalize(mat3(MODEL_MATRIX) * n_local);
	float ao = ideam_calc_sdf_ao(
		hit_local,
		n_local,
		sdf_inst_tex,
		sdf_payload_tex,
		sdf_inst_tex_width,
		sdf_payload_tex_width,
		sdf_base_op_count,
		sdf_delta_op_count
	);

	vec3 col_a = lookup_style_albedo(s.style_a);
	vec3 col_b = lookup_style_albedo(s.style_b);
	vec3 albedo = mix(col_a, col_b, clamp(s.blend, 0.0, 1.0));
	float rough = mix(lookup_style_roughness(s.style_a), lookup_style_roughness(s.style_b), clamp(s.blend, 0.0, 1.0));
	float metal = mix(lookup_style_metallic(s.style_a), lookup_style_metallic(s.style_b), clamp(s.blend, 0.0, 1.0));

	float w_mask = ideam_eval_accumulation_mask(
		n_world,
		weathering_dir,
		weathering_dir_power,
		hit_local.y - sdf_aabb_min.y,
		weathering_height_max,
		weathering_height_falloff,
		ao,
		weathering_crevice_bias,
		0.0,
		weathering_edge_bias,
		weathering_intensity
	);
	albedo = ideam_apply_weathering_pbr(albedo, rough, weathering_tint.rgb, w_mask);
	albedo = ideam_palette_clamp_color(albedo, palette_clamp_sat_val, palette_contrast_scale, palette_bypass_clamp);

	ALBEDO = albedo;
	NORMAL = normalize((VIEW_MATRIX * vec4(n_world, 0.0)).xyz);
	ROUGHNESS = rough;
	METALLIC = metal;
	AO = ao;
	DEPTH = ideam_project_frag_depth(hit_world, VIEW_MATRIX, PROJECTION_MATRIX);
}
