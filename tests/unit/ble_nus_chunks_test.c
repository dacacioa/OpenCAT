#include "ble_nus_chunks.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    assert(opencat_ble_nus_chunk_size(23, 100) == 20);
    assert(opencat_ble_nus_chunk_size(100, 10) == 10);
    assert(opencat_ble_nus_chunk_size(3, 10) == 0);
    assert(opencat_ble_nus_chunk_size(23, 0) == 0);
    puts("BLE NUS chunk tests passed.");
    return 0;
}
