# ESP32 Board Compatibility and Validation

This list tracks OpenCAT firmware and hardware evidence for ESP32 boards. A
firmware build alone is not hardware validation. Electrical power-path checks
are reported separately from functional tests.

| Manufacturer | Board | ESP32 module | Firmware build | Hardware evidence | Status | Open items |
|---|---|---|---|---|---|---|
| Freenove | ESP32-S3-WROOM Board Lite FNK0099 A | ESP32-S3-WROOM-1 N8R8 | OpenCAT bridge | USB-UART programming and logs; BLE NUS connection; QMX USB CDC enumeration and initial CAT updates via HaLo observed | Hardware tested, partial | USB-OTG VBUS voltage and protections, extended soak/reconnect, and complete board electrical validation |
| Freenove | ESP32-S3-WROOM FNK0085 | ESP32-S3 | Not built for this board | None | Planned | Confirm board revision, pin mapping, USB VBUS circuitry, flash/PSRAM settings, and build configuration |
| Espressif | ESP32-S3-USB-OTG | ESP32-S3 | Not built for this board | None | Planned | Confirm board revision, pin mapping, USB VBUS circuitry, flash settings, and build configuration |
| Freenove | ESP32-S3-WROOM Board Lite N16R8 variant | ESP32-S3-WROOM-1 N16R8 | Not built for this board | None | Planned | Confirm exact board/revision, pin mapping, USB VBUS circuitry, and flash/PSRAM settings |
| OpenCAT | Dedicated custom PCB | ESP32-S3 TBD | Not designed | None | Planned | Electrical design, schematic review, prototype bring-up, and hardware validation |

## Validation definitions

- **Planned**: no board-specific build or physical evidence yet.
- **Build verified**: the board configuration compiles, but firmware has not
  been run on the board.
- **Hardware tested, partial**: named functions were observed on the physical
  board, while important electrical or reliability checks remain open.
- **Fully validated**: the documented electrical, functional, and reliability
  test plan has passed on the exact board revision.

The FNK0099 A is the only board with OpenCAT bridge runtime evidence so far. Its
USB-OTG VBUS source, current limiting, reverse-current behavior, and protection
have not been independently verified. Do not treat its partial functional
status as electrical approval for connecting a radio.
