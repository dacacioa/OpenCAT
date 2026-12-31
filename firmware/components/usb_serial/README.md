# USB Serial Adapter

This component provides one byte-stream API for CDC-ACM, Silicon Labs CP210x,
FTDI, and CH34x USB serial devices. The application selects the driver and USB
interface using inspected descriptors or an explicit configuration. The
descriptor-aware selector recognizes the pinned chipset IDs only when one
interface is present, and selects generic CDC-ACM only when exactly one CDC
communication/data pair is present. It returns unknown or ambiguous for
incomplete or multiple evidence. The bridge applies the resolved CDC
communication interface; composite devices remain unresolved until the user
selects an interface. The helper does not identify a radio.

## Supported driver families

| Driver | Supported identifiers | Managed component |
| --- | --- | --- |
| CDC-ACM | Generic CDC-ACM class devices | `espressif/usb_host_cdc_acm` 2.5.0 |
| CP210x | Silicon Labs VID `0x10C4`; CP210x, CP2105, and CP2108 PIDs accepted by the adapter | `espressif/usb_host_cp210x_vcp` 2.2.0 |
| FTDI | FT232 PID `0x6001` and FT231 PID `0x6015`, VID `0x0403` | `espressif/usb_host_ftdi_vcp` 2.1.1 |
| CH34x | CH340 PIDs `0x7522`/`0x7523` and CH341 PID `0x5523`, VID `0x1A86` | `espressif/usb_host_ch34x_vcp` 2.2.1 |

The Espressif FTDI component documents FT231 and FT232 support. The Espressif
CH34x component documents CH340 and CH341 support, describes its implementation
as limited because the vendor does not publish a full specification, and does
not claim CH343 support. Both components are Apache-2.0 licensed. The CDC-ACM,
CP210x, FTDI, and CH34x components are pinned separately in the manifest.
Sources and licenses are listed in the [ESP Component Registry for FTDI](https://components.espressif.com/components/espressif/usb_host_ftdi_vcp)
and [ESP Component Registry for CH34x](https://components.espressif.com/components/espressif/usb_host_ch34x_vcp/versions/2.2.1/readme).

The common API configures baud rate, data bits, stop bits, and parity, and
provides bounded queued receive chunks with timeout-based reads. Modem-control
lines are explicitly set low after open. The bridge performs passive USB
enumeration and hotplug reconnection, but does not send CAT probes during
discovery. A detected USB serial chipset is not treated as radio identification.
Automatic selection is permitted only with unique descriptor evidence; unknown
or ambiguous devices require explicit profile, driver, and interface selection
in the local setup page and a reconnect. CH34x support is limited to the PIDs
listed above; CH343 and other WCH variants are not included.

## Hardware validation boundary

The source and managed-component dependency must pass the ESP32-S3 CI build
before integration is considered build-verified. A successful compile would
not establish that an adapter enumerates or communicates correctly on a
physical board. USB VBUS and board electrical behavior require the procedure in
`docs/hardware/electrical-safety.md` before connecting a radio.
