# Development Status

Last updated: 2027-01-01

## Current capabilities

- Public repository initialized for OpenCAT development.
- ESP-IDF 5.5.2 baseline and ESP32-S3 firmware project skeleton.
- ESP-IDF component manifest pins Espressif USB Host CDC-ACM v2.5.0, CP210x VCP v2.2.0, FTDI VCP v2.1.1, and CH34x VCP v2.2.1. The CH34x adapter accepts only WCH VID 0x1A86 with CH340/CH341 PIDs 0x7522, 0x7523, or 0x5523. The component documents limited implementation and does not claim CH343 support. All four USB serial component paths compile in CI run 52974175841.
- Opt-in Wi-Fi lifecycle component supports Station or secured WPA2 access-point mode, rejects the unsupported combined mode, bounds reconnect attempts, and does not log credentials. The bridge starts Wi-Fi for local setup; separate saved opt-ins control TCP/mDNS services.
- Portable QMX and IC-7300 CI-V rigctld backends convert read-only frequency/mode queries into rigctld responses, validate exact framing and data fields, reject setters, and are wired to the listener when the corresponding profile is resolved and rigctld is enabled.
- ESP-IDF Kconfig selects passive diagnostics by default or the bridge entry point. The bridge starts radio I/O only after its configured USB serial adapter opens; the passive diagnostic image never opens serial or sends payloads.
- Embedded HTTP configuration service with NVS persistence, bounded validation, authenticated configuration reads and writes, Wi-Fi password redaction, and an English setup page. The bridge runtime now starts it after Wi-Fi startup; the diagnostic image does not.
- The bridge runtime initializes NVS, loads saved settings, starts local Wi-Fi plus the authenticated setup page, and supplies saved USB identity and serial framing to discovery. On first run with no saved Wi-Fi policy it starts WPA2 AP `OpenCat` with Wi-Fi password `OpenCAT-Setup`. A connected phone receives a DHCP address and opens `http://192.168.4.1/`; the page login defaults to `OpenCat` / `OpenCat` and can be changed there. Runtime code compiled in CI; hardware behavior remains untested.
- The setup UI offers automatic, QMX, IC-7300, and manual profile choices and saves VID/PID, serial driver, interface, baud, data bits, stop bits, parity, network-service opt-ins, and editable web credentials. Configuration routes use HTTP Basic authentication and redact Wi-Fi and web passwords. Unknown or ambiguous USB devices still need a manual profile/driver/interface selection.
- The bridge captures ESP-IDF logs in an 8 KiB bounded ring and exposes the newest 4 KiB through authenticated `GET /api/logs`. The embedded page includes a live refresh panel; log text uses `textContent` and the endpoint sends `Cache-Control: no-store`.
- The authenticated configuration page polls `GET /api/status` every two seconds and reports USB presence, radio profile/confidence, serial driver/interface, BLE state, network-service opt-ins, CAT owner, and an explicit `hardwareValidated=false` value. Status output is rendered with `textContent` and responses are not cached.
- A separate read-only BLE management GATT service exposes firmware/hardware labels, current radio identity, USB state, serial settings, bounded diagnostics, and capabilities. The bridge registers a provider backed by the live runtime snapshot before NimBLE starts; it returns no credentials or CAT payloads. Firmware version comes from the running ESP-IDF app descriptor with an `unknown` fallback. NUS UUIDs and behavior remain unchanged.
- Bridge startup records and logs the ESP reset reason, flags brownout resets, and includes the reset code in BLE management diagnostics. It does not measure USB VBUS.
- Authenticated configuration export/import and factory reset endpoints are implemented. Exports omit the stored Wi-Fi password; imports preserve the existing password when the backup contains a blank/missing value; reset writes validated factory defaults. The embedded page includes load, save, export, import, and reset controls.
- The explicit bridge mode routes the USB serial pump to whichever CAT router owner holds the session. BLE claims the session while a NUS central is connected; configured raw TCP or rigctld can claim it when other transports are idle. Listeners start only after radio serial opens and their saved opt-in is enabled. Pending chunks are retained across serial and BLE backpressure, and late radio bytes are discarded when ownership changes.
- Passive USB Host diagnostic application. It queues host events, reports device VID/PID, string-descriptor availability, interface/endpoint descriptors, and a conservative serial-driver candidate. It never opens the serial driver or sends payloads. Manufacturer/product text is used in memory for passive radio matching but is not written to logs. It does not issue CAT payloads or manipulate radio control signals.
- Portable C descriptor parser reports interfaces, endpoints, and CDC communication/data class indicators, and converts bounded UTF-16LE string descriptors to safe printable ASCII. It rejects truncated and malformed descriptor streams.
- Static GitHub Pages installer with ESP Web Tools, distinct diagnostic/bridge image selection, development/stable channels, and explicit unavailable-image state. The Pages workflow builds each firmware configuration independently and generates separate manifests from actual `flasher_args.json` data; current diagnostic and bridge manifests are published at version `0.1.0-dev.39`.
- Host-side manifest validation and SHA-256 verification in `scripts/validate_site.py`.
- Host-side QMX CAT byte-stream simulator for documented read-only `FA;`, `MD;`, and `IF;` queries. It ignores write commands and does not model USB or physical radio behavior.
- Portable C CAT router component with single-client ownership, bounded 256-byte directional queues, and partial-write backpressure semantics. BLE bridge claims/releases ownership and routes bytes through it.
- The bridge installs a FreeRTOS portMUX synchronizer for router calls. The portable router remains unsynchronized unless a caller installs matching lock/unlock callbacks before sharing it between tasks. Host concurrency tests verify byte ordering.
- ESP-IDF USB serial adapter API for generic CDC-ACM, Espressif CP210x VCP, FTDI FT232/FT231 VCP, and limited CH340/CH341 VCP, with bounded receive chunks, timeout-based I/O, serial line coding, and RTS/DTR forced low. These adapter paths compile in CI.
- Portable QMX and IC-7300 CI-V read-only rigctld callbacks for frequency/mode/VFO/capabilities and router transaction adapters with bounded timeouts. They validate response framing and reject setters. Supported profiles can start the listener when its saved opt-in is enabled.
- ESP-IDF TCP socket service component for raw CAT (port 5000) and a callback-backed read-only rigctld subset (port 4532). NVS-backed `rawTcpEnabled`, `rigctldEnabled`, and `mdnsEnabled` flags default false. TCP listeners require a valid saved configuration with Wi-Fi enabled before binding to local interfaces. Wi-Fi can advertise `opencat.local` and enabled service records through pinned Espressif mDNS. Bridge startup now applies these gates after USB radio resolution.
- Config schema v4 migrates v3 NVS settings while defaulting all network-service flags off; invalid/unknown older blobs reset to safe defaults.
- Host-side Icom CI-V simulator for read-only frequency/mode queries, packed BCD frequency encoding, and configurable controller/radio addresses.
- Portable radio profile registry and passive evidence matcher. Host tests cover QMX product-string matching, reject manufacturer-only and generic Kenwood CAT identification, and distinguish USB serial chipset identity from radio model identity. Bridge runtime uses the matcher after USB descriptor enumeration and requires strong evidence before automatic profile selection.
- Public installer: https://dacacioa.github.io/OpenCAT/
- Development diagnostic manifest: https://dacacioa.github.io/OpenCAT/manifests/development.json
- Development bridge manifest: https://dacacioa.github.io/OpenCAT/manifests/development-bridge.json
- Published diagnostic application binary: https://dacacioa.github.io/OpenCAT/firmware/development/opencat_usb_diagnostics.bin

## Build and tests

- Firmware build: GitHub CI run `53130466854` passed passive diagnostics, manual-driver bridge, and auto-selected chipset bridge builds, including BLE management integration, radio lifecycle guard, reset-reason reporting, and compiled app-version reporting.
- Unit tests: 53 Python-discovered host tests pass locally, including compiled app-version reporting and reset/brownout contracts, production-C router and TCP listener disconnect/reconnect coverage, BLE management read-only/long-read contracts, authenticated status/configuration routes, configuration import/export/reset, network-service opt-in policy, pinned mDNS dependency declaration, QMX and CI-V rigctld parsing/formatting, runtime radio evidence matching, USB descriptor/interface selection, CAT routing, and manifest validation. `scripts/validate_site.py` passes. Local environment lacks `idf.py`/`IDF_PATH`; ESP-IDF CI supplies firmware compile evidence.
- Site/manifest validation: passes locally against the current development manifest.
- ESP-IDF TCP, BLE, USB adapter, configuration/status, Wi-Fi/mDNS, QMX/CI-V rigctld backends, and bridge runtime compiled in diagnostic, manual bridge, and auto-select bridge configurations in CI run `53130466854`, including FTDI and CH34x.
- Site/manifest validation: passed against manifest generated from the actual ESP-IDF `flasher_args.json`; component offsets were read from build metadata and all three image SHA-256 values were checked.
- Hardware tests: not run; Freenove N8R8 is unavailable.
- GitHub Actions CI passed for run `53130466854`; Pages deployment passed for run `53130466880`.
- Public installer, diagnostic and bridge manifests, all referenced binaries, and both `SHA256SUMS` files returned HTTP 200 on 2027-01-01. The manifests are version `0.1.0-dev.39`; each image part has a published SHA-256 entry.
- Published channel: development diagnostic and bridge builds. No stable release exists. Local generated build output remains ignored and is not committed.

## Limitations and known issues

- USB string descriptors are fetched and used for passive detection; raw strings are not logged. Contents and the QMX profile match still need verification on physical USB devices.
- Host fixtures validate descriptor parsing but cannot validate USB Host enumeration or disconnect callbacks on the ESP32-S3.
- USB host peripheral pin routing and VBUS source/control are not configured per-board. Electrical design is unverified.
- The passive diagnostic parser identifies CDC communication/data interface classes only. Serial adapters support CDC-ACM, CP210x, FTDI FT232/FT231, and Espressif's limited CH340/CH341 VCP adapter. Bridge runtime now enumerates USB descriptors, chooses exact supported chipset IDs or a unique CDC interface pair, and leaves unknown or ambiguous devices unresolved for manual setup. The CP210x VCP component API does not expose USB address selection, so that path remains limited to one matching CP210x device.
- Bridge runtime now handles USB connect/disconnect and attempts descriptor-based profile selection on every connection. It opens no CAT protocol transaction during discovery, does not assert RTS/DTR, serializes serial read/write/close access, waits for reconnection after disconnect, and only allows CAT clients while a serial link is open. QMX product strings can select the QMX profile; ambiguous or unsupported evidence requires a saved/manual profile and interface configuration.
- Raw CAT and read-only rigctld listeners are now started only after a radio serial link is open and the corresponding saved opt-in is enabled. Enabled listeners bind to local network interfaces; defaults remain disabled. rigctld has QMX and IC-7300 callbacks only when those profiles are resolved, and otherwise remains unavailable. mDNS startup follows its saved opt-in. Bridge startup, reconnect, live status, BLE management, reset diagnostics, app-version reporting, and radio lifecycle guard compiled in CI run `53130466854`.
- QMX and Icom simulators/backends do not validate physical radio behavior or Hamlib interoperability. USB host enumeration, actual string descriptors, hotplug behavior, USB power, and board pin routing remain unverified without hardware.
- The development bridge image is published from its dedicated build metadata and is not hardware tested. The diagnostic image remains separate and passive. Neither channel is stable, and the bridge must not be used with a radio before electrical validation. The installer guide documents the `OpenCat` AP and local configuration URL; unknown or ambiguous radio evidence still needs manual configuration.
- No radio has hardware-tested or fully validated status. QMX and CI-V simulator results remain software-only evidence.

## Decisions

- Use Apache-2.0 for OpenCAT project files; review third-party licenses independently.
- Pin ESP-IDF 5.5.2 for this milestone because USB host support is available in this baseline; re-evaluate managed-component migration before upgrading to ESP-IDF 6.x.
- Keep initial USB discovery passive and avoid VBUS assumptions until the board circuit is inspected and measured.
- Keep CAT simulation read-only until a real transport and radio-specific safety model are implemented; never infer physical compatibility from simulator tests.

## Recommended next task

### USB radio session lifecycle coverage

- The portable CAT router now tracks whether a radio transport is connected. The bridge marks it disconnected before enumeration and on USB removal; disconnect clears ownership plus queued client-to-radio and radio-to-client bytes. BLE and TCP claims/writes are rejected until a radio reconnects.
- Added a host C lifecycle scenario using the production router implementation. It covers BLE ownership, queued binary bytes, USB disconnect cleanup, denied BLE/TCP access while offline, TCP ownership after reconnect, and BLE takeover after a second reconnect. This is software-only coverage; USB events and radio I/O still require hardware validation.
- Added a POSIX host harness that compiles the production TCP listener with small FreeRTOS/LwIP shims. It verifies active-client ownership and byte forwarding, listener shutdown after the radio disconnects, and accepting a new TCP client after radio reconnect. The harness does not emulate ESP-IDF scheduling, lwIP, or physical USB/radio I/O.

The host suite now exercises production CAT router and TCP listener disconnect/reconnect paths. Continue with hardware-independent protocol and configuration coverage; keep physical USB enumeration, VBUS checks, HaLo interoperability, BLE interoperability, and radio CAT validation pending until the Freenove board is electrically inspected.
