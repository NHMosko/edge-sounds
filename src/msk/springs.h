#ifndef SPRINGS_H
#define SPRINGS_H

#include "defines.h"
#include "globals.h"
#include "math.h"
#include "things.h"

typedef struct {
	thing_idx thing;
	u32 prop_offset;
	f32 stiffness;
	f32 damping;
	f32 mass;
	f32 target;
	f32 velocity;
	bool alive;
} Spring;

typedef struct {
	Spring springs[MAX_SPRINGS];
} Springs;

static void spring_update(Springs *s, LAOT *laot) {
	f32 dt = msk_dt;

	u32 updates = 1;
	while (dt > 0.04) {
		dt /= 2.;
		updates *= 2;
	}

	for (u32 i = 0; i < MAX_SPRINGS; i++) {
		Spring *spring = &s->springs[i];
		if (!spring->alive) {
			continue;
		}

		f32 *property = (f32 *)((char *)things_get(laot, spring->thing) + spring->prop_offset);
		for (u32 i = 0; i < updates; i++) {
			f32 displacement = *property - spring->target;
			f32 Fspring = (-spring->stiffness) * displacement;
			f32 Fdamping = (-spring->damping) * spring->velocity;
			f32 a = (Fspring + Fdamping) / spring->mass;
			spring->velocity += a * dt;
			*property += spring->velocity * dt;

			if (f32_close_to(spring->velocity, 0) && f32_close_to(displacement, 0)) { 
				*property = spring->target;
				spring->alive = false;
				break;
			}
		}
	}
}

#define spring_f32_to(springs, thing, prop, target, ...) spring_add(springs, thing, offsetof(Thing, prop), target, __VA_ARGS__)
static void spring_add(Springs *s, thing_idx thing, u32 prop_offset, f32 target, f32 stiffness, f32 damping, f32 mass) {
	Assert(mass > 0 && "mass must be more than 0");
	Assert(damping > 0 && "damping must be more than 0 - USE SIN");
	if (!thing) return;

	Spring new_spring = (Spring){
		.thing = thing,
		.prop_offset = prop_offset,
		.stiffness = stiffness,
		.damping = damping,
		.mass = mass,
		.target = target,
		.velocity = 0,
		.alive = true,
	};
	Spring *first_dead = 0;
	for (int i = 0; i < MAX_SPRINGS; i++) {
		if (s->springs[i].alive) {
			if (s->springs[i].thing == new_spring.thing && s->springs[i].prop_offset == new_spring.prop_offset) {
				new_spring.velocity = s->springs[i].velocity;
				s->springs[i] = new_spring;
				return;
			}
		} else if (!first_dead) {
			first_dead = &s->springs[i];
		}
	}
	if (first_dead) {
		*first_dead = new_spring;
		return;
	}
	Assert(false && "Exceeded MAX_ANIMATIONS - Spring style");
}

#define spring_f32_exists(springs, thing, prop) spring_exists_impl(springs, thing, offsetof(Thing, prop))
static bool spring_exists_impl(Springs *s, thing_idx thing, u32 prop_offset) {
	if (!thing) return false;

	for (int i = 0; i < MAX_SPRINGS; i++) {
		if (!s->springs[i].alive) {
			continue;
		}
		if (s->springs[i].thing == thing && s->springs[i].prop_offset == prop_offset) {
			return true;
		}
	}
	return false;
}
#define spring_vec2_exists(springs, thing, prop) spring_vec2_exists_impl(springs, thing, offsetof(Thing, prop))
static bool spring_vec2_exists_impl(Springs *s, thing_idx thing, u32 prop_offset) {
	return spring_exists_impl(s, thing, prop_offset) || spring_exists_impl(s, thing, prop_offset + sizeof(f32));
}

#define spring_vec2_to(springs, thing, prop, target, ...) spring_vec2_add(springs, thing, offsetof(Thing, prop), (vec2)target, __VA_ARGS__)
static void spring_vec2_add(Springs *s, thing_idx thing, u32 prop_offset, vec2 target, f32 stiffness, f32 damping, f32 mass) {
	spring_add(s, thing, prop_offset, target.x, stiffness, damping, mass);
	spring_add(s, thing, prop_offset + sizeof(f32), target.y, stiffness, damping, mass);
}

#endif // SPRINGS_H 
