# ADR 0008: First-run local configuration

- Status: Accepted for development firmware
- Date: 2026-12-31

## Context

The embedded configuration server already had authenticated NVS-backed settings, but no bridge runtime started Wi-Fi or served the page. A device with no saved network settings therefore had no local configuration path. Radio configuration also depended on Kconfig values baked into the image.

## Decision

Bridge mode initializes NVS, loads a versioned configuration record, and starts the Wi-Fi service and authenticated HTTP setup page. On first run, when neither Station nor AP mode is configured, it starts a WPA2 access point named `OpenCAT-Setup` with a random password and uses a separate random bearer token. Both values are printed to the USB-UART debug console for the physically local setup session. The page is available at `http://192.168.4.1/` while connected to the setup AP.

Persist radio profile, USB vendor/product IDs, driver selection, interface, and serial framing in NVS. A user-configured bridge startup reads those fields after reboot. Keep the public installer responsible for installing firmware; device configuration is performed by the page served by the running ESP32.

## Consequences

- Initial setup requires access to the board's USB-UART diagnostic console to obtain the random AP password and bearer token.
- The saved settings can be changed without rebuilding firmware.
- NVS schema version 2 invalidates version 1 records and restores defaults; future schema changes need an explicit migration or documented reset.
- The current bridge still requires VID/PID and serial settings and does not apply the radio profile to automatic USB enumeration. This ADR does not claim automatic radio detection.
- Plain HTTP is acceptable only on the WPA2-protected first-run AP or a trusted local network. Do not expose the setup server to the public Internet.
- The credential flow and AP behavior still require ESP-IDF compilation and hardware validation.
