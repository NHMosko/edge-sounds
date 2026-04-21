#ifndef MSK_RANDOM_H
#define MSK_RANDOM_H

#include "defines.h"

static u64 rand_next(u64 input) {
	return input * 4673962306050354193 + 9096982203506370727;
}

static f32 rand_f32(u64 *state) {
	*state = rand_next(*state);
	return (f32)*state/(f32)U64_MAX;
}

static i64 rand_i64_range(u64 *state, i64 low, i64 high_non_inclusive) {
	Assert(high_non_inclusive > low);

	*state = rand_next(*state);
	u64 range = high_non_inclusive - low;
	u64 val = *state % range;

	return low + val;
}

#endif  // MSK_RANDOM_H
