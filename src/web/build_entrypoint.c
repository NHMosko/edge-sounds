#include "../msk/defines.h"
#include "../game.h"
#include "../msk/gl/renderer_opengl.h"

#include "../game.c"
#include "../msk/gl/renderer_opengl.c"

// Ask environment for opengl functions
#define Xo(return_type, name, params)
#define X(return_type, name, params) return_type gl##name params;
OPENGL_FUNCS
#undef X
#undef Xo

void web_log_handler(const char *msg, i32 msg_len);
void web_assert_fail_implementation(const char* message, const char* filename, int lineno);
void web_set_asset_path_lookup(i32 asset_key, const char* asset_path);
void web_play_audio(i32 asset_key);
void web_save_data(const char *chosen_name, Pronoun chosen_pronoun, u32 scene_idx, u32 fala_idx);
void web_load_data(const char *chosen_name, Pronoun *chosen_pronoun, u32 *scene_idx, u32 *fala_idx);

void web_load_font_texture(const char *path, object_gl *target);
void web_load_spritesheet_texture(const char *path, object_gl *target);

static Plataform plataform;
static GameState state;
static Logger logger;
static GameInput input;
static AudioPlays audio;
static AssetLoader to_load;
static Renderer renderer;

static OpenGLFuncs gl;
static GL_Renderer gl_renderer;
static GL_TextureStates loaded;

static u32 canvas_width, canvas_height;
static Recti viewport;

static void msk_assert_impl(bool condition, const char* message, const char* file, int lineno) {
	if (!condition) {
		web_assert_fail_implementation(message, file, lineno);
	}
}

void web_plataform_set_size(i32 width, i32 height) {
	canvas_width = width;
	canvas_height = height;
	viewport = compute_fit(FIT_CONTAIN, POSITION_CENTER, GAME_WIDTH, GAME_HEIGHT, canvas_width, canvas_height);
}

void web_input_set_mouse(int mouse_x, int mouse_y) {
	input.mouse_position = vec2_n(mouse_x - viewport.x, mouse_y - viewport.y);
	input.mouse_position *= GAME_WIDTH;
	input.mouse_position /= viewport.w;
}

void web_input_set_button_1_down(bool button_1_down) {
	input.mouse_left = button_1_down;
}

void web_input_set_button_2_down(bool button_2_down) {
	input.mouse_right = button_2_down;
}

void web_input_set_button_3_down(bool button_3_down) {
	input.mouse_middle = button_3_down;
}

void web_input_set_gamepad(
	f32 left_stick_x, f32 left_stick_y,
	f32 right_stick_x, f32 right_stick_y,
	f32 left_trigger, f32 right_trigger,
	bool start_button, bool x_button,
	bool dpad_up, bool dpad_down,
	bool dpad_left, bool dpad_right
) {
	input.gamepad_analog_left = (vec2){left_stick_x, left_stick_y};
	input.gamepad_analog_right = (vec2){right_stick_x, right_stick_y};
	input.gamepad_trigger_left = left_trigger;
	input.gamepad_trigger_right = right_trigger;

	input.gamepad_start = start_button;
	input.gamepad_cross = x_button;
	input.gamepad_dpad = 0;
	if (dpad_up) input.gamepad_dpad |= DPAD_UP;
	if (dpad_down) input.gamepad_dpad |= DPAD_DOWN;
	if (dpad_left) input.gamepad_dpad |= DPAD_LEFT;
	if (dpad_right) input.gamepad_dpad |= DPAD_RIGHT;
}

void web_log_callback(LogLevel level, const char* file, i32 lineno, const char *msg, i32 msg_len) {
	char print_msg[LOG_MAX_MESSAGE_LENGTH + 128];
	i32 size = stbsp_snprintf(print_msg, ArrayLen(print_msg), "[%s] %s:%d %s\n", LOG_LEVEL_NAME[level], file, lineno, msg);
	web_log_handler(print_msg, size);
}

OpenGLFuncs web_load_opengl_funcs(void) {
	OpenGLFuncs gl = {0};

	#define Xo(return_type, name, params)
	#define X(return_type, name, params)\
	gl.name = &gl##name;

	OPENGL_FUNCS
	#undef X
	#undef Xo

	return gl;
}


static void web_start_load_assets(const AssetLoader *to_load) {
	static bool started_loading[TEX_COUNT];

	// Kickoff font and spritesheet loading
	for (AssetFont font = 0; font < FONT_COUNT; font++) {
		const char *path = asset_font_paths[font];
		bool load_started = started_loading[tex_from_font(font)];
		bool load_requested = to_load->textures.by_category.fonts[font].request;

		if (path && !load_started && load_requested) {
			web_load_font_texture(path, &loaded.by_category.fonts[font].obj);
			started_loading[tex_from_font(font)] = true;
		}
	}
	for (AssetSpritesheet ss = 0; ss < A_SS_COUNT; ss++) {
		const char *path = asset_spritesheet_paths[ss];
		bool load_started = started_loading[tex_from_ss(ss)];
		bool load_requested = to_load->textures.by_category.spritesheets[ss].request;

		if (path && !load_started && load_requested) {
			web_load_spritesheet_texture(path, &loaded.by_category.spritesheets[ss].obj);
			started_loading[tex_from_ss(ss)] = true;
		}
	}
}

void web_update_and_render(f32 delta_time) {
	static bool first_run;

	if (!first_run) {
		logger.callback = web_log_callback;
		logger.level = LOG_DEBUG;
		gl = web_load_opengl_funcs();
		web_load_data(state.save_data.chosen_name, &state.save_data.chosen_pronoun, &state.save_data.scene_idx, &state.save_data.fala_idx);

		first_run = true;
	}

	input.delta_time = delta_time;

	game_update_and_render(&plataform, &input, &to_load, &logger, &state, &renderer, &audio);
	web_start_load_assets(&to_load);

	rgl_render_frame(&gl, &gl_renderer, &loaded, &renderer, &logger, viewport, false);

	for (i32 i = 0; i < audio.play_count; i++) {
		web_play_audio(audio.plays[i]);
	}

	// Save data
	if (state.save_data.changed) {
		web_save_data(state.save_data.chosen_name, state.save_data.chosen_pronoun, state.save_data.scene_idx, state.save_data.fala_idx);
	}
}

