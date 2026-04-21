#ifndef MSK_ASSETS_H
#define MSK_ASSETS_H

#include "defines.h"
#include "font.h"
#include "../msk_config.h"
#include "_data_font_debug.gen.h"

#ifndef SpritesheetAssets
	#define SpritesheetAssets
#endif

#ifndef AudioAssets
	#define AudioAssets
#endif

#ifndef FontAssets
	#define FontAssets
#endif


// Spritesheets
typedef enum {
	A_SS_NONE = 0,
#define Asset(NAME, path) A_SS_##NAME,
	SpritesheetAssets
#undef Asset
	A_SS_COUNT
} AssetSpritesheet;

static const char *asset_spritesheet_paths[A_SS_COUNT] = {
#define Asset(NAME, path) [A_SS_##NAME] = path,
	SpritesheetAssets
#undef Asset
};

static const char *asset_spritesheet_names[A_SS_COUNT] = {
#define Asset(NAME, path) [A_SS_##NAME] = "SS_" #NAME,
	SpritesheetAssets
#undef Asset
};


// Audio
typedef enum {
	AUDIO_NONE = 0,
#define Asset(NAME, path) AUDIO_##NAME,
	AudioAssets
#undef Asset
	AUDIO_COUNT
} AssetAudio;

static const char *asset_audio_paths[AUDIO_COUNT] = {
#define Asset(NAME, path) [AUDIO_##NAME] = path,
	AudioAssets
#undef Asset
};


// Fonts
typedef enum {
	FONT_DEBUG = 0,
#define Asset(NAME, path) FONT_##NAME,
	FontAssets
#undef Asset
	FONT_COUNT
} AssetFont;

static const char *asset_font_paths[FONT_COUNT] = {
#define Asset(NAME, path) [FONT_##NAME] = path,
	FontAssets
#undef Asset
};

static const Font *asset_font_data[FONT_COUNT] = {
	[FONT_DEBUG] = &_data_font_debug,
#define Asset(NAME, path) [FONT_##NAME] = &_data_font_##NAME,
	FontAssets
#undef Asset
};

static const char *asset_font_name[] = {
	[FONT_DEBUG] = "FONT_DEBUG",
#define Asset(NAME, path) [FONT_##NAME] = STRINGIFY(FONT_##NAME),
	FontAssets
#undef Asset
};


#endif // MSK_ASSETS_H
