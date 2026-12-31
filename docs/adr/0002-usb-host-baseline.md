# ADR 0002: Initial ESP-IDF USB Host Baseline

- Status: Accepted for initial diagnostic milestone
- Date: 2026-12-31

## Context

The first firmware needs ESP32-S3 USB Host and should minimize migration risk before hardware arrives. ESP-IDF 5.5.2 includes the USB Host framework API used by this diagnostic scaffold. Newer ESP-IDF 6.x separates USB Host support into managed components.

## Decision

Pin the initial firmware to ESP-IDF `v5.5.2` and ESP32-S3. Re-evaluate the host stack and CDC driver dependency before upgrading to 6.x. Keep board VBUS switching out of generic firmware until the exact board circuit is verified.

## Consequences

The first milestone uses the framework API without an added third-party class-driver dependency. USB serial class support remains future work. The baseline must be compiled in CI before being considered build validated.
