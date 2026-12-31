#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    OPENCAT_USB_SERIAL_CDC_ACM,
    OPENCAT_USB_SERIAL_CP210X,
    OPENCAT_USB_SERIAL_FTDI,
    OPENCAT_USB_SERIAL_CH34X,
} opencat_usb_serial_driver_t;

bool opencat_usb_serial_id_matches(opencat_usb_serial_driver_t driver,
                                   uint16_t vendor_id, uint16_t product_id);
