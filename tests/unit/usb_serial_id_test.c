#include <assert.h>
#include <stdio.h>

#include "usb_serial_id.h"

static void test_conservative_auto_selection(void)
{
    opencat_usb_serial_selection_t selection = opencat_usb_serial_auto_select(
        0x10C4U, 0xEA60U, 0U, 0U);
    assert(selection.result == OPENCAT_USB_SERIAL_SELECT_SELECTED);
    assert(selection.driver == OPENCAT_USB_SERIAL_CP210X);
    assert(selection.interface_selection_required);

    selection = opencat_usb_serial_auto_select(0x0403U, 0x6001U, 1U, 1U);
    assert(selection.result == OPENCAT_USB_SERIAL_SELECT_SELECTED);
    assert(selection.driver == OPENCAT_USB_SERIAL_FTDI);

    selection = opencat_usb_serial_auto_select(0x1A86U, 0x7522U, 0U, 0U);
    assert(selection.result == OPENCAT_USB_SERIAL_SELECT_SELECTED);
    assert(selection.driver == OPENCAT_USB_SERIAL_CH34X);

    selection = opencat_usb_serial_auto_select(0x1234U, 0x5678U, 1U, 1U);
    assert(selection.result == OPENCAT_USB_SERIAL_SELECT_SELECTED);
    assert(selection.driver == OPENCAT_USB_SERIAL_CDC_ACM);

    selection = opencat_usb_serial_auto_select(0x1234U, 0x5678U, 0U, 0U);
    assert(selection.result == OPENCAT_USB_SERIAL_SELECT_UNKNOWN);
    selection = opencat_usb_serial_auto_select(0x1234U, 0x5678U, 1U, 0U);
    assert(selection.result == OPENCAT_USB_SERIAL_SELECT_UNKNOWN);
    selection = opencat_usb_serial_auto_select(0x1234U, 0x5678U, 2U, 2U);
    assert(selection.result == OPENCAT_USB_SERIAL_SELECT_AMBIGUOUS);
    selection = opencat_usb_serial_auto_select(0x10C4U, 0x1234U, 1U, 1U);
    assert(selection.result == OPENCAT_USB_SERIAL_SELECT_UNKNOWN);
    selection = opencat_usb_serial_auto_select(0x1A86U, 0x55D3U, 1U, 1U);
    assert(selection.result == OPENCAT_USB_SERIAL_SELECT_UNKNOWN);
}

int main(void)
{
    assert(opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_CDC_ACM, 0x1234U, 0x5678U));
    assert(opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_CP210X, 0x10C4U, 0xEA60U));
    assert(opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_CP210X, 0x10C4U, 0xEA70U));
    assert(opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_CP210X, 0x10C4U, 0xEA71U));
    assert(!opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_CP210X, 0x0403U, 0x6001U));
    assert(opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_FTDI, 0x0403U, 0x6001U));
    assert(opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_FTDI, 0x0403U, 0x6015U));
    assert(!opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_FTDI, 0x0403U, 0x6010U));
    assert(opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_CH34X, 0x1A86U, 0x7522U));
    assert(opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_CH34X, 0x1A86U, 0x7523U));
    assert(opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_CH34X, 0x1A86U, 0x5523U));
    assert(!opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_CH34X, 0x1A86U, 0x55D3U));
    assert(!opencat_usb_serial_id_matches(OPENCAT_USB_SERIAL_CH34X, 0x303AU, 0x1001U));
    assert(!opencat_usb_serial_id_matches((opencat_usb_serial_driver_t)99, 0x1A86U, 0x7522U));

    test_conservative_auto_selection();

    puts("OpenCAT USB serial ID tests passed.");
    return 0;
}
