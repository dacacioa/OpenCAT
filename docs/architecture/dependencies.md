# Dependency and License Notes

## Project license

OpenCAT-authored files use Apache-2.0. This permissive license includes an express patent grant and supports redistribution of source and firmware. ESP-IDF and prospective Espressif components use permissive licenses, but every dependency must be checked at the pinned version before inclusion. Keep third-party notices and licenses when required.

## Initial dependency baseline

| Dependency | Version policy | License review |
|---|---|---|
| ESP-IDF | `v5.5.2` | Review Espressif `COPYING` and bundled component notices at the pinned tag. |
| `espressif/usb_host_cdc_acm` | `2.5.0` | Espressif component, Apache-2.0; supports CDC-ACM and CDC-like vendor-specific devices on ESP32-S3. |
| `espressif/usb_host_cp210x_vcp` | `2.2.0` | Espressif component, Apache-2.0; CP210x-specific VCP integration layered on the CDC host driver. |
| `espressif/mdns` | `1.15.1` | Espressif component; local multicast DNS service discovery. Review its included license at the pinned release. |
| NimBLE host | Bundled with ESP-IDF `v5.5.2` | ESP-IDF NimBLE host is enabled through the IDF Bluetooth Kconfig; no separate registry dependency is added. |
| ESP Web Tools | Pin exact web component version before first deployment | Review upstream package license and transitive dependencies. |
| Python host tooling | Standard library only initially | No runtime third-party packages planned. |

The passive diagnostic image currently uses the ESP-IDF USB Host API. CDC-ACM and CP210x managed components are pinned in the `usb_serial` component manifest so ESP-IDF's component manager resolves them when that component is in the build graph. Reassess USB Host API migration before ESP-IDF 6.x, where the host stack is distributed separately.
