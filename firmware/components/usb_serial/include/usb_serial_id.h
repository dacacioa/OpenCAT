#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "usb_descriptor_parser.h"

typedef enum {
    OPENCAT_USB_SERIAL_CDC_ACM,
    OPENCAT_USB_SERIAL_CP210X,
    OPENCAT_USB_SERIAL_FTDI,
    OPENCAT_USB_SERIAL_CH34X,
} opencat_usb_serial_driver_t;

typedef enum {
    OPENCAT_USB_SERIAL_SELECT_SELECTED = 0,
    OPENCAT_USB_SERIAL_SELECT_UNKNOWN,
    OPENCAT_USB_SERIAL_SELECT_AMBIGUOUS,
} opencat_usb_serial_selection_result_t;

typedef struct {
    opencat_usb_serial_selection_result_t result;
    opencat_usb_serial_driver_t driver;
    uint8_t interface_index;
    /* USB interface selection remains manual, including for composite devices. */
    bool interface_selection_required;
} opencat_usb_serial_selection_t;

bool opencat_usb_serial_id_matches(opencat_usb_serial_driver_t driver,
                                   uint16_t vendor_id, uint16_t product_id);

/*
 * Select only a known chipset ID or an unambiguous single CDC communication/data
 * interface pair. The caller must pass counts from a successfully parsed active
 * USB configuration; this never identifies a radio model.
 */
opencat_usb_serial_selection_t opencat_usb_serial_auto_select(
    uint16_t vendor_id, uint16_t product_id,
    uint8_t cdc_communication_interface_count,
    uint8_t cdc_data_interface_count);

/* Resolves a driver and interface only when descriptor evidence is unique. */
opencat_usb_serial_selection_t opencat_usb_serial_auto_select_descriptors(
    uint16_t vendor_id, uint16_t product_id,
    const opencat_usb_descriptor_summary_t *summary);
