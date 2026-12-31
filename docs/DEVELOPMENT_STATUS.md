# Development Status

Last updated: 2026-12-31

## Current capabilities

- Public repository initialized for OpenCAT development.
- ESP-IDF 5.5.2 baseline and ESP32-S3 firmware project skeleton.
- ESP-IDF component manifest pins Espressif USB Host CDC-ACM v2.5.0, CP210x VCP v2.2.0, FTDI VCP v2.1.1, and CH34x VCP v2.2.1. The CH34x adapter accepts only WCH VID 0x1A86 with CH340/CH341 PIDs 0x7522, 0x7523, or 0x5523. The component documents limited implementation and does not claim CH343 support. All four USB serial component paths compile in CI run 52974175841.
- Opt-in Wi-Fi lifecycle component supports Station or secured WPA2 access-point mode, rejects the unsupported combined mode, bounds reconnect attempts, and does not log credentials. It is not started by the application yet; the current saved configuration has a single SSID/password pair and cannot provision both modes independently.
- Portable QMX and IC-7300 CI-V rigctld backends convert read-only frequency/mode queries into rigctld responses, validate exact framing and data fields, and reject setters. Timed router transaction adapters preserve fragmented ASCII and binary responses, including CI-V zero bytes. The listener is not started in the application.
- ESP-IDF Kconfig selects passive diagnostics by default or an experimental bridge entry point. The bridge can start a manually VID/PID/interface/serial-configured NUS-to-USB byte pump; radio I/O remains disabled by default.
- Embedded HTTP configuration service with NVS persistence, bounded validation, authenticated configuration reads and writes, Wi-Fi password redaction, and an English setup page. The bridge runtime now starts it after Wi-Fi startup; the diagnostic image does not.
- The bridge runtime now initializes NVS, loads saved settings, starts local Wi-Fi plus the authenticated setup page, and supplies saved USB IDs, driver/interface, and serial framing to its startup attempt. On first run with no saved Wi-Fi policy it starts WPA2 AP `OpenCat` with Wi-Fi password `OpenCAT-Setup`. A connected phone receives a DHCP address and opens `http://192.168.4.1/`; the page login defaults to `OpenCat` / `OpenCat` and can be changed there. This code has not been compiled in this environment or exercised on a board yet.
- The setup UI now offers QMX, IC-7300, and manual profile choices and saves VID/PID, serial driver, interface, baud, data bits, stop bits, parity, and editable web credentials. Configuration routes use HTTP Basic authentication and redact Wi-Fi and web passwords. It explicitly tells users that the current runtime still requires USB VID/PID and does not yet auto-enumerate radio descriptors.
- The bridge captures ESP-IDF logs in an 8 KiB bounded ring and exposes the newest 4 KiB through authenticated `GET /api/logs`. The embedded page includes a live refresh panel; log text uses `textContent` and the endpoint sends `Cache-Control: no-store`.
- Authenticated configuration export/import and factory reset endpoints are implemented. Exports omit the stored Wi-Fi password; imports preserve the existing password when the backup contains a blank/missing value; reset writes validated factory defaults. The embedded page includes load, save, export, import, and reset controls.
- The explicit bridge mode routes the USB serial pump to whichever CAT router owner holds the session. BLE claims the session while a NUS central is connected; raw TCP can claim it when BLE is idle. The loopback-only raw CAT listener starts only in bridge mode. Pending chunks are retained across serial and BLE backpressure, and late radio bytes are discarded when ownership changes.
- Passive USB Host diagnostic application. It queues host events, reports device VID/PID, string-descriptor availability, interface/endpoint descriptors, and a conservative serial-driver candidate. It never opens the serial driver or sends payloads. Manufacturer/product text is used in memory for passive radio matching but is not written to logs. It does not issue CAT payloads or manipulate radio control signals.
- Portable C descriptor parser reports interfaces, endpoints, and CDC communication/data class indicators, and converts bounded UTF-16LE string descriptors to safe printable ASCII. It rejects truncated and malformed descriptor streams.
- Static GitHub Pages installer with ESP Web Tools, distinct diagnostic/bridge image selection, development/stable channels, and explicit unavailable-image state. The Pages workflow is configured to build each firmware configuration independently and generate a separate manifest from each actual `flasher_args.json`; this workflow change has not run yet.
- Host-side manifest validation and SHA-256 verification in `scripts/validate_site.py`.
- Host-side QMX CAT byte-stream simulator for documented read-only `FA;`, `MD;`, and `IF;` queries. It ignores write commands and does not model USB or physical radio behavior.
- Portable C CAT router component with single-client ownership, bounded 256-byte directional queues, and partial-write backpressure semantics. BLE bridge claims/releases ownership and routes bytes through it.
- The bridge installs a FreeRTOS portMUX synchronizer for router calls. The portable router remains unsynchronized unless a caller installs matching lock/unlock callbacks before sharing it between tasks. Host concurrency tests verify byte ordering.
- ESP-IDF USB serial adapter API for generic CDC-ACM, Espressif CP210x VCP, and FTDI FT232/FT231 VCP, with bounded receive chunks, timeout-based I/O, serial line coding, and RTS/DTR forced low. FTDI was added in the latest change and its dependency still requires CI firmware compilation.
- Portable QMX read-only rigctld callback for frequency/mode/VFO/capabilities and a router transaction adapter with a bounded timeout. It validates `FA;` and `MD;` replies and rejects malformed frames and writes. The listener claims a distinct rigctld router owner, but app startup remains disabled until Wi-Fi provisioning is integrated.
- ESP-IDF TCP socket service component for raw CAT (port 5000) and a callback-backed read-only rigctld subset (port 4532). NVS-backed `rawTcpEnabled`, `rigctldEnabled`, and `mdnsEnabled` flags default false. TCP listeners require a valid saved configuration with Wi-Fi enabled before binding to local interfaces. Wi-Fi can advertise `opencat.local` and enabled service records through pinned Espressif mDNS. App startup wiring for these new gates remains pending.
- Config schema v4 migrates v3 NVS settings while defaulting all network-service flags off; invalid/unknown older blobs reset to safe defaults.
- Host-side Icom CI-V simulator for read-only frequency/mode queries, packed BCD frequency encoding, and configurable controller/radio addresses.
- Portable radio profile registry and passive evidence matcher. Host tests cover QMX product-string matching, reject manufacturer-only and generic Kenwood CAT identification, and distinguish USB serial chipset identity from radio model identity. The matcher is not wired into the runtime.
- Public installer: https://dacacioa.github.io/OpenCAT/
- Development firmware manifest: https://dacacioa.github.io/OpenCAT/manifests/development.json
- Published diagnostic application binary: https://dacacioa.github.io/OpenCAT/firmware/development/opencat_usb_diagnostics.bin

## Build and tests

- Firmware build: GitHub CI passed passive diagnostics, manual-driver bridge, and auto-selected chipset bridge configurations, including USB drivers, Wi-Fi policy component, raw TCP routing, and the QMX rigctld transaction adapter. The latest full firmware run is 52979764052.
- Unit tests: 35 Python-discovered host tests pass locally, including authenticated configuration import/export/reset contracts, radio serial configuration validation, Wi-Fi mode/password policy, QMX and CI-V rigctld parsing/formatting, USB serial VID/PID matching, fragmented CAT reply framing, router owner isolation, and rigctld listener error recovery. CI host validation and ESP-IDF firmware builds passed on earlier commits; the current local tool environment does not expose `idf.py`/`IDF_PATH`.
- Site/manifest validation: passes locally against the current development manifest.
- ESP-IDF TCP, BLE, USB adapter, configuration, Wi-Fi, QMX/CI-V rigctld backends, and bridge components compiled in diagnostic, manual bridge, and auto-select bridge configurations in CI run 53002324393, including FTDI and CH34x. Authenticated configuration backup/reset UI and server changes also compiled successfully.
- Site/manifest validation: passed against manifest generated from the actual ESP-IDF `flasher_args.json`; component offsets were read from build metadata and all three image SHA-256 values were checked.
- Hardware tests: not run; Freenove N8R8 is unavailable.
- GitHub Actions CI and Pages deployment passed for commit `a357842`.
- Public page, development manifest, and diagnostic firmware URLs returned HTTP 200 on 2026-12-31; the Pages workflow published the current passive USB string diagnostic build.
- Published channel: development diagnostic generated from the current Pages workflow. No stable release exists. Local generated build output remains ignored and is not committed.

## Limitations and known issues

- USB string descriptors are fetched and used for passive detection; raw strings are not logged. Contents and the QMX profile match still need verification on physical USB devices.
- Host fixtures validate descriptor parsing but cannot validate USB Host enumeration or disconnect callbacks on the ESP32-S3.
- USB host peripheral pin routing and VBUS source/control are not configured per-board. Electrical design is unverified.
- The passive diagnostic parser identifies CDC communication/data interface classes only. The serial adapter code supports CDC-ACM, CP210x, FTDI FT232/FT231, and Espressif's limited CH340/CH341 VCP adapter. A portable selector recognizes exact supported chipset IDs and exactly one parsed CDC communication/data interface pair, and reports unknown or ambiguous evidence without guessing. Bridge mode can opt into VID/PID chipset selection; generic CDC and USB interface selection remain manual.
- The USB serial adapter and BLE pump compile in the selectable bridge build but are not part of the default diagnostic runtime. The CP210x VCP component API does not expose USB address selection, so the current adapter is limited to one matching CP210x device. The manually configured bridge path currently has no reconnect/profile persistence.
- The bridge path starts raw TCP with loopback-only binding and synchronized single-owner arbitration. QMX and IC-7300 CI-V rigctld callbacks can use the dedicated rigctld router owner, but the listener is not started by the app. Transaction replies have no protocol-level request IDs; the adapters serialize one command at a time and close the client after timeout or transport failure. An opt-in Wi-Fi Station/AP component exists, but the app does not start it and other network devices cannot reach the listener. Serial profile selection remains manual; reconnect and persisted profile behavior remain incomplete.
- Radio profiles and evidence scoring are host-tested and now run during passive diagnostic enumeration using manufacturer/product strings. They are not yet used to configure bridge startup.
- The diagnostic app does not start network services. The bridge app now starts its configured Wi-Fi and authenticated config server. Station-mode IP is logged after DHCP; mDNS and remote TCP listeners are not integrated. QMX and Icom simulators/backends do not validate physical radio behavior or Hamlib interoperability.
- Runtime radio discovery is still incomplete: the bridge does not enumerate descriptors to pick a USB interface or identify a radio at boot/reconnect. Saved/manual VID/PID and serial settings are loaded, but the selected radio profile is not yet applied to choose CAT behavior. Unsupported or ambiguous radio identity therefore still needs manual setup and cannot be auto-resolved at every boot.
- The Pages workflow will publish the development bridge image from its dedicated bridge build metadata after CI runs successfully; it is not hardware tested. The diagnostic image remains separate and passive. Neither channel is stable, and the bridge must not be used with a radio before electrical validation. The installer setup guide documents the `OpenCat` AP and local configuration URL and states that radio auto-detection remains incomplete.
- No radio has hardware-tested or fully validated status. QMX and CI-V simulator results remain software-only evidence.

## Decisions

- Use Apache-2.0 for OpenCAT project files; review third-party licenses independently.
- Pin ESP-IDF 5.5.2 for this milestone because USB host support is available in this baseline; re-evaluate managed-component migration before upgrading to ESP-IDF 6.x.
- Keep initial USB discovery passive and avoid VBUS assumptions until the board circuit is inspected and measured.
- Keep CAT simulation read-only until a real transport and radio-specific safety model are implemented; never infer physical compatibility from simulator tests.

## Recommended next task

Implement bridge-runtime USB enumeration and a conservative radio/profile-to-serial resolver, with host fixtures for known QMX strings, generic serial chipsets, composite interfaces, and ambiguous devices. Then wire radio connect/disconnect and reconnect into the byte pump. Keep physical enumeration, VBUS checks, HaLo interoperability, and radio CAT validation pending until the Freenove board is electrically inspected.
