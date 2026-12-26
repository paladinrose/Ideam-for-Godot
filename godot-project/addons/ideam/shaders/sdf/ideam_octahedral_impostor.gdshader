shader_type spatial;
render_mode cull_disabled, depth_draw_opaque;

// Camera-facing octahedral impostor billboard driven by MultiMesh INSTANCE_CUSTOM
// (`cell_u, cell_v, cell_scale, elevation_hint`) packed by `ImpostorAnglePackTransformLogic`.

uniform sampler2D albedo_atlas : filter_linear, repeat_disable;
uniform sampler2D normal_depth_atlas : filter_linear, repeat_disable;
uniform float impostor_radius = 1.0;
uniform int grid_dim = 8;
uniform float alpha_scissor_threshold = 0.5;
uniform float roughness_value = 0.65;

varying vec2 v_atlas_uv;

void vertex() {
	vec3 center_world = MODEL_MATRIX[3].xyz;
	vec3 cam_right = INV_VIEW_MATRIX[0].xyz;
	vec3 cam_up = INV_VIEW_MATRIX[1].xyz;
	vec3 billboard_world = center_world
		+ cam_right * (VERTEX.x * impostor_radius * 2.0)
		+ cam_up * (VERTEX.y * impostor_radius * 2.0);
	POSITION = PROJECTION_MATRIX * (VIEW_MATRIX * vec4(billboard_world, 1.0));

	vec2 cell_origin = INSTANCE_CUSTOM.xy;
	float cell_scale = (INSTANCE_CUSTOM.z > 0.0001) ? INSTANCE_CUSTOM.z : (1.0 / float(max(grid_dim, 1)));
	v_atlas_uv = cell_origin + UV * cell_scale;
}

void fragment() {
	vec4 alb = texture(albedo_atlas, v_atlas_uv);
	if (alb.a < alpha_scissor_threshold) {
		discard;
	}
	vec4 nd = texture(normal_depth_atlas, v_atlas_uv);
	vec3 n_world = normalize(nd.xyz * 2.0 - 1.0);

	ALBEDO = alb.rgb;
	NORMAL = normalize((VIEW_MATRIX * vec4(n_world, 0.0)).xyz);
	ROUGHNESS = roughness_value;
	ALPHA = alb.a;
}
