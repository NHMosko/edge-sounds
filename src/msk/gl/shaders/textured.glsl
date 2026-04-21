// @vert
#version 330 core
layout (location = 0) in vec2 position;
layout (location = 1) in vec4 modulate;
layout (location = 2) in vec2 texture_coords;
layout (location = 3) in vec2 normal_coords;

uniform mat3 transform;

out vec4 v_modulate;
out vec2 v_texture_coords;
out vec2 v_normal_coords;
out vec2 v_screen_coords;

void main() {
	vec3 position = transform * vec3(position, 1);
	gl_Position = vec4(position, 1.0);
	v_modulate = modulate;
	v_texture_coords = texture_coords;
	v_normal_coords = normal_coords;
	v_screen_coords = (position.xy + 1.f) / 2.f;
}

// @frag
#version 330 core
precision highp float;

in vec4 v_modulate;
in vec2 v_texture_coords;
in vec2 v_screen_coords;
in vec2 v_normal_coords;

uniform sampler2D spritesheet;
uniform sampler2D normals;
uniform sampler2D screen;

uniform int blur_samples;
uniform int blur_mode;

uniform vec4 light_color;
uniform vec3 light_position;

out vec4 f_color;

const float pi = atan(1.0) * 4.0;
const int distance_samples = 25;

float gaussian(float two_sigma2, float v) {
    return 1.0 / (pi * two_sigma2) * exp(-((v * v) / two_sigma2));
}

vec3 blur(sampler2D sp, vec2 uv, vec2 pix_offset) {
	float sigma = float(blur_samples) * 0.25;
	float two_sigma2 = 2.0 * sigma * sigma;
	vec3 blur_result = vec3(0.0);
	float accum = 0.0;
	int advance = 1;

	if (blur_samples < 4) {
		advance = 1;
	} else if (blur_samples < 32) {
		advance = 2;
	} else {
		advance = 3;
	}

	if (blur_mode == 1) {
		// Vertical pass
		int x = 0;
		for (int y = -blur_samples / 2; y < blur_samples / 2; y += advance) {
			float weight = gaussian(two_sigma2, float(y));

			vec2 tex_offset = vec2(x, y) * pix_offset;
			blur_result += texture(sp, uv + tex_offset).rgb * weight;
			accum += weight;
		}
	} else {
		// Horizontal pass
		int y = 0;
		for (int x = -blur_samples / 2; x < blur_samples / 2; x += advance) {
			float weight = gaussian(two_sigma2, float(x));

			vec2 tex_offset = vec2(x, y) * pix_offset;
			blur_result += texture(sp, uv + tex_offset).rgb * weight;
			accum += weight;
		}
	}

	return blur_result / accum;
}

void main() {
	if (blur_samples != 0) {
		vec2 pix_offset = 1.0 / vec2(textureSize(screen, 0));
		vec3 blur_result = blur(screen, v_screen_coords, pix_offset);

		if (blur_mode != 1) {
			f_color = vec4(blur_result * (1.0 - v_modulate.a) + (v_modulate.rgb * v_modulate.a), 1.0);
		} else {
			f_color = vec4(blur_result, 1);
		}
	} else {
		f_color = texture(spritesheet, v_texture_coords);
		f_color *= v_modulate;
	}

	if (light_color.a != 0.0 && f_color.a > 0.2) {
		vec2 size = vec2(textureSize(screen, 0));
		float aspect_ratio = size.x / size.y;
		vec3 normal = normalize(texture(normals, v_normal_coords).rgb);
		vec3 position = vec3(v_screen_coords, 0);

		vec3 t_light_pos = light_position;
		t_light_pos.x *= aspect_ratio;
		position.x *= aspect_ratio;

		vec3 light_diff = t_light_pos - position;
		vec3 light_dir = normalize(light_diff);

		float diffuse = max(dot(normal, light_dir), 0.0);
		float shadow = max(dot(normal, -light_dir), 0.0);
		float falloff = 1.0 - (min(dot(light_diff.xy, light_diff.xy), 0.8) / 0.8);

		vec3 shadow_color = -light_color.rgb;

		f_color.rgb = light_color.rgb * diffuse * falloff + f_color.rgb * 0.9 + shadow_color * shadow;
	}


	//f_color = vec4(normal/2. + 0.5, f_color.a);
}
