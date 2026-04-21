#if defined(_WIN32)
#include "../sdl/windows_impl.h"
#elif defined(__linux__)
#include "../sdl/linux_impl.h"
#endif

#include "../game.h"
#include "../game.c"

static Plataform platform;
static GameInput input;
static AssetLoader assets;
static Logger logger;
static GameState state;
static Renderer renderer;
static AudioPlays audio;

extern int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
	u32 count = 0;
	while (size >= sizeof(input)) {
		memcpy(&input, data, sizeof(input));
		if (input.delta_time < 0.001) {
			input.delta_time = 0.001;
		} 
		if (input.delta_time > 0.5) {
			input.delta_time = 0.5;
		}
		game_update_and_render(&platform, &input, &assets, &logger, &state, &renderer, &audio);
		size -= sizeof(input);
		data += sizeof(input);
	}
	return 0;
}
