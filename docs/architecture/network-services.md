# TCP CAT and rigctld services

`cat_tcp_service` provides two ESP-IDF socket listeners:

- Raw CAT byte stream on TCP port 5000.
- Read-only rigctld command handler on TCP port 4532.

Both listeners are disabled by default. They can start only after
`opencat_cat_tcp_service_apply_config` receives a valid persisted configuration
with the matching `rawTcpEnabled` or `rigctldEnabled` flag and an enabled Wi-Fi
policy. Explicitly enabled listeners bind to the device's active local Wi-Fi
interfaces; no Internet-facing setup is provided. Do not configure router port
forwarding for these unauthenticated CAT protocols.

The raw service claims `OPENCAT_CAT_CLIENT_TCP` before forwarding bytes and
releases ownership on disconnect. The application must serialize all router
operations across RTOS tasks because the portable CAT router is not internally
thread-safe. The rigctld service accepts a line callback and is read-only at
this layer; the callback is responsible for exact supported commands and
standard Hamlib responses. The service does not itself translate CAT commands
or claim that the radio is protected from transmission through other paths.

`mdnsEnabled` controls publication of `opencat.local` and HTTP, raw CAT, and
rigctld service records. TCP records are added only when their matching
persisted service flag is on. The Wi-Fi startup API rejects invalid settings
before it creates the network interface. `opencat_cat_tcp_service_stop`
requests shutdown; the caller must keep its service structure alive until the
FreeRTOS task exits. Physical radio connectivity and network security testing
remain unverified.
