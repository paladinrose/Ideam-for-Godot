shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_opaque, cull_disabled;

uniform sampler2D albedo_tex : source_color, filter_linear;
uniform float emission_boost : hint_range(0.0, 16.0) = 1.5;
uniform float soft_alpha_cutoff : hint_range(0.0, 1.0) = 0.01;

void vertex() {
    // Billboard particle quad toward view matrix while preserving MultiMesh per-instance scale
    float sx = length(MODEL_MATRIX[0].xyz);
    float sy = length(MODEL_MATRIX[1].xyz);
    float sz = length(MODEL_MATRIX[2].xyz);
    MODELVIEW_MATRIX = VIEW_MATRIX * mat4(
        vec4(INV_VIEW_MATRIX[0].xyz * sx, 0.0),
        vec4(INV_VIEW_MATRIX[1].xyz * sy, 0.0),
        vec4(INV_VIEW_MATRIX[2].xyz * sz, 0.0),
        MODEL_MATRIX[3]
    );
}

void fragment() {
    vec4 tex = texture(albedo_tex, UV);
    vec4 col = tex * COLOR;
    if (col.a < soft_alpha_cutoff) {
        discard;
    }
    ALBEDO = col.rgb * emission_boost;
    ALPHA = col.a;
}
