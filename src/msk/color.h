#ifndef COLOR_H
#define COLOR_H
#include "math.h"

#define COLOR_RED (vec4){1,0,0,1}
#define COLOR_GREEN (vec4){0,1,0,1}
#define COLOR_BLUE (vec4){0,0,1,1}
#define COLOR_YELLOW (vec4){1,1,0,1}
#define COLOR_PINK (vec4){1,0,1,1}
#define COLOR_CYAN (vec4){0,1,1,1}

#define COLOR_WHITE (vec4){1,1,1,1}
#define COLOR_BLACK (vec4){0,0,0,1}

#define COLOR_ALPHA(a) (vec4){1,1,1,a}

#define COLOR_RGB(r, g, b) ((vec4){r, g, b, 255.} / 255.)

static vec4 color_gray(f32 brightness) {
	return (vec4){brightness, brightness, brightness, 1};
}

static vec4 color_gray_a(f32 brightness, f32 alpha) {
	return (vec4){brightness, brightness, brightness, alpha};
}

static vec4 color_hex(const char *hex) {
	// TODO: implement this
	// [#]rrggbb[aa]
	// get pairs, convert to int, clamp to 0..1
	Assert(false);
	return (vec4){1,1,1,1};
}

#endif //COLOR_H
