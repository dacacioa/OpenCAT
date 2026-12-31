# USB Host Diagnostic Firmware

The initial diagnostic image is deliberately passive. It initializes the ESP-IDF USB Host library, queues connection events to a task, opens newly enumerated devices, and reports VID/PID plus configuration, interface, and endpoint descriptors. It sends no CAT commands or other payloads and does not change PTT, CW, RTS, or DTR.

The current scaffold reports manufacturer/product/serial string descriptor indices but does not request string contents. It does not yet identify CP210x, FTDI, or CH34x devices, handle hub/composite edge cases beyond descriptor iteration, or select a board VBUS GPIO. Those are explicit follow-up tasks.

The board's USB VBUS path must be inspected and measured before using a radio. Host controller initialization is not evidence that the connector supplies safe VBUS.
