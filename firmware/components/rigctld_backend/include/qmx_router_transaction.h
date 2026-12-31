#pragma once

#include <stddef.h>
#include <stdint.h>

#include "cat_router.h"

typedef uint64_t (*opencat_monotonic_ms_fn)(void *context);
typedef void (*opencat_delay_ms_fn)(uint32_t delay_ms, void *context);

typedef struct {
    opencat_cat_router_t *router;
    opencat_monotonic_ms_fn monotonic_ms;
    opencat_delay_ms_fn delay_ms;
    void *clock_context;
} opencat_qmx_router_transaction_t;

/*
 * Compatible with opencat_cat_transaction_fn. Requires the rigctld listener
 * to own OPENCAT_CAT_CLIENT_RIGCTLD before calling. Reads a single CAT reply
 * through its terminating semicolon and leaves later bytes in the router.
 */
int opencat_qmx_router_transaction(const uint8_t *request, size_t request_length,
                                   uint8_t *response, size_t response_capacity,
                                   size_t *response_length, uint32_t timeout_ms,
                                   void *context);
