#include "msk/color.h"
#include "msk/random.h"
#include "msk/game.h"
#include "_data_sprite_includer.gen.h"
#include "game.h"

static void game_main(
	const Input *input,
	AssetLoader *loader,
	Renderer *r,
	AudioPlays *audio,
	Game *g
) {
	LAOT *t = &g->laot;
	Springs *s = &g->springs;

	static bool QUADTIME = false;
# if QUADTIME
	Thing *quad = things_get_or_add(t, &g->quad, (Thing){
				.kind = KIND_QUAD,
				.position = GAME_CENTER + vec2_n(150, -250),
				.size = vec2_n(100, 100)
			});
#endif 

	Thing *image = things_get_or_add(t, &g->image, (Thing){
			.kind = KIND_OTHER,
			.size = 1000,
			.position = GAME_CENTER - 500,
			.sprite = sprite_test
		});

	u32 radius = 400;
	if (!g->initialized) {
		g->origin = vec2_n(300, GAME_HEIGHT/2.);
		g->initialized = true;
		g->direction = vec2_n(1, 0);

		for (f32 t = 0; t < 2*PI * 100; t += 0.01) {
			vec2 pos = vec2_n(radius*cos(t) + GAME_CENTER.x, radius*sin(t) + GAME_CENTER.y);
			g->coords[(u32)t] = pos;
		}

		g->current_pitch = 1.0;

	#if QUADTIME
		things_add(t, (Thing){
			.kind = KIND_QUAD,
			.position = GAME_CENTER + vec2_n(250, 0),
			.size = vec2_n(80, 80)
		});

		things_add(t, (Thing){
			.kind = KIND_QUAD,
			.position = GAME_CENTER + vec2_n(-250, 0),
			.size = vec2_n(80, 80)
		});

		things_add(t, (Thing){
			.kind = KIND_QUAD,
			.position = GAME_CENTER + vec2_n(0, 250),
			.size = vec2_n(200, 50)
		});

		things_add(t, (Thing){
			.kind = KIND_QUAD,
			.position = GAME_CENTER + vec2_n(0, -250),
			.size = vec2_n(50, 200)
		});

		for (u32 k = 0; k < ArrayLen(t->things); k++) {
			if (t->things[k].kind == KIND_QUAD) {
				Thing *this_quad = &t->things[k].thing;
				for (u32 i = this_quad->position.y; i < this_quad->position.y + this_quad->size.y; i++) {
					for (u32 j = this_quad->position.x; j < this_quad->position.x + this_quad->size.x; j++) {
						g->binary_map[i][j] = true;
						log_debug("true i = %d, j = %d, map: %b", i, j, g->binary_map[i][j]);
					}
				}
			}
		}
	#endif
	}

	vec2 vector = GAME_CENTER - g->origin;
	if (input->mouse_left) {
		//audio_play(audio, AUDIO_BEEP, 1.0, 1.0);
		vector = input->mouse_position - g->origin;
	}
	f32 length = sqrtf(vector.x * vector.x + vector.y * vector.y);
	// normalize vector
	vector.x /= length;
	vector.y /= length;

	g->direction = vector;
	

	//if (g->origin.y < GAME_HEIGHT && !g->rising) {
		//g->origin.y++;
	//} else if (!g->rising) {
		//g->rising = true;
	//} else if (g->origin.y > 0 && g->rising){
		//g->origin.y--;
	//} else {
		//g->rising = false;
	//}

	//if (g->direction.y < 1 && !g->rising) {
		//g->direction.y += msk_dt;
	//} else if (!g->rising) {
		//g->rising = true;
	//} else if (g->direction.y > -1 && g->rising){
		//g->direction.y -= msk_dt;
	//} else {
		//g->rising = false;
	//}
	
	for (u32 k = 0; k < ArrayLen(t->things); k++) {
		if (t->things[k].kind == KIND_QUAD) {
			Thing *this_quad = &t->things[k].thing;
			r_quad(r, this_quad->position, this_quad->size, COLOR_WHITE);
		}
	}
	r_sprite(r, image->sprite, image->position, 1000);

	//u32 i = 0;
	//vec2 this_pixel = {g->origin.x + i, g->origin.y};
	//while (!(this_pixel.x >= quad->position.x - 2.5 && this_pixel.x <= quad->position.x + 2.5 && this_pixel.y > quad->position.y - 10 && this_pixel.y <= quad->position.y + 10) && i < GAME_WIDTH) {
		//r_quad(r, this_pixel, 1, COLOR_RED);
		//i++;
		//this_pixel = g->origin + i * g->direction;
	//}
	f32 distance = 0;
	for (u32 i = 0; i < GAME_WIDTH; i++) {
		vec2 this_pixel = g->origin + i * g->direction;
		if (this_pixel.x < 0 || this_pixel.x > GAME_WIDTH || this_pixel.y < 0 || this_pixel.y > GAME_HEIGHT) {
			break;
		}
		//log_debug("y = %d, h = %d, map: %b", (u32)this_pixel.y, (u32)this_pixel.x, g->binary_map[(u32)this_pixel.y][(u32)this_pixel.x]);
		//
	#if QUADTIME
		if (g->binary_map[(u32)this_pixel.y][(u32)this_pixel.x]) {
	#else
		if (image->sprite.pixels[(u32)this_pixel.y * (u32)image->sprite.size.x + (u32)this_pixel.x]) {
	#endif
			f32 dx = this_pixel.x - g->origin.x;
			f32 dy = this_pixel.y - g->origin.y;
			distance = sqrtf(dx * dx + dy * dy);
			break;
		} else {
			r_quad(r, this_pixel, 1, COLOR_RED);
		}

	}
	log_debug("distance: %.2f", distance);
	// normalized distance for audio
	float target_pitch = distance / 200.0f;
	//if (target_pitch < 0.0f) target_pitch = 0.0f;
	//if (target_pitch > 1.0f) target_pitch = 1.0f;
	g->current_pitch += (target_pitch - g->current_pitch) * 0.1f;
	audio_loop(audio, BUS_SFX, AUDIO_BEEP, 0.5, g->current_pitch);

	g->t += msk_dt;
	if (g->t >= 2*PI) {
		g->t = 0;
	}
	g->origin.x = radius*cos(g->t) + GAME_CENTER.x;
	g->origin.y = radius*sin(g->t) + GAME_CENTER.y;

	for (u32 i = 0; i < ArrayLen(g->coords); i++) {
		r_quad(r, g->coords[i], 1, COLOR_CYAN);
	}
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
	g->mouse_left_was_down = input->mouse_left;
}

static Func_game_update_and_render *_assert_type_game_update_and_render = game_update_and_render;

