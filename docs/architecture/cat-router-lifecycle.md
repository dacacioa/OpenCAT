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

The host router lifecycle test compiles and exercises the production router C
code. It covers BLE traffic before removal, queue cleanup on removal, transport
rejection while absent, TCP ownership after reconnect, and BLE ownership after a
later reconnect. A separate POSIX harness compiles the production TCP listener
with FreeRTOS/LwIP shims and tests an active client's shutdown followed by a new
listener/client session after radio reconnect. The harness does not simulate
ESP-IDF scheduling, lwIP, USB callbacks, USB VBUS, or radio serial behavior; those
remain integration and hardware validation work.
