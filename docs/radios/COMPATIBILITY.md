# Radio Compatibility Matrix

## Detection implementation status

The portable detection component currently recognizes the QMX from a product string containing `QMX`. A QRP Labs manufacturer string alone is not enough to identify a model, and a Kenwood-compatible CAT identifier is deliberately not treated as a model identity. The component includes an IC-7300 profile entry, but does not auto-identify that radio from a CP210x VID/PID because that identifies the USB bridge chipset, not the radio. Detection does not send probes.

These profile rules are host-tested and are wired into passive manufacturer/product string matching in the USB diagnostic. Raw identity strings are not logged. A match is diagnostic evidence only and does not configure the active bridge. No radio has been hardware validated.

No radio has been hardware validated by OpenCAT. The website lists every candidate as **Not hardware validated**. Compatibility categories describe software evidence only: **Planned**, **Theoretical compatibility**, or **Simulator tested**. **Hardware tested** and **Fully validated** require documented tests on physical hardware. Do not promote a radio based on USB chipset or CAT identification response alone.

| Manufacturer | Model | USB interface / driver | CAT protocol | Adapter | Auto-detection | Status | Known limitations |
|---|---|---|---|---|---|---|---|
| QRP Labs | QMX | USB CDC-ACM transport implemented | Kenwood-compatible ASCII CAT | None expected | Product string candidate plus descriptor evidence; no active probe | Simulator tested (read-only query subset) | Simulator covers `FA;`, `MD;`, and `IF;` only; CDC transport and radio hardware are unvalidated. CAT ID may report TS-480 compatibility; do not use that response as model identity. |
| Icom | IC-7300 | CP210x VCP transport implemented | Binary CI-V | None expected | Manual profile required; CP210x VID/PID identifies only the USB bridge | Simulator tested (read-only CI-V subset) | Default CI-V address 0x94; baud rate and adapter/radio behavior must be verified. No automatic radio-model identification. |
| QRP Labs | QMX+ | To verify | To verify | To verify | To design | Planned | No documentation reviewed for implementation yet. |
| QRP Labs | QDX | To verify | To verify | To verify | To design | Planned | No documentation reviewed for implementation yet. |
| Icom | IC-705 | To verify | CI-V expected | To verify | To design | Planned | Verify USB interface and serial parameters. |
| Icom | IC-7100 | To verify | CI-V expected | To verify | To design | Planned | Verify USB interface and serial parameters. |
| Icom | IC-7610 | To verify | CI-V expected | To verify | To design | Planned | Verify USB interface and serial parameters. |
| Icom | IC-9700 | To verify | CI-V expected | To verify | To design | Planned | Verify USB interface and serial parameters. |
| Icom | IC-706MKIIG | USB CI-V adapter | CI-V | Required | Adapter identity only | Planned | Needs a separately selected and electrically verified adapter. |
| Yaesu | FT-891 | To verify | To verify | To verify | To design | Planned | No interface verified. |
| Yaesu | FT-710 | To verify | To verify | To verify | To design | Planned | No interface verified. |
| Yaesu | FT-991A | To verify | To verify | To verify | To design | Planned | No interface verified. |
| Yaesu | FTDX10 | To verify | To verify | To verify | To design | Planned | No interface verified. |
| Kenwood | TS-590SG | To verify | Kenwood ASCII expected | To verify | To design | Planned | No interface verified. |
| Kenwood | TS-890S | To verify | Kenwood ASCII expected | To verify | To design | Planned | No interface verified. |
| Elecraft | KX2 | To verify | To verify | To verify | To design | Planned | No interface verified. |
| Elecraft | KX3 | To verify | To verify | To verify | To design | Planned | No interface verified. |
| Elecraft | K4 | To verify | To verify | To verify | To design | Planned | No interface verified. |
| Xiegu | G90 | To verify | To verify | To verify | To design | Planned | No interface verified. |
| Xiegu | X6100 | To verify | To verify | To verify | To design | Planned | No interface verified. |
| Multiple | uSDX-compatible radios | To verify | To verify | To verify | To design | Planned | Model and firmware differences require profile-specific validation. |

## Recording a validation result

Record radio and firmware revision, board revision, cable/adapter, USB VID/PID and strings, serial settings, CAT transcript or simulator fixture, test date, firmware commit, exercised read/write operations, and any safety constraints. Do not log secrets or station-specific personal data. A simulator result is not a hardware result.

See [QMX CAT simulator scope and run instructions](QMX_SIMULATOR.md) for the
host-tested query subset and its limits.
