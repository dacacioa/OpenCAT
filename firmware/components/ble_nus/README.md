# BLE Nordic UART Service component

This ESP-IDF component exposes the standard NUS service and is intended to be
started by a future bridge application after NVS and the Bluetooth controller
are initialized. It advertises as `OpenCAT`, accepts writes through RX, and
notifies TX subscribers. The callback copies incoming bytes to a bounded
512-byte FreeRTOS stream buffer; callers consume it with
`opencat_ble_nus_read`. RX overflow returns an ATT insufficient-resources error
instead of silently truncating data.

`opencat_ble_nus_notify` fragments a byte stream using the negotiated ATT MTU.
It returns an error if NimBLE cannot accept a fragment; the caller must retain
and retry the unsent suffix. The component does not add framing, so ASCII and
binary CAT streams are preserved. The receive path verifies the exact byte
count copied from NimBLE's mbuf. `opencat_ble_nus_stop` stops advertising,
terminates an active connection, and clears queued RX data. The shared NimBLE
host remains initialized so another service can continue using it.

The component is wired into the opt-in bridge image; the passive diagnostic
image remains the default. Its GATT access is open to a connected BLE central and does not require pairing or
encryption. A product bridge must make and validate an explicit security policy
before it routes bytes to a radio. NUS interoperability and RF behavior have
not been tested on hardware.

The portable chunk-size helper is host tested. ESP-IDF component compilation is
covered by CI; hardware interoperability is not.
