#ifndef MSK_TEXTURES_H
#define MSK_TEXTURES_H

#include "defines.h"
#include "assets.h"

#define TEX_FONT_OFFSET 2
#define TEX_SS_OFFSET (TEX_FONT_OFFSET + FONT_COUNT)
#define TEX_RENDER_GROUP_OFFSET (TEX_SS_OFFSET + A_SS_COUNT)
#define TEX_RENDER_GROUP_COUNT 1

typedef enum {
	TEX_NOT_FOUND = 0,
	TEX_WHITE = 1,
	TEX_FONT_DEBUG = FONT_DEBUG + TEX_FONT_OFFSET,
#define Asset(NAME, path) TEX_FONT_##NAME = FONT_##NAME + TEX_FONT_OFFSET,
	FontAssets
#undef Asset
#define Asset(NAME, path) TEX_SS_##NAME = A_SS_##NAME + TEX_SS_OFFSET,
	SpritesheetAssets
#undef Asset
	TEX_RENDER_GROUP_0 = TEX_RENDER_GROUP_OFFSET + 0,
	TEX_COUNT
} texture_idx;

const char *texture_name[] = {
	[TEX_NOT_FOUND] = "TEX_NOT_FOUND",
	[TEX_WHITE] = "TEX_WHITE",
	[TEX_FONT_DEBUG] = "TEX_FONT_DEBUG",
#define Asset(NAME, path) [TEX_FONT_##NAME] = STRINGIFY(TEX_FONT_##NAME),
	FontAssets
#undef Asset
#define Asset(NAME, path) [TEX_SS_##NAME] = STRINGIFY(TEX_SS_##NAME),
	SpritesheetAssets
#undef Asset
	[TEX_RENDER_GROUP_0] = "TEX_RENDER_GROUP_0",
};

static texture_idx tex_from_font(AssetFont font) {
	Assert(0 <= font && font < FONT_COUNT);
	return font + TEX_FONT_OFFSET;
}

static texture_idx tex_from_ss(AssetSpritesheet ss) {
	Assert(0 <= ss && ss < A_SS_COUNT);
	return ss + TEX_SS_OFFSET;
}

static texture_idx tex_from_render_group(u32 render_group_level) {
	if (render_group_level != 1) {
		return TEX_NOT_FOUND;
	}
	return (render_group_level-1) + TEX_RENDER_GROUP_OFFSET;
}

static bool tex_is_font(texture_idx tex) {
	return TEX_FONT_OFFSET <= tex && tex < (TEX_FONT_OFFSET + FONT_COUNT);
}

static bool tex_is_ss(texture_idx tex) {
	return TEX_SS_OFFSET <= tex && tex < (TEX_SS_OFFSET + A_SS_COUNT);
}

static bool tex_is_render_group(texture_idx tex) {
	return TEX_RENDER_GROUP_OFFSET <= tex && tex < (TEX_RENDER_GROUP_OFFSET + 1);
}

static AssetFont tex_to_font(texture_idx tex) {
	Assert(tex_is_font(tex));
	return tex - TEX_FONT_OFFSET;
}

static AssetSpritesheet tex_to_ss(texture_idx tex) {
	Assert(tex_is_ss(tex));
	return tex - TEX_SS_OFFSET;
}

#endif // MSK_TEXTURES_H
