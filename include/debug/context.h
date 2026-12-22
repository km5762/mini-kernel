#pragma once

#include <debug/logging.h>
#include <panic.h>

struct debug_context {
  struct panic_handler panic;
  struct log_handler log;
};
