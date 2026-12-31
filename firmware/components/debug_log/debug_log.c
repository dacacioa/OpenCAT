#include "opencat_debug_log.h"

#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>

#include "esp_log.h"

#define OPENCAT_DEBUG_LOG_LINE_CAPACITY 512U

static vprintf_like_t previous_log_sink;
static bool sink_started;

static int capturing_log_sink(const char *format, va_list arguments)
{
    char line[OPENCAT_DEBUG_LOG_LINE_CAPACITY];
    va_list capture_arguments;
    va_copy(capture_arguments, arguments);
    const int formatted_length = vsnprintf(line, sizeof(line), format, capture_arguments);
    va_end(capture_arguments);

    if (formatted_length > 0) {
        size_t stored_length = (size_t)formatted_length;
        if (stored_length >= sizeof(line)) {
            stored_length = sizeof(line) - 1U;
        }
        opencat_debug_log_append(line, stored_length);
    }

    va_list output_arguments;
    va_copy(output_arguments, arguments);
    const int output_length = previous_log_sink != NULL
                                  ? previous_log_sink(format, output_arguments)
                                  : vprintf(format, output_arguments);
    va_end(output_arguments);
    return output_length;
}

void opencat_debug_log_start(void)
{
    if (!sink_started) {
        previous_log_sink = esp_log_set_vprintf(capturing_log_sink);
        sink_started = true;
    }
}
