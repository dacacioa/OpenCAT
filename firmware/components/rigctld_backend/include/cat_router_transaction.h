#pragma once

#include <stdint.h>

#include "cat_router.h"

typedef uint64_t (*opencat_monotonic_ms_fn)(void *context);
typedef void (*opencat_delay_ms_fn)(uint32_t delay_ms, void *context);

typedef struct {
    opencat_cat_router_t *router;
    opencat_monotonic_ms_fn monotonic_ms;
    opencat_delay_ms_fn delay_ms;
    void *clock_context;
} opencat_cat_router_transaction_t;
