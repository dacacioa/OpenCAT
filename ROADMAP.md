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
- [ ] Verify device strings, CDC interfaces, and endpoints in CI/hardware where feasible.
- [ ] Validate VBUS circuitry and enumeration using test peripherals.
- [ ] Publish downloadable diagnostic firmware only after a real build succeeds.

## Phase 2 — Public firmware installer

- [x] Add an English static installer page with ESP Web Tools integration.
- [x] Add manifest validation and publication workflow skeleton.
- [x] Build diagnostic firmware locally and validate a manifest generated from actual `flasher_args.json` offsets.
- [x] Build in the Pages workflow and publish a development channel image.
- [x] Enable GitHub Pages and verify deployed page, manifest, firmware, and checksum URLs.
- [ ] Verify installation and recovery on supported hardware.

## Later phases

1. QMX CDC-ACM CAT and simulator.
2. BLE Nordic UART Service bridge and HaLo compatibility validation.
3. Icom CI-V and CP210x support.
4. Additional profiles, detection, and USB serial drivers.
5. Wi-Fi, raw CAT TCP, and local configuration.
6. A documented rigctld-compatible subset.
7. Hardware, security, and release readiness.

## Current blockers

- The Freenove FNK0085 N8R8 is not available for physical validation.
- USB VBUS circuitry and protection behavior are not verified.
- This workstation did not have ESP-IDF installed at the start of the milestone; the first successful build remains pending until the pinned toolchain is installed and exercised.
- GitHub Pages deployment remains pending until an actual build artifact and manifest exist.
