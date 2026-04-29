#ifndef GAME_AUDIO_H
#define GAME_AUDIO_H

#include "defines.h"
#include "assets.h"
#include "plataform.h"

#ifndef MAX_AUDIO_PLAYS
#define MAX_AUDIO_PLAYS 16
#endif

typedef enum {
	BUS_SFX,
	BUS_MUSIC,
	BUS_COUNT
} Bus;

typedef struct {
	AssetAudio asset;
	f32 pitch;
	f32 volume;
	bool loop;
	Bus bus;
} PlayableSound;

typedef struct {
	f32 volume;
} SoundBus;

typedef struct {
	SoundBus buses[BUS_COUNT];
	PlayableSound loops[AUDIO_COUNT];
	PlayableSound plays[MAX_AUDIO_PLAYS];
	i32 play_count;
} AudioPlays;

void audio_play(AudioPlays *s, Bus bus, AssetAudio asset, f32 volume, f32 pitch) {
	Assert(s->play_count < MAX_AUDIO_PLAYS);
	s->plays[s->play_count++] = (PlayableSound) {
		.asset = asset,
		.pitch = pitch,
		.volume = volume,
		.loop = false,
		.bus = bus
	};
}

void audio_loop(AudioPlays *s, Bus bus, AssetAudio asset, f32 volume, f32 pitch) {
	s->loops[asset] = (PlayableSound) {
		.asset = asset,
		.pitch = pitch,
		.volume = volume,
		.loop = true,
		.bus = bus
	};
}

void audio_reset(AudioPlays *s) {
	memset(s, 0, sizeof(*s));
	for (u32 i = 0; i < BUS_COUNT; i++) {
		s->buses[i].volume = 1.0;
	}
}

#endif // GAME_AUDIO_H
