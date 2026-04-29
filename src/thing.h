#ifndef THING_H
#define THING_H

#include "msk/math.h"
#include "msk/sprite.h"
#include "msk/thing.h"

#define MAX_THINGS 64

typedef enum {
	KIND_DEAD = 0,
	KIND_QUAD,
	KIND_OTHER,
} Kind;

typedef struct {
	Kind kind;

	vec2 position;
	vec2 size;
} Thing;

#endif //THING_H
