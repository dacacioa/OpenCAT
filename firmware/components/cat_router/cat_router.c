#include "cat_router.h"

#include <string.h>

static size_t ring_write(opencat_cat_ring_t *ring, const uint8_t *bytes, size_t length)
{
    size_t available = OPENCAT_CAT_ROUTER_CAPACITY - ring->size;
    size_t count = length < available ? length : available;
    size_t tail = (ring->head + ring->size) % OPENCAT_CAT_ROUTER_CAPACITY;

    for (size_t index = 0; index < count; ++index) {
        ring->bytes[(tail + index) % OPENCAT_CAT_ROUTER_CAPACITY] = bytes[index];
    }
    ring->size += count;
    return count;
}

static size_t ring_read(opencat_cat_ring_t *ring, uint8_t *bytes, size_t capacity)
{
    size_t count = capacity < ring->size ? capacity : ring->size;

    for (size_t index = 0; index < count; ++index) {
        bytes[index] = ring->bytes[(ring->head + index) % OPENCAT_CAT_ROUTER_CAPACITY];
    }
    ring->head = (ring->head + count) % OPENCAT_CAT_ROUTER_CAPACITY;
    ring->size -= count;
    return count;
}

static bool valid_client(opencat_cat_client_t client)
{
    return client == OPENCAT_CAT_CLIENT_BLE || client == OPENCAT_CAT_CLIENT_TCP;
}

void opencat_cat_router_init(opencat_cat_router_t *router)
{
    if (router != NULL) {
        memset(router, 0, sizeof(*router));
    }
}

bool opencat_cat_router_claim(opencat_cat_router_t *router, opencat_cat_client_t client)
{
    if (router == NULL || !valid_client(client) ||
        (router->owner != OPENCAT_CAT_CLIENT_NONE && router->owner != client)) {
        return false;
    }
    router->owner = client;
    return true;
}

bool opencat_cat_router_release(opencat_cat_router_t *router, opencat_cat_client_t client)
{
    if (router == NULL || !valid_client(client) || router->owner != client) {
        return false;
    }
    router->owner = OPENCAT_CAT_CLIENT_NONE;
    memset(&router->to_radio, 0, sizeof(router->to_radio));
    memset(&router->to_client, 0, sizeof(router->to_client));
    return true;
}

size_t opencat_cat_router_client_write(opencat_cat_router_t *router, opencat_cat_client_t client,
                                       const uint8_t *bytes, size_t length)
{
    if (router == NULL || bytes == NULL || router->owner != client || !valid_client(client)) {
        return 0;
    }
    return ring_write(&router->to_radio, bytes, length);
}

size_t opencat_cat_router_radio_write(opencat_cat_router_t *router, const uint8_t *bytes,
                                      size_t length)
{
    if (router == NULL || bytes == NULL || router->owner == OPENCAT_CAT_CLIENT_NONE) {
        return 0;
    }
    return ring_write(&router->to_client, bytes, length);
}

size_t opencat_cat_router_read_radio(opencat_cat_router_t *router, uint8_t *bytes, size_t capacity)
{
    if (router == NULL || bytes == NULL) {
        return 0;
    }
    return ring_read(&router->to_radio, bytes, capacity);
}

size_t opencat_cat_router_read_client(opencat_cat_router_t *router, opencat_cat_client_t client,
                                      uint8_t *bytes, size_t capacity)
{
    if (router == NULL || bytes == NULL || router->owner != client || !valid_client(client)) {
        return 0;
    }
    return ring_read(&router->to_client, bytes, capacity);
}
