#include "qmx_router_transaction.h"

#include <string.h>

#define DEFAULT_TRANSACTION_TIMEOUT_MS 1000U
#define POLL_DELAY_MS 1U

int opencat_qmx_router_transaction(const uint8_t *request, size_t request_length,
                                   uint8_t *response, size_t response_capacity,
                                   size_t *response_length, uint32_t timeout_ms,
                                   void *opaque_context)
{
    opencat_cat_router_transaction_t *context = opaque_context;
    if (context == NULL || context->router == NULL || context->monotonic_ms == NULL ||
        context->delay_ms == NULL || request == NULL || request_length == 0U ||
        response == NULL || response_length == NULL || response_capacity == 0U ||
        opencat_cat_router_owner(context->router) != OPENCAT_CAT_CLIENT_RIGCTLD) {
        return -1;
    }
    *response_length = 0U;
    if (timeout_ms == 0U) {
        timeout_ms = DEFAULT_TRANSACTION_TIMEOUT_MS;
    }
    const uint64_t start_ms = context->monotonic_ms(context->clock_context);

    size_t request_offset = 0U;
    while (request_offset < request_length) {
        request_offset += opencat_cat_router_client_write(
            context->router, OPENCAT_CAT_CLIENT_RIGCTLD,
            request + request_offset, request_length - request_offset);
        if (request_offset < request_length) {
            if (context->monotonic_ms(context->clock_context) - start_ms >= timeout_ms) {
                return -1;
            }
            context->delay_ms(POLL_DELAY_MS, context->clock_context);
        }
    }

    while (*response_length < response_capacity) {
        if (context->monotonic_ms(context->clock_context) - start_ms >= timeout_ms) {
            return -1;
        }
        uint8_t byte = 0U;
        if (opencat_cat_router_read_client(context->router, OPENCAT_CAT_CLIENT_RIGCTLD,
                                           &byte, 1U) == 1U) {
            response[(*response_length)++] = byte;
            if (byte == ';') {
                return 0;
            }
        } else {
            if (context->monotonic_ms(context->clock_context) - start_ms >= timeout_ms) {
                return -1;
            }
            context->delay_ms(POLL_DELAY_MS, context->clock_context);
        }
    }
    return -1;
}
