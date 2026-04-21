#ifndef LINUX_SDL_IMPL_H
#define LINUX_SDL_IMPL_H

#include "../msk/defines.h"  // IWYU pragma: export

#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <dlfcn.h>

static void msk_assert_impl(bool condition, const char* message, const char* file, int lineno) {
	if (!condition) {
		char msg[1024] = {0}; 
		int size = snprintf(msg, ArrayLen(msg), "%s:%d: %s\n", file, lineno, message);

		int res = write(2, msg, size);
		Unused(res);
		__builtin_trap();
		exit(1);
	}
}

#include "../msk/logging.h"

static void msk_log_callback(LogLevel level, const char* file, i32 lineno, const char *msg, i32 msg_len) {
	char print_msg[LOG_MAX_MESSAGE_LENGTH + 256];
	static const char *log_level_ansi_color[LOG_LEVEL_COUNT] = {
		[LOG_ERROR] = "\033[0;31m",
		[LOG_WARN] = "\033[0;33m",
	};
	const char *color = log_level_ansi_color[level];
	if (!color) {
		color = "";
	}
	i32 size = stbsp_snprintf(print_msg, ArrayLen(print_msg), "%s[%s] %-80s %30s:%d\033[0m\n", color, LOG_LEVEL_NAME[level], msg, file, lineno);
	write(2, print_msg, size);
}

// hot reload interface
static void* msk_dlib_open(const char *path) {
	return dlopen(path, RTLD_NOW);
}

static bool msk_dlib_close(void *dlib) {
	return !dlclose(dlib);
}

static void* msk_dlib_get_proc_addr(void *dlib, const char* proc_name) {
	return dlsym(dlib, proc_name);
}

#endif // LINUX_SDL_IMPL_H
