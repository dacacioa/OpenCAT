#pragma once

#include <stddef.h>
#include <stdint.h>

#include "cat_router_transaction.h"

/* Binary CI-V transaction adapter; unlike QMX ASCII CAT, it frames at 0xFD. */
int opencat_icom_civ_router_transaction(const uint8_t *request, size_t request_length,
                                        uint8_t *response, size_t response_capacity,
                                        size_t *response_length, uint32_t timeout_ms,
                                        void *context);
