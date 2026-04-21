#ifndef GAME_LOGGING_H
#define GAME_LOGGING_H

#include <stdarg.h>
#include "defines.h"

#define STB_SPRINTF_STATIC
#define STB_SPRINTF_IMPLEMENTATION
#include <stb_sprintf.h>

#define LOG_LEVEL_STACK_SIZE 8
#define LOG_MAX_MESSAGES 2048
#define LOG_MAX_MESSAGE_LENGTH 256
#define LOG_MAX_FILE_LENGTH 128

typedef enum {
	LOG_TRACE = 0,
	LOG_DEBUG,
	LOG_INFO,
	LOG_WARN,
	LOG_ERROR,
	LOG_LEVEL_COUNT,
} LogLevel;

static const char *LOG_LEVEL_NAME[LOG_LEVEL_COUNT] = {
	[LOG_TRACE] = "TRACE",
	[LOG_DEBUG] = "DEBUG",
	[LOG_INFO] = "INFO",
	[LOG_WARN] = "WARN",
	[LOG_ERROR] = "ERROR"
};

typedef struct {
	LogLevel level;
	i32 lineno;
	i32 size;
	char text[LOG_MAX_MESSAGE_LENGTH];
	char file[LOG_MAX_FILE_LENGTH];
} LogMessage;

typedef void Func_log_callback(LogLevel level, const char* file, i32 lineno, const char *msg, i32 msg_len);

typedef struct {
	Func_log_callback *callback;
	LogLevel level;

	u32 next_message;
	LogMessage messages[LOG_MAX_MESSAGES]; // ring buffer
} Logger;

static void logger_message(Logger *l, LogLevel level, const char *file, int lineno, const char *fmt, ...) STBSP__ATTRIBUTE_FORMAT(5,6);

#define logger_trace(logger, ...) logger_message(logger, LOG_TRACE, __FILE__, __LINE__, __VA_ARGS__)
#define logger_debug(logger, ...) logger_message(logger, LOG_DEBUG, __FILE__, __LINE__, __VA_ARGS__)
#define logger_info(logger, ...)  logger_message(logger, LOG_INFO, __FILE__, __LINE__, __VA_ARGS__)
#define logger_warn(logger, ...)  logger_message(logger, LOG_WARN, __FILE__, __LINE__, __VA_ARGS__)
#define logger_error(logger, ...) logger_message(logger, LOG_ERROR, __FILE__, __LINE__, __VA_ARGS__)

static void logger_message(Logger *l, LogLevel level, const char *file, int lineno, const char *fmt, ...) {
	if (level < l->level || !fmt || !fmt[0]) return;
	Assert(0 <= level && level < LOG_LEVEL_COUNT);

	va_list args;
	va_start(args, fmt);

	u32 msg_idx = 0;
	do {
		msg_idx = AtomicLoad(&l->next_message);
	} while (!AtomicCompareExchange(&l->next_message, &msg_idx, (msg_idx + 1) % LOG_MAX_MESSAGES));

	LogMessage *msg = &l->messages[msg_idx];

	msg->level = level;
	msg->size = stbsp_vsnprintf(msg->text, ArrayLen(msg->text), fmt, args);
	Assert(msg->size && "Nothing printed in this message");

	i32 i = 0;
	for (; (i < LOG_MAX_FILE_LENGTH-1) && file[i]; i++) {
		msg->file[i] = file[i];
	}
	msg->file[i] = 0;

	msg->lineno = lineno;

	if (l->callback) {
		l->callback(msg->level, msg->file, msg->lineno, msg->text, msg->size);
	}

	va_end(args);
}

#endif // GAME_LOGGING_H
