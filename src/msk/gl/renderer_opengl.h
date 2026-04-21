#ifndef RENDERER_OPENGL_H
#define RENDERER_OPENGL_H

#include "../defines.h"
#include "../renderer.h"
#include "../compute_fit.h"
#include "gl.h"
#include "shader_opengl.h"
#include "_data_shader_pack.gen.h"

#define MAX_QUADS MAX_COMMANDS
#define MAX_VERTICES 4 * MAX_QUADS

typedef struct {
	object_gl spo;
	object_gl transform_loc;
	object_gl blur_samples_loc;
	object_gl blur_mode_loc;
	object_gl screen_loc;
	object_gl normals_loc;
	object_gl light_position_loc;
	object_gl light_color_loc;
} GL_Shader;

typedef struct {
	bool used;
	vec2 size;
	object_gl object;
} GL_Texture;

typedef struct {
	vec2 position;
	vec4 modulate;
	vec2 texture_coords;
	vec2 normal_coords;
} GL_Vertex;

typedef struct {
	const OpenGLFuncs *gl;
	u32 msaa_samples;

	u32 render_width, render_height;
	u32 last_viewport_width, last_viewport_height;
	u32 same_viewport_size_count;

	object_gl vertex_array;
	object_gl vertex_buffer;
	object_gl element_buffer;

	object_gl w_framebuffer;
	object_gl w_renderbuffers[1 + TEX_RENDER_GROUP_COUNT];
	object_gl w_depth_renderbuffer;

	object_gl r_framebuffer;
	object_gl r_screen_textures[1 + TEX_RENDER_GROUP_COUNT];
	object_gl r_depth_renderbuffer;

	u32 current_render_group;

	object_gl shader_draw_whole_texture;

	u32 blur_samples;
	vec3 light_position;
	vec4 light_color;
	mat3 transform;

	u32 debug_draw_calls;

	GL_Texture textures[TEX_COUNT];
	GL_Shader shaders[SHADER_COUNT];

	u32 vertex_count;
	GL_Vertex vertices[MAX_VERTICES];
} GL_Renderer;

typedef struct {
	object_gl obj; // either pre-load into object
	u32 w, h; // or gimme the raw data
	u8 *data;
} GL_TextureState;

typedef union {
	struct {
		GL_TextureState _base[2]; // Not found and White
		GL_TextureState fonts[FONT_COUNT];
		GL_TextureState spritesheets[A_SS_COUNT];
	} by_category;

	GL_TextureState textures[TEX_COUNT];
} GL_TextureStates;

typedef void Func_rgl_render_frame(const OpenGLFuncs *gl, GL_Renderer *rgl, const GL_TextureStates *tex_loader, const Renderer *r, Logger *logger, Recti viewport, u32 msaa_samples);

#endif // RENDERER_OPENGL_H
