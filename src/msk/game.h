#ifndef MSK_GAME_H
#define MSK_GAME_H

#include "input.h"
#include "asset_loader.h"
#include "renderer.h"
#include "audio.h"

typedef void Func_game_update_and_render(
	const Input *input,
	AssetLoader *loader,
	Logger *logger,
	Renderer *renderer,
	AudioPlays *audio,
	void *game_data,
	usize game_size
);

#endif // MSK_GAME_H
