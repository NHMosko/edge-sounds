#ifndef GAME_MATH_H
#define GAME_MATH_H

#include "defines.h"

// INFO: functions from math.h that are expected to be provided
double exp(double);
double cos(double);
double sin(double);
float sqrtf(float);

#define PI 3.1415926535897932384626433

static f32 deg2rad(f32 degrees) {
	return (degrees / 360.f) * 2.f * (f32)PI;
}

static f32 rad2deg(f32 radians) {
	return (radians / (2.f * PI)) * 360.f;
}

typedef f32 vec2 __attribute__((ext_vector_type(2)));
typedef f32 vec3 __attribute__((ext_vector_type(3)));
typedef f32 vec4 __attribute__((ext_vector_type(4)));
typedef i32 ivec2 __attribute__((ext_vector_type(2)));
typedef i32 ivec3 __attribute__((ext_vector_type(3)));
typedef i32 ivec4 __attribute__((ext_vector_type(4)));
typedef f32 mat4 __attribute__((matrix_type(4, 4)));
typedef f32 mat3 __attribute__((matrix_type(3, 3)));
typedef f32 mat2 __attribute__((matrix_type(2, 2)));
typedef f32 mat2x1 __attribute__((matrix_type(2, 1)));
typedef f32 mat3x1 __attribute__((matrix_type(3, 1)));

// mat2x1 <- vec2
static mat2x1 mat2x1_vec2(vec2 v) {
	return *(mat2x1*)(&v);
}

static mat2x1 mat2x1_n(f32 v00, f32 v10) {
	mat2x1 v;
	v[0][0] = v00;
	v[1][0] = v10;
	return v;
}

static f32 vec2_dot(vec2 a, vec2 b) {
	return a.x * b.x + a.y * b.y;
}

// vec2 <- mat2x1
static vec2 vec2_mat2x1(mat2x1 m) {
	return *(vec2*)(&m);
}

static mat3x1 mat3x1_n(f32 v00, f32 v10, f32 v20) {
	mat3x1 v;
	v[0][0] = v00;
	v[1][0] = v10;
	v[2][0] = v20;
	return v;
}

static vec3 vec3_n(f32 x, f32 y, f32 z) {
	return (vec3){x, y, z};
}

static mat3x1 mat3x1_vec3(vec3 v) {
	return mat3x1_n(v.x, v.y, v.z);
}

static vec3 vec3_mat3x1(mat3x1 m) {
	return vec3_n(m[0][0], m[1][0], m[2][0]);
}

static f32 f32_lerp(f32 start, f32 end, f32 progress) {
	Assert(0 <= progress && progress <= 1);
	return start * (1-progress) + end * progress;
}

static vec2 vec2_lerp(vec2 start, vec2 end, f32 progress) {
	Assert(0 <= progress && progress <= 1);
	return start * (1-progress) + end * progress;
}

// framerate-independent lerp substitute
static f32 f32_exp_decay(f32 a, f32 b, f32 decay, f32 dt) {
	return b+(a-b)*exp(-decay*dt);
}

static bool f32_close_to_tol(f32 value, f32 target, f32 tol) {
    f32 diff = value - target;
    if (diff < 0) {
        diff *= -1;
    }
    return diff < tol;
}

static bool f32_close_to(f32 value, f32 target) {
    return f32_close_to_tol(value, target, 0.001);
} 

static u32 f32_ceil(f32 value) {
    return value + 1.0;
} 

static u32 f32_approx(f32 value) {
    return value + 0.5;
} 

static f32 f32_clamp(f32 v, f32 min, f32 max) {
	Assert(min < max);
	if (v < min) {
		return min;
	}
	if (v > max) {
		return max;
	}
	return v;
}

static vec2 vec2_n(f32 x, f32 y) {
	return (vec2){x, y};
}

static vec4 vec4_n(f32 x, f32 y, f32 z, f32 w) {
	return (vec4){x, y, z, w};
}

static vec2 vec2_exp_decay(vec2 a, vec2 b, f32 decay, f32 dt) {
	return b+(a-b)*exp(-decay*dt);
}

static bool vec2_eq(vec2 a, vec2 b) {
	return a.x == b.x && a.y == b.y;
}

static mat4 mat4_n(
	f32 v00, f32 v01, f32 v02, f32 v03,
	f32 v10, f32 v11, f32 v12, f32 v13,
	f32 v20, f32 v21, f32 v22, f32 v23,
	f32 v30, f32 v31, f32 v32, f32 v33
) {
	mat4 res;
	res[0][0] = v00;
	res[0][1] = v01;
	res[0][2] = v02;
	res[0][3] = v03;
	res[1][0] = v10;
	res[1][1] = v11;
	res[1][2] = v12;
	res[1][3] = v13;
	res[2][0] = v20;
	res[2][1] = v21;
	res[2][2] = v22;
	res[2][3] = v23;
	res[3][0] = v30;
	res[3][1] = v31;
	res[3][2] = v32;
	res[3][3] = v33;
	return res;
}

static mat4 mat4_identity(void) {
	return mat4_n(
		1, 0, 0, 0,
		0, 1, 0, 0,
		0, 0, 1, 0,
		0, 0, 0, 1
	);
}

static mat3 mat3_n(
	f32 v00, f32 v01, f32 v02,
	f32 v10, f32 v11, f32 v12,
	f32 v20, f32 v21, f32 v22
) {
	mat3 res;
	res[0][0] = v00;
	res[0][1] = v01;
	res[0][2] = v02;
	res[1][0] = v10;
	res[1][1] = v11;
	res[1][2] = v12;
	res[2][0] = v20;
	res[2][1] = v21;
	res[2][2] = v22;
	return res;
}

static mat3 mat3_identity(void) {
	return mat3_n(
		1, 0, 0,
		0, 1, 0,
		0, 0, 1
	);
}

static mat2 mat2_n(
	f32 v00, f32 v01,
	f32 v10, f32 v11
) {
	mat2 res;
	res[0][0] = v00;
	res[0][1] = v01;
	res[1][0] = v10;
	res[1][1] = v11;
	return res;
}

static mat2 mat2_identity(void) {
	return mat2_n(
		1, 0,
		0, 1
	);
}

#endif // GAME_MATH_H
