#include "ble_nus_chunks.h"

size_t opencat_ble_nus_chunk_size(uint16_t mtu, size_t remaining)
{
    if (mtu <= 3U || remaining == 0U) {
        return 0;
    }
    const size_t payload_limit = (size_t)mtu - 3U;
    return remaining < payload_limit ? remaining : payload_limit;
}
