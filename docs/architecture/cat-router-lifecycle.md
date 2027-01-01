# CAT Router Radio Lifecycle

The portable CAT router starts with its radio disconnected. The bridge marks it
connected only after USB descriptor resolution and serial open succeed. When the
USB device is removed, the bridge marks it disconnected before stopping network
CAT service or closing serial handles.

Changing the state to disconnected is an atomic router operation when the
application installed its synchronizer. It clears the current BLE, raw TCP, or
rigctld owner and both queued byte directions. While disconnected, transport
claims and byte reads/writes are rejected. A later successful serial open marks
the radio connected again; clients then compete for the same single owner slot.

The host lifecycle test compiles and exercises this production router C code. It
covers BLE traffic before removal, queue cleanup on removal, transport rejection
while absent, TCP ownership after reconnect, and BLE ownership after a later
reconnect. It does not simulate ESP-IDF USB callbacks, socket teardown, USB VBUS,
or radio serial behavior; those remain hardware/integration validation work.
