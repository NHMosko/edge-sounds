// @vert
#version 330 core
layout (location = 0) in vec2 position;
layout (location = 1) in vec4 color;
layout (location = 2) in vec2 texture_coords;

uniform mat3 transform;

out vec4 v_color;
out vec2 v_texture_coords;

void main() {
	vec3 position = transform * vec3(position, 1);
	gl_Position = vec4(position, 1.0);
	v_color = color;
	v_texture_coords = texture_coords;
}

// @frag
#version 330 core
precision mediump float;

in vec4 v_color;
in vec2 v_texture_coords;

uniform sampler2D rune_atlas;

out vec4 f_color;

void main() {
	float alpha = texture(rune_atlas, v_texture_coords).r;
	f_color = vec4(v_color.rgb, v_color.a * alpha);
}
