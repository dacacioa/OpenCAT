# QMX CAT Simulator

The host-side simulator in `tests/simulators/qmx_cat_simulator.py` provides a
deterministic byte-stream test double for the initial read-only QMX CAT subset.
It answers only exact `FA;`, `MD;`, and `IF;` queries. It does not implement
frequency or mode writes, PTT, CW keying, or any other command that could
change radio state. Unknown and malformed commands receive no response.

QRP Labs documents semicolon-terminated CAT commands, permits multiple
commands in one stream, and defines the three query response formats. The
simulator follows the QMX CAT programming manual for firmware 1.03_000:
[QRP Labs QMX CAT programming manual](https://www.qrp-labs.com/images/qmx/manuals/cat_1_03_000.pdf).
The manual also says a carriage return switches the serial port to terminal
mode, so CAT clients should not append CR or LF to commands.

The simulator has configurable starting frequency and operating mode. It
keeps partial commands between calls to `feed`, preserves query order, and
discards an oversized command through its semicolon terminator. That length
limit is a test-harness guard, not a claim about QMX firmware behavior.

Run the host tests from the repository root:

```sh
python3 -m unittest discover -s tests -p 'test_*.py' -v
```

Passing these tests means only that OpenCAT's host fixtures agree with the
documented CAT query subset. It does not validate QMX USB CDC-ACM enumeration,
serial parameters, actual response timing, or physical radio compatibility.
