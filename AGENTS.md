# OpenCAT Agent Instructions

## Mission and language

OpenCAT is a universal wireless CAT bridge for amateur radio transceivers. Everything added to this repository must be in English: source, identifiers, comments, documentation, tests, logs, commit messages, website content, and GitHub content.

## Start each session

1. Read `AGENTS.md`, `docs/PROJECT_SPEC.md`, `ROADMAP.md`, and `docs/DEVELOPMENT_STATUS.md`.
2. Inspect `git status`, recent commits, and the affected code before editing.
3. Preserve existing work and extend existing abstractions instead of duplicating them.
4. Report uncertainty and distinguish planned, simulator-tested, and hardware-tested behavior.

## Architecture principles

- ESP-IDF is the primary firmware framework; do not introduce Arduino as the firmware base.
- Keep portable CAT, detection, and routing logic separate from ESP-IDF adapters.
- Keep board-specific USB VBUS and GPIO behavior in board support. Never assume a board can source USB VBUS safely.
- Use explicit ownership, bounded buffers, timeouts, and ordered byte streams.
- Never activate PTT, CW, RTS, or DTR during discovery.
- Do not probe unknown radios indiscriminately. Begin with passive USB descriptor inspection.
- BLE NUS remains a standard transparent byte transport. Management features use a separate service.
- Bridge-mode first-run configuration uses WPA2 AP `OpenCat` with temporary Wi-Fi key `OpenCAT-Setup` and web login `OpenCat` / `OpenCat`. The web login must remain editable and passwords must be redacted from responses and logs. HTTP Basic is plain HTTP and must stay on the protected setup AP or a trusted LAN.
- The authenticated configuration page may expose recent firmware logs from a bounded RAM ring. Never add credential or CAT-payload logging; render fetched log text as text and keep the log API authenticated and uncached.
- A saved radio profile or USB chipset ID does not prove radio identity. Keep passive descriptors separate from CAT protocol selection; do not claim auto-detection until bridge runtime enumeration selects and opens the correct interface and profile conservatively.
- Do not claim transmission blocking, electrical safety, radio compatibility, or hardware validation without evidence.
- Pin toolchain and component versions. Document licenses and security-relevant changes.
- Pin GitHub Actions to full commit SHAs and use Node.js 24-compatible action releases; verify transitive actions inside composite actions when upgrading.

## Coding standards

- Use the repository's `.clang-format` and `.clang-tidy` configuration when present.
- C code uses explicit-width integer types, checked ESP-IDF return values, bounded buffers, and descriptive names.
- Keep callbacks short; send work to a task through a bounded queue.
- Do not log credentials, tokens, or radio payloads by default.
- Use Python standard library for host tooling unless a dependency is justified and pinned.
- Every test must be deterministic and must not require radio hardware unless categorized as a hardware test.

## Build and verification

Firmware baseline: ESP-IDF `v5.5.2`, target `esp32s3`.

```sh
cd firmware
. "$IDF_PATH/export.sh"
idf.py set-target esp32s3
idf.py build
idf.py -B build-bridge -D SDKCONFIG=sdkconfig.bridge -D SDKCONFIG_DEFAULTS=sdkconfig.bridge.defaults build
idf.py -B build-bridge-auto -D SDKCONFIG=sdkconfig.bridge.auto -D SDKCONFIG_DEFAULTS=sdkconfig.bridge.auto.defaults build
```

Host checks:

```sh
python3 -m unittest discover -s tests -p 'test_*.py' -v
python3 scripts/validate_site.py
```

Run checks affected by the change and report exact results. Hardware validation requires actual hardware and must never be inferred from a successful compile.

## Hardware safety

Read `docs/hardware/electrical-safety.md` before changing USB Host power, pin, or board configuration. Initial discovery must be passive. Software cannot verify USB VBUS voltage, overcurrent protection, reverse-current protection, backfeeding, or isolation. Never flash or electrically test a connected device without explicit user authorization.

## Git workflow

- Use small, focused commits with English imperative subjects.
- Keep generated build outputs out of source control.
- Do not push firmware binaries to a stable channel or call a build stable without required validation.
- Do not modify or submit changes to third-party repositories without authorization.
- Update `ROADMAP.md` and `docs/DEVELOPMENT_STATUS.md` at milestone boundaries.

## Current milestone boundary

Continue implementing all software layers that can be compiled, host-tested, or simulator-tested without the Freenove board, including USB class adapters, radio profiles, BLE, TCP, rigctld, configuration, CI, and installer work. Keep the passive diagnostic image available as the default until bridge firmware has a separate build configuration. Clearly mark simulator-only results and do not claim USB enumeration, serial-driver operation with real devices, VBUS behavior, radio compatibility, or physical validation. Install one shared CAT router synchronizer before sharing the router between RTOS tasks; the portable router is unsynchronized by default. Physical electrical inspection and hardware-in-loop tests remain blocked; follow `docs/hardware/electrical-safety.md` before connecting a radio.

Rigctld work must name the exact protocol subset implemented. Keep transmission and radio write operations out of the initial rigctld handler; a generic CAT transport can still carry such commands and must not be described as transmission-safe.

CI-V framing is binary. Preserve all bytes, including `0x00`, and validate frame addresses and terminators before dispatching. A simulator response is not evidence that a specific Icom firmware revision behaves identically.
