#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "esp_err.h"

#define OPENCAT_BLE_NUS_RX_CAPACITY 512U
#define OPENCAT_BLE_MANAGEMENT_DIAGNOSTICS_CAPACITY 96U
#define OPENCAT_BLE_MANAGEMENT_CAPABILITIES_CAPACITY 96U

typedef struct {
    char firmware_version[24];
    char hardware_version[32];
    char radio_profile[24];
    char radio_model[48];
    char detection_confidence[16];
    char usb_status[48];
    char serial_settings[96];
    char diagnostics[OPENCAT_BLE_MANAGEMENT_DIAGNOSTICS_CAPACITY];
    char capabilities[OPENCAT_BLE_MANAGEMENT_CAPABILITIES_CAPACITY];
} opencat_ble_management_status_t;

typedef esp_err_t (*opencat_ble_management_status_provider_t)(
    opencat_ble_management_status_t *status, void *context);

/* Register a read-only status provider before starting the NUS service. */
esp_err_t opencat_ble_management_set_status_provider(
    opencat_ble_management_status_provider_t provider, void *context);

/* Start the NUS peripheral. Call once after the ESP-IDF controller is ready. */
esp_err_t opencat_ble_nus_start(void);

/* Stop advertising and disconnect the active client. The shared NimBLE stack stays initialized. */
esp_err_t opencat_ble_nus_stop(void);

/* Read received NUS bytes; returns ESP_ERR_TIMEOUT when no data arrives in time. */
esp_err_t opencat_ble_nus_read(uint8_t *destination, size_t capacity,
                               size_t *bytes_read, uint32_t timeout_ms);

/* Send an ordered byte stream as MTU-aware notifications; failure leaves the unsent suffix to caller. */
esp_err_t opencat_ble_nus_notify(const uint8_t *data, size_t length);
/* Sends as much as NimBLE accepts and reports the exact accepted prefix. */
esp_err_t opencat_ble_nus_notify_some(const uint8_t *data, size_t length, size_t *bytes_sent);

/* True while a NUS central is connected; notification subscription is separate. */
bool opencat_ble_nus_is_connected(void);
/* True only after the NUS central subscribes to TX notifications. */
bool opencat_ble_nus_notifications_enabled(void);
