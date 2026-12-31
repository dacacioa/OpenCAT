# Ham2K HaLo integration

## Current upstream source review

Reviewed HaLo `main` at commit [`ff7d9d6b9a080f2ddaef1ee871856fe80ef17a43`](https://github.com/ham2k/halo/commit/ff7d9d6b9a080f2ddaef1ee871856fe80ef17a43) on 2026-12-31. The current repository contains a native BLE serial transport and profile selection code:

- [`ble_serial_profiles.dart`](https://github.com/ham2k/halo/blob/ff7d9d6b9a080f2ddaef1ee871856fe80ef17a43/app/lib/services/cat/transports/ble_serial_profiles.dart) recognizes Nordic UART Service (NUS), HM-10, and Microchip Transparent UART. It can also choose an unknown layout by shape when only one safe candidate is present.
- [`ble_serial_transport.dart`](https://github.com/ham2k/halo/blob/ff7d9d6b9a080f2ddaef1ee871856fe80ef17a43/app/lib/services/cat/transports/ble_serial_transport.dart) scans, connects, discovers the GATT table, subscribes to notifications, and forwards serial CAT data. It does not depend on Bluetooth Classic SPP.
- [`equipment_registry.dart`](https://github.com/ham2k/halo/blob/ff7d9d6b9a080f2ddaef1ee871856fe80ef17a43/app/lib/services/cat/equipment_registry.dart) derives BLE transport variants for serial radios. The source currently gates offering those variants behind the experimental setting `500mp`; the flag description explicitly includes Bluetooth LE connections through a serial bridge. Therefore the experiment is still needed in this upstream revision to expose the BLE choice in the equipment editor.
- The current registry has a QMX model using the Kenwood CAT driver. Selecting the BLE transport is separate from selecting that radio profile.

The OpenCAT NUS UUIDs match HaLo's known Nordic UART profile. HaLo can discover the standard service without OpenCAT-specific changes. Its additional management service is independent of NUS and should not alter the standard data path. This is source-level compatibility only: HaLo has not been tested with OpenCAT firmware or hardware.

## HaLo setup

In a HaLo build that exposes experimental settings, enable `500mp`, add the QMX equipment profile, and select its Bluetooth LE serial transport. Scan and select the `OpenCAT` peripheral. Set the OpenCAT radio-side serial parameters to the QMX settings after those settings are verified against the radio documentation. The experiment name is historical and covers the general BLE serial transport, not only the Lab599 radio.

HaLo runs the BLE transport on iOS, so a separate OpenCAT iOS application is not required for CAT forwarding. Keep the radio interface connected to OpenCAT and use the standard NUS data service. No change or pull request to HaLo is required for this integration.

## Validation boundary

- Source-level NUS profile compatibility: reviewed against the upstream commit above.
- HaLo's QMX CAT driver: listed upstream as a Kenwood-compatible radio profile; OpenCAT has not validated its behavior with a physical QMX.
- HaLo plus OpenCAT BLE session: not tested.
- iPhone scanning, connection, notification subscription, reconnect, and long CAT sessions: not tested.

Future upstream discussion could remove the `500mp` gate for the general BLE serial transport and optionally recognize OpenCAT's management service for radio identity and diagnostics. Do not send an upstream issue or pull request without project-owner authorization.
