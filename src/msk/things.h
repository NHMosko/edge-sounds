#ifndef MSK_THINGS_H
#define MSK_THINGS_H

#include "defines.h"
#include "plataform.h"
#include "globals.h"
#include "thing.h"
#include "../msk_config.h"

#ifndef THING_SLOT_SIZE
	#ifdef DEBUG
		#define THING_SLOT_SIZE KB(1)
	#else
		#define THING_SLOT_SIZE sizeof(Thing)
	#endif
#endif

typedef struct {
	u32 last_used_slot;
	u32 free_list_size;
	u32 free_list[MAX_THINGS];
	union {
		Kind kind;
		Thing thing;
		u8 data[THING_SLOT_SIZE]; // Allows inserting props in hot reload
	} things[MAX_THINGS];
} LAOT;

static thing_idx things_add(LAOT *t, Thing thing) {
	u32 slot = t->last_used_slot;
	if (slot == MAX_THINGS) {
		for (u32 i = 0; i < MAX_THINGS; i++) {
			if (t->things[i].kind == KIND_DEAD) {
				slot = i;
			}
		}
	} else {
		t->last_used_slot++;
	}
	Assert(slot < MAX_THINGS && "Max things exceedeed.");

	if (!thing.kind) thing.kind = KIND_OTHER;
	t->things[slot].thing = thing;
	return slot;
}

static Thing *things_get(LAOT *t, thing_idx idx) {
	if (0 < idx && idx < MAX_THINGS) {
		return &t->things[idx].thing;
	} else {
		memset(t->things[0].data, 0, THING_SLOT_SIZE);
		return &t->things[0].thing;
	}
}

static Thing *things_get_or_add(LAOT *t, thing_idx *idx, Thing or_add) {
	if (*idx <= 0 || MAX_THINGS <= *idx) {
		*idx = things_add(t, or_add);
	}
	return &t->things[*idx].thing;
}

static void things_rem(LAOT *t, thing_idx idx) {
	if (0 < idx && idx < MAX_THINGS) {
		memset(t->things[idx].data, 0, THING_SLOT_SIZE);
	}
}

#endif //MSK_THINGS_H
