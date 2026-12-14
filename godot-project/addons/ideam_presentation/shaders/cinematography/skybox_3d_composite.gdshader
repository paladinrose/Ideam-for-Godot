shader_type spatial;
render_mode unshaded, depth_draw_never, cull_front;

uniform sampler2D left_eye_texture : source_color, filter_linear;
uniform sampler2D right_eye_texture : source_color, filter_linear;
uniform bool use_stereo_views = false;
uniform float exposure : hint_range(0.0, 8.0) = 1.0;
uniform vec4 tint_color : source_color = vec4(1.0, 1.0, 1.0, 1.0);

void fragment() {
    vec4 sky_sample;
    if (use_stereo_views && VIEW_INDEX == 1) {
        sky_sample = texture(right_eye_texture, SCREEN_UV);
    } else {
        sky_sample = texture(left_eye_texture, SCREEN_UV);
    }

    ALBEDO = sky_sample.rgb * tint_color.rgb * exposure;
    ALPHA = sky_sample.a * tint_color.a;
}
