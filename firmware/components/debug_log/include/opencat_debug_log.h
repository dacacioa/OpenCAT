#pragma once

#include <stddef.h>
#include <stdint.h>

#define OPENCAT_DEBUG_LOG_CAPACITY 8192U

/* Redirects ESP-IDF log output through a bounded in-memory copy and preserves the previous sink. */
void opencat_debug_log_start(void);

/* Copies the newest retained log bytes as a NUL-terminated string. */
size_t opencat_debug_log_snapshot(char *destination, size_t capacity);

/* Internal sink entry point; kept public so the portable ring can be host-tested. */
void opencat_debug_log_append(const char *text, size_t length);
