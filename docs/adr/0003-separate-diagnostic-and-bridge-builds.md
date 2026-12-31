# ADR 0003: Keep diagnostic and bridge builds separate

- Status: Accepted
- Date: 2026-12-31

## Context

The diagnostic firmware is currently the only image published through Pages. It
is passive and intentionally does not open serial interfaces or forward CAT.
Bridge features are being developed without the target board, so compiling
them must not silently change the diagnostic image's behavior or imply device
validation.

## Decision

Keep the diagnostic application as the default ESP-IDF build. Add bridge
features as independently selectable components and expose them through a
separate development build configuration. CI must compile both configurations
when the bridge entry point is available. The Pages development installer may
continue to publish diagnostics until the bridge image has passed its own
software and safety review; no firmware is labeled stable without hardware
validation.

## Consequences

- USB Host, BLE, TCP, and CAT components can be compiled and tested without
  replacing the passive diagnostic behavior.
- Component APIs and build configuration need explicit ownership and lifecycle
  boundaries.
- Physical enumeration, VBUS, radio compatibility, RF immunity, and installation
  remain separate hardware validation tasks.
