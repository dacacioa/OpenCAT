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
    return client == OPENCAT_CAT_CLIENT_BLE || client == OPENCAT_CAT_CLIENT_TCP ||
           client == OPENCAT_CAT_CLIENT_RIGCTLD;
}

static void acquire(opencat_cat_router_t *router)
{
    if (router->lock != NULL) {
        router->lock(router->synchronization_context);
    }
}

static void release(opencat_cat_router_t *router)
{
    if (router->unlock != NULL) {
        router->unlock(router->synchronization_context);
    }
}

void opencat_cat_router_init(opencat_cat_router_t *router)
{
    if (router != NULL) {
        memset(router, 0, sizeof(*router));
    }
}

void opencat_cat_router_set_radio_connected(opencat_cat_router_t *router, bool connected)
{
    if (router == NULL) {
        return;
    }
    acquire(router);
    router->radio_connected = connected;
    if (!connected) {
        router->owner = OPENCAT_CAT_CLIENT_NONE;
        memset(&router->to_radio, 0, sizeof(router->to_radio));
        memset(&router->to_client, 0, sizeof(router->to_client));
    }
    release(router);
}

bool opencat_cat_router_set_synchronizer(opencat_cat_router_t *router,
                                         void (*lock)(void *context),
                                         void (*unlock)(void *context),
                                         void *context)
{
    if (router == NULL || ((lock == NULL) != (unlock == NULL))) {
        return false;
    }
    router->lock = lock;
    router->unlock = unlock;
    router->synchronization_context = context;
    return true;
}

opencat_cat_client_t opencat_cat_router_owner(opencat_cat_router_t *router)
{
    if (router == NULL) {
        return OPENCAT_CAT_CLIENT_NONE;
    }
    acquire(router);
    const opencat_cat_client_t owner = router->owner;
    release(router);
    return owner;
}

bool opencat_cat_router_claim(opencat_cat_router_t *router, opencat_cat_client_t client)
{
    if (router == NULL || !valid_client(client)) {
        return false;
    }
    acquire(router);
    const bool claimed = router->radio_connected &&
                         (router->owner == OPENCAT_CAT_CLIENT_NONE || router->owner == client);
    if (claimed) {
        router->owner = client;
    }
    release(router);
    return claimed;
}

bool opencat_cat_router_release(opencat_cat_router_t *router, opencat_cat_client_t client)
{
    if (router == NULL || !valid_client(client)) {
        return false;
    }
    acquire(router);
    const bool released = router->owner == client;
    if (released) {
        router->owner = OPENCAT_CAT_CLIENT_NONE;
        memset(&router->to_radio, 0, sizeof(router->to_radio));
        memset(&router->to_client, 0, sizeof(router->to_client));
    }
    release(router);
    return released;
}

size_t opencat_cat_router_client_write(opencat_cat_router_t *router, opencat_cat_client_t client,
                                       const uint8_t *bytes, size_t length)
{
    if (router == NULL || bytes == NULL || !valid_client(client)) {
        return 0;
    }
    acquire(router);
    const size_t written = router->radio_connected && router->owner == client
                               ? ring_write(&router->to_radio, bytes, length)
                               : 0U;
    release(router);
    return written;
}

size_t opencat_cat_router_radio_write(opencat_cat_router_t *router, const uint8_t *bytes,
                                      size_t length)
{
    if (router == NULL || bytes == NULL) {
        return 0;
    }
    acquire(router);
    const size_t written = router->radio_connected && router->owner != OPENCAT_CAT_CLIENT_NONE
                               ? ring_write(&router->to_client, bytes, length)
                               : 0U;
    release(router);
    return written;
}

size_t opencat_cat_router_read_radio(opencat_cat_router_t *router, uint8_t *bytes, size_t capacity)
{
    if (router == NULL || bytes == NULL) {
        return 0;
    }
    acquire(router);
    const size_t read = router->radio_connected ? ring_read(&router->to_radio, bytes, capacity) : 0U;
    release(router);
    return read;
}

size_t opencat_cat_router_read_client(opencat_cat_router_t *router, opencat_cat_client_t client,
                                      uint8_t *bytes, size_t capacity)
{
    if (router == NULL || bytes == NULL || !valid_client(client)) {
        return 0;
    }
    acquire(router);
    const size_t read = router->radio_connected && router->owner == client
                            ? ring_read(&router->to_client, bytes, capacity)
                            : 0U;
    release(router);
    return read;
}
