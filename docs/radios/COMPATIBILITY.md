# Radio Compatibility Matrix

## Detection implementation status

The portable detection component currently recognizes the QMX from a product
string containing `QMX`. A QRP Labs manufacturer string alone is not enough to
identify a model, and a Kenwood-compatible CAT identifier is deliberately not
treated as a model identity. The component includes an IC-7300 profile entry,
but does not auto-identify that radio from a CP210x VID/PID because that
identifies the USB bridge chipset, not the radio. Detection does not send
probes.

These profile rules are host-tested and used by bridge runtime after USB
enumeration. Raw identity strings are not logged. The QMX was identified from
its USB product string on an FNK0099 A, and the active bridge selected its
CDC-ACM interface. The IC-7300 profile remains simulator-tested only.

Validation categories describe the strongest evidence OpenCAT has for each
row:

- **Planned**: no OpenCAT protocol simulator or hardware validation.
- **Theoretical compatibility**: documented protocol/interface evidence has
  been reviewed, but no OpenCAT simulator or hardware test exists.
- **Simulator tested**: host-side protocol fixtures pass; USB and radio hardware
  are still unvalidated.
- **Hardware tested**: a named radio and setup were exercised on physical
  hardware, with evidence recorded below.
- **Fully validated**: the documented feature set passed the complete project
  validation procedure on physical hardware.

The QMX is **Hardware tested** for initial USB CDC-ACM enumeration, automatic
profile selection, and CAT updates through HaLo. It is not **Fully validated**;
electrical VBUS behavior and extended reliability remain unverified. Fields
marked unverified are intentionally not inferred from manufacturer, radio
family, or USB chipset names.

| Manufacturer | Model | USB interface / driver | CAT protocol | Adapter | Detection capability | Validation category | Known limitations |
|---|---|---|---|---|---|---|---|
| QRP Labs | QMX | CDC-ACM; FNK0099 A USB Host | Kenwood-compatible ASCII CAT | No external adapter used in the test | USB VID 0x0483/PID 0xA34C; QMX product string; high-confidence profile match | Hardware tested | Initial CAT updates through HaLo were user-confirmed. Latest local build showed no CDC overflow for 15 seconds after RX enable. Extended soak/reconnect and exact command transcript are pending. USB VBUS electrical behavior is unverified. CAT ID may report TS-480; do not use it as model identity. |
| Icom | IC-7300 | CP210x VCP driver implemented; exact radio USB identity unverified | Binary CI-V | No external adapter expected; verify the radio USB connection | No radio-model auto-detection; a CP210x identity identifies the serial chipset only | Simulator tested | Host CI-V simulator covers read-only frequency/mode queries. The documented address default is 0x94; actual serial settings and radio behavior remain unverified. |
| QRP Labs | QMX+ | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB descriptors, supported serial transport, CAT behavior, and safe read-only queries. |
| QRP Labs | QDX | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm whether its USB interface exposes the required CAT transport and document separate functions/interfaces. |
| Icom | IC-705 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB serial transport, CI-V settings, and model-identification evidence. |
| Icom | IC-7100 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB serial transport, CI-V settings, and model-identification evidence. |
| Icom | IC-7610 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB serial transport, CI-V settings, and model-identification evidence. |
| Icom | IC-9700 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB serial transport, CI-V settings, and model-identification evidence. |
| Icom | IC-706MKIIG | USB serial adapter interface unverified | CI-V is the planned protocol; model settings unverified | Suitable USB CI-V adapter required | Adapter chipset detection only; radio model must be selected or separately identified | Planned | Verify the adapter, electrical connection, CI-V address, and serial settings before implementation. |
| Yaesu | FT-891 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm CAT connector, adapter/interface, protocol details, and safe identification behavior. |
| Yaesu | FT-710 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB interface, protocol details, and safe identification behavior. |
| Yaesu | FT-991A | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB interface, serial settings, and protocol details. |
| Yaesu | FTDX10 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB interface, serial settings, and protocol details. |
| Kenwood | TS-590SG | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB interface and exact CAT command/response behavior; do not infer from family name. |
| Kenwood | TS-890S | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB interface and exact CAT command/response behavior; do not infer from family name. |
| Elecraft | KX2 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm CAT connector/interface, protocol, and required adapter. |
| Elecraft | KX3 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm CAT connector/interface, protocol, and required adapter. |
| Elecraft | K4 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB interface, protocol, and model-identification behavior. |
| Xiegu | G90 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm CAT connector/interface, protocol, and required adapter. |
| Xiegu | X6100 | Unverified | Unverified | Unverified | Not implemented | Planned | Confirm USB interface, protocol, and model-identification behavior. |
| Multiple | uSDX-compatible radios | Varies; unverified | Varies; unverified | Varies; unverified | Not implemented | Planned | Compatibility must be scoped to exact model, hardware revision, and firmware; the family name is not enough to auto-select a profile. |

The website shows a short overview of the same model set and each row's
validation category. Keep its statuses consistent with this detailed matrix.
`Simulator tested` does not confirm USB enumeration, serial settings, CAT
behavior on a physical radio, or a complete OpenCAT hardware setup.

## Recording a validation result

Record radio and firmware revision, board revision, cable/adapter, USB VID/PID
and strings, serial settings, CAT transcript or simulator fixture, test date,
firmware commit, exercised read/write operations, and any safety constraints.
Do not log secrets or station-specific personal data. A simulator result is not
a hardware result.

See [QMX CAT simulator scope and run instructions](QMX_SIMULATOR.md) for the
host-tested query subset and its limits.
