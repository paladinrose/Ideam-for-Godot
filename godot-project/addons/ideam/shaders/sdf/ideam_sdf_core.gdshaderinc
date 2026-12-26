// ideam_sdf_core.gdshaderinc
// Bit-compatible GLSL mirror of `ideam::core::SDFMath<float>` and `SDFInstructionPOD` (32B = 2 RGBA32F texels).
// Supports 2D/3D exact primitives, smooth material-blending CSG combinators, domain folds,
// immutable base + appendable delta stream evaluation, proxy-box raymarching, and Forward+ DEPTH projection.

const uint IDEAM_SDF_INVALID_PAYLOAD = 0xFFFFFFFFu;
const int IDEAM_SDF_MAX_STACK = 16;
const int IDEAM_SDF_MAX_DOMAIN = 8;
const int IDEAM_SDF_MAX_OPS = 128;

// Opcodes (1:1 with `ideam::core::SDFOpCode`)
const uint IDEAM_OP_NOP = 0u;
const uint IDEAM_OP_CIRCLE_2D = 1u;
const uint IDEAM_OP_BOX_2D = 2u;
const uint IDEAM_OP_ROUNDED_BOX_2D = 3u;
const uint IDEAM_OP_ORIENTED_BOX_2D = 4u;
const uint IDEAM_OP_SEGMENT_2D = 5u;
const uint IDEAM_OP_POLYGON_2D_REF = 6u;
const uint IDEAM_OP_CHLADNI_2D = 7u;
const uint IDEAM_OP_POLYLINE_2D_REF = 8u;

const uint IDEAM_OP_SPHERE_3D = 16u;
const uint IDEAM_OP_BOX_3D = 17u;
const uint IDEAM_OP_ROUNDED_BOX_3D = 18u;
const uint IDEAM_OP_CAPSULE_3D = 19u;
const uint IDEAM_OP_TORUS_3D = 20u;
const uint IDEAM_OP_CYLINDER_3D = 21u;
const uint IDEAM_OP_ROUND_CONE_3D = 22u;
const uint IDEAM_OP_ELLIPSOID_3D = 23u;
const uint IDEAM_OP_HALF_SPACE_3D = 24u;

const uint IDEAM_OP_DOMAIN_PUSH_TRANSFORM = 40u;
const uint IDEAM_OP_DOMAIN_REPEAT_2D = 41u;
const uint IDEAM_OP_DOMAIN_REPEAT_3D = 42u;
const uint IDEAM_OP_DOMAIN_MIRROR = 43u;
const uint IDEAM_OP_DOMAIN_WALLPAPER_FOLD = 44u;
const uint IDEAM_OP_DOMAIN_REVOLVE = 45u;
const uint IDEAM_OP_DOMAIN_POP = 47u;

const uint IDEAM_OP_NEGATE = 48u;
const uint IDEAM_OP_ONION = 49u;
const uint IDEAM_OP_ROUND = 50u;

const uint IDEAM_OP_UNION = 64u;
const uint IDEAM_OP_SUBTRACTION = 65u;
const uint IDEAM_OP_INTERSECTION = 66u;
const uint IDEAM_OP_XOR = 67u;
const uint IDEAM_OP_SMOOTH_UNION = 68u;
const uint IDEAM_OP_SMOOTH_SUBTRACTION = 69u;
const uint IDEAM_OP_SMOOTH_INTERSECTION = 70u;

struct IdeamSDFSample {
	float d;
	uint style_a;
	uint style_b;
	float blend;
};

// ============================================================================
// 2D Primitives & Analytic AA
// ============================================================================

float ideam_sd_circle(vec2 p, vec2 center, float radius) {
	return length(p - center) - radius;
}

float ideam_sd_box_2d(vec2 p, vec2 center, vec2 half_extents) {
	vec2 d = abs(p - center) - half_extents;
	return length(max(d, vec2(0.0))) + min(max(d.x, d.y), 0.0);
}

float ideam_sd_rounded_box_2d(vec2 p, vec2 center, vec2 half_extents, float r) {
	vec2 q = abs(p - center) - (half_extents - vec2(r));
	return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0) - r;
}

float ideam_sd_segment_2d(vec2 p, vec2 a, vec2 b, float r) {
	vec2 pa = p - a;
	vec2 ba = b - a;
	float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-8), 0.0, 1.0);
	return length(pa - ba * h) - r;
}

float ideam_sd_oriented_box_2d(vec2 p, vec2 a, vec2 b, float thickness) {
	vec2 ba = b - a;
	float l = length(ba);
	if (l <= 1e-6) {
		return length(p - a) - thickness * 0.5;
	}
	vec2 dir = ba / l;
	vec2 q = p - (a + b) * 0.5;
	q = vec2(dir.x * q.x + dir.y * q.y, -dir.y * q.x + dir.x * q.y);
	q = abs(q) - vec2(l, thickness) * 0.5;
	return length(max(q, vec2(0.0))) + min(max(q.x, q.y), 0.0);
}

float ideam_sd_ellipse_2d(vec2 p, vec2 center, vec2 radii) {
	vec2 r = max(radii, vec2(1e-4));
	vec2 q = p - center;
	float k0 = length(q / r);
	float k1 = length(q / (r * r));
	return (k1 > 1e-6) ? (k0 * (k0 - 1.0) / k1) : -min(r.x, r.y);
}

float ideam_evaluate_chladni_2d(vec2 uv, float mode_n, float mode_m, float amp_a, float amp_b) {
	return amp_a * sin(PI * mode_n * uv.x) * sin(PI * mode_m * uv.y)
		 + amp_b * sin(PI * mode_m * uv.x) * sin(PI * mode_n * uv.y);
}

float ideam_aa_coverage(float d) {
	float w = max(fwidth(d), 1e-5);
	return 1.0 - smoothstep(-w, w, d);
}

// ============================================================================
// 3D Primitives
// ============================================================================

float ideam_sd_sphere(vec3 p, vec3 center, float radius) {
	return length(p - center) - radius;
}

float ideam_sd_box_3d(vec3 p, vec3 center, vec3 half_extents) {
	vec3 q = abs(p - center) - half_extents;
	return length(max(q, vec3(0.0))) + min(max(q.x, max(q.y, q.z)), 0.0);
}

float ideam_sd_rounded_box_3d(vec3 p, vec3 center, vec3 half_extents, float r) {
	vec3 q = abs(p - center) - (half_extents - vec3(r));
	return length(max(q, vec3(0.0))) + min(max(q.x, max(q.y, q.z)), 0.0) - r;
}

float ideam_sd_capsule_3d(vec3 p, vec3 a, vec3 b, float r) {
	vec3 pa = p - a;
	vec3 ba = b - a;
	float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-8), 0.0, 1.0);
	return length(pa - ba * h) - r;
}

float ideam_sd_torus_3d(vec3 p, vec3 center, float major_r, float minor_r) {
	vec3 q = p - center;
	vec2 t = vec2(length(q.xz) - major_r, q.y);
	return length(t) - minor_r;
}

float ideam_sd_cylinder_3d(vec3 p, vec3 center, float radius, float half_h, float r) {
	vec3 q = p - center;
	vec2 d = vec2(length(q.xz) - max(radius - r, 0.0), abs(q.y) - max(half_h - r, 0.0));
	return min(max(d.x, d.y), 0.0) + length(max(d, vec2(0.0))) - r;
}

float ideam_sd_round_cone_3d(vec3 p, vec3 a, vec3 b, float r1, float r2) {
	vec3 ba = b - a;
	float l2 = dot(ba, ba);
	if (l2 <= 1e-8) {
		return length(p - a) - max(r1, r2);
	}
	float rr = r1 - r2;
	float a2 = l2 - rr * rr;
	if (a2 <= 1e-8) {
		return ideam_sd_capsule_3d(p, a, b, 0.5 * (r1 + r2));
	}
	float il2 = 1.0 / l2;
	vec3 pa = p - a;
	float y = dot(pa, ba);
	float z = y - l2;
	vec3 x = pa * l2 - ba * y;
	float x2 = dot(x, x);
	float y2 = y * y * l2;
	float z2 = z * z * l2;
	float k = sign(rr) * rr * rr * x2;
	if (sign(z) * a2 * z2 > k) {
		return sqrt(x2 + z2) * il2 - r2;
	}
	if (sign(y) * a2 * y2 < k) {
		return sqrt(x2 + y2) * il2 - r1;
	}
	return (sqrt(x2 * a2 * il2) + y * rr) * il2 - r1;
}

float ideam_sd_ellipsoid_3d(vec3 p, vec3 center, vec3 radii) {
	vec3 r = max(radii, vec3(1e-4));
	vec3 q = p - center;
	float k0 = length(q / r);
	float k1 = length(q / (r * r));
	return (k1 > 1e-6) ? (k0 * (k0 - 1.0) / k1) : -min(r.x, min(r.y, r.z));
}

float ideam_sd_half_space_3d(vec3 p, vec3 n, float d) {
	float len = length(n);
	vec3 un = (len > 1e-6) ? (n / len) : vec3(0.0, 1.0, 0.0);
	return dot(p, un) - d;
}

// ============================================================================
// Combinators & Domain Folds
// ============================================================================

float ideam_op_union(float a, float b) { return min(a, b); }
float ideam_op_subtraction(float a, float b) { return max(a, -b); }
float ideam_op_intersection(float a, float b) { return max(a, b); }
float ideam_op_xor(float a, float b) { return max(min(a, b), -max(a, b)); }

float ideam_op_smooth_union(float d1, float d2, float k) {
	if (k <= 1e-6) { return min(d1, d2); }
	float h = clamp(0.5 + 0.5 * (d2 - d1) / k, 0.0, 1.0);
	return mix(d2, d1, h) - k * h * (1.0 - h);
}

float ideam_op_smooth_subtraction(float d1, float d2, float k) {
	if (k <= 1e-6) { return max(d1, -d2); }
	float h = clamp(0.5 - 0.5 * (d1 + d2) / k, 0.0, 1.0);
	return mix(d1, -d2, h) + k * h * (1.0 - h);
}

float ideam_op_smooth_intersection(float d1, float d2, float k) {
	if (k <= 1e-6) { return max(d1, d2); }
	float h = clamp(0.5 - 0.5 * (d2 - d1) / k, 0.0, 1.0);
	return mix(d2, d1, h) + k * h * (1.0 - h);
}

vec2 ideam_op_repeat_2d(vec2 p, vec2 period) {
	return p - period * round(p / period);
}

vec3 ideam_op_repeat_3d(vec3 p, vec3 period) {
	return p - period * round(p / period);
}

IdeamSDFSample ideam_combine_samples(uint op_code, IdeamSDFSample a, IdeamSDFSample b, float k) {
	IdeamSDFSample out_s;
	if (op_code == IDEAM_OP_UNION) {
		return (a.d <= b.d) ? a : b;
	} else if (op_code == IDEAM_OP_SUBTRACTION) {
		if (a.d >= -b.d) { return a; }
		out_s.d = -b.d; out_s.style_a = b.style_a; out_s.style_b = a.style_a; out_s.blend = 0.0;
		return out_s;
	} else if (op_code == IDEAM_OP_INTERSECTION) {
		return (a.d >= b.d) ? a : b;
	} else if (op_code == IDEAM_OP_XOR) {
		out_s.d = ideam_op_xor(a.d, b.d);
		out_s.style_a = (abs(a.d) <= abs(b.d)) ? a.style_a : b.style_a;
		out_s.style_b = out_s.style_a;
		out_s.blend = 0.0;
		return out_s;
	} else if (op_code == IDEAM_OP_SMOOTH_UNION) {
		if (k <= 1e-6) { return (a.d <= b.d) ? a : b; }
		float h = clamp(0.5 + 0.5 * (b.d - a.d) / k, 0.0, 1.0);
		out_s.d = mix(b.d, a.d, h) - k * h * (1.0 - h);
		out_s.style_a = a.style_a; out_s.style_b = b.style_a; out_s.blend = 1.0 - h;
		return out_s;
	} else if (op_code == IDEAM_OP_SMOOTH_SUBTRACTION) {
		if (k <= 1e-6) {
			if (a.d >= -b.d) { return a; }
			out_s.d = -b.d; out_s.style_a = b.style_a; out_s.style_b = a.style_a; out_s.blend = 0.0;
			return out_s;
		}
		float h = clamp(0.5 - 0.5 * (a.d + b.d) / k, 0.0, 1.0);
		out_s.d = mix(a.d, -b.d, h) + k * h * (1.0 - h);
		out_s.style_a = a.style_a; out_s.style_b = b.style_a; out_s.blend = h;
		return out_s;
	} else if (op_code == IDEAM_OP_SMOOTH_INTERSECTION) {
		if (k <= 1e-6) { return (a.d >= b.d) ? a : b; }
		float h = clamp(0.5 - 0.5 * (b.d - a.d) / k, 0.0, 1.0);
		out_s.d = mix(b.d, a.d, h) + k * h * (1.0 - h);
		out_s.style_a = a.style_a; out_s.style_b = b.style_a; out_s.blend = 1.0 - h;
		return out_s;
	}
	return a;
}

vec4 ideam_fetch_payload(sampler2D payload_tex, int payload_width, uint idx) {
	int ix = clamp(int(idx), 0, max(payload_width - 1, 0));
	return texelFetch(payload_tex, ivec2(ix, 0), 0);
}

vec2 ideam_op_wallpaper_fold_2d(vec2 xy, sampler2D payload_tex, int payload_width, uint idx) {
	vec4 r0 = ideam_fetch_payload(payload_tex, payload_width, idx);
	vec4 r1 = ideam_fetch_payload(payload_tex, payload_width, idx + 1u);
	vec4 r2 = ideam_fetch_payload(payload_tex, payload_width, idx + 2u);
	vec2 d = xy - r1.xy;
	float u = r1.z * d.x + r2.x * d.y;
	float v = r1.w * d.x + r2.y * d.y;
	float fu = u - floor(u) - 0.5;
	float fv = v - floor(v) - 0.5;

	int group_id = int(round(r2.z));
	if (group_id >= 12) {
		vec2 q = vec2(r0.x * fu + r0.z * fv, r0.y * fu + r0.w * fv);
		float r = length(q);
		if (r <= 1e-6) {
			return vec2(0.0);
		}
		float sector = (group_id >= 15) ? (PI / 3.0) : (2.0 * PI / 3.0);
		float ang = atan(q.y, q.x);
		ang = ang - sector * floor(ang / sector);
		if (group_id == 13 || group_id == 14 || group_id == 16) {
			if (ang > 0.5 * sector) {
				ang = sector - ang;
			}
		}
		return vec2(cos(ang), sin(ang)) * r;
	}

	if (group_id == 1) { // P2
		if (fv < 0.0) { fu = -fu; fv = -fv; }
	} else if (group_id == 2 || group_id == 4) { // PM, CM
		fu = abs(fu);
	} else if (group_id == 3) { // PG
		if (fv < 0.0) { fv += 0.5; fu = -fu; }
	} else if (group_id >= 5 && group_id <= 8) { // PMM, PMG, PGG, CMM
		fu = abs(fu);
		fv = abs(fv);
	} else if (group_id == 9) { // P4
		if (fu < 0.0 && fv >= 0.0) { float t = fu; fu = fv; fv = -t; }
		else if (fu < 0.0 && fv < 0.0) { fu = -fu; fv = -fv; }
		else if (fu >= 0.0 && fv < 0.0) { float t = fu; fu = -fv; fv = t; }
	} else if (group_id == 10 || group_id == 11) { // P4M, P4G
		fu = abs(fu);
		fv = abs(fv);
		if (fu < fv) { float t = fu; fu = fv; fv = t; }
	}

	return vec2(r0.x * fu + r0.z * fv, r0.y * fu + r0.w * fv);
}

// ============================================================================
// Postfix Bytecode VM (Base Slice + Appendable Delta Slice)
// ============================================================================

IdeamSDFSample ideam_eval_sdf_stream(
	vec3 initial_pos,
	sampler2D inst_tex,
	sampler2D payload_tex,
	int inst_tex_width,
	int payload_tex_width,
	int base_count,
	int delta_count
) {
	IdeamSDFSample stack[16];
	int sp = 0;

	vec3 pos_stack[8];
	float scale_stack[8];
	int dp = 0;
	vec3 cur_pos = initial_pos;
	float cur_scale = 1.0;

	int total_ops = min(base_count + delta_count, min(inst_tex_width / 2, IDEAM_SDF_MAX_OPS));
	for (int i = 0; i < IDEAM_SDF_MAX_OPS; i++) {
		if (i >= total_ops) { break; }
		vec4 t0 = texelFetch(inst_tex, ivec2(i * 2, 0), 0);
		vec4 t1 = texelFetch(inst_tex, ivec2(i * 2 + 1, 0), 0);

		uint header = floatBitsToUint(t0.x);
		uint payload_idx = floatBitsToUint(t0.y);
		uint op_code = header & 0xFFu;
		uint style_slot = (header >> 16u) & 0xFFu;
		uint aux_tag = (header >> 24u) & 0xFFu;

		float p0 = t0.z;
		float p1 = t0.w;
		float p2 = t1.x;
		float p3 = t1.y;
		float p4 = t1.z;
		float p5 = t1.w;

		if (op_code == IDEAM_OP_SPHERE_3D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_sphere(cur_pos, vec3(p0, p1, p2), p3) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_BOX_3D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_box_3d(cur_pos, vec3(p0, p1, p2), vec3(p3, p4, p5)) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_ROUNDED_BOX_3D) {
			float r = float(aux_tag) * (1.0 / 255.0);
			if (payload_idx != IDEAM_SDF_INVALID_PAYLOAD) {
				r = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx).x;
			}
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_rounded_box_3d(cur_pos, vec3(p0, p1, p2), vec3(p3, p4, p5), r) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_CAPSULE_3D) {
			float d = 1e6;
			if (payload_idx != IDEAM_SDF_INVALID_PAYLOAD) {
				vec4 pa = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx);
				vec4 pb = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + 1u);
				d = ideam_sd_capsule_3d(cur_pos, pa.xyz, pb.xyz, pa.w);
			} else {
				vec3 c = vec3(p0, p1, p2);
				d = ideam_sd_capsule_3d(cur_pos, c - vec3(0.0, p3, 0.0), c + vec3(0.0, p3, 0.0), p4);
			}
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(d * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_TORUS_3D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_torus_3d(cur_pos, vec3(p0, p1, p2), p3, p4) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_CYLINDER_3D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_cylinder_3d(cur_pos, vec3(p0, p1, p2), p3, p4, p5) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_ROUND_CONE_3D) {
			float d = 1e6;
			if (payload_idx != IDEAM_SDF_INVALID_PAYLOAD) {
				vec4 pa = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx);
				vec4 pb = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + 1u);
				d = ideam_sd_round_cone_3d(cur_pos, pa.xyz, pb.xyz, pa.w, pb.w);
			} else {
				vec3 c = vec3(p0, p1, p2);
				d = ideam_sd_round_cone_3d(cur_pos, c - vec3(0.0, p3, 0.0), c + vec3(0.0, p3, 0.0), p4, p5);
			}
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(d * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_ELLIPSOID_3D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_ellipsoid_3d(cur_pos, vec3(p0, p1, p2), vec3(p3, p4, p5)) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_HALF_SPACE_3D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_half_space_3d(cur_pos, vec3(p0, p1, p2), p3) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_CIRCLE_2D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_circle(cur_pos.xy, vec2(p0, p1), p2) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_BOX_2D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_box_2d(cur_pos.xy, vec2(p0, p1), vec2(p2, p3)) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_ROUNDED_BOX_2D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_rounded_box_2d(cur_pos.xy, vec2(p0, p1), vec2(p2, p3), p4) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_ORIENTED_BOX_2D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_oriented_box_2d(cur_pos.xy, vec2(p0, p1), vec2(p2, p3), p4) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_SEGMENT_2D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(ideam_sd_segment_2d(cur_pos.xy, vec2(p0, p1), vec2(p2, p3), p4) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_POLYGON_2D_REF) {
			int vcount = clamp(int(p0), 0, 64);
			float d = 1e6;
			if (payload_idx != IDEAM_SDF_INVALID_PAYLOAD && vcount >= 3) {
				vec2 q = cur_pos.xy;
				vec4 pv0 = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx);
				vec2 d0 = q - pv0.xy;
				float d_sq = dot(d0, d0);
				float sgn = 1.0;
				for (int vi = 0; vi < 64; vi++) {
					if (vi >= vcount) { break; }
					int vj_idx = (vi == 0) ? (vcount - 1) : (vi - 1);
					vec4 pvi = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + uint(vi >> 1));
					vec4 pvj = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + uint(vj_idx >> 1));
					vec2 vi_p = ((vi & 1) == 0) ? pvi.xy : pvi.zw;
					vec2 vj_p = ((vj_idx & 1) == 0) ? pvj.xy : pvj.zw;
					vec2 e = vj_p - vi_p;
					vec2 w = q - vi_p;
					float ee = dot(e, e);
					float ht = (ee > 1e-12) ? clamp(dot(w, e) / ee, 0.0, 1.0) : 0.0;
					vec2 b = w - e * ht;
					d_sq = min(d_sq, dot(b, b));
					bool c0 = (q.y >= vi_p.y);
					bool c1 = (q.y < vj_p.y);
					bool c2 = (e.x * w.y > e.y * w.x);
					if ((c0 && c1 && c2) || (!c0 && !c1 && !c2)) {
						sgn = -sgn;
					}
				}
				d = sgn * sqrt(d_sq) - p1;
			}
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(d * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_POLYLINE_2D_REF) {
			int vcount = clamp(int(p0), 0, 64);
			float d = 1e6;
			if (payload_idx != IDEAM_SDF_INVALID_PAYLOAD && vcount >= 2) {
				vec2 q = cur_pos.xy;
				if (aux_tag == 1u) {
					for (int vi = 0; vi < 63; vi++) {
						if (vi + 1 >= vcount) { break; }
						vec4 va = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + uint(vi));
						vec4 vb = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + uint(vi + 1));
						vec2 pa = q - va.xy;
						vec2 ba = vb.xy - va.xy;
						float ht = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-8), 0.0, 1.0);
						float r_seg = mix(va.z, vb.z, ht);
						d = min(d, length(pa - ba * ht) - r_seg);
					}
				} else {
					for (int vi = 0; vi < 63; vi++) {
						if (vi + 1 >= vcount) { break; }
						vec4 pva = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + uint(vi >> 1));
						vec4 pvb = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + uint((vi + 1) >> 1));
						vec2 a = ((vi & 1) == 0) ? pva.xy : pva.zw;
						vec2 b = (((vi + 1) & 1) == 0) ? pvb.xy : pvb.zw;
						d = min(d, ideam_sd_segment_2d(q, a, b, 0.0));
					}
					d -= max(0.0, p1);
				}
			}
			if (sp < IDEAM_SDF_MAX_STACK) {
				stack[sp++] = IdeamSDFSample(d * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_CHLADNI_2D) {
			if (sp < IDEAM_SDF_MAX_STACK) {
				float sc = (abs(p4) > 1e-6) ? p4 : 1.0;
				stack[sp++] = IdeamSDFSample(ideam_evaluate_chladni_2d(cur_pos.xy * sc, p0, p1, p2, p3) * cur_scale, style_slot, style_slot, 0.0);
			}
		} else if (op_code == IDEAM_OP_DOMAIN_PUSH_TRANSFORM) {
			if (dp < IDEAM_SDF_MAX_DOMAIN) {
				pos_stack[dp] = cur_pos;
				scale_stack[dp] = cur_scale;
				dp++;
			}
			if (payload_idx != IDEAM_SDF_INVALID_PAYLOAD) {
				vec4 r0 = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx);
				vec4 r1 = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + 1u);
				vec4 r2 = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + 2u);
				cur_pos = vec3(dot(r0.xyz, cur_pos) + r0.w, dot(r1.xyz, cur_pos) + r1.w, dot(r2.xyz, cur_pos) + r2.w);
				if (p0 > 1e-6) { cur_scale *= p0; }
			}
		} else if (op_code == IDEAM_OP_DOMAIN_REPEAT_2D) {
			if (dp < IDEAM_SDF_MAX_DOMAIN) {
				pos_stack[dp] = cur_pos;
				scale_stack[dp] = cur_scale;
				dp++;
			}
			if (p0 > 1e-5 && p1 > 1e-5) {
				if ((aux_tag & 1u) != 0u) {
					vec2 f = ideam_op_repeat_2d(cur_pos.xz, vec2(p0, p1));
					cur_pos.x = f.x; cur_pos.z = f.y;
				} else {
					cur_pos.xy = ideam_op_repeat_2d(cur_pos.xy, vec2(p0, p1));
				}
			}
		} else if (op_code == IDEAM_OP_DOMAIN_REPEAT_3D) {
			if (dp < IDEAM_SDF_MAX_DOMAIN) {
				pos_stack[dp] = cur_pos;
				scale_stack[dp] = cur_scale;
				dp++;
			}
			cur_pos = ideam_op_repeat_3d(cur_pos, max(vec3(p0, p1, p2), vec3(1e-4)));
		} else if (op_code == IDEAM_OP_DOMAIN_MIRROR) {
			if (dp < IDEAM_SDF_MAX_DOMAIN) {
				pos_stack[dp] = cur_pos;
				scale_stack[dp] = cur_scale;
				dp++;
			}
			if ((aux_tag & 1u) != 0u) { cur_pos.x = abs(cur_pos.x - p0) + p0; }
			if ((aux_tag & 2u) != 0u) { cur_pos.y = abs(cur_pos.y - p1) + p1; }
			if ((aux_tag & 4u) != 0u) { cur_pos.z = abs(cur_pos.z - p2) + p2; }
		} else if (op_code == IDEAM_OP_DOMAIN_WALLPAPER_FOLD) {
			if (dp < IDEAM_SDF_MAX_DOMAIN) {
				pos_stack[dp] = cur_pos;
				scale_stack[dp] = cur_scale;
				dp++;
			}
			if (payload_idx != IDEAM_SDF_INVALID_PAYLOAD) {
				vec4 r2 = ideam_fetch_payload(payload_tex, payload_tex_width, payload_idx + 2u);
				if (r2.w > 0.5) {
					vec2 f = ideam_op_wallpaper_fold_2d(cur_pos.xz, payload_tex, payload_tex_width, payload_idx);
					cur_pos.x = f.x; cur_pos.z = f.y;
				} else {
					cur_pos.xy = ideam_op_wallpaper_fold_2d(cur_pos.xy, payload_tex, payload_tex_width, payload_idx);
				}
			}
		} else if (op_code == IDEAM_OP_DOMAIN_REVOLVE) {
			if (dp < IDEAM_SDF_MAX_DOMAIN) {
				pos_stack[dp] = cur_pos;
				scale_stack[dp] = cur_scale;
				dp++;
			}
			float r = 0.0;
			float h = 0.0;
			float ang = 0.0;
			if (aux_tag == 1u) {
				r = length(cur_pos.yz);
				h = cur_pos.x;
				ang = atan(cur_pos.z, cur_pos.y);
			} else if (aux_tag == 2u) {
				r = length(cur_pos.xy);
				h = cur_pos.z;
				ang = atan(cur_pos.y, cur_pos.x);
			} else {
				r = length(cur_pos.xz);
				h = cur_pos.y;
				ang = atan(cur_pos.z, cur_pos.x);
			}
			if (p1 >= 0.5 && abs(p2) > 1e-5) {
				float n = round(p1);
				r += cos(ang * n) * p2;
				cur_scale *= clamp(1.0 / (1.0 + abs(n * p2) * 2.0), 0.25, 1.0);
			}
			cur_pos = vec3(r - p0, h, 0.0);
		} else if (op_code == IDEAM_OP_DOMAIN_POP) {
			if (dp > 0) {
				dp--;
				cur_pos = pos_stack[dp];
				cur_scale = scale_stack[dp];
			}
		} else if (op_code == IDEAM_OP_NEGATE && sp > 0) {
			stack[sp - 1].d = -stack[sp - 1].d;
		} else if (op_code == IDEAM_OP_ONION && sp > 0) {
			stack[sp - 1].d = abs(stack[sp - 1].d) - p0;
		} else if (op_code == IDEAM_OP_ROUND && sp > 0) {
			stack[sp - 1].d -= p0;
		} else if (op_code >= IDEAM_OP_UNION && op_code <= IDEAM_OP_SMOOTH_INTERSECTION && sp >= 2) {
			IdeamSDFSample b = stack[--sp];
			IdeamSDFSample a = stack[--sp];
			stack[sp++] = ideam_combine_samples(op_code, a, b, p0);
		}
	}

	if (sp > 0) {
		return stack[sp - 1];
	}
	return IdeamSDFSample(1e6, 0u, 0u, 0.0);
}

// ============================================================================
// Proxy-Box Ray Intersection, Normals, AO & Forward+ DEPTH Projection
// ============================================================================

vec2 ideam_intersect_aabb(vec3 ray_origin, vec3 ray_dir, vec3 bmin, vec3 bmax) {
	vec3 inv_dir = 1.0 / ray_dir;
	vec3 t0 = (bmin - ray_origin) * inv_dir;
	vec3 t1 = (bmax - ray_origin) * inv_dir;
	vec3 tmin = min(t0, t1);
	vec3 tmax = max(t0, t1);
	float near_t = max(max(tmin.x, tmin.y), tmin.z);
	float far_t = min(min(tmax.x, tmax.y), tmax.z);
	return vec2(max(near_t, 0.0), far_t);
}

vec3 ideam_calc_sdf_normal(
	vec3 p,
	float eps,
	sampler2D inst_tex,
	sampler2D payload_tex,
	int inst_tex_width,
	int payload_tex_width,
	int base_count,
	int delta_count
) {
	const vec2 e = vec2(1.0, -1.0);
	vec3 g = e.xyy * ideam_eval_sdf_stream(p + e.xyy * eps, inst_tex, payload_tex, inst_tex_width, payload_tex_width, base_count, delta_count).d
		   + e.yyx * ideam_eval_sdf_stream(p + e.yyx * eps, inst_tex, payload_tex, inst_tex_width, payload_tex_width, base_count, delta_count).d
		   + e.yxy * ideam_eval_sdf_stream(p + e.yxy * eps, inst_tex, payload_tex, inst_tex_width, payload_tex_width, base_count, delta_count).d
		   + e.xxx * ideam_eval_sdf_stream(p + e.xxx * eps, inst_tex, payload_tex, inst_tex_width, payload_tex_width, base_count, delta_count).d;
	float l = length(g);
	return (l > 1e-6) ? (g / l) : vec3(0.0, 1.0, 0.0);
}

float ideam_calc_sdf_ao(
	vec3 p,
	vec3 n,
	sampler2D inst_tex,
	sampler2D payload_tex,
	int inst_tex_width,
	int payload_tex_width,
	int base_count,
	int delta_count
) {
	float occ = 0.0;
	float sca = 1.0;
	for (int i = 0; i < 4; i++) {
		float h = 0.02 + 0.08 * float(i);
		float d = ideam_eval_sdf_stream(p + n * h, inst_tex, payload_tex, inst_tex_width, payload_tex_width, base_count, delta_count).d;
		occ += (h - d) * sca;
		sca *= 0.65;
	}
	return clamp(1.0 - 2.0 * occ, 0.0, 1.0);
}

float ideam_project_frag_depth(vec3 world_pos, mat4 view_mat, mat4 proj_mat) {
	vec4 clip = proj_mat * (view_mat * vec4(world_pos, 1.0));
	return clip.z / clip.w;
}
