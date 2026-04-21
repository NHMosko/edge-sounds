// @vert
#version 330 core
layout (location = 0) in vec2 position;
layout (location = 2) in vec2 coords;

out vec2 v_coords;

void main() {
	gl_Position = vec4(position, 0.0, 1.0);
	v_coords = coords;
}

// @frag
#version 330 core
precision mediump float;

in vec2 v_coords;

uniform sampler2D screen;

out vec4 f_color;

void main() {
	f_color = texture(screen, v_coords);
}
