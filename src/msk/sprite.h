#ifndef SPRITE_H
#define SPRITE_H

#include "math.h"

typedef struct {
	u32 spritesheet;
	vec2 coords;
	vec2 size;
	vec2 pix_size;
	const bool *pixels;
	u32 pixel_count;
} RenderSprite;

#endif // SPRITE_H
