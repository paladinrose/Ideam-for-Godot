shader_type canvas_item;

// Analytic fwidth() anti-aliased 2D SDF / vector texture shader with live PaletteBudgetResource clamping.

#include "res://addons/ideam/shaders/sdf/ideam_sdf_core.gdshaderinc"
#include "res://addons/ideam/shaders/sdf/ideam_weathering.gdshaderinc"

uniform sampler2D source_tex : filter_linear, repeat_disable;
uniform bool sample_as_sdf = false;
uniform vec4 fill_color : source_color = vec4(0.9, 0.9, 0.92, 1.0);
uniform vec4 stroke_color : source_color = vec4(0.12, 0.14, 0.18, 1.0);
uniform float stroke_width = 0.02;

uniform vec4 palette_clamp_sat_val = vec4(0.0, 1.0, 0.0, 1.0);
uniform float palette_contrast_scale = 1.0;
uniform bool palette_bypass_clamp = true;

void fragment() {
	vec4 tex = texture(source_tex, UV);
	vec4 out_col = tex;

	if (sample_as_sdf) {
		float d = tex.r;
		float fill_cov = ideam_aa_coverage(d);
		float stroke_cov = ideam_aa_coverage(abs(d) - stroke_width * 0.5);
		vec3 rgb = mix(fill_color.rgb, stroke_color.rgb, stroke_cov);
		float alpha = max(fill_cov * fill_color.a, stroke_cov * stroke_color.a);
		out_col = vec4(rgb, alpha);
	}

	out_col.rgb = ideam_palette_clamp_color(out_col.rgb, palette_clamp_sat_val, palette_contrast_scale, palette_bypass_clamp);
	COLOR = out_col;
}
