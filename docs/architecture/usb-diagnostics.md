# USB Host Diagnostic Firmware

The initial diagnostic image is deliberately passive. It initializes the ESP-IDF USB Host library, queues connection events to a task, opens newly enumerated devices, and reports VID/PID plus configuration, interface, and endpoint descriptors. It sends no CAT commands or other payloads and does not change PTT, CW, RTS, or DTR.

Configuration parsing lives in `firmware/components/usb_descriptor_parser`, a C component with no ESP-IDF dependency. It validates descriptor lengths and bounds, reports interface and endpoint fields, and counts CDC communication/data interface classes. These class counts are descriptor hints only; they do not prove a USB serial chipset or supported host driver. Host fixtures test CDC, composite, unknown, truncated, and malformed descriptor streams.

The diagnostic fetches manufacturer and product string descriptors when the host library provides them, converts them with a bounded UTF-16LE parser, and passes the strings to conservative passive radio matching. Logs report whether strings were available and any candidate profile, but never print raw strings. The serial-number string is not read. QMX product-name matching is a candidate only; it has not been checked against physical devices. A shared serial chipset is not treated as a radio model.

The diagnostic tracks one USB device at a time. Descriptor iteration reports interfaces and endpoints; passive driver selection reports an exact supported chipset candidate or requires manual selection when CDC interface evidence is missing or ambiguous. It never opens a serial driver or sends payloads. CDC interface classes are hints and do not establish that a working CDC-ACM transport can communicate with the device. Board-specific VBUS control and hub support remain unverified.

The board's USB VBUS path must be inspected and measured before using a radio. Host controller initialization is not evidence that the connector supplies safe VBUS.
