#include "msk/color.h"
#include "msk/random.h"
#include "msk/game.h"
#include "msk/renderer.h"
#include "msk/logging.h"
#include "game.h"

void game_main(
	const Input *input,
	AssetLoader *loader,
	Renderer *r,
	AudioPlays *audio,
	Game *g
) {
	LAOT *t = &g->laot;
	Springs *s = &g->springs;

	Thing *quad = things_get_or_add(t, &g->quad, (Thing){0});

	if (input->mouse_left) {
		spring_vec2_to(s, g->quad, position, input->mouse_position, 30, 10, 1);
	}

	r_quad_origin(r, quad->position, 100, COLOR_WHITE, 100./2);
	spring_update(s, t);
}

GAME_API_EXPORT
void game_update_and_render(
	const Input *input,
	AssetLoader *loader,
	Logger *logger,
	Renderer *r,
	AudioPlays *audio,
	void *game_data,
	usize game_size
) {
	msk_dt = input->delta_time;
	msk_logger = logger;

	Game *g = game_data;
	Assert(sizeof(*g) <= game_size);

	audio_reset(audio);
	loader_reset(loader);
	r_reset(r, loader, GAME_WIDTH, GAME_HEIGHT);

	// Trace frame
	if (g->debug_trace_frame) {
		log_trace("TRACE finish");
		logger->level = LOG_DEBUG;
		g->debug_trace_frame = false;
	}
	if (input->key_f5 && !g->key_f5_was_down) {
		logger->level = LOG_TRACE;
		g->debug_trace_frame = true;
		log_trace("TRACE start");
	}

	game_main(input, loader, r, audio, g);

	if (input->key_f1 && !g->key_f1_was_down) {
		g->debug_show_logs = !g->debug_show_logs;
	}

	if (g->debug_show_logs) {
		f32 text_height = 24;
		f32 text_scale = font_scale_for_height(&_data_font_debug, text_height);
		f32 line_advance = (_data_font_debug.ascent - _data_font_debug.descent + _data_font_debug.line_gap) * text_scale;
		f32 margin = 16;
		vec2 origin = {margin, 500.0};

		vec4 level_color[LOG_LEVEL_COUNT] = {
			[LOG_TRACE] = {0.2, 0.8, 0.6, 1},
			[LOG_DEBUG] = 1,
			[LOG_INFO] = {0.4, 0.5, 0.8, 1},
			[LOG_WARN] = {1, 1, 0.3, 1},
			[LOG_ERROR] = {1, 0.3, 0.3, 1},
		};

		r_quad(r, 0, (vec2){GAME_WIDTH, origin.y+margin}, (vec4){0, 0, 0, 0.8});

		for (i32 i = msk_logger->next_message - 1; i != msk_logger->next_message; i--) {
			if (i < 0) {
				i = LOG_MAX_MESSAGES + i;
			}

			LogMessage *msg = &msk_logger->messages[i];
			if (!msg->size) break;
			vec4 text_color = level_color[msg->level];

			origin = r_text_line_scaled(r, FONT_DEBUG, "[", -1, text_scale, origin, text_color);
			origin = r_text_line_scaled(r, FONT_DEBUG, LOG_LEVEL_NAME[msg->level], -1, text_scale, origin, text_color);
			origin = r_text_line_scaled(r, FONT_DEBUG, "] ", -1, text_scale, origin, text_color);
			origin = r_text_line_scaled(r, FONT_DEBUG, msg->text, msg->size, text_scale, origin, text_color);

			char filename[512];
			i32 size = stbsp_snprintf(filename, 512, "%s:%d", msg->file, msg->lineno);
			origin.x = GAME_WIDTH - 400;
			r_text_line_scaled(r, FONT_DEBUG, filename, size, text_scale, origin, text_color * 0.9);

			origin.y -= line_advance;
			origin.x = margin;
			if (origin.y <= 0) break;
		}
	}

	g->key_f5_was_down = input->key_f5;
	g->key_f1_was_down = input->key_f1;
}

static Func_game_update_and_render *_assert_type_game_update_and_render = game_update_and_render;

