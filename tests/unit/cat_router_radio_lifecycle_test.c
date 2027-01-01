#include "cat_router.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    opencat_cat_router_t router;
    const uint8_t ble_command[] = {'F', 'A', ';', 0x00, 'X'};
    const uint8_t tcp_command[] = {'M', 'D', ';'};
    uint8_t buffer[OPENCAT_CAT_ROUTER_CAPACITY];

    opencat_cat_router_init(&router);
    opencat_cat_router_set_radio_connected(&router, false);
    assert(!opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(!opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_TCP));
    assert(opencat_cat_router_client_write(&router, OPENCAT_CAT_CLIENT_BLE,
                                           ble_command, sizeof(ble_command)) == 0U);

    opencat_cat_router_set_radio_connected(&router, true);
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(opencat_cat_router_client_write(&router, OPENCAT_CAT_CLIENT_BLE,
                                           ble_command, sizeof(ble_command)) == sizeof(ble_command));
    assert(opencat_cat_router_radio_write(&router, ble_command, sizeof(ble_command)) ==
           sizeof(ble_command));

    /* USB DEV_GONE invalidates ownership and both in-flight byte directions. */
    opencat_cat_router_set_radio_connected(&router, false);
    assert(opencat_cat_router_owner(&router) == OPENCAT_CAT_CLIENT_NONE);
    assert(!opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(!opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_TCP));
    assert(opencat_cat_router_read_radio(&router, buffer, sizeof(buffer)) == 0U);
    assert(opencat_cat_router_read_client(&router, OPENCAT_CAT_CLIENT_BLE,
                                          buffer, sizeof(buffer)) == 0U);

    /* A raw TCP session can take ownership only after a new USB connection. */
    opencat_cat_router_set_radio_connected(&router, true);
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_TCP));
    assert(opencat_cat_router_read_radio(&router, buffer, sizeof(buffer)) == 0U);
    assert(opencat_cat_router_read_client(&router, OPENCAT_CAT_CLIENT_TCP,
                                          buffer, sizeof(buffer)) == 0U);
    assert(opencat_cat_router_client_write(&router, OPENCAT_CAT_CLIENT_TCP,
                                           tcp_command, sizeof(tcp_command)) == sizeof(tcp_command));
    assert(opencat_cat_router_read_radio(&router, buffer, sizeof(buffer)) == sizeof(tcp_command));
    assert(memcmp(buffer, tcp_command, sizeof(tcp_command)) == 0);

    /* Disconnecting again also drops TCP ownership; BLE can claim after reconnect. */
    opencat_cat_router_set_radio_connected(&router, false);
    opencat_cat_router_set_radio_connected(&router, true);
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(!opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_TCP));

    puts("CAT router radio lifecycle tests passed.");
    return 0;
}
