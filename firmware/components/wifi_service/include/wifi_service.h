#pragma once

#include <stdbool.h>
#include <stdatomic.h>
#include <stdint.h>

#include "esp_err.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "opencat_config.h"
#include "opencat_wifi_policy.h"

#define OPENCAT_WIFI_RECONNECT_LIMIT 5U
#define OPENCAT_WIFI_SERVICE_INITIALIZER {0}

typedef struct {
    esp_netif_t *netif;
    esp_event_handler_instance_t wifi_event_instance;
    esp_event_handler_instance_t ip_event_instance;
    uint8_t reconnect_attempts;
    opencat_wifi_policy_t policy;
    bool initialized;
    atomic_bool started;
    bool owns_netif;
    bool owns_wifi;
    bool wifi_started;
    bool wifi_handler_registered;
    bool ip_handler_registered;
    bool mdns_started;
} opencat_wifi_service_t;

esp_err_t opencat_wifi_service_start(opencat_wifi_service_t *service,
                                     const opencat_config_t *config);
esp_err_t opencat_wifi_service_stop(opencat_wifi_service_t *service);

