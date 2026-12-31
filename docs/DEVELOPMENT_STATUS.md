# Development Status

Last updated: 2026-12-31

## Current capabilities

- Public repository initialized for OpenCAT development.
- ESP-IDF 5.5.2 baseline and ESP32-S3 firmware project skeleton.
- Passive USB Host diagnostic application. It queues host events, reports device VID/PID and interface/endpoint descriptors, and does not issue CAT payloads or manipulate radio control signals.
- Portable C configuration-descriptor parser reports interfaces, endpoints, and CDC communication/data class indicators. It rejects truncated and malformed descriptor streams.
- Static GitHub Pages installer with ESP Web Tools, development-channel selection, and explicit unavailable-image state.
- Host-side manifest validation and SHA-256 verification in `scripts/validate_site.py`.
- Host-side QMX CAT byte-stream simulator for documented read-only `FA;`, `MD;`, and `IF;` queries. It ignores write commands and does not model USB or physical radio behavior.
- Public installer: https://dacacioa.github.io/OpenCAT/
- Development firmware manifest: https://dacacioa.github.io/OpenCAT/manifests/development.json
- Published diagnostic application binary: https://dacacioa.github.io/OpenCAT/firmware/development/opencat_usb_diagnostics.bin

## Build and tests

- Firmware build: passed locally with ESP-IDF v5.5.2, target `esp32s3`; application size 0x3B9D0 bytes, with 0xC4630 bytes free in the 1 MiB app partition.
- Unit tests: 7 Python-discovered host tests passed. These include the portable C USB descriptor parser and QMX simulator tests for documented responses, fragmentation, ordering, malformed input, unsupported writes, and oversized commands.
- Site/manifest validation: passed against manifest generated from the actual ESP-IDF `flasher_args.json`; component offsets were read from build metadata and all three image SHA-256 values were checked.
- Hardware tests: not run; Freenove N8R8 is unavailable.
- GitHub Actions CI and Pages workflows passed for commit `0cf4124`. Public HTML, current manifest, application binary, and SHA-256 sidecar returned HTTP 200; all three remote firmware-part checksums matched.
- Published channel: `0.1.0-dev.2` development diagnostic, including the portable descriptor parser. No stable release exists. Local generated build output remains ignored and is not committed.

## Limitations and known issues

- USB string descriptors are not yet fetched. The current diagnostic code reports string descriptor indices only.
- Host fixtures validate descriptor parsing but cannot validate USB Host enumeration or disconnect callbacks on the ESP32-S3.
- USB host peripheral pin routing and VBUS source/control are not configured per-board. Electrical design is unverified.
- Driver detection currently identifies CDC communication/data interface classes only; no CP210x, FTDI, or CH34x driver is implemented.
- The QMX CAT simulator is a host fixture only. No firmware CAT, BLE, TCP, radio profile, or web configuration service is implemented.
- Installer publishes only a development diagnostic image generated from actual `flasher_args.json` data. It is not hardware tested and must not be used with a radio before electrical validation.
- All compatibility and hardware status remains planned/unverified.

## Decisions

- Use Apache-2.0 for OpenCAT project files; review third-party licenses independently.
- Pin ESP-IDF 5.5.2 for this milestone because USB host support is available in this baseline; re-evaluate managed-component migration before upgrading to ESP-IDF 6.x.
- Keep initial USB discovery passive and avoid VBUS assumptions until the board circuit is inspected and measured.
- Keep CAT simulation read-only until a real transport and radio-specific safety model are implemented; never infer physical compatibility from simulator tests.

## Recommended next task

Implement the portable CAT request framing and response routing layer against host tests, then add an ESP-IDF CDC-ACM adapter that can compile without claiming hardware validation. When the Freenove board arrives, complete electrical inspection and passive enumeration with inexpensive USB devices before connecting a radio.
