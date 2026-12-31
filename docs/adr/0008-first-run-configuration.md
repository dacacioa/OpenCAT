# ADR 0008: First-run local configuration

- Status: Accepted for development firmware
- Date: 2026-12-31

## Context

The embedded configuration server already had authenticated NVS-backed settings, but no bridge runtime started Wi-Fi or served the page. A device with no saved network settings therefore had no local configuration path. Radio configuration also depended on Kconfig values baked into the image.

## Decision

Bridge mode initializes NVS, loads a versioned configuration record, and starts the Wi-Fi service and authenticated HTTP setup page. On first run, when neither Station nor AP mode is configured, it starts a WPA2 access point with SSID `OpenCat` and password `OpenCAT-Setup`. The HTTP page uses temporary credentials `OpenCat` / `OpenCat`, which can be changed through the page. A connected phone receives a DHCP lease and opens `http://192.168.4.1/`.

Persist radio profile, USB vendor/product IDs, driver selection, interface, and serial framing in NVS. A user-configured bridge startup reads those fields after reboot. Keep the public installer responsible for installing firmware; device configuration is performed by the page served by the running ESP32.

## Consequences

- Initial setup uses fixed development credentials; users should change the web login before exposing the device on a shared network.
- The saved settings can be changed without rebuilding firmware.
- NVS schema version 3 invalidates older records and restores defaults; future schema changes need an explicit migration or documented reset.
- The current bridge still requires VID/PID and serial settings and does not apply the radio profile to automatic USB enumeration. This ADR does not claim automatic radio detection.
- HTTP Basic credentials are sent over plain HTTP. Use the WPA2-protected first-run AP or a trusted local network; do not expose the setup server to the public Internet.
- The credential flow and AP behavior still require ESP-IDF compilation and hardware validation.
