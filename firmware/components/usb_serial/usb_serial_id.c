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
