# OpenCAT Roadmap

## Phase 0 — Repository and project foundation

- [x] Create the public GitHub repository.
- [x] Establish project context, architecture principles, license, and safety requirements.
- [x] Pin the initial ESP-IDF baseline.
- [ ] Complete dependency license review as dependencies are added.

## Phase 1 — USB Host diagnostic firmware

- [x] Add an ESP-IDF ESP32-S3 diagnostic project skeleton.
- [x] Implement passive USB Host connection/disconnection reporting and descriptor inspection.
- [x] Compile locally with pinned ESP-IDF v5.5.2 for ESP32-S3.
- [x] Confirm the same build passes in GitHub Actions.
- [x] Extract portable configuration descriptor parsing and CDC class classification.
- [x] Add host fixtures for valid CDC/composite descriptors and malformed descriptor boundaries.
   - [x] Retrieve manufacturer/product strings in passive diagnostic firmware and feed them to conservative profile matching.
   - [ ] Verify string contents and profile matches with real USB peripherals.
- [ ] Validate VBUS circuitry and enumeration using test peripherals.
- [x] Publish downloadable development diagnostic firmware after a successful build.

## Phase 2 — Public firmware installer

- [x] Add an English static installer page with ESP Web Tools integration.
- [x] Add manifest validation and publication workflow skeleton.
- [x] Build diagnostic firmware locally and validate a manifest generated from actual `flasher_args.json` offsets.
- [x] Build in the Pages workflow and publish a development channel image.
- [x] Add a separate bridge build and development manifest generated from that build's own `flasher_args.json`.
- [x] Publish only one OpenCAT bridge firmware bundle through Pages; keep diagnostic firmware out of public install assets.
- [x] Link Pages to the ESP32 board compatibility and validation list.
- [x] Enable GitHub Pages and verify deployed page, manifest, firmware, and checksum URLs.
- [ ] Verify installation and recovery on supported hardware.

## Later phases

1. QMX CDC-ACM CAT and simulator.
   - [x] Add a host simulator for the documented read-only `FA;`, `MD;`, and `IF;` query subset.
   - [x] Test fragmented/coalesced CAT byte streams and malformed or unsupported commands.
   - [x] Add a portable single-owner CAT router with bounded byte queues and host tests.
   - [x] Add optional router synchronization callbacks, a FreeRTOS portMUX in bridge mode, and concurrent host ownership/ordering tests.
   - [x] Pin Espressif CDC-ACM and CP210x host components for the upcoming adapter integration.
   - [x] Add an ESP-IDF serial adapter API with safe line-control defaults.
   - [x] Implement the ESP-IDF CDC-ACM, CP210x, and FTDI adapter paths with safe line-control defaults.
   - [ ] Compile the FTDI dependency and adapter in the diagnostic/bridge CI matrix.
   - [x] Validate QMX USB identity, CDC-ACM interface selection, profile matching, and CAT updates through HaLo on FNK0099 A hardware (initial test; see development status for limits).
2. BLE Nordic UART Service bridge and HaLo compatibility validation.
   - [x] Add an ESP-IDF NUS component with standard UUIDs, bounded RX, MTU-aware notifications, and start/stop lifecycle.
   - [x] Review current HaLo BLE serial profile selection and document the still-required `500mp` experiment gate.
   - [x] Add an explicit Kconfig application choice while preserving passive diagnostics as the default.
   - [x] Add a manually configured NUS-to-USB-serial byte pump with radio I/O disabled by default.
   - [x] Add a separate CI build configuration that compiles the bridge radio path without flashing hardware.
   - [x] Route bridge bytes through the single-owner CAT router; claim on BLE connect and release/clear queues on disconnect.
   - [x] Start the loopback-only raw CAT TCP service in bridge mode and route its exclusive session through the synchronized CAT router and USB byte pump.
   - [ ] Review pairing/encryption policy and validate HaLo on hardware.
   - [x] Validate NUS connection, TX notification subscription, CAT session ownership, and initial HaLo/QMX CAT updates on hardware; extended soak remains pending.
3. Icom CI-V and CP210x support.
   - [x] Add a host simulator for read-only CI-V frequency and mode queries with configurable addresses.
   - [x] Test packed BCD frequency bytes, binary framing, fragmentation, and address filtering.
   - [x] Add a portable read-only IC-7300 CI-V rigctld backend with exact address/frame/BCD validation and binary router transactions.
   - [ ] Implement CI-V firmware profile and CP210x transport.
   - [ ] Validate with IC-7300 hardware.
4. Additional profiles, detection, and USB serial drivers.
   - [x] Add a portable profile registry and conservative passive evidence matcher for QMX and IC-7300 profile metadata.
   - [x] Add portable USB serial driver auto-selection for exact supported chipset IDs and a single parsed CDC interface pair; leave interface choice manual and return unknown/ambiguous when evidence is incomplete.
   - [x] Report passive USB serial driver candidates from the diagnostic firmware without opening the driver or sending data.
   - [x] Add an opt-in runtime bridge choice to auto-select supported USB serial chipsets by configured VID/PID; keep interface selection manual.
   - [x] Wire passive USB manufacturer/product string evidence into conservative profile candidate reporting; do not identify a radio from a shared serial chipset.
   - [x] Pin and integrate FT232/FT231 through Espressif's Apache-2.0 USB Host VCP component.
   - [x] Review Espressif CH34x VCP v2.2.1 Apache-2.0 terms and integrate CH340/CH341 support with strict VID/PID matching.
   - [x] Compile the CH34x dependency and adapter in the diagnostic/bridge CI matrix.
   - [ ] Verify FTDI and CH34x operation with physical adapters before marking either hardware-tested.
5. Wi-Fi, raw CAT TCP, and local configuration.
   - [x] Add ESP-IDF raw CAT and read-only rigctld TCP service components with loopback-only defaults.
   - [x] Add embedded HTTP status/configuration service and NVS-backed settings validation.
   - [x] Add an English setup page and authenticated configuration writes.
   - [x] Add an opt-in Wi-Fi lifecycle component with Station or WPA2 AP policy and bounded reconnect attempts.
   - [x] Gate raw CAT and rigctld listeners behind saved opt-in settings, validate network configuration, and pin mDNS discovery for enabled services.
   - [x] Add authenticated configuration export, validated import, and factory reset controls with redacted Wi-Fi secrets.
   - [x] Start the bridge's local configuration service from validated NVS settings.
   - [x] Add first-run WPA2 setup AP (`OpenCat`, Wi-Fi password `OpenCAT-Setup`) and editable `OpenCat` / `OpenCat` web credentials.
   - [x] Extend saved radio settings with profile, VID/PID, driver, interface, and serial framing; load them from NVS when the bridge starts.
   - [x] Add configuration page fields for saved radio and USB serial settings.
   - [x] Add authenticated live debug logs with a bounded in-memory ring buffer.
   - [x] Show authenticated, non-cached live USB/radio/BLE/network/router status on the local setup page.
   - [x] Expose device, radio, USB, serial, diagnostics, and capability status through a separate read-only BLE management GATT service while preserving NUS.
   - [x] Enumerate USB descriptors in bridge runtime, identify supported radios conservatively, and apply matching profiles on each connection/reboot when evidence is strong.
   - [x] Handle radio disconnect/reconnect and keep CAT transports unavailable until a serial radio link is open.
   - [x] Start raw CAT and supported read-only rigctld listeners only when saved opt-in settings are enabled and a radio serial link is open.
   - [x] Compile runtime discovery, gated listener, and live-status integration in ESP-IDF CI (run 53027799129).
   - [x] Compile the BLE management provider integration in ESP-IDF CI (run 53128392157; before the lifecycle-router follow-up).
   - [x] Verify runtime QMX enumeration and descriptor-based profile selection on hardware.
   - [ ] Verify repeated USB reconnects and local-network discovery on hardware.
   - [x] Add embedded configuration UI and HTTP Basic authentication for configuration reads and writes.
6. A documented rigctld-compatible subset.
   - [x] Add a host-tested read-only default-protocol command handler for frequency, mode, VFO, and supported-mode query responses.
   - [x] Add an ESP-IDF callback-backed TCP listener with client ownership and timeout handling.
   - [x] Add a portable QMX read-only rigctld callback and timed router transaction adapter with fragmented-response handling.
   - [x] Give rigctld its own CAT router owner identity, separate from raw TCP.
   - [x] Start the rigctld listener only when saved opt-in settings enable it, Wi-Fi is configured, and the resolved radio has a supported read-only backend.
   - [ ] Validate QMX backend behavior against a physical radio and installed Hamlib clients.
   - [ ] Validate against installed Hamlib clients.
7. Runtime lifecycle and BLE management validation.
   - [x] Add a separate read-only BLE management GATT service with bounded, offset-aware reads and documented UUIDs.
   - [x] Connect management reads to the live bridge runtime snapshot without exposing credentials or CAT payloads.
   - [x] Add host contract tests for read-only access, UUIDs, long-read offsets, and NUS compatibility.
   - [x] Compile the integrated BLE service and provider in ESP-IDF CI (run 53128392157).
   - [x] Add production-C lifecycle tests for BLE/TCP ownership across USB disconnect and reconnect.
   - [x] Test the production TCP listener's active-client shutdown and reconnect path with a POSIX host harness.
   - [x] Compile the radio lifecycle router changes in ESP-IDF CI (run 53129134913).
   - [x] Report MCU reset reason in BLE diagnostics and log brownout resets explicitly.
   - [x] Compile reset-reason reporting in ESP-IDF CI (run 53130077331).
   - [x] Report the actual compiled ESP-IDF app version through BLE management with a bounded fallback.
   - [x] Compile the compiled-app-version reporting change in ESP-IDF CI (run 53130466854).
   - [ ] Validate BLE management reads and NUS interoperability with HaLo on hardware.
8. Hardware, security, and release readiness.

## Current blockers

- Initial QMX CAT updates through HaLo have been observed on the FNK0099 A. Extended soak, repeated hot-plug, and a fresh CAT check after the latest local firmware flash remain pending.
- USB VBUS voltage, current limiting, reverse-current behavior, backfeeding, and protection remain unverified. Do not treat successful enumeration as electrical validation.
- The published development bridge artifact was found to boot the passive diagnostics app because bridge builds reused the diagnostics `sdkconfig`. Isolated bridge configs and CI selection checks are in place; a corrected Pages deployment is pending.
- USB VBUS circuitry and protection behavior are not verified.
- QMX VID/PID and strings have been observed; broader hot-plug behavior and board power remain unverified.

The QMX read-only CAT simulator is host-tested. The QMX is now categorized as Hardware tested for initial USB CDC-ACM and HaLo CAT updates only; it is not Fully validated.
