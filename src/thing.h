#ifndef THING_H
#define THING_H

#include "msk/math.h"
#include "msk/sprite.h"
#include "msk/thing.h"

#define MAX_THINGS 1024

typedef enum {
	KIND_DEAD = 0,
	KIND_QUAD,
	KIND_OTHER,
} Kind;

typedef enum {
	BODY_TYPE_NONE = 0,
	BODY_TYPE_BOX,
	BODY_TYPE_CIRCLE,
	BODY_TYPE_CAPSULE,
	BODY_TYPE_COUNT,
} BodyType;

typedef struct {
	Kind kind;
	vec2 position;
	vec2 size;
} Thing;

#endif //THING_H
