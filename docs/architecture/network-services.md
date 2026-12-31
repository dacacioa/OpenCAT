# TCP CAT and rigctld services

`cat_tcp_service` provides two ESP-IDF socket listeners:

- Raw CAT byte stream on TCP port 5000.
- Read-only rigctld command handler on TCP port 4532.

Both listeners bind to IPv4 loopback by default. An application must explicitly
set `bind_loopback_only` to false before the service binds to all interfaces.
That setting can expose CAT traffic on the local network and must only be used
with an appropriate network access policy. No Internet-facing setup is
provided.

The raw service claims `OPENCAT_CAT_CLIENT_TCP` before forwarding bytes and
releases ownership on disconnect. The application must serialize all router
operations across RTOS tasks because the portable CAT router is not internally
thread-safe. The rigctld service accepts a line callback and is read-only at
this layer; the callback is responsible for exact supported commands and
standard Hamlib responses. The service does not itself translate CAT commands
or claim that the radio is protected from transmission through other paths.

`opencat_cat_tcp_service_stop` requests shutdown. The caller must keep the
service structure alive until its FreeRTOS task exits. Physical radio
connectivity and network security testing remain unverified.
