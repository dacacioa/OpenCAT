# Development Status

Last updated: 2026-12-31

## Current capabilities

- Public repository initialized for OpenCAT development.
- ESP-IDF 5.5.2 baseline and ESP32-S3 firmware project skeleton.
- ESP-IDF component manifest pins Espressif USB Host CDC-ACM v2.5.0 and CP210x VCP v2.2.0.
- ESP-IDF Kconfig selects passive diagnostics by default or an experimental bridge entry point. The bridge can start a manually VID/PID/interface/serial-configured NUS-to-USB byte pump; radio I/O remains disabled unless explicitly enabled in Kconfig.
- Embedded HTTP configuration service with NVS persistence, bounded validation, redacted Wi-Fi password reads, authenticated configuration writes, and an English setup page. It is not started by diagnostics.
- Passive USB Host diagnostic application. It queues host events, reports device VID/PID and interface/endpoint descriptors, and does not issue CAT payloads or manipulate radio control signals.
- Portable C configuration-descriptor parser reports interfaces, endpoints, and CDC communication/data class indicators. It rejects truncated and malformed descriptor streams.
- Static GitHub Pages installer with ESP Web Tools, development-channel selection, and explicit unavailable-image state.
- Host-side manifest validation and SHA-256 verification in `scripts/validate_site.py`.
- Host-side QMX CAT byte-stream simulator for documented read-only `FA;`, `MD;`, and `IF;` queries. It ignores write commands and does not model USB or physical radio behavior.
- Portable C CAT router component with single-client ownership, bounded 256-byte directional queues, and partial-write backpressure semantics. The bridge pump does not yet claim router ownership.
- ESP-IDF USB serial adapter API for generic CDC-ACM and Espressif CP210x VCP, with bounded receive chunks, timeout-based I/O, serial line coding, and RTS/DTR forced low. It is compiled into the component graph but not started by the diagnostic application.
- Host-tested read-only rigctld default-protocol handler for frequency, mode, VFO, and supported-mode queries. It has no socket listener and is not yet a Hamlib-validated server.
- ESP-IDF TCP socket service component for raw CAT (port 5000) and a callback-backed read-only rigctld subset (port 4532); both default to loopback binding. It is not started by the diagnostic firmware.
- Host-side Icom CI-V simulator for read-only frequency/mode queries, packed BCD frequency encoding, and configurable controller/radio addresses.
- Public installer: https://dacacioa.github.io/OpenCAT/
- Development firmware manifest: https://dacacioa.github.io/OpenCAT/manifests/development.json
- Published diagnostic application binary: https://dacacioa.github.io/OpenCAT/firmware/development/opencat_usb_diagnostics.bin

## Build and tests

- Firmware build: passed locally with ESP-IDF v5.5.2, target `esp32s3`; application size 0x3B9D0 bytes, with 0xC4630 bytes free in the 1 MiB app partition.
- Unit tests: 17 Python-discovered host tests passed. These include portable C descriptor-parser, CAT-router, config-validation, and BLE notification chunk tests; QMX and Icom simulators; and rigctld command/TCP fixtures.
- The rigctld TCP host harness tests fragmented commands, multiple requests, and unsupported operations. ESP-IDF TCP component compilation passed in GitHub CI for commit `3e4db5f`; later bridge/config changes require a fresh CI build.
- Site/manifest validation: passed against manifest generated from the actual ESP-IDF `flasher_args.json`; component offsets were read from build metadata and all three image SHA-256 values were checked.
- Hardware tests: not run; Freenove N8R8 is unavailable.
- GitHub Actions CI and Pages workflows passed for commit `0cf4124`. Public HTML, current manifest, application binary, and SHA-256 sidecar returned HTTP 200; all three remote firmware-part checksums matched.
- Published channel: `0.1.0-dev.2` development diagnostic, including the portable descriptor parser. No stable release exists. Local generated build output remains ignored and is not committed.

## Limitations and known issues

- USB string descriptors are not yet fetched. The current diagnostic code reports string descriptor indices only.
- Host fixtures validate descriptor parsing but cannot validate USB Host enumeration or disconnect callbacks on the ESP32-S3.
- USB host peripheral pin routing and VBUS source/control are not configured per-board. Electrical design is unverified.
- Driver detection currently identifies CDC communication/data interface classes only; no CP210x, FTDI, or CH34x driver is implemented.
- The USB serial adapter and BLE pump compile in the selectable bridge build but are not part of the default diagnostic runtime. The CP210x VCP component API does not expose USB address selection, so the current adapter is limited to one matching CP210x device. The manually configured bridge path currently has no reconnect/profile persistence.
- The bridge path does not yet use CAT router ownership or start raw TCP/rigctld listeners. The serial profile is manually configured and not verified with physical hardware. Error/reconnect policy and persisted profile selection remain incomplete.
- The raw TCP, rigctld, and configuration services are not started by the diagnostic app. The CAT router is not yet connected to USB serial/BLE ownership or the TCP runtime. QMX and Icom simulators do not validate physical radio behavior. Wi-Fi provisioning and web configuration-to-runtime application are incomplete.
- Installer publishes only a development diagnostic image generated from actual `flasher_args.json` data. It is not hardware tested and must not be used with a radio before electrical validation.
- All compatibility and hardware status remains planned/unverified.

## Decisions

- Use Apache-2.0 for OpenCAT project files; review third-party licenses independently.
- Pin ESP-IDF 5.5.2 for this milestone because USB host support is available in this baseline; re-evaluate managed-component migration before upgrading to ESP-IDF 6.x.
- Keep initial USB discovery passive and avoid VBUS assumptions until the board circuit is inspected and measured.
- Keep CAT simulation read-only until a real transport and radio-specific safety model are implemented; never infer physical compatibility from simulator tests.

## Recommended next task

Add protocol simulators and host integration tests around CAT transport lifecycle, then implement the ESP-IDF CDC-ACM/CP210x adapters and network listeners. Keep physical enumeration and radio communication pending until the Freenove board is electrically inspected.
