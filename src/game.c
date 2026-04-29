#include "msk/color.h"
#include "msk/random.h"
#include "msk/game.h"
#include "msk/renderer.h"
#include "msk/logging.h"
#include "game.h"

#define GAME_SIZE (vec2){GAME_WIDTH, GAME_HEIGHT}
#define WORLD_ORIGIN (vec2){GAME_WIDTH / 2., GAME_HEIGHT}
#define WORLD_SCALE 300

static Thing body_capsule(thing_idx world, vec2 position, vec2 size, f32 mass) {
	vec2 half_size = size / 2.;

	f32 radius = half_size.y;
	f32 rr = radius * radius;

	f32 circle_area = (PI * rr);
	f32 box_area = (size.x * size.y);
	f32 total_area = circle_area + box_area;

	f32 circle_mass = mass * (circle_area / total_area);
	f32 box_mass = mass * (box_area / total_area);

	float circle_inertia = circle_mass * ( 0.5f * rr + half_size.x * half_size.x + 2.0f * half_size.x * (4. * radius / (3. * PI)) );
	float box_inertia = box_mass * ( 4.0f * rr + (size.x * size.x) ) / 12.0f;

	// Adapted from https://github.com/erincatto/box2d/blob/ddfd9df727a06940af34b5bc2ef79bcaba287d50/src/geometry.c#L234
	f32 mass_moment_of_inertia = circle_inertia + box_inertia;

	return (Thing){
		.body_type = BODY_TYPE_CAPSULE,
		.world = world,
		.position = position,
		.half_size = half_size,
		.mass = mass, .inv_mass = 1. / mass,
		.mass_moment_of_inertia = mass_moment_of_inertia,
		.inv_mass_moment_of_inertia = 1. / mass_moment_of_inertia,
	};
}

static Thing body_circle(thing_idx world, vec2 position, f32 radius, f32 mass) {
	// Thin, solid disk of radius r and mass m.
	// https://en.wikipedia.org/wiki/List_of_moments_of_inertia
	f32 mass_moment_of_inertia = mass * radius * radius / 2.;

	return (Thing){
		.body_type = BODY_TYPE_CIRCLE,
		.world = world,
		.position = position,
		.half_size = radius,
		.mass = mass, .inv_mass = 1. / mass,
		.mass_moment_of_inertia = mass_moment_of_inertia,
		.inv_mass_moment_of_inertia = 1. / mass_moment_of_inertia,
	};
}

static const char *body_type_name(BodyType body) {
	static const char *_body_type_name[BODY_TYPE_COUNT] = {
		[BODY_TYPE_NONE] = "BODY_TYPE_NONE",
		[BODY_TYPE_BOX] = "BODY_TYPE_BOX",
		[BODY_TYPE_CIRCLE] = "BODY_TYPE_CIRCLE",
		[BODY_TYPE_CAPSULE] = "BODY_TYPE_CAPSULE",
	};
	return _body_type_name[body];
}

static Thing body_box(thing_idx world, vec2 position, vec2 size, f32 mass) {
	// Rectangular plate with axis of rotation at the center
	// https://en.wikipedia.org/wiki/List_of_moments_of_inertia
	f32 mass_moment_of_inertia = (size.x * size.x + size.y * size.y) * mass / 12.;

	return (Thing){
		.body_type = BODY_TYPE_BOX,
		.world = world,
		.position = position,
		.half_size = size / 2.,
		.mass = mass, .inv_mass = 1. / mass,
		.mass_moment_of_inertia = mass_moment_of_inertia,
		.inv_mass_moment_of_inertia = 1. / mass_moment_of_inertia,
	};
}

#define dbg_vec2(v) (log_debug("%s: {%f, %f}", #v, (v).x, (v).y), (v))
#define dbg_f32(v) (log_debug("%s: %f", #v, v), v)

static void body_apply_impulse(LAOT *t, thing_idx body_idx, vec2 world_position, vec2 impulse) {
	Thing *body = things_get(t, body_idx);
	vec2 d = world_position - body->position;
	f32 angular_impulse = vec2_cross(d, impulse);

	body->velocity += impulse * body->inv_mass;
	body->angular_velocity += angular_impulse * body->inv_mass_moment_of_inertia;
}


static bool body_collides_box_box(Renderer *r, Thing *a, Thing *b) {
	mat2 rot_a = mat2_angle(a->rotation);
	mat2 rot_b = mat2_angle(b->rotation);
	mat2 rot_inv_a = mat2_transpose(rot_a);
	mat2 rot_inv_b = mat2_transpose(rot_b);

	// Apply rotation b then inverse of a (only absolute)
	mat2 rot_abs_b_to_a = Abs(rot_inv_a * rot_b);
	mat2 rot_abs_a_to_b = mat2_transpose(rot_abs_b_to_a);

	vec2 dp = b->position - a->position;
	vec2 local_a_dp = mat2_transform_vec2(rot_inv_a, dp);
	vec2 local_b_dp = mat2_transform_vec2(rot_inv_b, dp);

	vec2 face_dist_a = Abs(local_a_dp) - a->half_size - mat2_transform_vec2(rot_abs_b_to_a, b->half_size);
	dbg_vec2(face_dist_a);
	if (any(face_dist_a > 0)) {
		return false;
	}

	vec2 face_dist_b = Abs(local_b_dp) - mat2_transform_vec2(rot_abs_a_to_b, a->half_size) - b->half_size;
	dbg_vec2(face_dist_b);
	if (any(face_dist_b > 0)) {
		return false;
	}

	return true;
}

static bool body_collides(Renderer *r, Thing *a, Thing *b) {
	if (a->body_type == BODY_TYPE_BOX && b->body_type == BODY_TYPE_BOX) {
		return body_collides_box_box(r, a, b);
	}

	log_error("Can't collide types: %s with %s", body_type_name(a->body_type), body_type_name(b->body_type));
	return false;
}

static void game_main(
	const Input *input,
	AssetLoader *loader,
	Renderer *r,
	AudioPlays *audio,
	Game *g
) {
	LAOT *t = &g->laot;
	Springs *s = &g->springs;

	Thing *quad = things_get_or_add(t, &g->quad, (Thing){
				.kind = KIND_QUAD,
				.position = GAME_CENTER + vec2_n(150, -250),
				.size = vec2_n(100, 100)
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
		if (g->binary_map[(u32)this_pixel.y][(u32)this_pixel.x]) {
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
	float target_pitch = distance / 400.0f;
	if (target_pitch < 0.0f) target_pitch = 0.0f;
	if (target_pitch > 1.0f) target_pitch = 1.0f;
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
	usize game_size,

	u8 *file,
	u32 file_size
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

