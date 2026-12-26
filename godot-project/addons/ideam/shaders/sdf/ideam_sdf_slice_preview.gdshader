shader_type spatial;
render_mode unshaded, cull_disabled, blend_mix, depth_draw_opaque;

// Diagnostic 2D signed-distance isoline slice shader for SDFVolumeNode3D.
// Evaluates the exact same SDF bytecode stream as ideam_sdf_raymarch_pbr.gdshader.

#include "res://addons/ideam/shaders/sdf/ideam_sdf_core.gdshaderinc"

uniform sampler2D sdf_inst_tex : filter_nearest, repeat_disable;
uniform sampler2D sdf_payload_tex : filter_nearest, repeat_disable;
uniform int sdf_inst_tex_width = 2;
uniform int sdf_payload_tex_width = 1;
uniform int sdf_base_op_count = 0;
uniform int sdf_delta_op_count = 0;

uniform vec3 slice_origin = vec3(0.0);
uniform vec3 slice_axis_u = vec3(1.0, 0.0, 0.0);
uniform vec3 slice_axis_v = vec3(0.0, 0.0, 1.0);
uniform float slice_opacity = 0.85;
uniform float isoline_freq = 62.831853; // 2*PI / 0.1m contour spacing

varying vec3 v_sdf_pos;

void vertex() {
	v_sdf_pos = slice_origin + slice_axis_u * VERTEX.x + slice_axis_v * VERTEX.y;
}

void fragment() {
	if (sdf_base_op_count + sdf_delta_op_count <= 0) {
		discard;
	}

	IdeamSDFSample s = ideam_eval_sdf_stream(
		v_sdf_pos,
		sdf_inst_tex,
		sdf_payload_tex,
		sdf_inst_tex_width,
		sdf_payload_tex_width,
		sdf_base_op_count,
		sdf_delta_op_count
	);

	float d = s.d;
	vec3 col = (d > 0.0) ? vec3(0.92, 0.56, 0.28) : vec3(0.24, 0.58, 0.86);
	col *= 1.0 - exp(-3.0 * abs(d));
	col *= 0.8 + 0.2 * cos(d * isoline_freq);
	col = mix(col, vec3(1.0), 1.0 - smoothstep(0.0, 0.015, abs(d)));

	ALBEDO = col;
	ALPHA = slice_opacity;
}
