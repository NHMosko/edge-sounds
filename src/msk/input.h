#ifndef MSK_INPUT_H
#define MSK_INPUT_H

#include "defines.h"
#include "math.h"

typedef enum {
	DPAD_CENTERED,
	DPAD_UP = 1 << 0,
	DPAD_RIGHT = 1 << 1,
	DPAD_DOWN = 1 << 2,
	DPAD_LEFT = 1 << 3,
} DPadButton; // bitflag

typedef struct {
	f32 delta_time;

	vec2 mouse_position;
	bool mouse_left;
	bool mouse_middle;
	bool mouse_right;

	bool gamepad_start;
	bool gamepad_cross;

	DPadButton gamepad_dpad; // bitflag

	vec2 gamepad_analog_left;
	vec2 gamepad_analog_right;

	f32 gamepad_trigger_left;
	f32 gamepad_trigger_right;

	bool key_f1;
	bool key_f5;
	bool key_f6;
} Input;

#endif // MSK_INPUT_H
