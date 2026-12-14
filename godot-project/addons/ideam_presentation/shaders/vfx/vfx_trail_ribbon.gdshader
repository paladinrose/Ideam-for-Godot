shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled;

uniform sampler2D trail_tex : source_color, filter_linear;
uniform vec4 head_color : source_color = vec4(0.4, 0.9, 1.0, 1.0);
uniform vec4 tail_color : source_color = vec4(0.6, 0.2, 1.0, 0.0);
uniform float emission_boost : hint_range(0.0, 16.0) = 2.0;

void fragment() {
    vec4 tex = texture(trail_tex, UV);
    float age_t = clamp(UV.y, 0.0, 1.0);
    vec4 grad = mix(head_color, tail_color, age_t);
    ALBEDO = tex.rgb * grad.rgb * emission_boost;
    ALPHA = tex.a * grad.a;
}
