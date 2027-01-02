# OpenCAT Project Specification

This document is the repository's authoritative, durable project brief. All project-produced content must be in English.

## Mission and user scenario

OpenCAT is a low-cost universal wireless CAT bridge for amateur radio transceivers. Initial scenario: iPhone running Ham2K HaLo connects over Bluetooth LE to an ESP32-S3, which connects as USB Host to a QRP Labs QMX. The scope is CAT control; USB audio and digital-mode processing are excluded initially.

The architecture must support USB serial, BLE NUS, raw CAT TCP, and eventually a lightweight rigctld-compatible TCP service, with a central router providing ordered communication, bounded buffering, backpressure, timeouts, explicit ownership, and safe disconnection. Initially only one client may own the radio CAT session.

## Initial board and safety

Initial target: Freenove ESP32-S3-WROOM Board Lite FNK0099 A N8R8 (received; package marking A1B0) (ESP32-S3, 8 MB flash, 8 MB PSRAM, USB-UART and native USB-OTG connectors). With the antenna at the top and the USB connectors at the bottom, the left connector is native USB-OTG (host) and the right connector is USB-UART (programming/logging/power). In the user-supplied photo orientation, this maps to the upper connector near EN/RST as USB-OTG and the lower connector near BOOT/IO0 as USB-UART. The electrical power behavior remains unverified. Future targets require separate board configurations and electrical review.

USB Host diagnostics must report connection lifecycle, VID/PID, manufacturer/product strings, interfaces/endpoints, CDC-ACM indications, serial chipset identification where possible, communication errors, resets, and logs. Discovery sends no arbitrary payloads. PTT, CW, RTS, and DTR must never be activated during discovery. Software cannot establish actual VBUS voltage, overcurrent/reverse-current protection, backfeeding, or isolation. Hardware validation with inexpensive peripherals and measurement equipment is required before connecting a radio. Never claim physical validation unless performed.

## USB serial and radio detection

Build a common, thread-safe, hot-pluggable serial abstraction with timeouts, buffers, reconnect handling, baud/data/stop/parity/flow-control configuration, and an explicit safe RTS/DTR policy. Support CDC-ACM first, then CP210x, FT23x, and CH34x through appropriate Espressif drivers or justified components. Handle composite devices and ambiguous interfaces; provide manual interface/profile fallback.

Detection uses, in order, USB IDs, strings, interface descriptors, known signatures, previously validated settings, safe protocol queries, and manual fallback. Report confidence and distinguish chipset, CAT protocol, radio model, and serial parameters. Do not indiscriminately probe. Invalidate persisted settings when hardware identity changes. QMX USB product identity must take precedence over a CAT response that may emulate Kenwood TS-480.

First radio: QRP Labs QMX, CDC-ACM and Kenwood-compatible CAT; validate documented read-only `FA;`, `MD;`, and `IF;` behavior against current QMX documentation. Second radio: Icom IC-7300 via CP210x and binary CI-V, configurable speed/address (default address 0x94). Future candidates are listed in the user project brief; add each to a compatibility matrix with interface, driver, protocol, adapter, detection, validation category, and limitations. Categories: Planned, Theoretical compatibility, Simulator tested, Hardware tested, Fully validated.

Candidate list: QMX+, QDX, Icom IC-705/IC-7100/IC-7610/IC-9700, IC-706MKIIG with a suitable USB CI-V adapter, Yaesu FT-891/FT-710/FT-991A/FTDX10, Kenwood TS-590SG/TS-890S, Elecraft KX2/KX3/K4, Xiegu G90/X6100, and uSDX-compatible radios.

## BLE and HaLo

Implement NimBLE Nordic UART Service: service `6e400001-b5a3-f393-e0a9-e50e24dcca9e`; RX `6e400002-b5a3-f393-e0a9-e50e24dcca9e` (Write and Write Without Response); TX `6e400003-b5a3-f393-e0a9-e50e24dcca9e` (Notify). Advertise as `OpenCAT`. Support ASCII and binary byte streams, ordering, MTU-aware fragmentation, subscription lifecycle, bounded buffers, backpressure, access control, and reconnect. Do not depend on Bluetooth Classic SPP. Optional management GATT must be separate and expose versions, radio identity/confidence, USB/BLE status, serial settings, diagnostics, and capabilities without changing NUS.

Review current Ham2K HaLo source before integration. Target compatibility without changing HaLo. Verify whether `EXP 500MP` is still needed. Do not fork or submit third-party changes without authorization. Document potential upstream discovery, profile, metadata, configuration, troubleshooting, and compatibility improvements.

## Wi-Fi, TCP, and rigctld

Wi-Fi is optional: station/AP, offline local operation, configurable credentials, mDNS, local configuration, low-power portable operation, and disable unused services. Never expose CAT to the Internet by default.

Raw CAT TCP, rigctld, and mDNS must each have an explicit persistent opt-in, defaulting off. A listener may bind to the configured Wi-Fi network only after the saved configuration validates and Wi-Fi startup succeeds. Never configure Internet port forwarding for CAT services.

Raw CAT TCP defaults to port 5000 and forwards byte streams, including binary protocols. Configure port, timeouts, access control, and client ownership through the common router. Do not interleave clients.

Rigctld-compatible subset defaults to port 4532. Start with frequency, mode, VFO, capabilities, standardized responses/errors; add write operations only after protocol tests. Do not port full Hamlib without feasibility justification. Clearly state subset coverage. Remote transmission control is excluded from the initial MVP. Transparent forwarding may still carry transmit commands and must not be described as blocking them.

## Embedded configuration and public installer

An English lightweight ESP32-hosted responsive configuration UI eventually supports device/firmware/radio status, auto detection, USB/BLE status, Wi-Fi and serial configuration, profile/interface selection, TCP/rigctld settings, diagnostics, configuration import/export, factory reset, and update status. Protect configuration changes; do not log credentials.

The public GitHub Pages site uses ESP Web Tools and Web Serial for compatible desktop Chrome/Edge browsers; do not claim iPhone Safari flashing support. The public installer publishes one OpenCAT bridge firmware bundle per channel. Passive diagnostic firmware is reserved for engineering and must not be included in the public installer or release bundle. Pages provides firmware channel selection, installation/bootloader/recovery instructions, links to the ESP32 board validation list and radio compatibility matrix, release notes, troubleshooting, and repository links. Generate manifests only from real ESP-IDF outputs (including `flasher_args.json` or a verified merged image); validate chip family, offsets, URLs, board, checksums, and version. Do not erase persistent configuration during updates unless disclosed and required. Never call untested firmware stable.

Bridge-mode first-run configuration must be reachable without an existing Wi-Fi network. The development setup AP uses SSID `OpenCat` and WPA2 key `OpenCAT-Setup`; a connected phone receives a DHCP lease and opens `http://192.168.4.1/`. The page uses temporary web credentials `OpenCat` / `OpenCat` that can be changed through the interface. Store radio profile, USB identity, serial driver/interface, and line settings in NVS so configuration survives firmware updates and reboot. Keep installation and device configuration as separate steps; do not bake a specific radio choice into a universal firmware image. Runtime USB descriptor enumeration and automatic profile application remain required before claiming automatic radio setup.

## Build, CI, and firmware lifecycle

Primary framework: ESP-IDF; C/C++; FreeRTOS; NimBLE; official Espressif USB Host where available; NVS; CMake; Python automation; HTML/CSS/JavaScript; ESP Web Tools; GitHub Actions/Pages. Pin compatible dependencies and minimize dependencies. CI may compile the passive USB Diagnostics target for engineering checks, but public Pages and release bundles contain only the OpenCAT bridge firmware. Do not enable other board targets until pin, VBUS, flash, and board settings are defined.

PR CI: formatting, static analysis, host unit/protocol simulator tests, firmware build, partition/size checks, website and manifest checks. Development builds produce commit/version metadata, binaries, SHA-256 files, Actions artifacts, and a development channel only. Semantic version releases run full CI, produce artifacts/manifests/notes and GitHub Releases. Stable promotion requires validation. Use official Pages artifact deployment, least privilege, pinned actions, no production secrets in PR jobs, and no generated binary commits unless justified.

Evaluate dual OTA partitions against 8 MB flash. Preserve recovery through ROM bootloader. Document USB install/recovery, bootloader, reset, downgrade, and migration. Do not implement insecure remote updates.

## Testing and security

Before hardware, test host-portable CAT/router/detection logic and simulators for QMX Kenwood CAT, Icom CI-V, USB serial, BLE, TCP, and rigctld. Cover malformed and fragmented commands, zero bytes, ordering, disconnect/reconnect, timeouts, saturation, ambiguous interfaces/IDs, invalid settings, contention, resets, corrupted config, and manifests. Keep hardware-in-loop separate. Never claim a test that was not run.

Use secure defaults for BLE, CAT commands, configuration, credentials, network exposure, firmware integrity, dependencies, memory safety, and denial-of-service. Document transparent CAT security limits. Use minimum GitHub Actions permissions and responsible disclosure in SECURITY.md.

## Repository, language, and workflow

Use a monorepo for firmware, diagnostics, hardware documentation, installer, integrations, tests, scripts, docs, and workflows. Preserve existing work. Record important design decisions as ADRs. Keep this brief, AGENTS.md, roadmap, and development status current across sessions. Work in small English-language commits. Each session should read project context and inspect repository state first. Do not implement the whole roadmap in one session; stop at hardware-dependent boundaries and specify exact unblock steps.

## Phases

0. Foundation, specification, toolchain, coding standards, dependencies.
1. Passive USB Host diagnostics, reproducible build, CI, downloadable artifact.
2. Public installer, manifest validation, deployment, URL verification.
3. QMX USB CAT and simulator.
4. BLE NUS bridge and HaLo validation.
5. IC-7300 CI-V/CP210x.
6. Universal serial/radio profiles and detection.
7. Wi-Fi, TCP, configuration UI.
8. rigctld subset.
9. Product readiness, power/RF/security/hardware/release validation.

## Primary references

- Freenove FNK0099 docs: https://docs.freenove.com/projects/fnk0099/en/latest/
- Freenove board repository: https://github.com/Freenove/Freenove_ESP32_S3_WROOM_Board_Lite
- ESP-IDF CDC Host example: https://github.com/espressif/esp-idf/tree/master/examples/peripherals/usb/host/cdc
- Ham2K HaLo: https://github.com/ham2k/halo
- QRP Labs QMX: https://www.qrp-labs.com/qmx.html
- Hamlib: https://github.com/Hamlib/Hamlib
- rigctld manual: https://hamlib.sourceforge.net/snapshots/man1/rigctld.1.html
- ESP Web Tools: https://esphome.github.io/esp-web-tools/
