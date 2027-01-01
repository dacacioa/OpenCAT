# OpenCAT BLE Management Service

## Purpose

OpenCAT provides a separate, read-only Bluetooth Low Energy GATT service for device status and diagnostics. The standard Nordic UART Service remains unchanged and is the only service UUID included in the advertising packet. A connected central can discover the management service after connecting.

The management characteristics do not accept writes. Reading them does not send CAT commands to the radio, manipulate RTS/DTR, or change configuration. The provider must not place Wi-Fi passwords, web credentials, or other secrets in status fields.

## Service and characteristics

UUIDs are 128-bit values in canonical notation. Characteristic values are UTF-8 text without a trailing NUL byte. Each read is a current snapshot; clients should allow for a value to change between reads.

Values can be longer than the default ATT payload. Clients must use the GATT long-read procedure (Read Blob requests with increasing offsets) to retrieve the complete value. The server returns the suffix beginning at the requested offset and reports Invalid Offset when the offset is beyond the value. Provider values are bounded by their fixed-size fields in `opencat_ble_management_status_t`; the largest fields are 95 UTF-8 bytes plus the terminator. A client should tolerate a status value changing between separate reads.

| Attribute | UUID | Access | Value format |
| --- | --- | --- | --- |
| OpenCAT Management Service | `d1a1c001-1a2b-4c3d-8e4f-4f5043415400` | Primary service | — |
| Device Information | `d1a1c002-1a2b-4c3d-8e4f-4f5043415400` | Read | `firmware=<compiled ESP-IDF app version>;hardware=<version>` |
| Radio Identity | `d1a1c003-1a2b-4c3d-8e4f-4f5043415400` | Read | `profile=<id>;model=<model>;confidence=<level>` |
| USB Status | `d1a1c004-1a2b-4c3d-8e4f-4f5043415400` | Read | Provider-defined short status, such as connected/disconnected and VID:PID |
| Serial Settings | `d1a1c005-1a2b-4c3d-8e4f-4f5043415400` | Read | Provider-defined baud, framing, driver, and interface summary |
| Diagnostics | `d1a1c006-1a2b-4c3d-8e4f-4f5043415400` | Read | Provider-defined bounded diagnostic summary without secrets; bridge includes the boot reset reason |
| Capabilities | `d1a1c007-1a2b-4c3d-8e4f-4f5043415400` | Read | Provider-defined supported transport and protocol summary |

If no provider is registered, the service returns explicit unavailable/unresolved defaults and reports hardware as `unverified`.

## Firmware integration

Before calling `opencat_ble_nus_start()`, an application may call `opencat_ble_management_set_status_provider(provider, context)`. The callback fills `opencat_ble_management_status_t` and returns `ESP_OK` on success. Its fields have fixed capacities, and the GATT access callback enforces termination before forming a response. Returning an error causes the read to fail with an ATT unlikely-error response.

The callback should copy a consistent runtime snapshot quickly. It must not block on network I/O or perform CAT transactions. A separate diagnostics characteristic is not a log streaming channel; it returns a bounded summary only.

The bridge gets its firmware version from the running image's `esp_app_desc_t` through `esp_app_get_description()`. If the app descriptor or version string is unavailable, the management value uses `unknown`. The app version is bounded by the fixed BLE management field and is returned as UTF-8 text.

API reference: [ESP-IDF v5.5.2 application version and app descriptor APIs](https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32/api-reference/system/misc_system_api.html#app-version).

The bridge logs the ESP reset-reason code at startup and reports it through the diagnostics characteristic. Brownout resets also produce an explicit error log advising inspection of the supply and USB load. This reports the MCU reset classification; it does not measure USB VBUS or prove a power fault's source.

## Compatibility and security

- The NUS service and characteristic UUIDs, access flags, notification behavior, device name, and advertising service list remain unchanged.
- Management data is readable by any connected BLE central. It contains status only; it is not an authenticated configuration or control interface.
- Unknown or ambiguous radio detection must be reported as unresolved. Do not infer the radio model from a shared USB serial chipset.
- Hardware validation remains false until physical validation is completed.
