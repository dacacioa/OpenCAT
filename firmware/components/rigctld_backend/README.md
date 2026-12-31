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

## IC-7300 CI-V backend

`icom_civ_rigctld.c` is a separate read-only callback for the IC-7300. It
issues only CI-V command `0x03` (read operating frequency) and `0x04` (read
operating mode). It defaults to radio address `0x94` and controller address
`0xE0`, with both addresses configurable. Replies must have the exact CI-V
framing, expected source and destination, command, payload length, and `0xFD`
terminator. Frequency uses five packed-BCD bytes; each nibble is checked
before conversion. Mode codes `00`, `01`, `02`, `03`, `04`, `05`, `07`, and
`08` map to LSB, USB, AM, CW, RTTY, FM, CWR, and RTTYR. Filter codes 1 through
3 are accepted and the rigctld passband response remains zero (unspecified).

The binary router transaction adapter reads through `0xFD`, preserving binary
zero bytes and fragmented frames. It shares the rigctld router owner used by
the TCP service, but is separate from the QMX ASCII adapter, which frames at
`;`. No setter, PTT, or keying command is issued. CI-V timeout and malformed
frame fixtures do not establish that the IC-7300 hardware responds as modeled.

Protocol details follow Icom's [IC-7300 Advanced Manual](https://www.icomeurope.com/wp-content/uploads/2023/04/IC-7300_ENG_IM_Advanced_11a_web.pdf): CI-V frame layout in section 19-2, command IDs and BCD/mode fields in sections 19-3 and 19-9, and the default CI-V address in section 12-10.
