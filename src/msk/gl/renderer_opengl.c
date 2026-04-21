#include "renderer_opengl.h"
#include "../compute_fit.h"

static void rgl_allocate_render_targets(GL_Renderer *rgl, u32 render_width, u32 render_height);

static void APIENTRY debug_opengl_callback(GLenum source, GLenum type, unsigned int id, GLenum severity, GLsizei length, const char *message, const void *userParam) {
	const char *source_name = "Unknown";
	switch (source)
	{
		case GL_DEBUG_SOURCE_API:             source_name = "API"; break;
		case GL_DEBUG_SOURCE_WINDOW_SYSTEM:   source_name = "Window System"; break;
		case GL_DEBUG_SOURCE_SHADER_COMPILER: source_name = "Shader Compiler"; break;
		case GL_DEBUG_SOURCE_THIRD_PARTY:     source_name = "Third Party"; break;
		case GL_DEBUG_SOURCE_APPLICATION:     source_name = "Application"; break;
		case GL_DEBUG_SOURCE_OTHER:           source_name = "Other"; break;
	}

	const char *type_name = "Unknown";
	switch (type)
	{
		case GL_DEBUG_TYPE_ERROR:               type_name = "Error"; break;
		case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR: type_name = "Deprecated Behaviour"; break;
		case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:  type_name = "Undefined Behaviour"; break; 
		case GL_DEBUG_TYPE_PORTABILITY:         type_name = "Portability"; break;
		case GL_DEBUG_TYPE_PERFORMANCE:         type_name = "Performance"; break;
		case GL_DEBUG_TYPE_MARKER:              type_name = "Marker"; break;
		case GL_DEBUG_TYPE_PUSH_GROUP:          type_name = "Push Group"; break;
		case GL_DEBUG_TYPE_POP_GROUP:           type_name = "Pop Group"; break;
		case GL_DEBUG_TYPE_OTHER:               type_name = "Other"; break;
	}

	const char *severity_name = "Unknown";
	switch (severity)
	{
		case GL_DEBUG_SEVERITY_HIGH:         severity_name =  "high"; break;
		case GL_DEBUG_SEVERITY_MEDIUM:       severity_name =  "medium"; break;
		case GL_DEBUG_SEVERITY_LOW:          severity_name =  "low"; break;
		case GL_DEBUG_SEVERITY_NOTIFICATION: severity_name =  "notification"; break;
	}

	log_trace("OPENGL(%d): %.*s %s -  %s - %s", id, length, message, source_name, type_name, severity_name);
}

static void rgl_init(GL_Renderer *rgl, const OpenGLFuncs *gl, u32 render_width, u32 render_height, u32 msaa_samples) {
	rgl->gl = gl;
	rgl->msaa_samples = msaa_samples;

	#if defined(DEBUG)
	{
		// Try to enable opengl debug messages
		i32 flags = 0; 
		gl->GetIntegerv(GL_CONTEXT_FLAGS, &flags);

		if (flags & GL_CONTEXT_FLAG_DEBUG_BIT && gl->DebugMessageCallback && gl->DebugMessageControl) {
			gl->Enable(GL_DEBUG_OUTPUT);
			gl->Enable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
			gl->DebugMessageCallback(debug_opengl_callback, 0);

		} else {
			log_warn("debug mode, but no debug opengl");
		}
	}
	#endif // defined(DEBUG)

	{ // Load TEX_NOT_FOUND
		#ifdef DEBUG
		static u8 color_tex_not_found[] = { 255, 0, 255, 255 };
		#else
		static u8 color_tex_not_found[] = { 0, 0, 0, 0 };
		#endif

		rgl->textures[TEX_NOT_FOUND] = (GL_Texture) { .size = 1 };
		gl->GenTextures(1, &rgl->textures[TEX_NOT_FOUND].object);
		log_debug("TEX_NOT_FOUND: %u", rgl->textures[TEX_NOT_FOUND].object);
		gl->BindTexture(GL_TEXTURE_2D, rgl->textures[0].object);
		gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		gl->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &color_tex_not_found);
	}

	{ // Load TEX_WHITE
		static u8 color_white[] = { 255, 255, 255, 255 };
		rgl->textures[TEX_WHITE] = (GL_Texture) { .size = 1 };
		gl->GenTextures(1, &rgl->textures[TEX_WHITE].object);
		log_debug("TEX_WHITE: %u", rgl->textures[TEX_WHITE].object);
		gl->BindTexture(GL_TEXTURE_2D, rgl->textures[TEX_WHITE].object);
		gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		gl->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, &color_white);
	}

	{ // Create Framebuffers for screen effects (like blur and crossfade)
		rgl_allocate_render_targets(rgl, render_width, render_height);
		rgl->shader_draw_whole_texture = load_shader(gl, shader_draw_whole_texture);
	}

	gl->GenVertexArrays(1, &rgl->vertex_array);
	gl->BindVertexArray(rgl->vertex_array);

	GL_Vertex *vertex;
	gl->GenBuffers(1, &rgl->vertex_buffer);
	gl->BindBuffer(GL_ARRAY_BUFFER, rgl->vertex_buffer);
	gl->BufferData(GL_ARRAY_BUFFER, sizeof(*vertex) * MAX_VERTICES, NULL, GL_DYNAMIC_DRAW);

	gl->VertexAttribPointer(0, sizeof(vertex->position) / sizeof(f32), GL_FLOAT, false, sizeof(*vertex), (void*)offsetof(type_of(*vertex), position));
	gl->EnableVertexAttribArray(0); 
	gl->VertexAttribPointer(1, sizeof(vertex->modulate) / sizeof(f32), GL_FLOAT, false, sizeof(*vertex), (void*)offsetof(type_of(*vertex), modulate));
	gl->EnableVertexAttribArray(1); 
	gl->VertexAttribPointer(2, sizeof(vertex->texture_coords) / sizeof(f32), GL_FLOAT, false, sizeof(*vertex), (void*)offsetof(type_of(*vertex), texture_coords));
	gl->EnableVertexAttribArray(2); 
	gl->VertexAttribPointer(3, sizeof(vertex->normal_coords) / sizeof(f32), GL_FLOAT, false, sizeof(*vertex), (void*)offsetof(type_of(*vertex), normal_coords));
	gl->EnableVertexAttribArray(3); 

	{
		GL_Shader *s = &rgl->shaders[SHADER_TEXTURE];
		s->spo = load_shader(gl, shader_textured);
		s->transform_loc = gl->GetUniformLocation(s->spo, "transform");
		s->blur_samples_loc = gl->GetUniformLocation(s->spo, "blur_samples");
		s->blur_mode_loc = gl->GetUniformLocation(s->spo, "blur_mode");
		s->screen_loc = gl->GetUniformLocation(s->spo, "screen");
		s->normals_loc = gl->GetUniformLocation(s->spo, "normals");
		s->light_color_loc = gl->GetUniformLocation(s->spo, "light_color");
		s->light_position_loc = gl->GetUniformLocation(s->spo, "light_position");
	}
	{
		GL_Shader *s = &rgl->shaders[SHADER_TEXT];
		s->spo = load_shader(gl, shader_text_debug);
		s->transform_loc = gl->GetUniformLocation(s->spo, "transform");
		s->blur_samples_loc = gl->GetUniformLocation(s->spo, "blur_samples");
		s->blur_mode_loc = gl->GetUniformLocation(s->spo, "blur_mode");
		s->screen_loc = gl->GetUniformLocation(s->spo, "screen");
		s->normals_loc = gl->GetUniformLocation(s->spo, "normals");
		s->light_color_loc = gl->GetUniformLocation(s->spo, "light_color");
		s->light_position_loc = gl->GetUniformLocation(s->spo, "light_position");
	}

	static u16 indexes[6 * MAX_QUADS];
	for (u32 i = 0; i < MAX_QUADS; i++) {
		indexes[i * 6 + 0] = i * 4 + 0;
		indexes[i * 6 + 1] = i * 4 + 1;
		indexes[i * 6 + 2] = i * 4 + 2;
		indexes[i * 6 + 3] = i * 4 + 2;
		indexes[i * 6 + 4] = i * 4 + 3;
		indexes[i * 6 + 5] = i * 4 + 0;

		if (i) {
			Assert(indexes[i * 6] > indexes[(i - 1) * 6] && "ebo overflow");
		}
	}

	gl->GenBuffers(1, &rgl->element_buffer);
	gl->BindBuffer(GL_ELEMENT_ARRAY_BUFFER, rgl->element_buffer);
	gl->BufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indexes), indexes, GL_STATIC_DRAW);
}

static void rgl_allocate_render_targets(GL_Renderer *rgl, u32 render_width, u32 render_height) {
	const OpenGLFuncs *gl = rgl->gl;

	log_debug("rgl_allocate_render_targets(%u, %u)", render_width, render_height);

	bool force_depth_renderbuffer = true;

	// Prepare writing
	if (!rgl->w_framebuffer) {
		gl->GenFramebuffers(1, &rgl->w_framebuffer);
	}
	gl->BindFramebuffer(GL_FRAMEBUFFER, rgl->w_framebuffer);

	// Create color components
	if (!rgl->w_renderbuffers[0]) {
		gl->GenRenderbuffers(ArrayLen(rgl->w_renderbuffers), rgl->w_renderbuffers);
	}
	for (u32 i = 0; i < ArrayLen(rgl->w_renderbuffers); i++) {
		object_gl w_renderbuffer = rgl->w_renderbuffers[i];

		gl->BindRenderbuffer(GL_RENDERBUFFER, w_renderbuffer);
		gl->RenderbufferStorageMultisample(GL_RENDERBUFFER, rgl->msaa_samples, i == 0 ? GL_RGB8 : GL_RGBA8, render_width, render_height);
	}
	gl->FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rgl->w_renderbuffers[0]);

	u32 fb_status = gl->CheckFramebufferStatus(GL_FRAMEBUFFER);
	if (force_depth_renderbuffer || fb_status != GL_FRAMEBUFFER_COMPLETE) {
		// If incomplete, tries attaching a depth component
		if (!rgl->w_depth_renderbuffer) {
			gl->GenRenderbuffers(1, &rgl->w_depth_renderbuffer);
		}
		gl->BindRenderbuffer(GL_RENDERBUFFER, rgl->w_depth_renderbuffer);
		gl->RenderbufferStorageMultisample(GL_RENDERBUFFER, rgl->msaa_samples, GL_DEPTH_COMPONENT16, render_width, render_height);
		gl->FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rgl->w_depth_renderbuffer);

		u32 fb_status = gl->CheckFramebufferStatus(GL_FRAMEBUFFER);
		if (fb_status != GL_FRAMEBUFFER_COMPLETE) {
			log_error("w_framebuffer incomplete: %X", fb_status);
		}
	}

	// Prepare reading sources
	if (!rgl->r_framebuffer) {
		gl->GenFramebuffers(1, &rgl->r_framebuffer);
	}
	gl->BindFramebuffer(GL_FRAMEBUFFER, rgl->r_framebuffer);

	if (!rgl->r_screen_textures[0]) {
		gl->GenTextures(ArrayLen(rgl->r_screen_textures), rgl->r_screen_textures);
	}
	for (u32 i = 0; i < ArrayLen(rgl->r_screen_textures); i++) {
		object_gl r_screen_texture = rgl->r_screen_textures[i];
		log_debug("r_screen_texture: %u", r_screen_texture);

		gl->BindTexture(GL_TEXTURE_2D, r_screen_texture);
		gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		gl->TexImage2D(GL_TEXTURE_2D, 0, i == 0 ? GL_RGB : GL_RGBA, render_width, render_height, 0, i == 0 ? GL_RGB : GL_RGBA, GL_UNSIGNED_BYTE, NULL);

		if (i > 0) {
			// put in general textures as well
			rgl->textures[tex_from_render_group(i)] = (GL_Texture){
				.object = r_screen_texture,
				.size = {render_width, render_height},
			};
		}
	}
	gl->FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rgl->r_screen_textures[0], 0);

	fb_status = gl->CheckFramebufferStatus(GL_FRAMEBUFFER);
	if (force_depth_renderbuffer || fb_status != GL_FRAMEBUFFER_COMPLETE) {
		if (!rgl->r_depth_renderbuffer) {
			gl->GenRenderbuffers(1, &rgl->r_depth_renderbuffer);
		}
		gl->BindRenderbuffer(GL_RENDERBUFFER, rgl->r_depth_renderbuffer);
		gl->RenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, render_width, render_height);
		gl->FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rgl->r_depth_renderbuffer);

		fb_status = gl->CheckFramebufferStatus(GL_FRAMEBUFFER);
		if (fb_status != GL_FRAMEBUFFER_COMPLETE) {
			log_error("r_framebuffer incomplete: %X", fb_status);
		}
	}


	rgl->render_width = render_width;
	rgl->render_height = render_height;
}


static void rgl_set_spritesheet(GL_Renderer *rgl, AssetSpritesheet ss, object_gl obj, u32 w, u32 h, u8 *data) {
	const OpenGLFuncs *gl = rgl->gl;
	Assert(data || obj);
	if (data) {
		log_debug("rgl_set_spritesheet: %s -> %ux%u", asset_spritesheet_names[ss], w, h);
	} else {
		log_debug("rgl_set_spritesheet: %s -> obj %u", asset_spritesheet_names[ss], obj);
	}

	GL_Texture *tex = &rgl->textures[tex_from_ss(ss)];

	if (!obj) {
		gl->GenTextures(1, &obj);
	}

	gl->BindTexture(GL_TEXTURE_2D, obj);

	if (data) {
		gl->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
	}

	gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	gl->GenerateMipmap(GL_TEXTURE_2D);

	if (tex->object) {
		gl->DeleteTextures(1, &tex->object);
	}

	*tex = (GL_Texture) {
		.object = obj,
		.size = {w, h},
	};
}

static void rgl_set_font(GL_Renderer *rgl, AssetFont font, object_gl obj, u32 w, u32 h, u8 *data) {
	if (font == FONT_DEBUG && !data) return; // Cannot remove FONT_DEBUG
	Assert(data || obj);
	if (data) {
		log_debug("rgl_set_font: %s -> %ux%u", asset_font_name[font], w, h);
	} else {
		log_debug("rgl_set_font: %s -> obj %u", asset_font_name[font], obj);
	}

	const OpenGLFuncs *gl = rgl->gl;

	GL_Texture *tex = &rgl->textures[tex_from_font(font)];

	if (!obj) {
		gl->GenTextures(1, &obj);
	}

	gl->BindTexture(GL_TEXTURE_2D, obj);

	if (data) {
		gl->TexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, data);
	}

	gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	gl->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	gl->GenerateMipmap(GL_TEXTURE_2D);

	if (tex->object) {
		gl->DeleteTextures(1, &tex->object);
	}

	*tex = (GL_Texture) {
		.object = obj,
		.size = {w, h},
	};
}

static void rgl_draw_whole_texture(GL_Renderer *rgl, object_gl texture) {
	const OpenGLFuncs *gl = rgl->gl;

	GL_Vertex vertices[4] = {
		{ .position = {-1, -1}, .texture_coords = {0, 1} },
		{ .position = {1, -1}, .texture_coords = {1, 1} },
		{ .position = {1, 1}, .texture_coords = {1, 0} },
		{ .position = {-1, 1}, .texture_coords = {0, 0} },
	};

	gl->UseProgram(rgl->shader_draw_whole_texture);

	gl->BindTexture(GL_TEXTURE_2D, texture);
	gl->BufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
	gl->DrawElements(GL_TRIANGLES, (ArrayLen(vertices) / 4) * 6, GL_UNSIGNED_SHORT, 0);

	log_trace("rgl_draw_whole_texture(%2d)", rgl->debug_draw_calls);
	rgl->debug_draw_calls++;
}

static void rgl_update_read_framebuffer_rect(GL_Renderer *rgl, i32 x0, i32 y0, i32 x1, i32 y1) {
	const OpenGLFuncs *gl = rgl->gl;

	gl->BindFramebuffer(GL_READ_FRAMEBUFFER, rgl->w_framebuffer);
	gl->BindFramebuffer(GL_DRAW_FRAMEBUFFER, rgl->r_framebuffer);
	gl->BlitFramebuffer(
		x0, y0, x1, y1, // src
		x0, y0, x1, y1, // dest
		GL_COLOR_BUFFER_BIT,
		GL_NEAREST
	);
	gl->BindFramebuffer(GL_FRAMEBUFFER, rgl->w_framebuffer);
	log_trace("rgl_resolve_multisampling()");
}

static void rgl_update_read_framebuffer(GL_Renderer *rgl) {
	rgl_update_read_framebuffer_rect(rgl, 0, 0, rgl->render_width, rgl->render_height);
}

static void rgl_set_current_render_group(GL_Renderer *rgl, u32 render_group) {
	const OpenGLFuncs *gl = rgl->gl;
	if (render_group == 0 || render_group == 1) {
		rgl->current_render_group = render_group;

		gl->BindFramebuffer(GL_FRAMEBUFFER, rgl->r_framebuffer);
		gl->FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rgl->r_screen_textures[rgl->current_render_group], 0);

		gl->BindFramebuffer(GL_FRAMEBUFFER, rgl->w_framebuffer);
		gl->FramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rgl->w_renderbuffers[rgl->current_render_group]);

		// Let shaders access screen texture so far by texture slot 1
		gl->ActiveTexture(GL_TEXTURE1);
		gl->BindTexture(GL_TEXTURE_2D, rgl->r_screen_textures[rgl->current_render_group]);
		gl->ActiveTexture(GL_TEXTURE0);

		log_trace("render_group: %u", rgl->current_render_group);
	} else {
		log_trace("bad render_group %u", render_group);
	}
}

static void rgl_draw(GL_Renderer *rgl, texture_idx texture, texture_idx normals, shader_idx shader) {
	const OpenGLFuncs *gl = rgl->gl;
	GL_Texture *tex = &rgl->textures[texture];
	GL_Texture *tex_normal = &rgl->textures[normals];
	GL_Shader *s = &rgl->shaders[shader];
	if (!tex->object) {
		tex = &rgl->textures[TEX_NOT_FOUND];
	}

	gl->UseProgram(s->spo);
	gl->UniformMatrix3fv(s->transform_loc, 1, false, (f32*)&rgl->transform);
	if (s->blur_samples_loc != -1) gl->Uniform1i(s->blur_samples_loc, rgl->blur_samples);
	if (s->screen_loc != -1) gl->Uniform1i(s->screen_loc, 1);
	if (s->normals_loc != -1) gl->Uniform1i(s->normals_loc, 2);
	if (s->light_position_loc != -1) gl->Uniform3f(s->light_position_loc, rgl->light_position.x, rgl->light_position.y, rgl->light_position.z);
	if (s->light_color_loc != -1) gl->Uniform4f(s->light_color_loc, rgl->light_color.r, rgl->light_color.g, rgl->light_color.b, rgl->light_color.a);

	// Let shaders access nomral texture so far by texture slot 2
	gl->ActiveTexture(GL_TEXTURE2);
	gl->BindTexture(GL_TEXTURE_2D, tex_normal->object);

	gl->ActiveTexture(GL_TEXTURE0);
	gl->BindTexture(GL_TEXTURE_2D, tex->object);
	gl->BufferSubData(GL_ARRAY_BUFFER, 0, rgl->vertex_count * sizeof(*rgl->vertices), rgl->vertices);

	if (rgl->blur_samples && s->blur_mode_loc != -1 && s->screen_loc != -1) {
		// Find dirty quad
		vec2 aa = rgl->vertices[0].position.xy;
		vec2 bb = rgl->vertices[0].position.xy;
		for (u32 i = 1; i < rgl->vertex_count; i++) {
			GL_Vertex v = rgl->vertices[i];
			if (v.position.x < aa.x) {
				aa.x = v.position.x;
			}
			if (v.position.y < aa.y) {
				aa.y = v.position.y;
			}
			if (v.position.x > bb.x) {
				bb.x = v.position.x;
			}
			if (v.position.y > bb.y) {
				bb.y = v.position.y;
			}
		}
		aa = (vec3_mat3x1(rgl->transform * mat3x1_n(aa.x, aa.y, 1)).xy+1) /2;
		bb = (vec3_mat3x1(rgl->transform * mat3x1_n(bb.x, bb.y, 1)).xy+1) /2;

		vec2 render_res = vec2_n(rgl->render_width, rgl->render_height);
		aa *= render_res;
		bb *= render_res;

		rgl_update_read_framebuffer_rect(rgl, aa.x, aa.y-rgl->blur_samples, bb.x, bb.y+rgl->blur_samples);

		// First blur pass
		gl->Uniform1i(s->blur_mode_loc, 1);
		gl->DrawElements(GL_TRIANGLES, (rgl->vertex_count / 4) * 6, GL_UNSIGNED_SHORT, 0);

		log_trace("rgl_draw(%2d) blur first pass. samples: %u", rgl->debug_draw_calls, rgl->blur_samples);
		rgl->debug_draw_calls++;

		rgl_update_read_framebuffer_rect(rgl, aa.x-rgl->blur_samples, aa.y, bb.x+rgl->blur_samples, bb.y);

		gl->UseProgram(s->spo);
		gl->BindTexture(GL_TEXTURE_2D, tex->object);
		gl->Uniform1i(s->blur_mode_loc, 2);
	}

	gl->DrawElements(GL_TRIANGLES, (rgl->vertex_count / 4) * 6, GL_UNSIGNED_SHORT, 0);

	log_trace("rgl_draw(%2d) %-15s %-20s %-20s vertex_count: %d blur: %u", rgl->debug_draw_calls, shader_name[shader], texture_name[texture], texture_name[normals], rgl->vertex_count, rgl->blur_samples);
	tex->used = true;
	rgl->debug_draw_calls++;
	rgl->vertex_count = 0;
}

GAME_API_EXPORT
void rgl_render_frame(
	const OpenGLFuncs *gl,
	GL_Renderer *rgl,
	const GL_TextureStates *tex_states,
	const Renderer *r,
	Logger *logger,
	Recti viewport,
	u32 msaa_samples
) {
	msk_logger = logger;
	gl->Disable(GL_DEPTH_TEST);

	if (!rgl->gl) {
		rgl_init(rgl, gl, viewport.w, viewport.h, msaa_samples);
		rgl_set_font(rgl, FONT_DEBUG, 0, _data_font_debug_texture_size, _data_font_debug_texture_size, _data_font_debug_texture);
	}

	if (viewport.w == rgl->last_viewport_width && viewport.h == rgl->last_viewport_height) {
		rgl->same_viewport_size_count++;
	} else {
		rgl->same_viewport_size_count = 0;
	}

	if (msaa_samples != rgl->msaa_samples || ((viewport.w != rgl->render_width || viewport.h != rgl->render_height) && rgl->same_viewport_size_count >= 20)) {
		rgl->msaa_samples = msaa_samples;
		rgl_allocate_render_targets(rgl, viewport.w, viewport.h);
	}

	rgl->debug_draw_calls = 0;

	for (texture_idx tex = 3; tex < TEX_COUNT; tex++) {
		const GL_TextureState *load = &tex_states->textures[tex];
		bool has_data = load->data;
		bool has_obj = load->obj;
		bool already_loaded = rgl->textures[tex].object;

		if ((has_data || has_obj) && !already_loaded) {
			if (tex_is_font(tex)) {
				rgl_set_font(rgl, tex_to_font(tex), load->obj, load->w, load->h, load->data);
			} else if (tex_is_ss(tex)) {
				rgl_set_spritesheet(rgl, tex_to_ss(tex), load->obj, load->w, load->h, load->data);
			}
		}
		rgl->textures[tex].used = false;
	}

	// Reset all uniforms
	rgl->blur_samples = 0;
	rgl->light_position = 0;
	rgl->light_color = 0;
	rgl->transform = mat3_identity();

	// put in more understandable coordinate system
	// top-left     = (0, 0)
	// bottom-right = (1, 1)
	rgl->transform *= mat3_n(
		2, 0, -1,
		0, 2, -1,
		0, 0,  1
	);

	// scale to desired dimensions
	// top-left     = (0, 0)
	// bottom-right = (width, height)
	rgl->transform *= mat3_n(
		1. / r->width, 0, 0,
		0, 1. / r->height, 0,
		0, 0, 1
	);

	log_trace("rgl_render_frame() resolution: %ux%u, viewport: %ux%u, render_commands: %u", rgl->render_width, rgl->render_height, viewport.w, viewport.h, r->command_count);

	rgl_set_current_render_group(rgl, 0);

	gl->Viewport(0, 0, rgl->render_width, rgl->render_height);

	gl->BindVertexArray(rgl->vertex_array);
	gl->BindBuffer(GL_ARRAY_BUFFER, rgl->vertex_buffer);
	gl->BindBuffer(GL_ELEMENT_ARRAY_BUFFER, rgl->element_buffer);

	gl->Enable(GL_BLEND);
	gl->BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	gl->ClearColor(0,0,0,0);
	gl->Clear(GL_COLOR_BUFFER_BIT);

	texture_idx current_texture = TEX_NOT_FOUND;
	texture_idx current_normal_texture = TEX_NOT_FOUND;
	shader_idx current_shader = SHADER_TEXTURE;
	for (i32 i = 0; i < r->command_count; i++) {
		const RenderCommand *command = &r->commands[i];

		if (command->type == R_CMD_SET_BLUR) {
			const RenderCommandSetBlur *cmd = &command->set_blur;

			if (rgl->vertex_count) {
				rgl_draw(rgl, current_texture, current_normal_texture, current_shader);
			}

			rgl->blur_samples = cmd->blur_samples * rgl->render_width / 1000.;
			if (rgl->blur_samples <= 1) {
				rgl->blur_samples = 0;
			}

		} else if (command->type == R_CMD_SET_BLEND_FUNC) {
			const RenderCommandSetBlendFunc *cmd = &command->set_blend_func;

			if (rgl->vertex_count) {
				rgl_draw(rgl, current_texture, current_normal_texture, current_shader);
			}

			const i32 blend_factor_lookup[BF_COUNT] = {
				[BF_SRC_ALPHA] = GL_SRC_ALPHA,
				[BF_ONE_MINUS_SRC_ALPHA] = GL_ONE_MINUS_SRC_ALPHA,
				[BF_ONE] = GL_ONE,
			};

			gl->BlendFunc(blend_factor_lookup[cmd->source], blend_factor_lookup[cmd->destination]);

		} else if (command->type == R_CMD_SET_LIGHT) {
			const RenderCommandSetLight *cmd = &command->set_light;

			if (rgl->vertex_count) {
				rgl_draw(rgl, current_texture, current_normal_texture, current_shader);
			}
			rgl->light_position = cmd->position;
			rgl->light_position.y = r->height - rgl->light_position.y;
			rgl->light_position.xy *= vec2_n(1. / r->width, 1. / r->height);
			rgl->light_color = cmd->color;

			log_trace("set_light position: {%f, %f, %f} color: {%.2f, %.2f, %.2f, %.2f}",
				 rgl->light_position.x, rgl->light_position.y, rgl->light_position.z,
				 rgl->light_color.r, rgl->light_color.g, rgl->light_color.b, rgl->light_color.a
			 );
		} else if (command->type == R_CMD_PUSH_GROUP) {
			if (rgl->vertex_count) {
				rgl_draw(rgl, current_texture, current_normal_texture, current_shader);
			}
			rgl_set_current_render_group(rgl, rgl->current_render_group + 1);

			gl->ClearColor(0,0,0,0);
			gl->Clear(GL_COLOR_BUFFER_BIT);

		} else if (command->type == R_CMD_POP_GROUP ) {
			if (rgl->vertex_count) {
				rgl_draw(rgl, current_texture, current_normal_texture, current_shader);
			}

			rgl_update_read_framebuffer(rgl);
			rgl_set_current_render_group(rgl, rgl->current_render_group - 1);

		} else if (command->type == R_CMD_QUAD) {
			const RenderCommandQuad *cmd = &command->quad;

			if (rgl->vertex_count && (cmd->texture != current_texture || cmd->shader != current_shader || cmd->normal != current_normal_texture)) {
				rgl_draw(rgl, current_texture, current_normal_texture, current_shader);
			}

			current_texture = cmd->texture;
			current_normal_texture = cmd->normal;
			current_shader = cmd->shader;

			vec2 v1 = -cmd->origin;
			vec2 v2 = v1;
			vec2 v3 = v1;
			vec2 v4 = v1;

			v2.x += cmd->size.x;
			v3 += cmd->size;
			v4.y += cmd->size.y;

			if (cmd->rotation) {
				mat2 rotation = mat2_n(
					cos(cmd->rotation), -sin(cmd->rotation),
					sin(cmd->rotation), cos(cmd->rotation)
				);

				v1 = vec2_mat2x1(rotation * mat2x1_vec2(v1));
				v2 = vec2_mat2x1(rotation * mat2x1_vec2(v2));
				v3 = vec2_mat2x1(rotation * mat2x1_vec2(v3));
				v4 = vec2_mat2x1(rotation * mat2x1_vec2(v4));
			}

			v1 += cmd->coords;
			v2 += cmd->coords;
			v3 += cmd->coords;
			v4 += cmd->coords;

			rgl->vertices[rgl->vertex_count++] = (GL_Vertex){ .modulate = cmd->modulate, .position = v1, .texture_coords = cmd->tex_coords, .normal_coords = cmd->tex_normal_coords};
			rgl->vertices[rgl->vertex_count++] = (GL_Vertex){ .modulate = cmd->modulate, .position = v2, .texture_coords = cmd->tex_coords+vec2_n(cmd->tex_size.x, 0), .normal_coords = cmd->tex_normal_coords+vec2_n(cmd->tex_normal_size.x, 0)};
			rgl->vertices[rgl->vertex_count++] = (GL_Vertex){ .modulate = cmd->modulate, .position = v3, .texture_coords = cmd->tex_coords+cmd->tex_size, .normal_coords = cmd->tex_normal_coords+cmd->tex_normal_size};
			rgl->vertices[rgl->vertex_count++] = (GL_Vertex){ .modulate = cmd->modulate, .position = v4, .texture_coords = cmd->tex_coords+vec2_n(0, cmd->tex_size.y), .normal_coords = cmd->tex_normal_coords+vec2_n(0, cmd->tex_normal_size.y)};
		} else {
			log_trace("unknown render command type: %d", command->type);
		}
	}

	if (rgl->vertex_count) {
		rgl_draw(rgl, current_texture, current_normal_texture, current_shader);
	}

	rgl_set_current_render_group(rgl, 0);
	rgl_update_read_framebuffer(rgl);

	// Render screen to screen
	gl->BindFramebuffer(GL_FRAMEBUFFER, 0);
	gl->ClearColor(0, 0, 0, 1);
	gl->Clear(GL_COLOR_BUFFER_BIT);

	gl->Viewport(viewport.x, viewport.y, viewport.w, viewport.h);

	rgl_draw_whole_texture(rgl, rgl->r_screen_textures[0]);

	log_trace("rgl_render_frame() finished with %d draw calls", rgl->debug_draw_calls);

	rgl->last_viewport_width = viewport.w;
	rgl->last_viewport_height = viewport.h;
}

static Func_rgl_render_frame *_assert_type_rgl_render_frame = rgl_render_frame;
