#include "usb_serial_id.h"

#include <stddef.h>

bool opencat_usb_serial_id_matches(opencat_usb_serial_driver_t driver,
                                   uint16_t vendor_id, uint16_t product_id)
{
    switch (driver) {
    case OPENCAT_USB_SERIAL_CDC_ACM:
        return true;
    case OPENCAT_USB_SERIAL_CP210X:
        return vendor_id == 0x10C4U &&
               (product_id == 0xEA60U || product_id == 0xEA70U || product_id == 0xEA71U);
    case OPENCAT_USB_SERIAL_FTDI:
        return vendor_id == 0x0403U && (product_id == 0x6001U || product_id == 0x6015U);
    case OPENCAT_USB_SERIAL_CH34X:
        return vendor_id == 0x1A86U &&
               (product_id == 0x7522U || product_id == 0x7523U || product_id == 0x5523U);
    default:
        return false;
    }
}

opencat_usb_serial_selection_t opencat_usb_serial_auto_select(
    uint16_t vendor_id, uint16_t product_id,
    uint8_t cdc_communication_interface_count,
    uint8_t cdc_data_interface_count)
{
    opencat_usb_serial_selection_t selection = {
        .result = OPENCAT_USB_SERIAL_SELECT_UNKNOWN,
        .driver = OPENCAT_USB_SERIAL_CDC_ACM,
        .interface_selection_required = true,
    };

    const opencat_usb_serial_driver_t known_drivers[] = {
        OPENCAT_USB_SERIAL_CP210X,
        OPENCAT_USB_SERIAL_FTDI,
        OPENCAT_USB_SERIAL_CH34X,
    };
    for (size_t index = 0; index < sizeof(known_drivers) / sizeof(known_drivers[0]); ++index) {
        if (opencat_usb_serial_id_matches(known_drivers[index], vendor_id, product_id)) {
            selection.result = OPENCAT_USB_SERIAL_SELECT_SELECTED;
            selection.driver = known_drivers[index];
            return selection;
        }
    }

    /* A known chipset vendor with an unsupported PID must not fall through to CDC. */
    if (vendor_id == 0x10C4U || vendor_id == 0x0403U || vendor_id == 0x1A86U) {
        return selection;
    }

    if (cdc_communication_interface_count > 1U || cdc_data_interface_count > 1U) {
        selection.result = OPENCAT_USB_SERIAL_SELECT_AMBIGUOUS;
        return selection;
    }
    if (cdc_communication_interface_count == 1U && cdc_data_interface_count == 1U) {
        selection.result = OPENCAT_USB_SERIAL_SELECT_SELECTED;
        selection.driver = OPENCAT_USB_SERIAL_CDC_ACM;
    }
    return selection;
}

opencat_usb_serial_selection_t opencat_usb_serial_auto_select_descriptors(
    uint16_t vendor_id, uint16_t product_id,
    const opencat_usb_descriptor_summary_t *summary)
{
    opencat_usb_serial_selection_t selection = {
        .result = OPENCAT_USB_SERIAL_SELECT_UNKNOWN,
        .driver = OPENCAT_USB_SERIAL_CDC_ACM,
        .interface_index = 0U,
        .interface_selection_required = true,
    };
    if (summary == NULL) {
        return selection;
    }

    const opencat_usb_serial_driver_t known_drivers[] = {
        OPENCAT_USB_SERIAL_CP210X,
        OPENCAT_USB_SERIAL_FTDI,
        OPENCAT_USB_SERIAL_CH34X,
    };
    for (size_t index = 0U; index < sizeof(known_drivers) / sizeof(known_drivers[0]); ++index) {
        if (!opencat_usb_serial_id_matches(known_drivers[index], vendor_id, product_id)) {
            continue;
        }
        if (summary->unique_interface_count != 1U) {
            selection.result = summary->unique_interface_count == 0U
                                   ? OPENCAT_USB_SERIAL_SELECT_UNKNOWN
                                   : OPENCAT_USB_SERIAL_SELECT_AMBIGUOUS;
            return selection;
        }
        selection.result = OPENCAT_USB_SERIAL_SELECT_SELECTED;
        selection.driver = known_drivers[index];
        selection.interface_index = summary->first_interface_number;
        selection.interface_selection_required = false;
        return selection;
    }

    if (vendor_id == 0x10C4U || vendor_id == 0x0403U || vendor_id == 0x1A86U) {
        return selection;
    }
    if (summary->unique_cdc_communication_interface_count > 1U ||
        summary->unique_cdc_data_interface_count > 1U) {
        selection.result = OPENCAT_USB_SERIAL_SELECT_AMBIGUOUS;
        return selection;
    }
    if (summary->unique_cdc_communication_interface_count == 1U &&
        summary->unique_cdc_data_interface_count == 1U &&
        summary->first_cdc_communication_interface != summary->first_cdc_data_interface) {
        selection.result = OPENCAT_USB_SERIAL_SELECT_SELECTED;
        selection.driver = OPENCAT_USB_SERIAL_CDC_ACM;
        selection.interface_index = summary->first_cdc_communication_interface;
        selection.interface_selection_required = false;
    }
    return selection;
}
