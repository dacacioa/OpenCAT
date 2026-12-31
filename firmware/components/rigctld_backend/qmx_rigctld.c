#include "qmx_rigctld.h"

#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define QMX_RESPONSE_CAPACITY 32U
#define QMX_FREQUENCY_DIGITS 11U

static const uint8_t frequency_query[] = {'F', 'A', ';'};
static const uint8_t mode_query[] = {'M', 'D', ';'};
static const char error_response[] = "RPRT -1\n";

static int send_response(char *response, size_t capacity, const char *format, ...)
{
    if (response == NULL || capacity == 0U) {
        return -1;
    }
    va_list arguments;
    va_start(arguments, format);
    int length = vsnprintf(response, capacity, format, arguments);
    va_end(arguments);
    if (length < 0 || (size_t)length >= capacity) {
        return -1;
    }
    return length;
}

static int report_error(char *response, size_t capacity)
{
    size_t length = sizeof(error_response) - 1U;
    if (response == NULL || capacity <= length) {
        return -1;
    }
    memcpy(response, error_response, length + 1U);
    return (int)length;
}

static bool query_radio(opencat_qmx_rigctld_context_t *context,
                        const uint8_t *request, size_t request_length,
                        uint8_t *response, size_t capacity, size_t *length)
{
    if (context->transact == NULL) {
        return false;
    }
    uint32_t timeout = context->timeout_ms == 0U ? OPENCAT_QMX_RIGCTLD_TIMEOUT_MS : context->timeout_ms;
    if (context->transact(request, request_length, response, capacity, length,
                          timeout, context->transaction_context) != 0 || *length > capacity) {
        return false;
    }
    return true;
}

static bool parse_frequency(const uint8_t *response, size_t length, uint64_t *frequency_hz)
{
    if (length != 2U + QMX_FREQUENCY_DIGITS + 1U || response[0] != 'F' || response[1] != 'A' ||
        response[length - 1U] != ';') {
        return false;
    }
    uint64_t value = 0U;
    for (size_t index = 2U; index < length - 1U; ++index) {
        if (response[index] < '0' || response[index] > '9') {
            return false;
        }
        value = value * 10U + (uint64_t)(response[index] - '0');
    }
    *frequency_hz = value;
    return true;
}

static const char *mode_name(uint8_t mode_code)
{
    switch (mode_code) {
    case '3': return "CW";
    case '6': return "RTTY";
    case '7': return "CWR";
    case '9': return "RTTYR";
    default: return NULL;
    }
}

static bool parse_mode(const uint8_t *response, size_t length, const char **mode)
{
    if (length != 4U || response[0] != 'M' || response[1] != 'D' || response[3] != ';') {
        return false;
    }
    *mode = mode_name(response[2]);
    return *mode != NULL;
}

int opencat_qmx_rigctld_query(const char *line, char *response,
                              size_t response_capacity, void *opaque_context)
{
    if (line == NULL || response == NULL || opaque_context == NULL || response_capacity == 0U) {
        return -1;
    }
    opencat_qmx_rigctld_context_t *context = opaque_context;
    if (strcmp(line, "f") == 0 || strcmp(line, "\\get_freq") == 0) {
        uint8_t radio_response[QMX_RESPONSE_CAPACITY];
        size_t response_length = 0U;
        uint64_t frequency_hz = 0U;
        if (!query_radio(context, frequency_query, sizeof(frequency_query), radio_response,
                         sizeof(radio_response), &response_length)) {
            /* A transaction failure may leave a late CAT reply; close this client session. */
            return -1;
        }
        if (!parse_frequency(radio_response, response_length, &frequency_hz)) {
            return report_error(response, response_capacity);
        }
        return send_response(response, response_capacity, "%llu\nVFOA\n",
                             (unsigned long long)frequency_hz);
    }
    if (strcmp(line, "m") == 0 || strcmp(line, "\\get_mode") == 0) {
        uint8_t radio_response[QMX_RESPONSE_CAPACITY];
        size_t response_length = 0U;
        const char *mode = NULL;
        if (!query_radio(context, mode_query, sizeof(mode_query), radio_response,
                         sizeof(radio_response), &response_length)) {
            /* A transaction failure may leave a late CAT reply; close this client session. */
            return -1;
        }
        if (!parse_mode(radio_response, response_length, &mode)) {
            return report_error(response, response_capacity);
        }
        return send_response(response, response_capacity, "%s\n0\n", mode);
    }
    if (strcmp(line, "v") == 0 || strcmp(line, "\\get_vfo") == 0) {
        return send_response(response, response_capacity, "VFOA\n");
    }
    if (strcmp(line, "M ?") == 0) {
        return send_response(response, response_capacity, OPENCAT_QMX_RIGCTLD_CAPACITY "\n");
    }
    return report_error(response, response_capacity);
}
