# OpenCAT Configuration Server

This component provides a small English device page and HTTP API. The
application must initialize NVS and networking before calling
`opencat_config_server_start`. The component is compiled with the firmware but
is not started by the passive diagnostic application.

Routes:

- `GET /` — built-in minimal setup page.
- `GET /api/status` — current firmware, USB, BLE, radio, and validation status.
- `GET /api/config` — configuration with Wi-Fi and web passwords redacted.
- `GET /api/config/export` — downloadable redacted JSON configuration backup.
- `GET /api/logs` — newest retained debug log output, authenticated and not cached.
- `PUT /api/config` — bounded JSON configuration update, requiring
  HTTP Basic authentication using the saved web username and password.
- `PUT /api/config/import` — same bounded, validated JSON contract as config
  update; a blank/missing password preserves the current stored password.
- `DELETE /api/config` — authenticated factory reset to versioned defaults;
  the endpoint rejects request bodies.

The first-run web login is `OpenCat` / `OpenCat`; the user can change it from
the setup page. The component never logs credentials. It validates
SSID/password lengths, radio profile, USB identity, driver, interface, serial
framing, baud rate, and distinct nonzero CAT ports before storing a versioned
NVS blob. The bridge runtime loads these values at startup. Existing version 1
configuration blobs older than version 3 are rejected and replaced by factory
defaults because the saved web credentials and radio settings schema changed.

The included HTML is a minimal status/setup page with QMX, IC-7300, and manual
profile choices and a live debug log panel. A bounded 8 KiB ring captures
ESP-IDF log output; the page displays the newest 4 KiB and polls every two
seconds while live refresh is enabled. Log text is rendered as text, not HTML.
The bridge starts an isolated WPA2 setup AP on first boot when
no Wi-Fi mode has been saved. Its SSID is `OpenCat` and its temporary Wi-Fi
password is `OpenCAT-Setup`. The phone receives a DHCP address and opens
`http://192.168.4.1/`; the page uses the `OpenCat` / `OpenCat` web login. The
user can change the web credentials and saved Wi-Fi settings there. This
first-run credential handoff is intended for a physically local setup session.
The bridge currently still requires USB
VID/PID and serial interface settings to be entered manually; passive radio
evidence is not yet connected to runtime serial opening. Firmware updates,
automatic radio enumeration, and persistent backup encryption remain future
work. Exports never contain the stored Wi-Fi password. NVS encryption depends
on the device's flash-encryption and NVS encryption configuration and is not
enabled by this component.
