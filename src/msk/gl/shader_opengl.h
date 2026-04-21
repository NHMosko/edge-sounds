#ifndef MSK_SHADER_OPENGL_H
#define MSK_SHADER_OPENGL_H

#include "../defines.h"
#include "../globals.h"
#include "gl.h"

typedef struct {
	const char *vertex;
	i32 vertex_len;
	const char *fragment;
	i32 fragment_len;
} ShaderSource;

static object_gl load_shader(const OpenGLFuncs *gl, ShaderSource source) {
	object_gl vertex_shader;
	{ // Compile vertex shader
		vertex_shader = gl->CreateShader(GL_VERTEX_SHADER);
		gl->ShaderSource(vertex_shader, 1, &source.vertex, &source.vertex_len);
		gl->CompileShader(vertex_shader);

		i32 success; 
		gl->GetShaderiv(vertex_shader, GL_COMPILE_STATUS, &success);
		if (!success) {
			char log[512] = {0};
			i32 log_length = 0;
			gl->GetShaderInfoLog(vertex_shader, ArrayLen(log), &log_length, log);
			log_error("vertex_shader failed: %*s", log_length, log);
			TODO_HandleError("vertex shader failed to compile");
		}
	}

	object_gl fragment_shader;
	{ // Compile fragment shader
		fragment_shader = gl->CreateShader(GL_FRAGMENT_SHADER);
		gl->ShaderSource(fragment_shader, 1, &source.fragment, &source.fragment_len);
		gl->CompileShader(fragment_shader);

		i32 success; 
		gl->GetShaderiv(fragment_shader, GL_COMPILE_STATUS, &success);
		if (!success) {
			char log[512] = {0};
			i32 log_length = 0;
			gl->GetShaderInfoLog(fragment_shader, ArrayLen(log), &log_length, log);
			log_error("fragment_shader failed: %*s", log_length, log);
			TODO_HandleError("fragment shader failed to compile");
		}
	}

	object_gl shader_program = gl->CreateProgram();
	gl->AttachShader(shader_program, vertex_shader);
	gl->AttachShader(shader_program, fragment_shader);
	gl->LinkProgram(shader_program);

	int success;
	gl->GetProgramiv(shader_program, GL_LINK_STATUS, &success);
	if (!success) {
		char log[512] = {0};
		i32 log_length = 0;
		gl->GetProgramInfoLog(shader_program, ArrayLen(log), &log_length, log);
		log_error("program failed to link: %*s", log_length, log);
		TODO_HandleError("program failed to link");
	}

	gl->DeleteShader(vertex_shader);
	gl->DeleteShader(fragment_shader);

	return shader_program;
}

#endif // MSK_SHADER_OPENGL_H
