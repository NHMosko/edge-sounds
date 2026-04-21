#ifndef WINDOWS_SDL_IMPL_H
#define WINDOWS_SDL_IMPL_H

#include "../msk/defines.h"

#undef GAME_API_EXPORT
#define GAME_API_EXPORT __declspec(dllexport)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <stdio.h>

static void msk_assert_impl(bool condition, const char* message, const char* file, int lineno) {
	if (!condition) {
		char msg[1024] = {0}; 
		int size = snprintf(msg, ArrayLen(msg), "%s:%d: %s\n", file, lineno, message);

		OutputDebugStringA(msg);
		MessageBoxA(NULL, msg, NULL, MB_OK);

		__builtin_trap();
		_Exit(1);
	}
}

#include "../msk/logging.h"

static void msk_log_callback(LogLevel level, const char* file, i32 lineno, const char *msg, i32 msg_len) {
	char print_msg[LOG_MAX_MESSAGE_LENGTH + 128];
	i32 size = stbsp_snprintf(print_msg, ArrayLen(print_msg), "[%s] %s | %s:%d\n", LOG_LEVEL_NAME[level], msg, file, lineno);
	OutputDebugStringA(print_msg);
	fprintf(stderr, "%s\n", print_msg);
}

// hot reload interface
static void* msk_dlib_open(const char *path) {
	return LoadLibraryA(path);
}

static bool msk_dlib_close(void *dlib) {
	return FreeLibrary(dlib);
}

static void* msk_dlib_get_proc_addr(void *dlib, const char* proc_name) {
	return (void*)GetProcAddress(dlib, proc_name);
}

#endif // WINDOWS_SDL_IMPL_H
