#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "esp_err.h"

#define OPENCAT_BLE_NUS_RX_CAPACITY 512U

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
