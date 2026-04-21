#ifndef MSK_ASSET_LOADER_H
#define MSK_ASSET_LOADER_H

#include "defines.h"
#include "plataform.h"
#include "assets.h"
#include "textures.h"
#include "sprite.h"

// Loader
typedef struct {
	bool request;
} TextureLoader;

typedef struct {
	union {
		struct {
			TextureLoader _base[2]; // Not found and White
			TextureLoader fonts[FONT_COUNT];
			TextureLoader spritesheets[A_SS_COUNT];
		} by_category;
		TextureLoader all[TEX_COUNT];
	} textures;
} AssetLoader;


static void loader_reset(AssetLoader *l) {
	memset(l, 0, sizeof(*l));
}

static void load_texture(AssetLoader *l, texture_idx tex) {
	l->textures.all[tex].request = true;
}

static void load_spritesheet(AssetLoader *l, AssetSpritesheet spritesheet) {
	l->textures.by_category.spritesheets[spritesheet].request = true;
}

static void load_sprite(AssetLoader *l, RenderSprite sprite) {
	load_spritesheet(l, sprite.spritesheet);
}


#endif // MSK_ASSET_LOADER_H
