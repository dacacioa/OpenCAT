#pragma once

#include <stddef.h>
#include <stdint.h>

/* ATT notification payload is MTU minus the 3-byte ATT header. */
size_t opencat_ble_nus_chunk_size(uint16_t mtu, size_t remaining);
