#include "usb_serial_id.h"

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
