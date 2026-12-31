# USB Serial Adapter

This component provides one byte-stream API for CDC-ACM, Silicon Labs CP210x,
and FTDI USB serial devices. The application must select the driver and USB
interface using inspected descriptors or an explicit configuration; the
component does not guess among ambiguous interfaces.

## Supported driver families

| Driver | Supported identifiers | Managed component |
| --- | --- | --- |
| CDC-ACM | Generic CDC-ACM class devices | `espressif/usb_host_cdc_acm` 2.5.0 |
| CP210x | Silicon Labs VID `0x10C4`; CP210x, CP2105, and CP2108 PIDs accepted by the adapter | `espressif/usb_host_cp210x_vcp` 2.2.0 |
| FTDI | FT232 PID `0x6001` and FT231 PID `0x6015`, VID `0x0403` | `espressif/usb_host_ftdi_vcp` 2.1.1 |

The FTDI component documents FT231 and FT232 support and is Apache-2.0
licensed. The CDC-ACM and CP210x components remain separately pinned in the
manifest. Component licenses and source are available from the
[ESP Component Registry](https://components.espressif.com/components/espressif/usb_host_ftdi_vcp).

The common API configures baud rate, data bits, stop bits, and parity, and
provides bounded queued receive chunks with timeout-based reads. Modem-control
lines are explicitly set low after open. Automatic driver detection,
flow-control policy, and hotplug reconnection are not provided by this adapter
yet; callers must not treat a chipset match as radio identification.

## Hardware validation boundary

The source and managed-component dependency are compiled in CI for the ESP32-S3
build configurations. This does not establish that an FTDI adapter enumerates
or communicates correctly on a physical board. USB VBUS and board electrical
behavior require the procedure in `docs/hardware/electrical-safety.md` before
connecting a radio.
