# QMX rigctld backend

This portable C component implements a read-only rigctld callback for the QMX
Kenwood-compatible CAT subset. It can be passed directly as the query callback
to `opencat_cat_tcp_service_init`; the application must provide a transaction
callback that sends one complete CAT query and returns its matching response.

Supported commands are `f`, `\\get_freq`, `m`, `\\get_mode`, `v`,
`\\get_vfo`, and `M ?`. Frequency queries use `FA;` and require exactly an
11-digit `FA` reply. Mode queries use `MD;` and accept only QMX mode codes 3,
6, 7, and 9, reported as CW, RTTY, CWR, and RTTYR. VFO is reported as `VFOA`.
All other rigctld commands, including setters, and malformed radio replies
receive `RPRT -1` without additional CAT traffic. A transaction callback
failure returns a fatal callback result so
the TCP service closes that rigctld client and releases router ownership; this
prevents a delayed response after timeout from being mistaken for a later
query.

The transaction callback has a timeout argument. The backend uses 1000 ms when
its configured timeout is zero. It does not own or synchronize a serial link;
`qmx_router_transaction.c` provides the callback adapter for a CAT router. The
rigctld TCP service must first claim `OPENCAT_CAT_CLIENT_RIGCTLD`; raw TCP owns
`OPENCAT_CAT_CLIENT_TCP`. Only one owner can hold the router. The adapter sends
partial command writes as queue space becomes available, reads one response
byte at a time through the semicolon, and times out using injected monotonic
clock and delay callbacks. Reading one byte at a time leaves any later frame
bytes queued for the next transaction. The component is compiled into both
firmware configurations, but the application does not currently start a
rigctld listener with this backend.

Host tests compile the C component with the system compiler:

```sh
python3 -m unittest tests/test_qmx_rigctld_backend.py -v
```

These tests establish parser and callback behavior against fixtures only,
including fragmented serial responses, ownership arbitration, and timeout
handling. They do not establish QMX firmware behavior, serial timing, or
Hamlib-client interoperability on hardware.

Mode codes and CAT response shape follow the [QMX CAT programming manual,
firmware 1_03_000](https://www.qrp-labs.com/images/qmx/manuals/cat_1_03_000.pdf).
