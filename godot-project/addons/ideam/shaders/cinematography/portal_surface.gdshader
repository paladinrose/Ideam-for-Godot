shader_type spatial;
render_mode unshaded, cull_back;

uniform sampler2D left_eye_texture : source_color, filter_linear;
uniform sampler2D right_eye_texture : source_color, filter_linear;
uniform bool use_stereo_views = false;
uniform vec4 portal_clip_plane = vec4(0.0, 0.0, -1.0, 0.0);
uniform float edge_fade : hint_range(0.0, 0.5) = 0.0;
uniform vec4 tint_color : source_color = vec4(1.0, 1.0, 1.0, 1.0);

void fragment() {
    vec4 eye_sample;
    if (use_stereo_views && VIEW_INDEX == 1) {
        eye_sample = texture(right_eye_texture, SCREEN_UV);
    } else {
        eye_sample = texture(left_eye_texture, SCREEN_UV);
    }

    float fade = 1.0;
    if (edge_fade > 0.0001) {
        vec2 edge_dist = min(UV, vec2(1.0) - UV);
        fade = clamp(min(edge_dist.x, edge_dist.y) / edge_fade, 0.0, 1.0);
    }

    ALBEDO = eye_sample.rgb * tint_color.rgb;
    ALPHA = eye_sample.a * tint_color.a * fade;
}
