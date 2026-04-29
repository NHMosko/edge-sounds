#include "../msk/defines.h"

#undef Assert
#define Assert(condition) msk_assert_impl((condition), "assertion failed: " #condition, __FILE__, __LINE__)

#undef TODO_HandleError
#define TODO_HandleError(error) msk_assert_impl(!(error), "unhandled error: " #error, __FILE__, __LINE__)

#if defined(_WIN32)
#include "windows_impl.h"
#include <dinput.h>
#include <windowsx.h>
#elif defined(__linux__)
#include "linux_impl.h"
#endif

#include "../msk/game.h"
#include "../msk/gl/renderer_opengl.h"
#include "../msk/compute_fit.h"
#include "../game.h"

#include <GL/gl.h>
#include <stdlib.h>

#define STBI_ASSERT(condition) msk_assert_impl((condition), "stbi assert failed: " #condition, __FILE__, __LINE__)
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#define MA_IMPLEMENTATION
#define MA_NO_DSOUND
#define MA_NO_GENERATION
#define MA_API static
#include <miniaudio.h>

#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_hints.h>

static SDL_Window *window;
static SDL_Gamepad *gamepad;
static SDL_GLContext gl_ctx;
static OpenGLFuncs gl;
static bool fullscreen;

static ma_engine audio_engine;
static bool audio_ok;
static ma_sound engine_sounds[MAX_AUDIO_PLAYS];
static bool sound_active[MAX_AUDIO_PLAYS];
static ma_sound looping_sounds[AUDIO_COUNT];
static bool looping_active[AUDIO_COUNT];
static ma_sound_group audio_groups[BUS_COUNT];

static Input input;

static u32 window_width, window_height;
static Recti viewport;

static Logger *logger;
static Renderer *renderer;
static GL_Renderer *gl_renderer;
static AudioPlays *audio;

static SDL_Mutex *mx_shared_textures;
static GL_TextureStates shared_loaded;
static AssetLoader shared_to_load;

#define GAME_DATA_SIZE MB(8)
static void *game;

static u64 time_ns_checkpoint;

#define FRAME_TIME_SAMPLES 20
static f32 frame_time_samples[FRAME_TIME_SAMPLES];
static u32 next_frame_time_sample;

#if defined(GAME_DLIB_PATH)
	static Func_game_update_and_render *game_update_and_render;
	static Func_rgl_render_frame *rgl_render_frame;
	static b32 should_reload = true;
	static void *game_dlib;
	static i64 time_ns_game_dlib_modify;
#else
	#include "../game.c"
	#include "../msk/gl/renderer_opengl.c"
#endif


#if defined(DEBUG)
	static bool debug_is_recording;
	static bool debug_playing_recording;

	#define MAX_RECORDING_LENGTH 60 * 10
	static Input debug_recording_inputs[MAX_RECORDING_LENGTH];
	static u32 debug_next_recording_input;
	static u32 debug_end_recording_input;
	static void *debug_recording_start_state;

	const char* __asan_default_options(void) { return "detect_leaks=0"; }
#endif // defined(DEBUG)

#if defined(INPUT_RECORDING)
	static bool recording_play_mode = false;
	static FILE *recording;
	static const char *recording_file;
#endif // defined(INPUT_RECORDING)


static OpenGLFuncs sdl_load_opengl_funcs(void) {
	OpenGLFuncs gl = {0};

	#define Xo(return_type, name, params)\
	gl.name = (Func_gl##name*) SDL_GL_GetProcAddress("gl" #name);

	#define X(return_type, name, params)\
	Xo(return_type, name, params) \
	if (!gl.name) logger_error(logger, "unable to load gl function: gl" #name);

	OPENGL_FUNCS
	#undef X

	return gl;
}

static AssetLoader locked_swap_give_loaded(const GL_TextureStates *loaded) {
	SDL_LockMutex(mx_shared_textures);
	shared_loaded = *loaded;
	AssetLoader to_load = shared_to_load;
	SDL_UnlockMutex(mx_shared_textures);

	return to_load;
}

static GL_TextureStates locked_swap_give_to_load(const AssetLoader *to_load) {
	SDL_LockMutex(mx_shared_textures);
	shared_to_load = *to_load;
	GL_TextureStates loaded = shared_loaded;
	SDL_UnlockMutex(mx_shared_textures);

	return loaded;
}

static int SDLCALL load_textures(void* param) {
	GL_TextureStates loaded = {0};

	while (true) {
		AssetLoader to_load = locked_swap_give_loaded(&loaded);
		bool did_something = false;

		for (AssetFont font = 0; font < FONT_COUNT; font++) {
			const char *path = asset_font_paths[font];
			bool already_loaded = loaded.by_category.fonts[font].data;
			bool load_requested = to_load.textures.by_category.fonts[font].request;

			if (path && !already_loaded && load_requested) {
				i32 w = 0, h = 0, c = 0;
				u8 *texture = stbi_load(path, &w, &h, &c, STBI_grey);
				if (!texture) {
					logger_error(logger, "unable to load %s from \"%s\"", asset_font_name[font], path);
					continue;
				}
				if (c != 1) {
					logger_error(logger, "bad number of channels in %s: expected 1, got %d", asset_font_name[font], c);
					continue;
				}

				loaded.by_category.fonts[font] = (GL_TextureState){
					.data = texture,
					.w = w,
					.h = h,
				};
				did_something = true;
				logger_debug(logger, "loaded %s texture", asset_font_name[font]);
			}
		}
		for (AssetSpritesheet ss = 0; ss < A_SS_COUNT; ss++) {
			const char *path = asset_spritesheet_paths[ss];
			bool already_loaded = loaded.by_category.spritesheets[ss].data;
			bool load_requested = to_load.textures.by_category.spritesheets[ss].request;

			if (path && !already_loaded && load_requested) {
				i32 w = 0, h = 0, c = 0;
				u8 *texture = stbi_load(path, &w, &h, &c, STBI_rgb_alpha);
				if (!texture) {
					logger_error(logger, "unable to load %s from \"%s\"", asset_spritesheet_names[ss], path);
					continue;
				}
				if (c != 4) {
					logger_error(logger, "bad number of channels in %s: expected 4, got %d", asset_spritesheet_names[ss], c);
					continue;
				}

				loaded.by_category.spritesheets[ss] = (GL_TextureState){
					.data = texture,
					.w = w,
					.h = h,
				};
				did_something = true;
				logger_debug(logger, "loaded %s texture", asset_spritesheet_names[ss]);
			}
		}

		if (!did_something) {
			SDL_Delay(100);
		}
	}
	return 0;
}


SDL_AppResult SDL_AppInit(void **appstate, int argc, char *argv[]) {
	#ifdef _WIN32
	{
		if(AttachConsole(ATTACH_PARENT_PROCESS)){
			freopen("CONOUT$","wb",stdout);
			freopen("CONOUT$","wb",stderr);
		}
	}
	#endif

	// Heap-allocate so they can be modified in hot-reload
	game = calloc(1, GAME_DATA_SIZE);
	audio = calloc(1, sizeof(*audio) + KB(4));
	logger = calloc(1, sizeof(*logger) + KB(4));
	gl_renderer = calloc(1, sizeof(*gl_renderer) + KB(4));
	renderer = calloc(1, sizeof(*renderer) + KB(4));

	#if defined(DEBUG)
	{
		debug_recording_start_state = calloc(1, GAME_DATA_SIZE);
	}
	#endif // defined(DEBUG)

	logger->callback = msk_log_callback;
	logger->level = LOG_DEBUG;

	{ // Start texture loading
		mx_shared_textures = SDL_CreateMutex();
		SDL_Thread *thread_tex_load = SDL_CreateThread(load_textures, "load_textures", NULL);
		SDL_DetachThread(thread_tex_load);
	}

	// Initialize Window + OpenGL
	window_width = 1280;
	window_height = 720;
	viewport = compute_fit(FIT_CONTAIN, POSITION_CENTER, GAME_WIDTH, GAME_HEIGHT, window_width, window_height);

	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
	TODO_HandleError(!SDL_InitSubSystem(SDL_INIT_VIDEO));

	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);

	#if defined(DEBUG)
	{
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
	}
	#endif // defined(DEBUG)

	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
	window = SDL_CreateWindow("Gacha The Frog", window_width, window_height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL | SDL_WINDOW_INPUT_FOCUS);
	TODO_HandleError(!window);

	#if !defined(DEBUG)
	{
		SDL_RaiseWindow(window);
	}
	#endif

	gl_ctx = SDL_GL_CreateContext(window);
	TODO_HandleError(!gl_ctx);

	SDL_GL_MakeCurrent(window, gl_ctx);

	// Enable vsync by default 
	SDL_GL_SetSwapInterval(1);

	gl = sdl_load_opengl_funcs();

	// Initialize Audio Engine
	ma_result result = ma_engine_init(0, &audio_engine);
	if (result != MA_SUCCESS) {
		logger_error(logger, "unable to initialize audio engine: %d", result);
	} else {
		audio_ok = true;
	}
	for (u32 i = 0; i < ArrayLen(audio->buses); i++) {
		ma_sound_group *group = &audio_groups[i];
		ma_result result = ma_sound_group_init(&audio_engine, 0, NULL, group);
		if (result != MA_SUCCESS) {
			logger_error(logger, "unable to initialize audio group: %d", result);
		}
	}

	// Initialize gamepad input
	SDL_InitSubSystem(SDL_INIT_GAMEPAD);

	#ifdef INPUT_RECORDING
	{
		if (argc == 2) {
			recording = fopen(argv[1], "rb");
			recording_play_mode = true;
			SDL_GL_SetSwapInterval(0);
			recording_file = argv[1];
		} else {
			recording = fopen("recording.bin", "wb");
		}
	}
	#endif

	time_ns_checkpoint = SDL_GetTicksNS();
	return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppEvent(void *appstate, SDL_Event *ev) {
	//logger_debug(logger, "SDL_AppEvent - start");
	switch (ev->type) {
		case SDL_EVENT_QUIT: {
			return SDL_APP_SUCCESS;
		} break;

		case SDL_EVENT_GAMEPAD_ADDED: {
			if (!gamepad) {
				gamepad = SDL_OpenGamepad(ev->gdevice.which);
				if (!gamepad) {
					logger_error(logger, "failed to open gamepad: %u: %s", ev->gdevice.which, SDL_GetError());
				}
			}
		} break;

		case SDL_EVENT_GAMEPAD_REMOVED: {
			if (gamepad && SDL_GetGamepadID(gamepad) == ev->gdevice.which) {
				SDL_CloseGamepad(gamepad);
				gamepad = 0;
			}
		} break;

		case SDL_EVENT_MOUSE_MOTION: {
			input.mouse_position = vec2_n(ev->motion.x - viewport.x, ev->motion.y - viewport.y);
			input.mouse_position *= GAME_WIDTH;
			input.mouse_position /= viewport.w;
		} break;

		case SDL_EVENT_MOUSE_BUTTON_UP:
		case SDL_EVENT_MOUSE_BUTTON_DOWN: {
			switch (ev->button.button) {
			case SDL_BUTTON_LEFT: {
				input.mouse_left = ev->button.down;
			} break;
			case SDL_BUTTON_MIDDLE: {
				input.mouse_middle = ev->button.down;
			} break;
			case SDL_BUTTON_RIGHT: {
				input.mouse_right = ev->button.down;
			} break;
			}
		} break;


		case SDL_EVENT_WINDOW_ENTER_FULLSCREEN: {
			fullscreen = true;
		} break;
		case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN: {
			fullscreen = false;
		} break;

		case SDL_EVENT_WINDOW_RESIZED: {
			window_width = ev->window.data1;
			window_height = ev->window.data2;
			viewport = compute_fit(FIT_CONTAIN, POSITION_CENTER, GAME_WIDTH, GAME_HEIGHT, window_width, window_height);
		} break;

		case SDL_EVENT_KEY_DOWN: {
			switch (ev->key.key) {
				// debug keyboard shortcuts
				case SDLK_F1: {
					input.key_f1 = true;
				} break;
				case SDLK_F5: {
					input.key_f5 = true;
				} break;
				case SDLK_F6: {
					input.key_f6 = true;
					SDL_GL_SetSwapInterval(0);
				} break;

			#if defined(DEBUG)
				// Game Input Recording
				case SDLK_F2: {
					// start recording
					debug_is_recording = true;
					debug_playing_recording = false;
					debug_next_recording_input = 0;
					debug_end_recording_input = 0;
					memcpy(debug_recording_start_state, game, GAME_DATA_SIZE);
				} break;
				case SDLK_F3: {
					// play recording
					debug_is_recording = false;
					debug_playing_recording = true;
					debug_next_recording_input = 0;
					memcpy(game, debug_recording_start_state, GAME_DATA_SIZE);
				} break;
				case SDLK_F4: {
					// stop playing recording
					debug_is_recording = false;
					debug_playing_recording = false;
				} break;
				case SDLK_F7: {
					memset(game, 0, GAME_DATA_SIZE);
				} break;
			#endif // defined(DEBUG)

				case SDLK_F11: {
					SDL_SetWindowFullscreen(window, !fullscreen);
				} break;
			}
		} break;

		case SDL_EVENT_KEY_UP: {
			switch (ev->key.key) {
				// debug keyboard shortcuts
				case SDLK_F1: {
					input.key_f1 = false;
				} break;
				case SDLK_F5: {
					input.key_f5 = false;
				} break;
				case SDLK_F6: {
					input.key_f6 = false;
					SDL_GL_SetSwapInterval(1);
				} break;
			}
		} break;
	}
	return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void *appstate) {
	if (gamepad) {
		input.gamepad_trigger_left = (f32)SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) / (f32)S16_MAX;
		input.gamepad_trigger_right =  (f32)SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) / (f32)S16_MAX;
		input.gamepad_start = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_START);
		input.gamepad_cross = SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_SOUTH);

		input.gamepad_dpad = 0;
		if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP)) input.gamepad_dpad |= DPAD_UP;
		if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN)) input.gamepad_dpad |= DPAD_DOWN;
		if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT)) input.gamepad_dpad |= DPAD_LEFT;
		if (SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) input.gamepad_dpad |= DPAD_RIGHT;

		input.gamepad_analog_left = (vec2){SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX), SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY)};
		input.gamepad_analog_left /= (vec2){input.gamepad_analog_left.x > 0 ? S16_MAX : -S16_MIN, input.gamepad_analog_left.y > 0 ? S16_MAX : -S16_MIN};

		input.gamepad_analog_right  = (vec2){SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTX), SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTY)};
		input.gamepad_analog_right /= (vec2){input.gamepad_analog_right.x > 0 ? S16_MAX : -S16_MIN, input.gamepad_analog_right.y > 0 ? S16_MAX : -S16_MIN};
	}

    #if defined(GAME_DLIB_PATH)
	{
		SDL_PathInfo info = {0};
		if (!SDL_GetPathInfo(GAME_DLIB_PATH, &info)) {
			logger_error(logger, "unable to get dlib info: %s", SDL_GetError());
		}
		if (info.modify_time > time_ns_game_dlib_modify) {
			time_ns_game_dlib_modify = info.modify_time;
			should_reload = true;
		}

		if (should_reload) {
			should_reload = false;

			if (game_dlib) {
				if (!msk_dlib_close(game_dlib)) {
					logger_error(logger, "unable to close game lib");
				}
				gl_ctx = (SDL_GL_DestroyContext(gl_ctx), NULL);
				game_update_and_render = 0;
			}

			const char *game_dlib_copy_path = GAME_DLIB_PATH ".current";
			TODO_HandleError(!SDL_CopyFile(GAME_DLIB_PATH, game_dlib_copy_path) && "unable to copy game lib");

			game_dlib = msk_dlib_open(game_dlib_copy_path);
			TODO_HandleError(!game_dlib && "unable to open game lib");

			game_update_and_render = (Func_game_update_and_render*)msk_dlib_get_proc_addr(game_dlib, "game_update_and_render");
			TODO_HandleError(!game_update_and_render && "unable to load game function");

			rgl_render_frame = (Func_rgl_render_frame*)msk_dlib_get_proc_addr(game_dlib, "rgl_render_frame");
			TODO_HandleError(!rgl_render_frame && "unable to load opengl renderer function");

			logger_debug(logger, "dlib loaded");

			if (!gl_ctx) {
				gl_ctx = SDL_GL_CreateContext(window);
				SDL_GL_MakeCurrent(window, gl_ctx);
				gl = sdl_load_opengl_funcs();
				memset(gl_renderer, 0, sizeof(*gl_renderer) + KB(4));
				logger_debug(logger, "gl reset");
			}
		}
	}
    #endif // defined(GAME_DLIB_PATH)

    #if defined(DEBUG)
	{
		if (debug_is_recording) {
			debug_recording_inputs[debug_next_recording_input] = input;
			debug_next_recording_input++;
			debug_end_recording_input = debug_next_recording_input;

			if (debug_next_recording_input == MAX_RECORDING_LENGTH) {
				debug_is_recording = false;
				debug_playing_recording = true;
			}
		} else if (debug_playing_recording) {
			if (debug_next_recording_input == debug_end_recording_input) {
				memcpy(game, debug_recording_start_state, GAME_DATA_SIZE);
				debug_next_recording_input = 0;
			}

			input = debug_recording_inputs[debug_next_recording_input];
			debug_next_recording_input++;
		}
	}
    #endif // defined(DEBUG)

	#ifdef INPUT_RECORDING
	{
		if (recording) {
			if (recording_play_mode) {
				u32 read = fread(&input, sizeof(input), 1, recording);
				if (!read) {
					fclose(recording);
					recording = fopen(recording_file, "ab");
					SDL_GL_SetSwapInterval(1);
				}
			} else {
				fwrite(&input, sizeof(input), 1, recording);
			}
		}
	}
	#endif // INPUT_RECORDING

	AssetLoader to_load = {0};
	game_update_and_render(&input, &to_load, logger, renderer, audio, game, GAME_DATA_SIZE);

	GL_TextureStates tex_states = locked_swap_give_to_load(&to_load);
	rgl_render_frame(&gl, gl_renderer, &tex_states, renderer, logger, viewport, 4);

	if (audio_ok) {
		// Free sounds
		for (u32 i = 0; i < ArrayLen(engine_sounds); i++) {
			if (sound_active[i] && !ma_sound_is_playing(&engine_sounds[i])) {
				ma_sound_uninit(&engine_sounds[i]);
				sound_active[i] = false;
			}
		}

		// Play sounds
		for (i32 i = 0; i < audio->play_count; i++) {
			PlayableSound sound_asset = audio->plays[i];
			for (u32 j = 0; j < ArrayLen(engine_sounds); j++) {
				if (!sound_active[j]) {
					ma_sound *sound = &engine_sounds[j];
					ma_result result = ma_sound_init_from_file(&audio_engine, asset_audio_paths[sound_asset.asset], 0, &audio_groups[sound_asset.bus], NULL, sound);
					if (result != MA_SUCCESS) {
						log_error("Sound failed to load: %s", asset_audio_paths[sound_asset.asset]);
					} else {
						log_debug("Playing sound");
						ma_sound_set_volume(sound, sound_asset.volume);
						ma_sound_set_pitch(sound, sound_asset.pitch);
						ma_sound_start(sound);
						sound_active[j] = true;
					}

					break;
					//ma_engine_play_sound(&audio_engine, asset_audio_paths[audio->plays[i].asset], 0);
				}
			}
		}

		// Loop sounds
		for (u32 i = 0; i < ArrayLen(audio->loops); i++) {
			PlayableSound sound_asset = audio->loops[i];
			if (sound_asset.loop) {
				ma_sound *sound = &looping_sounds[i];
				if (!looping_active[i]) {
					ma_result result = ma_sound_init_from_file(&audio_engine, asset_audio_paths[sound_asset.asset], 0, &audio_groups[sound_asset.bus], NULL, sound);
					if (result != MA_SUCCESS) {
						log_error("Sound failed to load: %s", asset_audio_paths[sound_asset.asset]);
					} else {
						log_debug("Playing sound");
						ma_sound_set_looping(sound, MA_TRUE);
						ma_sound_start(sound);
						looping_active[i] = true;
					}
				}

				ma_sound_set_volume(sound, sound_asset.volume);
				ma_sound_set_pitch(sound, sound_asset.pitch);
			}

		}
	}

	u64 time_ns_before_swap = SDL_GetTicksNS();
	SDL_GL_SwapWindow(window);
	u64 time_ns_after_swap = SDL_GetTicksNS();

	u64 duration_ns_frame = time_ns_after_swap - time_ns_checkpoint;
	input.delta_time = (f32)duration_ns_frame/(f32)NS_IN_SECS;

	time_ns_checkpoint = time_ns_after_swap;

	frame_time_samples[next_frame_time_sample++] = input.delta_time;
	if (next_frame_time_sample == FRAME_TIME_SAMPLES) {
		next_frame_time_sample = 0;

		if (input.key_f6) {
			f32 mean_frame_time = 0;
			for (u32 i = 0; i < FRAME_TIME_SAMPLES; i++) {
				mean_frame_time += frame_time_samples[i];
			}
			mean_frame_time /= FRAME_TIME_SAMPLES;

			logger_debug(logger, "fps: %.2f", 1. / mean_frame_time);
		}
	}

	return SDL_APP_CONTINUE;
}

void SDL_AppQuit(void *appstate, SDL_AppResult result) {
	#ifdef INPUT_RECORDING
	{
		if (recording) fclose(recording);
	}
	#endif
	logger_debug(logger, "SDL_AppQuit");
}

