# ADR 0003: Keep diagnostic and bridge builds separate

- Status: Accepted
- Date: 2026-12-31

## Context

The diagnostic firmware is passive and intentionally does not open serial
interfaces or forward CAT. It is useful for engineering but is not the product
firmware users install for radio operation. The bridge is the sole public
installer and release bundle.

## Decision

Keep the diagnostic application as the default ESP-IDF build for the passive
engineering workflow. Add bridge features as independently selectable
components and expose them through a separate build configuration. CI may
compile both configurations, but Pages and versioned release bundles publish
only the bridge build. No firmware is labeled stable without the required
hardware validation.

## Consequences

- USB Host, BLE, TCP, and CAT components can be compiled and tested without
  replacing the passive diagnostic behavior.
- The public installer has exactly one firmware product: OpenCAT Bridge.
- Diagnostic builds remain available to developers through local builds and CI
  validation, but are not copied into public Pages firmware assets.
- Component APIs and build configuration need explicit ownership and lifecycle
  boundaries.
- Physical enumeration, VBUS, radio compatibility, RF immunity, and installation
  remain separate hardware validation tasks.
