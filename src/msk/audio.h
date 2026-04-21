#ifndef GAME_AUDIO_H
#define GAME_AUDIO_H

#include "defines.h"
#include "assets.h"

#ifndef MAX_AUDIO_PLAYS
#define MAX_AUDIO_PLAYS 16
#endif

typedef struct {
	AssetAudio plays[MAX_AUDIO_PLAYS];
	i32 play_count;
} AudioPlays;

void audio_play(AudioPlays *s, AssetAudio asset) {
	Assert(s->play_count < MAX_AUDIO_PLAYS);
	s->plays[s->play_count++] = asset;
}

void audio_reset(AudioPlays *s) {
	s->play_count = 0;
}

#endif // GAME_AUDIO_H
