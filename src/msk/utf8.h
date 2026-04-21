#ifndef MSK_UTF8_H
#define MSK_UTF8_H

#include "defines.h"

static i32 utf8_next(const char *utf8, const char **next_utf8) {
	if (BitMatch(*utf8, 0, 0b10000000)) {
		if (next_utf8) *next_utf8 = utf8 + 1;
		// ascii, just return
		return *utf8;
	}
	if (BitMatch(*utf8, 0b10000000, 0b11000000)) {
		do {
			// continuation byte, find next
			utf8++;
		} while (BitMatch(*utf8, 0b10000000, 0b11000000));
		if (next_utf8) *next_utf8 = utf8;

		// this was a replacement character, next should be valid
		return 0xFFFD;
	}

	u32 codepoint = 0;
	i32 bytes = 0;
	if (BitMatch(*utf8, 0b11000000, 0b11100000)) {
		bytes = 2;
		codepoint = *utf8 & 0b00011111;
	} else if (BitMatch(*utf8, 0b11100000, 0b11110000)) {
		bytes = 3;
		codepoint = *utf8 & 0b00001111;
	} else if (BitMatch(*utf8, 0b11110000, 0b11111000)) {
		bytes = 4;
		codepoint = *utf8 & 0b00000111;
	} else {
		if (next_utf8) *next_utf8 = utf8 + 1;
		return 0xFFFD;
	}

	// WARN: does not check bad encodings
	for (i32 i = 1; i < bytes; ++i) {
		codepoint = (codepoint << 6) | (utf8[i] & 0b00111111);
	}
	if (next_utf8) *next_utf8 = utf8 + bytes;
	return codepoint;
}

typedef struct {
	u8 bytes;
	char value[5];
} char_utf8;

static char_utf8 utf8_from_codepoint(i32 codepoint) {
	char_utf8 ret = {0};
	if (codepoint <= 0x7F) {
		ret.value[0] = codepoint;
		ret.bytes = 1;
	} else if (codepoint <= 0x7FF) {
		ret.value[0] = 0b11000000 | ((u8)(codepoint >> 6) & 0b00011111);
		ret.value[1] = 0b10000000 | ((u8)(codepoint) & 0b00111111);
		ret.bytes = 2;
	} else if (codepoint <= 0xFFFF) {
		ret.value[0] = 0b11100000 | ((u8)(codepoint >> (6 * 2)) & 0b00001111);
		ret.value[1] = 0b10000000 | ((u8)(codepoint >> 6) & 0b00111111);
		ret.value[2] = 0b10000000 | ((u8)(codepoint) & 0b00111111);
		ret.bytes = 3;
	} else if (codepoint <= 0x10FFFF) {
		ret.value[0] = 0b11110000 | ((u8)(codepoint >> (6 * 3)) & 0b00000111);
		ret.value[1] = 0b10000000 | ((u8)(codepoint >> (6 * 2)) & 0b00111111);
		ret.value[2] = 0b10000000 | ((u8)(codepoint >> 6) & 0b00111111);
		ret.value[3] = 0b10000000 | ((u8)(codepoint) & 0b00111111);
		ret.bytes = 4;
	} else {
		// Bad codepoint, return replacement
		return utf8_from_codepoint(0xFFFD);
	}
	return ret;
}

static u32 utf8_len(const char *utf8) {
	u32 sum = 0;
	for (i32 c = utf8_next(utf8, &utf8); c; c = utf8_next(utf8, &utf8)) {
		sum++;
	}
	return sum;
}

#endif // MSK_UTF8_H
