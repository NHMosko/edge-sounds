#ifndef MSK_FONT_H
#define MSK_FONT_H

#include "defines.h"
#include "math.h"
#include "globals.h"
#include "utf8.h"

//typedef struct {
//	i32 codepoint;
//	f32 advance;
//} FontKerning;

typedef struct {
	i32 codepoint;
	vec2 origin;
	vec2 uv_top_left;
	vec2 uv_size;

	f32 advance;
	f32 left_side_bearing;

	//u32 kerning_count;
	//FontKerning *kernings;
} FontCodepoint;

typedef struct {
	vec2 bb_top_left;
	vec2 bb_bottom_right;

	// vertical metrics
	f32 ascent;
	f32 descent;
	f32 line_gap;

	u32 codepoint_count;
	FontCodepoint *codepoints;
	FontCodepoint *replacement_codepoint;
} Font;

static const FontCodepoint* font_get_codepoint(const Font *font, i32 codepoint) {
	i32 lo = 0;
	i32 hi = font->codepoint_count;

	while (lo <= hi) {
		i32 mid = lo + ((hi - lo) / 2);
		const FontCodepoint* c = &font->codepoints[mid];

		if (c->codepoint < codepoint) {
			lo = mid + 1;
		} else if (c->codepoint > codepoint) {
			hi = mid - 1;
		} else {
			return c;
		}
	}
	return font->replacement_codepoint;
}

static int font_codepoint_compare(const void *cp1, const void *cp2) {
	const FontCodepoint *a = cp1, *b = cp2;
	return a->codepoint - b->codepoint;
}

static f32 font_scale_for_height(const Font *font, f32 pixel_height) {
	return pixel_height / (font->bb_bottom_right.y - font->bb_top_left.y);
}

static f32 font_measure_text(const Font *font, const char *text, u32 size) {
	const char *it = text;
	const char *end = size == -1 ? (void*)-1 : (text + size);
	f32 width = 0;

	for (i32 c = utf8_next(it, &it); c; c = it < end ? utf8_next(it, &it) : 0) {
		const FontCodepoint *cp = font_get_codepoint(font, c);
		if (!width) width = cp->left_side_bearing;
		width += cp->advance;
	}
	return width;
}

/*
static f32 font_get_kerning(const FontCodepoint *cp, i32 other_codepoint) {
	i32 lo = 0;
	i32 hi = cp->kerning_count;

	while (lo <= hi) {
		i32 mid = lo + ((hi - lo) / 2);
		const FontKerning* k = &cp->kernings[mid];

		if (k->codepoint < other_codepoint) {
			lo = mid + 1;
		} else if (k->codepoint > other_codepoint) {
			hi = mid - 1;
		} else {
			return k->advance;
		}
	}
	return 0;
}
*/


#endif // MSK_FONT_H
