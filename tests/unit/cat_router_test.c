#include "cat_router.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    opencat_cat_router_t router;
    const uint8_t command[] = {'F', 'A', ';', 0x00, 'X'};
    uint8_t buffer[OPENCAT_CAT_ROUTER_CAPACITY];

    opencat_cat_router_init(&router);
    opencat_cat_router_set_radio_connected(&router, true);
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(!opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_TCP));
    assert(opencat_cat_router_client_write(&router, OPENCAT_CAT_CLIENT_TCP, command,
                                           sizeof(command)) == 0);
    assert(opencat_cat_router_client_write(&router, OPENCAT_CAT_CLIENT_BLE, command,
                                           sizeof(command)) == sizeof(command));
    assert(opencat_cat_router_read_radio(&router, buffer, sizeof(buffer)) == sizeof(command));
    assert(memcmp(buffer, command, sizeof(command)) == 0);

    memset(buffer, 0xA5, sizeof(buffer));
    assert(opencat_cat_router_radio_write(&router, buffer, sizeof(buffer)) == sizeof(buffer));
    assert(opencat_cat_router_radio_write(&router, buffer, 1) == 0);
    assert(opencat_cat_router_read_client(&router, OPENCAT_CAT_CLIENT_TCP, buffer, 1) == 0);
    assert(opencat_cat_router_read_client(&router, OPENCAT_CAT_CLIENT_BLE, buffer, 3) == 3);
    assert(opencat_cat_router_radio_write(&router, buffer, 3) == 3);
    assert(opencat_cat_router_read_client(&router, OPENCAT_CAT_CLIENT_BLE, buffer,
                                          sizeof(buffer)) == sizeof(buffer));
    assert(opencat_cat_router_read_client(&router, OPENCAT_CAT_CLIENT_BLE, buffer, 1) == 0);

    assert(opencat_cat_router_release(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(!opencat_cat_router_release(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_TCP));
    assert(opencat_cat_router_read_client(&router, OPENCAT_CAT_CLIENT_TCP, buffer, sizeof(buffer)) == 0);

    assert(opencat_cat_router_release(&router, OPENCAT_CAT_CLIENT_TCP));
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(opencat_cat_router_client_write(&router, OPENCAT_CAT_CLIENT_BLE, command,
                                           sizeof(command)) == sizeof(command));
    assert(opencat_cat_router_radio_write(&router, command, sizeof(command)) == sizeof(command));
    assert(opencat_cat_router_release(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_TCP));
    assert(opencat_cat_router_read_radio(&router, buffer, sizeof(buffer)) == 0);
    assert(opencat_cat_router_read_client(&router, OPENCAT_CAT_CLIENT_TCP, buffer, sizeof(buffer)) == 0);

    uint8_t saturated[OPENCAT_CAT_ROUTER_CAPACITY];
    memset(saturated, 0x5A, sizeof(saturated));
    assert(opencat_cat_router_client_write(&router, OPENCAT_CAT_CLIENT_TCP, saturated,
                                           sizeof(saturated) - 1U) == sizeof(saturated) - 1U);
    assert(opencat_cat_router_client_write(&router, OPENCAT_CAT_CLIENT_TCP, command,
                                           sizeof(command)) == 1U);
    assert(opencat_cat_router_client_write(&router, OPENCAT_CAT_CLIENT_TCP, command + 1,
                                           sizeof(command) - 1U) == 0U);
    assert(opencat_cat_router_read_radio(&router, buffer, sizeof(buffer)) == sizeof(buffer));
    assert(memcmp(buffer + sizeof(buffer) - 1U, command, 1U) == 0);

    puts("CAT router tests passed.");
    return 0;
}
