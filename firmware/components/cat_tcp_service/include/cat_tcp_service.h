#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "cat_router.h"
#include "opencat_config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define OPENCAT_RAW_CAT_TCP_PORT 5000U
#define OPENCAT_RIGCTLD_TCP_PORT 4532U
#define OPENCAT_TCP_LINE_CAPACITY 128U

typedef enum {
    OPENCAT_TCP_PROTOCOL_RAW_CAT = 0,
    OPENCAT_TCP_PROTOCOL_RIGCTLD_READ_ONLY,
} opencat_tcp_protocol_t;

typedef int (*opencat_rigctld_query_callback_t)(const char *line, char *response,
                                                size_t response_capacity, void *context);

typedef struct {
    opencat_tcp_protocol_t protocol;
    uint16_t port;
    uint32_t client_timeout_ms;
    bool bind_loopback_only;
    opencat_cat_router_t *router;
    opencat_rigctld_query_callback_t rigctld_query;
    void *rigctld_context;
    TaskHandle_t task;
    int listen_socket;
    int client_socket;
    volatile bool running;
    bool enabled_by_persisted_config;
} opencat_cat_tcp_service_t;

/* Defaults to loopback binding and the protocol's standard port. */
int opencat_cat_tcp_service_init(opencat_cat_tcp_service_t *service,
                                 opencat_tcp_protocol_t protocol,
                                 opencat_cat_router_t *router,
                                 opencat_rigctld_query_callback_t rigctld_query,
                                 void *rigctld_context);
int opencat_cat_tcp_service_start(opencat_cat_tcp_service_t *service);
int opencat_cat_tcp_service_apply_config(opencat_cat_tcp_service_t *service,
                                         const opencat_config_t *config);
void opencat_cat_tcp_service_stop(opencat_cat_tcp_service_t *service);
