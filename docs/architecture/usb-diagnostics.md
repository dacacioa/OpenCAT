# USB Host Diagnostic Firmware

The initial diagnostic image is deliberately passive. It initializes the ESP-IDF USB Host library, queues connection events to a task, opens newly enumerated devices, and reports VID/PID plus configuration, interface, and endpoint descriptors. It sends no CAT commands or other payloads and does not change PTT, CW, RTS, or DTR.

Configuration parsing lives in `firmware/components/usb_descriptor_parser`, a C component with no ESP-IDF dependency. It validates descriptor lengths and bounds, reports interface and endpoint fields, and counts CDC communication/data interface classes. These class counts are descriptor hints only; they do not prove a USB serial chipset or supported host driver. Host fixtures test CDC, composite, unknown, truncated, and malformed descriptor streams.

The current scaffold reports manufacturer/product/serial string descriptor indices but does not request string contents. It does not yet identify CP210x, FTDI, or CH34x devices, handle hub/composite edge cases beyond descriptor iteration, or select a board VBUS GPIO. Those are explicit follow-up tasks.

The board's USB VBUS path must be inspected and measured before using a radio. Host controller initialization is not evidence that the connector supplies safe VBUS.
