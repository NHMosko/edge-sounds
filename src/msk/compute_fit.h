#ifndef MSK_COMPUTE_FIT_H
#define MSK_COMPUTE_FIT_H

#include "defines.h"

typedef enum{
	FIT_CONTAIN,
	FIT_COVER
} FitMode ;

typedef enum {
	POSITION_CENTER,
	POSITION_TOP,
	POSITION_BOTTOM,
	POSITION_LEFT,
	POSITION_RIGHT
} PositionMode;

typedef struct {
	i32 x, y, w, h;
} Recti;

static Recti compute_fit(
	FitMode fit, PositionMode position,
	i32 in_w, i32 in_h,
	i32 out_w, i32 out_h
) {
	Recti r = {0};
	const i32 Y_AXIS = 0;
	const i32 X_AXIS = 1;
	i32 center_mode = 0;

	/* compute both fits */
	i32 w_by_x = out_w;
	i32 h_by_x = in_h * out_w / in_w;
	i32 area_by_x = w_by_x * h_by_x;

	i32 h_by_y = out_h;
	i32 w_by_y = in_w * out_h / in_h;
	i32 area_by_y = w_by_y * h_by_y;

	switch (fit) {
		case FIT_CONTAIN: {
			/* choose smaller fit */
			if (area_by_x < area_by_y) {
				r.w = w_by_x;
				r.h = h_by_x;
				center_mode = Y_AXIS;
			} else {
				r.w = w_by_y;
				r.h = h_by_y;
				center_mode = X_AXIS;
			}
		} break;
		case FIT_COVER: {
			/* choose bigger fit */
			if (area_by_x > area_by_y) {
				r.w = w_by_x;
				r.h = h_by_x;
				center_mode = Y_AXIS;
			} else {
				r.w = w_by_y;
				r.h = h_by_y;
				center_mode = X_AXIS;
			}
		} break;
	}

	switch (position) {
		case POSITION_CENTER: {
			if (center_mode == Y_AXIS) {
				r.y = (out_h / 2) - (r.h / 2);
			} else {
				r.x = (out_w / 2) - (r.w / 2);
			}
		} break;
		case POSITION_TOP: {
			if (center_mode == X_AXIS) {
				r.x = (out_w / 2) - (r.w / 2);
			}
		} break;
		case POSITION_BOTTOM: {
			r.y = out_h - r.h;
			if (center_mode == X_AXIS) {
				r.x = (out_w / 2) - (r.w / 2);
			}
		} break;
		case POSITION_LEFT: {
			if (center_mode == Y_AXIS) {
				r.y = (out_h / 2) - (r.h / 2);
			}
		} break;
		case POSITION_RIGHT: {
			r.x = out_w - r.w;
			if (center_mode == X_AXIS) {
				// center x
				r.y = (out_h / 2) - (r.h / 2);
			}
		} break;
	}
	return r;
}

#endif // MSK_COMPUTE_FIT_H
