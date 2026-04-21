#ifndef GAME_H
#define GAME_H

#include "msk/defines.h"
#include "msk/things.h"
#include "msk/springs.h"

#define GAME_WIDTH 1920
#define GAME_HEIGHT 1080

typedef struct {
	bool debug_trace_frame;
	bool debug_show_logs;
	bool key_f5_was_down;
	bool key_f1_was_down;

	LAOT laot;
	Springs springs;

	thing_idx quad;
} Game;

#endif // GAME_H
