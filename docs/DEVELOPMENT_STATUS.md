# Development Status

Last updated: 2026-12-31

## Current capabilities

- Public repository initialized for OpenCAT development.
- ESP-IDF 5.5.2 baseline and ESP32-S3 firmware project skeleton.
- ESP-IDF component manifest pins Espressif USB Host CDC-ACM v2.5.0 and CP210x VCP v2.2.0.
- ESP-IDF Kconfig selects passive diagnostics by default or an experimental bridge entry point. The bridge can start a manually VID/PID/interface/serial-configured NUS-to-USB byte pump; radio I/O remains disabled by default.
- Embedded HTTP configuration service with NVS persistence, bounded validation, authenticated configuration reads and writes, Wi-Fi password redaction, and an English setup page. It is not started by either application mode yet.
- The explicit bridge mode claims the CAT router for BLE while a NUS central is connected, routes both byte directions through bounded queues, and releases the session on disconnect. Pending chunks are retained across serial and BLE backpressure.
- Passive USB Host diagnostic application. It queues host events, reports device VID/PID, manufacturer/product strings, and interface/endpoint descriptors, and does not issue CAT payloads or manipulate radio control signals.
- Portable C descriptor parser reports interfaces, endpoints, and CDC communication/data class indicators, and converts bounded UTF-16LE string descriptors to safe printable ASCII. It rejects truncated and malformed descriptor streams.
- Static GitHub Pages installer with ESP Web Tools, development-channel selection, and explicit unavailable-image state.
- Host-side manifest validation and SHA-256 verification in `scripts/validate_site.py`.
- Host-side QMX CAT byte-stream simulator for documented read-only `FA;`, `MD;`, and `IF;` queries. It ignores write commands and does not model USB or physical radio behavior.
- Portable C CAT router component with single-client ownership, bounded 256-byte directional queues, and partial-write backpressure semantics. BLE bridge claims/releases ownership and routes bytes through it.
- ESP-IDF USB serial adapter API for generic CDC-ACM and Espressif CP210x VCP, with bounded receive chunks, timeout-based I/O, serial line coding, and RTS/DTR forced low. It is compiled into the component graph but not started by the diagnostic application.
- Host-tested read-only rigctld default-protocol handler for frequency, mode, VFO, and supported-mode queries. The ESP-IDF callback-backed listener exists but is not yet integrated with a live radio backend or validated against Hamlib clients.
- ESP-IDF TCP socket service component for raw CAT (port 5000) and a callback-backed read-only rigctld subset (port 4532); both default to loopback binding. It is not started by the diagnostic firmware.
- Host-side Icom CI-V simulator for read-only frequency/mode queries, packed BCD frequency encoding, and configurable controller/radio addresses.
- Portable radio profile registry and passive evidence matcher. Host tests cover QMX product-string matching, reject manufacturer-only and generic Kenwood CAT identification, and distinguish USB serial chipset identity from radio model identity. The matcher is not wired into the runtime.
- Public installer: https://dacacioa.github.io/OpenCAT/
- Development firmware manifest: https://dacacioa.github.io/OpenCAT/manifests/development.json
- Published diagnostic application binary: https://dacacioa.github.io/OpenCAT/firmware/development/opencat_usb_diagnostics.bin

## Build and tests

- Firmware build: GitHub CI passed both passive diagnostics and the manually configured bridge radio path on commit `73b0dd0` (run 52968846251). This includes the CAT router integration, radio detection component, and configuration hardening.
- Unit tests: 23 Python-discovered host tests pass locally. The previous CI run passed the 22-test suite before the latest embedded setup-page contract test. The tests include portable C descriptor-parser, CAT-router, configuration-validation, BLE notification chunking, and radio detection tests; configuration API source-contract checks; QMX and Icom simulators; and rigctld command/TCP fixtures. The portable configuration C test also passed AddressSanitizer and UndefinedBehaviorSanitizer.
- Site/manifest validation: passes locally against the current development manifest.
- ESP-IDF TCP, BLE, USB adapter, configuration, and bridge components compile in the diagnostics/bridge CI matrix. The newest BLE mbuf-length and config-page changes are awaiting a fresh CI run.
- Site/manifest validation: passed against manifest generated from the actual ESP-IDF `flasher_args.json`; component offsets were read from build metadata and all three image SHA-256 values were checked.
- Hardware tests: not run; Freenove N8R8 is unavailable.
- GitHub Actions CI passed for commit `73b0dd0`; the latest Pages deployment from commit `cdf03fc` passed. A fresh CI run for the last embedded setup-page changes is still running.
- Public page, development manifest, and diagnostic firmware URLs returned HTTP 200 on 2026-12-31.
- Published channel: `0.1.0-dev.2` development diagnostic, including the portable descriptor parser. No stable release exists. Local generated build output remains ignored and is not committed.

## Limitations and known issues

- USB string descriptors are fetched and reported in diagnostics. Their contents and the QMX profile match still need verification on physical USB devices.
- Host fixtures validate descriptor parsing but cannot validate USB Host enumeration or disconnect callbacks on the ESP32-S3.
- USB host peripheral pin routing and VBUS source/control are not configured per-board. Electrical design is unverified.
- The passive diagnostic parser identifies CDC communication/data interface classes only. The serial adapter code supports CDC-ACM and CP210x; FTDI and CH34x are not implemented.
- The USB serial adapter and BLE pump compile in the selectable bridge build but are not part of the default diagnostic runtime. The CP210x VCP component API does not expose USB address selection, so the current adapter is limited to one matching CP210x device. The manually configured bridge path currently has no reconnect/profile persistence.
- The bridge path uses router ownership for BLE, but does not start raw TCP/rigctld listeners because the portable router is not synchronized across those task contexts. The serial profile is manually configured and not verified with physical hardware. Error/reconnect policy and persisted profile selection remain incomplete.
- Radio profiles and evidence scoring are currently portable/testable only. USB enumeration does not retrieve product strings, and the detector is not connected to bridge startup.
- The raw TCP, rigctld, and configuration services are not started by the diagnostic or bridge app. The CAT router currently has only the BLE bridge task as a runtime caller; it is not synchronized for concurrent RTOS clients. QMX and Icom simulators do not validate physical radio behavior. Wi-Fi provisioning and web configuration-to-runtime application are incomplete.
- Installer publishes only a development diagnostic image generated from actual `flasher_args.json` data. It is not hardware tested and must not be used with a radio before electrical validation.
- All compatibility and hardware status remains planned/unverified.

## Decisions

- Use Apache-2.0 for OpenCAT project files; review third-party licenses independently.
- Pin ESP-IDF 5.5.2 for this milestone because USB host support is available in this baseline; re-evaluate managed-component migration before upgrading to ESP-IDF 6.x.
- Keep initial USB discovery passive and avoid VBUS assumptions until the board circuit is inspected and measured.
- Keep CAT simulation read-only until a real transport and radio-specific safety model are implemented; never infer physical compatibility from simulator tests.

## Recommended next task

Integrate Wi-Fi/configuration lifecycle and the TCP services after adding synchronized router access, then connect USB descriptor/string evidence to the portable radio detector. Keep physical enumeration, VBUS checks, HaLo interoperability, and radio CAT validation pending until the Freenove board is electrically inspected.
