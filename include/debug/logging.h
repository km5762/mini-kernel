#pragma once

#include "debug/location.h"
#include "graphics/terminal.h"
#include <stdarg.h>

enum log_level {
  LOG_LEVEL_TRACE,
  LOG_LEVEL_DEBUG,
  LOG_LEVEL_INFO,
  LOG_LEVEL_WARN,
  LOG_LEVEL_ERROR
};

struct log_handler {
  void (*handle)(void *data, enum log_level level,
                 const struct debug_location *ctx, const char *fmt,
                 va_list args);
  void *data;
};

#define LOG_TRACE(handler, ...)                                                \
  log_write(handler, LOG_LEVEL_TRACE,                                          \
            &(struct debug_location){__FILE__, __LINE__, __func__},            \
            __VA_ARGS__)

#define LOG_DEBUG(handler, ...)                                                \
  log_write(handler, LOG_LEVEL_DEBUG,                                          \
            &(struct debug_location){__FILE__, __LINE__, __func__},            \
            __VA_ARGS__)

#define LOG_INFO(handler, ...)                                                 \
  log_write(handler, LOG_LEVEL_INFO,                                           \
            &(struct debug_location){__FILE__, __LINE__, __func__},            \
            __VA_ARGS__)

#define LOG_WARN(handler, ...)                                                 \
  log_write(handler, LOG_LEVEL_WARN,                                           \
            &(struct debug_location){__FILE__, __LINE__, __func__},            \
            __VA_ARGS__)

#define LOG_ERROR(handler, ...)                                                \
  log_write(handler, LOG_LEVEL_ERROR,                                          \
            &(struct debug_location){__FILE__, __LINE__, __func__},            \
            __VA_ARGS__)

void log_write(struct log_handler handler, enum log_level level,
               const struct debug_location *location, const char *fmt, ...);

void log_write_va(struct log_handler handler, enum log_level level,
                  const struct debug_location *location, const char *fmt,
                  va_list args);

struct log_handler log_create_handler_terminal(struct terminal *terminal);
