#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "usb/cdc_host_types.h"
#include "usb_serial_id.h"

#define OPENCAT_USB_SERIAL_RX_CHUNK_SIZE 256U
#define OPENCAT_USB_SERIAL_RX_QUEUE_DEPTH 64U

typedef struct {
    uint32_t baud_rate;
    uint8_t data_bits;
    uint8_t stop_bits; /* 1 or 2; 1.5 stop bits are intentionally unsupported. */
    uint8_t parity;    /* CDC coding: 0 none, 1 odd, 2 even. */
} opencat_usb_serial_line_config_t;

typedef struct {
    opencat_usb_serial_driver_t driver;
    uint16_t vendor_id;
    uint16_t product_id;
    uint8_t device_address;
    uint8_t interface_index;
    uint32_t connection_timeout_ms;
    opencat_usb_serial_line_config_t line;
} opencat_usb_serial_config_t;

typedef struct opencat_usb_serial_device opencat_usb_serial_device_t;

/* The USB Host library must already be installed by the board/application layer. */
esp_err_t opencat_usb_serial_driver_install(void);
esp_err_t opencat_usb_serial_driver_uninstall(void);
esp_err_t opencat_usb_serial_open(const opencat_usb_serial_config_t *config,
                                  opencat_usb_serial_device_t **device);
/* Start queuing receive bytes after the application has established a CAT owner. */
esp_err_t opencat_usb_serial_receive_enable(opencat_usb_serial_device_t *device);
esp_err_t opencat_usb_serial_write(opencat_usb_serial_device_t *device, const uint8_t *data,
                                   size_t length, uint32_t timeout_ms);
esp_err_t opencat_usb_serial_read(opencat_usb_serial_device_t *device, uint8_t *data,
                                  size_t capacity, uint32_t timeout_ms, size_t *bytes_read);
esp_err_t opencat_usb_serial_close(opencat_usb_serial_device_t *device);
