#ifndef RENDERER_H
#define RENDERER_H

#include "defines.h"
#include "math.h"
#include "globals.h"
#include "font.h"
#include "utf8.h"
#include "assets.h"
#include "textures.h"
#include "asset_loader.h"
#include "_data_font_debug.gen.h"

#define MAX_COMMANDS 8192

typedef enum {
	SHADER_TEXTURE = 0,
	SHADER_TEXT,
	SHADER_COUNT,
} shader_idx;

const char *shader_name[] = {
	[SHADER_TEXTURE] = "SHADER_TEXTURE",
	[SHADER_TEXT] = "SHADER_TEXT",
};

typedef enum {
	R_CMD_NONE,
	R_CMD_SET_BLUR,
	R_CMD_SET_BLEND_FUNC,
	R_CMD_SET_LIGHT,
	R_CMD_PUSH_GROUP,
	R_CMD_POP_GROUP,
	R_CMD_QUAD,
} RenderCommandType;

typedef enum {
	BF_SRC_ALPHA,
	BF_ONE_MINUS_SRC_ALPHA,
	BF_ONE,
	BF_COUNT
} BlendFactor;

typedef struct {
	RenderCommandType type;
} RenderCommandBase;

typedef struct {
	RenderCommandBase base;
	u32 blur_samples;
} RenderCommandSetBlur;

typedef struct {
	RenderCommandBase base;
	BlendFactor source;
	BlendFactor destination;
} RenderCommandSetBlendFunc;

typedef struct {
	RenderCommandBase base;
} RenderCommandPushGroup;

typedef struct {
	RenderCommandBase base;
} RenderCommandPopGroup;

typedef struct {
	RenderCommandBase base;
	vec3 position;
	vec4 color;
} RenderCommandSetLight;

typedef struct {
	RenderCommandBase base;
	texture_idx texture;
	texture_idx normal;
	shader_idx shader;
	vec2 coords;
	vec2 size;
	vec4 modulate;
	vec2 tex_normal_coords;
	vec2 tex_normal_size;
	vec2 tex_coords;
	vec2 tex_size;
	vec2 origin;
	f32 rotation;
} RenderCommandQuad;

typedef union {
	RenderCommandType type;
	RenderCommandBase base;
	RenderCommandQuad quad;
	RenderCommandSetBlur set_blur;
	RenderCommandSetBlendFunc set_blend_func;
	RenderCommandSetLight set_light;
	RenderCommandPushGroup push_group;
	RenderCommandPopGroup pop_group;
} RenderCommand;

typedef struct {
	bool debug_already_warned_too_many_render_commands;
	AssetLoader *loader;

	u32 width;
	u32 height;

	u32 render_group_level;

	u32 command_count;
	RenderCommand commands[MAX_COMMANDS];
} Renderer;

static void r_reset(Renderer *r, AssetLoader *loader, u32 width, u32 height) {
	r->debug_already_warned_too_many_render_commands = false;
	r->command_count = 0;
	r->width = width;
	r->height = height;
	r->render_group_level = 0;
	r->loader = loader;
}

static void r_cmd_push(Renderer *r, RenderCommand cmd) {
	if (r->command_count == MAX_COMMANDS) {
		if (!r->debug_already_warned_too_many_render_commands) {
			log_error("r_cmd_push: too many render commands");
			r->debug_already_warned_too_many_render_commands = true;
		}
		return;
	}
	r->commands[r->command_count++] = cmd;
}

static void r_set_blur(Renderer *r, u32 blur_samples) {
	r_cmd_push(r, (RenderCommand){ .set_blur = {
		.base.type = R_CMD_SET_BLUR,
		.blur_samples = blur_samples,
	}});
}

static void r_set_blend_func(Renderer *r, BlendFactor source, BlendFactor destination) {
	r_cmd_push(r, (RenderCommand){ .set_blend_func = {
		.base.type = R_CMD_SET_BLEND_FUNC,
		.source = source,
		.destination = destination,
	}});
}

static void r_set_light(Renderer *r, vec3 position, vec4 color) {
	r_cmd_push(r, (RenderCommand){ .set_light = {
		.base.type = R_CMD_SET_LIGHT,
		.position = position,
		.color = color,
	}});
}

static void r_push_group(Renderer *r) {
	r->render_group_level++;
	if (r->render_group_level > 1) {
		log_error("r_push_group: too many groups %u", r->render_group_level);
	}

	r_cmd_push(r, (RenderCommand){ .push_group = {
		.base.type = R_CMD_PUSH_GROUP,
	}});
}

static texture_idx r_pop_group(Renderer *r) {
	if (r->render_group_level == 0) {
		log_error("r_pop_group: more pops than pushes");
		return TEX_NOT_FOUND;
	}

	r_cmd_push(r, (RenderCommand){ .pop_group = {
		.base.type = R_CMD_POP_GROUP,
	}});
	return tex_from_render_group(r->render_group_level--);
}

static void r_cmd_push_quad(Renderer *r, RenderCommandQuad cmd) {
	cmd.base.type = R_CMD_QUAD;
	if (r->loader) {
		load_texture(r->loader, cmd.texture);
		load_texture(r->loader, cmd.normal);
	}
	r_cmd_push(r, (RenderCommand){ .quad = cmd });
}

static void r_quad(Renderer *r, vec2 coords, vec2 size, vec4 color) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = TEX_WHITE,
		.coords = coords,
		.size = size,
		.modulate = color,
		.tex_coords = {0, 0},
		.tex_size = {1, 1},
		.shader = SHADER_TEXTURE,
	});
}

static void r_group(Renderer *r, texture_idx group_texture, vec4 modulate) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = group_texture,
		.coords = 0,
		.size = vec2_n(r->width, r->height),
		.modulate = modulate,
		.tex_coords = {0, 0},
		.tex_size = {1, 1},
		.shader = SHADER_TEXTURE,
	});
}

static void r_group_scale(Renderer *r, texture_idx group_texture, vec4 modulate, vec2 origin, vec2 scale) {
	vec2 size = vec2_n(r->width, r->height);
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = group_texture,
		.coords = origin,
		.origin = origin*scale,
		.size = size * scale,
		.modulate = modulate,
		.tex_coords = {0, 0},
		.tex_size = {1, 1},
		.shader = SHADER_TEXTURE,
	});
}

static void r_quad_origin(Renderer *r, vec2 coords, vec2 size, vec4 color, vec2 origin) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = TEX_WHITE,
		.coords = coords,
		.size = size,
		.modulate = color,
		.tex_coords = {0, 0},
		.tex_size = {1, 1},
		.shader = SHADER_TEXTURE,
		.origin = origin,
	});
}

static void r_quad_rot(Renderer *r, vec2 top_left, vec2 size, vec4 color, vec2 origin, f32 rotation) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = TEX_WHITE,
		.coords = top_left,
		.size = size,
		.modulate = color,
		.tex_coords = {0, 0},
		.tex_size = {1, 1},
		.shader = SHADER_TEXTURE,
		.origin = origin,
		.rotation = rotation,
	});
}

static void r_sprite(Renderer *r, RenderSprite sp, vec2 coords, vec2 pix_size) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = tex_from_ss(sp.spritesheet),
		.coords = coords,
		.size = sp.pix_size * pix_size,
		.modulate = 1,
		.tex_coords = sp.coords,
		.tex_size = sp.size,
		.shader = SHADER_TEXTURE,
	});
}

static void r_quad_sprite(Renderer *r, vec2 coords, vec2 size, RenderSprite sp, vec2 s_coords, vec2 s_size) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = tex_from_ss(sp.spritesheet),
		.coords = coords,
		.size = size,
		.modulate = 1,
		.tex_coords = sp.coords + sp.size * s_coords,
		.tex_size = sp.size * s_size - (sp.size * s_coords),
		.shader = SHADER_TEXTURE,
	});
}

static void r_sprite_mod(Renderer *r, RenderSprite sp, vec2 coords, vec2 pix_size, vec4 modulate) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = tex_from_ss(sp.spritesheet),
		.coords = coords,
		.size = sp.pix_size * pix_size,
		.modulate = modulate,
		.tex_coords = sp.coords,
		.tex_size = sp.size,
		.shader = SHADER_TEXTURE,
	});
}

static void r_sprite_light(Renderer *r, RenderSprite sp, RenderSprite normals, vec2 coords, vec2 pix_size) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = tex_from_ss(sp.spritesheet),
		.normal = tex_from_ss(normals.spritesheet),
		.coords = coords,
		.size = sp.pix_size * pix_size,
		.modulate = 1,
		.tex_normal_coords = normals.coords,
		.tex_normal_size = normals.size,
		.tex_coords = sp.coords,
		.tex_size = sp.size,
		.shader = SHADER_TEXTURE,
	});
}

static void r_sprite_light_mod(Renderer *r, RenderSprite sp, RenderSprite normals, vec2 coords, vec2 pix_size, vec4 modulate) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = tex_from_ss(sp.spritesheet),
		.normal = tex_from_ss(normals.spritesheet),
		.coords = coords,
		.size = sp.pix_size * pix_size,
		.modulate = modulate,
		.tex_normal_coords = normals.coords,
		.tex_normal_size = normals.size,
		.tex_coords = sp.coords,
		.tex_size = sp.size,
		.shader = SHADER_TEXTURE,
	});
}

static void r_sprite_rot(Renderer *r, RenderSprite sp, vec2 coords, vec2 pix_size, f32 rotation) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = tex_from_ss(sp.spritesheet),
		.coords = coords,
		.size = sp.pix_size * pix_size,
		.modulate = 1,
		.tex_coords = sp.coords,
		.tex_size = sp.size,
		.origin = 0,
		.rotation = rotation,
		.shader = SHADER_TEXTURE,
	});
}

static void r_sprite_rot_origin(Renderer *r, RenderSprite sp, vec2 coords, vec2 pix_size, f32 rotation, vec2 origin) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = tex_from_ss(sp.spritesheet),
		.coords = coords,
		.size = sp.pix_size * pix_size,
		.modulate = 1,
		.tex_coords = sp.coords,
		.tex_size = sp.size,
		.origin = origin,
		.rotation = rotation,
		.shader = SHADER_TEXTURE,
	});
}

static void r_sprite_origin_mod(Renderer *r, RenderSprite sp, vec2 coords, vec2 pix_size, vec2 origin, vec4 modulate) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = tex_from_ss(sp.spritesheet),
		.coords = coords,
		.size = sp.pix_size * pix_size,
		.modulate = modulate,
		.tex_coords = sp.coords,
		.tex_size = sp.size,
		.origin = origin,
		.shader = SHADER_TEXTURE,
	});
}

// Text rendering
static void r_codepoint_resolved(Renderer *r, const FontCodepoint *c, texture_idx texture, f32 scale, vec2 origin, vec4 color) {
	r_cmd_push_quad(r, (RenderCommandQuad) {
		.texture = texture,
		.coords = origin + c->origin * scale,
		.size = c->uv_size * scale,
		.modulate = color,
		.tex_coords = c->uv_top_left,
		.tex_size = c->uv_size,
		.shader = SHADER_TEXT,
	});
}

static void r_codepoint(Renderer *r, AssetFont font, i32 codepoint, f32 target_height, vec2 origin, vec4 color) {
	const FontCodepoint *c = font_get_codepoint(asset_font_data[font], codepoint);
	if (c) {
		f32 scale = font_scale_for_height(asset_font_data[font], target_height);
		r_cmd_push_quad(r, (RenderCommandQuad) {
			.texture = tex_from_font(font),
			.coords = origin + c->origin * scale,
			.size = c->uv_size * scale,
			.modulate = color,
			.tex_coords = c->uv_top_left,
			.tex_size = c->uv_size,
			.shader = SHADER_TEXT,
		});
	}
}

static vec2 r_text_line_scaled(Renderer *r, AssetFont font, const char *utf8, u32 max_bytes, f32 scale, vec2 origin, vec4 color) {
	const char *it = utf8;
	const char *end = max_bytes == -1 ? (void*)-1 : (utf8 + max_bytes);
	texture_idx texture = tex_from_font(font);

	for (i32 c = utf8_next(it, &it); c; c = it < end ? utf8_next(it, &it) : 0) {
		const FontCodepoint *cp = font_get_codepoint(asset_font_data[font], c);
		r_codepoint_resolved(r, cp, texture, scale, origin, color);
		origin.x += cp->advance * scale;
	}
	return origin;
}

static vec2 r_text_line(Renderer *r, AssetFont font, const char *utf8, u32 max_bytes, f32 target_height, vec2 origin, vec4 color) {
	return r_text_line_scaled(r, font, utf8, max_bytes, font_scale_for_height(asset_font_data[font], target_height), origin, color);
}


#endif // RENDERER_H
