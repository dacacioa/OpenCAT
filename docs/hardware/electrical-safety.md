# Electrical Safety and First USB Host Test

## Current status

No Freenove FNK0085 electrical validation has been performed. The exact USB-OTG VBUS source, switching GPIO, current limit, reverse-current behavior, and protection must be verified from the current schematic and by measurement. USB Host firmware cannot establish those facts.

## Before connecting any radio

1. Obtain the exact FNK0085 revision schematic and identify the USB-OTG VBUS path, power switch, enable pin, protection devices, and connector wiring.
2. With the board unpowered, inspect continuity and component markings. Do not infer the OTG port's power behavior from its connector label.
3. Power the board through its intended USB-UART/power input. With no USB load connected, measure OTG VBUS using a suitable multimeter and verify polarity and voltage against the USB specification and board documentation.
4. Use an inexpensive sacrificial USB device first. Measure VBUS under load with appropriate equipment and observe resets/brownouts.
5. Verify current limiting, reverse-current protection, and absence of backfeeding with a controlled setup. Stop if circuit behavior is uncertain.
6. Run passive diagnostic firmware and inspect serial logs for enumeration and disconnect behavior.
7. Only after the electrical path is verified, use a low-risk radio setup with transmit controls disconnected or otherwise physically inhibited for CAT receive-only validation.

Software cannot verify actual VBUS voltage, overcurrent protection, reverse-current protection, power backfeeding, or electrical isolation. A successful USB enumeration does not prove these protections exist. Never automatically activate PTT, CW, RTS, or DTR during discovery.

## Recovery and logging

Use the USB-UART connector for programming and serial logs. Record board revision, instruments, measurements, connected test peripheral, firmware commit, reset reason, and observed logs. Do not label the board validated without this record.
