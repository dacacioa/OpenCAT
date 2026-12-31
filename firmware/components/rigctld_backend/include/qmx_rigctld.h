#pragma once

#include <stddef.h>
#include <stdint.h>

#define OPENCAT_QMX_RIGCTLD_TIMEOUT_MS 1000U
#define OPENCAT_QMX_RIGCTLD_CAPACITY "CW CWR RTTY RTTYR"

typedef int (*opencat_cat_transaction_fn)(const uint8_t *request, size_t request_length,
                                          uint8_t *response, size_t response_capacity,
                                          size_t *response_length, uint32_t timeout_ms,
                                          void *context);

typedef struct {
    opencat_cat_transaction_fn transact;
    void *transaction_context;
    uint32_t timeout_ms;
} opencat_qmx_rigctld_context_t;

/* Callback for cat_tcp_service's rigctld query hook. Only read operations are supported. */
int opencat_qmx_rigctld_query(const char *line, char *response,
                              size_t response_capacity, void *context);

