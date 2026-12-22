// ideam_weathering.gdshaderinc
// GLSL mirror of M1's `PaletteBudgetResource` (`palette_budget_core.h`) HSV/value clamping
// and `SurfaceAccumulationProfile` (`surface_accumulation_core.h`) weathering masks.

vec3 ideam_rgb_to_hsv(vec3 rgb) {
	float cmax = max(rgb.r, max(rgb.g, rgb.b));
	float cmin = min(rgb.r, min(rgb.g, rgb.b));
	float delta = cmax - cmin;
	float s = (cmax > 1e-6) ? (delta / cmax) : 0.0;
	float h = 0.0;
	if (delta > 1e-6) {
		if (cmax == rgb.r) {
			h = (rgb.g - rgb.b) / delta;
			if (h < 0.0) { h += 6.0; }
			h /= 6.0;
		} else if (cmax == rgb.g) {
			h = (((rgb.b - rgb.r) / delta) + 2.0) / 6.0;
		} else {
			h = (((rgb.r - rgb.g) / delta) + 4.0) / 6.0;
		}
	}
	return vec3(fract(h), s, cmax);
}

vec3 ideam_hsv_to_rgb(vec3 hsv) {
	float v = max(hsv.z, 0.0);
	float s = clamp(hsv.y, 0.0, 1.0);
	if (s <= 1e-6) {
		return vec3(v);
	}
	float h6 = fract(hsv.x) * 6.0;
	float f = fract(h6);
	float p = v * (1.0 - s);
	float q = v * (1.0 - s * f);
	float t = v * (1.0 - s * (1.0 - f));
	int sector = int(floor(h6)) % 6;
	if (sector == 0) { return vec3(v, t, p); }
	if (sector == 1) { return vec3(q, v, p); }
	if (sector == 2) { return vec3(p, v, t); }
	if (sector == 3) { return vec3(p, q, v); }
	if (sector == 4) { return vec3(t, p, v); }
	return vec3(v, p, q);
}

vec3 ideam_palette_clamp_color(vec3 color, vec4 sat_val_bounds, float contrast_scale, bool bypass) {
	if (bypass) {
		return color;
	}
	float min_s = clamp(min(sat_val_bounds.x, sat_val_bounds.y), 0.0, 1.0);
	float max_s = clamp(max(sat_val_bounds.x, sat_val_bounds.y), 0.0, 1.0);
	float min_v = max(min(sat_val_bounds.z, sat_val_bounds.w), 0.0);
	float max_v = max(max(sat_val_bounds.z, sat_val_bounds.w), 0.0);

	vec3 hsv = ideam_rgb_to_hsv(color);
	float mid_v = 0.5 * (min_v + max_v);
	hsv.z = mid_v + (hsv.z - mid_v) * contrast_scale;
	hsv.y = clamp(hsv.y, min_s, max_s);
	hsv.z = clamp(hsv.z, min_v, max_v);
	return ideam_hsv_to_rgb(hsv);
}

float ideam_eval_accumulation_mask(
	vec3 world_normal,
	vec3 direction,
	float dir_power,
	float contact_height,
	float height_max,
	float height_falloff,
	float crevice_ao,
	float crevice_bias,
	float edge_curvature,
	float edge_bias,
	float intensity
) {
	if (intensity <= 0.0) {
		return 0.0;
	}
	float base = 0.0;
	if (dir_power > 0.0) {
		float dlen = length(direction);
		float nlen = length(world_normal);
		if (dlen > 1e-6 && nlen > 1e-6) {
			float ndot = clamp(dot(world_normal, direction) / (nlen * dlen), 0.0, 1.0);
			base = pow(ndot, dir_power);
		}
	}
	if (height_max > 0.0) {
		float h = clamp(1.0 - max(contact_height, 0.0) / height_max, 0.0, 1.0);
		base = max(base, pow(h, max(height_falloff, 0.05)));
	}
	float crevice = clamp(1.0 - crevice_ao, 0.0, 1.0) * max(crevice_bias, 0.0);
	float edge = clamp(edge_curvature, 0.0, 1.0) * max(edge_bias, 0.0);
	return clamp((base + crevice + edge) * intensity, 0.0, 1.0);
}

vec3 ideam_apply_weathering_pbr(
	vec3 base_albedo,
	inout float roughness,
	vec3 tint,
	float mask
) {
	float m = clamp(mask, 0.0, 1.0);
	roughness = mix(roughness, clamp(roughness + 0.25, 0.0, 1.0), m);
	return mix(base_albedo, tint, m);
}
