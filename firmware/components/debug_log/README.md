# Debug log ring

This component installs an ESP-IDF `vprintf` log sink that copies output into
an 8 KiB statically allocated ring and forwards the original `va_list` to the
previous sink so UART logs remain available. Appends and snapshots use a
FreeRTOS portMUX. Snapshots are bounded and NUL-terminated.

The bridge configuration server exposes the newest 4 KiB only through the
authenticated `/api/logs` endpoint. The web page renders it as text and polls
every two seconds when live refresh is enabled. Log retention is volatile and
ends at reset. Do not log Wi-Fi/web credentials, CAT payload bytes, or other
sensitive data.

The portable ring behavior has a host test. Actual ESP-IDF log interception,
HTTP serving, stack/heap behavior, and concurrency still need a firmware build
and device validation.
