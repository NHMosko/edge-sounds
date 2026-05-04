#ifndef GAME_H
#define GAME_H

#include "msk/defines.h"
#include "msk/things.h"
#include "msk/springs.h"
#include "msk/asset_loader.h"
#include "msk/renderer.h"
#include "msk/logging.h"

#define GAME_WIDTH 1920
#define GAME_HEIGHT 1080
#define GAME_CENTER (vec2){GAME_WIDTH/2.,GAME_HEIGHT/2.}

typedef struct {
	bool debug_trace_frame;
	bool debug_show_logs;
	bool key_f5_was_down;
	bool key_f1_was_down;
	bool mouse_left_was_down;

	LAOT laot;
	Springs springs;

	bool initialized;
	thing_idx quad;
	thing_idx image;
	bool rising;
	vec2 coords[1024];
	bool binary_map[GAME_HEIGHT][GAME_WIDTH];

	vec2 origin;
	vec2 direction;
	f32 t;
	f32 current_pitch;
} Game;

#endif // GAME_H
