#ifndef THING_H
#define THING_H

#include "msk/math.h"
#include "msk/sprite.h"
#include "msk/thing.h"

#define MAX_THINGS 64

typedef enum {
	KIND_DEAD = 0,
	KIND_OTHER,
} Kind;

typedef struct {
	Kind kind;

	vec2 position;
} Thing;

#endif //THING_H
