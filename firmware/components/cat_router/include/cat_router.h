#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OPENCAT_CAT_ROUTER_CAPACITY 256U

typedef enum {
    OPENCAT_CAT_CLIENT_NONE = 0,
    OPENCAT_CAT_CLIENT_BLE,
    OPENCAT_CAT_CLIENT_TCP,
    OPENCAT_CAT_CLIENT_RIGCTLD,
} opencat_cat_client_t;

typedef struct {
    uint8_t bytes[OPENCAT_CAT_ROUTER_CAPACITY];
    size_t head;
    size_t size;
} opencat_cat_ring_t;

typedef struct {
    opencat_cat_client_t owner;
    bool radio_connected;
    opencat_cat_ring_t to_radio;
    opencat_cat_ring_t to_client;
    void (*lock)(void *context);
    void (*unlock)(void *context);
    void *synchronization_context;
} opencat_cat_router_t;

/* Calls remain portable; install a pair of synchronization callbacks before sharing across tasks. */
void opencat_cat_router_init(opencat_cat_router_t *router);
/* Routers start disconnected. A disconnect drops the owner and both byte queues atomically. */
void opencat_cat_router_set_radio_connected(opencat_cat_router_t *router, bool connected);
bool opencat_cat_router_set_synchronizer(opencat_cat_router_t *router,
                                         void (*lock)(void *context),
                                         void (*unlock)(void *context),
                                         void *context);
opencat_cat_client_t opencat_cat_router_owner(opencat_cat_router_t *router);
bool opencat_cat_router_claim(opencat_cat_router_t *router, opencat_cat_client_t client);
bool opencat_cat_router_release(opencat_cat_router_t *router, opencat_cat_client_t client);
size_t opencat_cat_router_client_write(opencat_cat_router_t *router, opencat_cat_client_t client,
                                       const uint8_t *bytes, size_t length);
size_t opencat_cat_router_radio_write(opencat_cat_router_t *router, const uint8_t *bytes,
                                      size_t length);
size_t opencat_cat_router_read_radio(opencat_cat_router_t *router, uint8_t *bytes, size_t capacity);
size_t opencat_cat_router_read_client(opencat_cat_router_t *router, opencat_cat_client_t client,
                                      uint8_t *bytes, size_t capacity);
