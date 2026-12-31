#pragma once

#include <stddef.h>
#include <stdint.h>

#define OPENCAT_ICOM_CIV_DEFAULT_RADIO_ADDRESS 0x94U
#define OPENCAT_ICOM_CIV_DEFAULT_CONTROLLER_ADDRESS 0xE0U
#define OPENCAT_ICOM_CIV_RIGCTLD_TIMEOUT_MS 1000U
#define OPENCAT_ICOM_CIV_RIGCTLD_CAPACITY "LSB USB AM CW RTTY FM CWR RTTYR"

typedef int (*opencat_icom_civ_transaction_fn)(const uint8_t *request, size_t request_length,
                                               uint8_t *response, size_t response_capacity,
                                               size_t *response_length, uint32_t timeout_ms,
                                               void *context);

typedef struct {
    opencat_icom_civ_transaction_fn transact;
    void *transaction_context;
    uint8_t radio_address;
    uint8_t controller_address;
    uint32_t timeout_ms;
} opencat_icom_civ_rigctld_context_t;

/* Read-only rigctld callback for IC-7300 CI-V commands 0x03 and 0x04. */
int opencat_icom_civ_rigctld_query(const char *line, char *response,
                                   size_t response_capacity, void *context);
