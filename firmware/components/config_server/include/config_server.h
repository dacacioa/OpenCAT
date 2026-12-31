#pragma once

#include "esp_err.h"
#include "esp_http_server.h"
#include "opencat_config.h"

#define OPENCAT_STATUS_PROFILE_CAPACITY 24U
#define OPENCAT_STATUS_MODEL_CAPACITY 48U
#define OPENCAT_STATUS_CONFIDENCE_CAPACITY 16U
#define OPENCAT_STATUS_DRIVER_CAPACITY 16U
#define OPENCAT_STATUS_OWNER_CAPACITY 16U

typedef struct {
    bool usb_present;
    bool radio_connected;
    bool ble_connected;
    bool raw_tcp_enabled;
    bool rigctld_enabled;
    uint16_t usb_vendor_id;
    uint16_t usb_product_id;
    uint8_t usb_interface;
    char radio_profile[OPENCAT_STATUS_PROFILE_CAPACITY];
    char radio_model[OPENCAT_STATUS_MODEL_CAPACITY];
    char detection_confidence[OPENCAT_STATUS_CONFIDENCE_CAPACITY];
    char serial_driver[OPENCAT_STATUS_DRIVER_CAPACITY];
    char cat_owner[OPENCAT_STATUS_OWNER_CAPACITY];
} opencat_runtime_status_t;

typedef void (*opencat_config_status_provider_t)(opencat_runtime_status_t *status,
                                                 void *context);

typedef struct {
    httpd_handle_t http_server;
    opencat_config_status_provider_t status_provider;
    void *status_provider_context;
} opencat_config_server_t;

void opencat_config_server_init(opencat_config_server_t *server);
/* Registers an in-process snapshot provider; no provider means disconnected defaults. */
void opencat_config_server_set_status_provider(opencat_config_server_t *server,
                                               opencat_config_status_provider_t provider,
                                               void *context);
/* Loads validated settings from NVS, or returns factory defaults when absent. */
esp_err_t opencat_config_load(opencat_config_t *config);

/* Starts an HTTP server on the already-configured local network interface. */
esp_err_t opencat_config_server_start(opencat_config_server_t *server);
esp_err_t opencat_config_server_stop(opencat_config_server_t *server);
