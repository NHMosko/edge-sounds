#ifndef MSK_GLOBALS_H
#define MSK_GLOBALS_H

#include "defines.h"
#include "logging.h"

// NOTE: these should probably be "const" in a per frame basis
// they're here mostly for convenient access by any game function

static f32 msk_dt;
static Logger *msk_logger;

#define log_trace(...) (msk_logger ? logger_trace(msk_logger, __VA_ARGS__) : noop)
#define log_debug(...) (msk_logger ? logger_debug(msk_logger, __VA_ARGS__) : noop)
#define log_info(...) (msk_logger ? logger_info(msk_logger, __VA_ARGS__) : noop)
#define log_warn(...) (msk_logger ? logger_warn(msk_logger, __VA_ARGS__) : noop)
#define log_error(...) (msk_logger ? logger_error(msk_logger, __VA_ARGS__) : noop)

#endif // MSK_GLOBALS_H
