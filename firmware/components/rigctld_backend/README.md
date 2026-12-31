# QMX rigctld backend

This portable C component implements a read-only rigctld callback for the QMX
Kenwood-compatible CAT subset. It can be passed directly as the query callback
to `opencat_cat_tcp_service_init`; the application must provide a transaction
callback that sends one complete CAT query and returns its matching response.

Supported commands are `f`, `\\get_freq`, `m`, `\\get_mode`, `v`,
`\\get_vfo`, and `M ?`. Frequency queries use `FA;` and require exactly an
11-digit `FA` reply. Mode queries use `MD;` and accept only QMX mode codes 3,
6, 7, and 9, reported as CW, RTTY, CWR, and RTTYR. VFO is reported as `VFOA`.
All other rigctld commands, including setters, receive `RPRT -1` without
issuing CAT traffic. Transaction failures and malformed replies also return
`RPRT -1`.

The transaction callback has a timeout argument. The backend uses 1000 ms when
its configured timeout is zero. It does not own or synchronize a serial link;
the application must serialize the query/response transaction with other CAT
clients. The component is compiled into both firmware configurations, but the
application does not currently start a rigctld listener with this backend.

Host tests compile the C component with the system compiler:

```sh
python3 -m unittest tests/test_qmx_rigctld_backend.py -v
```

These tests establish parser and callback behavior against fixtures only. They
do not establish QMX firmware behavior, serial timing, or Hamlib-client
interoperability on hardware.

Mode codes and CAT response shape follow the [QMX CAT programming manual,
firmware 1_03_000](https://www.qrp-labs.com/images/qmx/manuals/cat_1_03_000.pdf).
