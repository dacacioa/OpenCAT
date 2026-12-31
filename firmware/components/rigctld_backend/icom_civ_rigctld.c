#include "icom_civ_rigctld.h"

#include <stdbool.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define CI_V_PREAMBLE 0xFEU
#define CI_V_TERMINATOR 0xFDU
#define CI_V_FREQUENCY_COMMAND 0x03U
#define CI_V_MODE_COMMAND 0x04U
#define CI_V_FREQUENCY_BCD_BYTES 5U
#define CI_V_FREQUENCY_RESPONSE_LENGTH 11U
#define CI_V_MODE_RESPONSE_LENGTH 8U
#define CI_V_RESPONSE_CAPACITY 16U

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

static bool addresses_valid(const opencat_icom_civ_rigctld_context_t *context)
{
    return context->radio_address >= 0x02U && context->radio_address <= 0xDFU &&
           context->controller_address != context->radio_address &&
           context->controller_address != CI_V_PREAMBLE &&
           context->controller_address != CI_V_TERMINATOR;
}

static int transact_query(opencat_icom_civ_rigctld_context_t *context,
                          uint8_t command, uint8_t *response, size_t capacity,
                          size_t *response_length)
{
    if (context->transact == NULL || !addresses_valid(context)) {
        return -1;
    }
    const uint8_t request[] = {
        CI_V_PREAMBLE, CI_V_PREAMBLE, context->radio_address,
        context->controller_address, command, CI_V_TERMINATOR,
    };
    uint32_t timeout = context->timeout_ms == 0U
                          ? OPENCAT_ICOM_CIV_RIGCTLD_TIMEOUT_MS
                          : context->timeout_ms;
    if (context->transact(request, sizeof(request), response, capacity, response_length,
                          timeout, context->transaction_context) != 0 ||
        *response_length > capacity) {
        return -1;
    }
    return 0;
}

static bool response_header_valid(const uint8_t *frame, size_t length,
                                  const opencat_icom_civ_rigctld_context_t *context,
                                  uint8_t command, size_t expected_length)
{
    return length == expected_length && frame[0] == CI_V_PREAMBLE &&
           frame[1] == CI_V_PREAMBLE && frame[2] == context->controller_address &&
           frame[3] == context->radio_address && frame[4] == command &&
           frame[length - 1U] == CI_V_TERMINATOR;
}

static bool parse_frequency(const uint8_t *frame, size_t length,
                            const opencat_icom_civ_rigctld_context_t *context,
                            uint64_t *frequency_hz)
{
    if (!response_header_valid(frame, length, context, CI_V_FREQUENCY_COMMAND,
                               CI_V_FREQUENCY_RESPONSE_LENGTH)) {
        return false;
    }
    uint64_t value = 0U;
    for (size_t byte_index = CI_V_FREQUENCY_BCD_BYTES; byte_index > 0U; --byte_index) {
        uint8_t byte = frame[4U + byte_index];
        uint8_t tens = (uint8_t)(byte >> 4U);
        uint8_t ones = (uint8_t)(byte & 0x0FU);
        if (tens > 9U || ones > 9U) {
            return false;
        }
        value = value * 10U + tens;
        value = value * 10U + ones;
    }
    *frequency_hz = value;
    return true;
}

static const char *mode_name(uint8_t code)
{
    switch (code) {
    case 0x00U: return "LSB";
    case 0x01U: return "USB";
    case 0x02U: return "AM";
    case 0x03U: return "CW";
    case 0x04U: return "RTTY";
    case 0x05U: return "FM";
    case 0x07U: return "CWR";
    case 0x08U: return "RTTYR";
    default: return NULL;
    }
}

static bool parse_mode(const uint8_t *frame, size_t length,
                       const opencat_icom_civ_rigctld_context_t *context,
                       const char **mode)
{
    if (!response_header_valid(frame, length, context, CI_V_MODE_COMMAND,
                               CI_V_MODE_RESPONSE_LENGTH) ||
        frame[6] < 0x01U || frame[6] > 0x03U) {
        return false;
    }
    *mode = mode_name(frame[5]);
    return *mode != NULL;
}

int opencat_icom_civ_rigctld_query(const char *line, char *response,
                                   size_t response_capacity, void *opaque_context)
{
    if (line == NULL || response == NULL || opaque_context == NULL || response_capacity == 0U) {
        return -1;
    }
    opencat_icom_civ_rigctld_context_t *context = opaque_context;
    if (strcmp(line, "f") == 0 || strcmp(line, "\\get_freq") == 0) {
        uint8_t frame[CI_V_RESPONSE_CAPACITY];
        size_t length = 0U;
        uint64_t frequency_hz = 0U;
        if (transact_query(context, CI_V_FREQUENCY_COMMAND, frame, sizeof(frame), &length) != 0) {
            return -1;
        }
        if (!parse_frequency(frame, length, context, &frequency_hz)) {
            return report_error(response, response_capacity);
        }
        return send_response(response, response_capacity, "%llu\nVFOA\n",
                             (unsigned long long)frequency_hz);
    }
    if (strcmp(line, "m") == 0 || strcmp(line, "\\get_mode") == 0) {
        uint8_t frame[CI_V_RESPONSE_CAPACITY];
        size_t length = 0U;
        const char *mode = NULL;
        if (transact_query(context, CI_V_MODE_COMMAND, frame, sizeof(frame), &length) != 0) {
            return -1;
        }
        if (!parse_mode(frame, length, context, &mode)) {
            return report_error(response, response_capacity);
        }
        return send_response(response, response_capacity, "%s\n0\n", mode);
    }
    if (strcmp(line, "v") == 0 || strcmp(line, "\\get_vfo") == 0) {
        return send_response(response, response_capacity, "VFOA\n");
    }
    if (strcmp(line, "M ?") == 0) {
        return send_response(response, response_capacity, OPENCAT_ICOM_CIV_RIGCTLD_CAPACITY "\n");
    }
    return report_error(response, response_capacity);
}
