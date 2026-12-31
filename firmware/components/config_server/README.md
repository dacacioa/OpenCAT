# OpenCAT Configuration Server

This component provides a small English device page and HTTP API. The
application must initialize NVS and networking before calling
`opencat_config_server_start`. The component is compiled with the firmware but
is not started by the passive diagnostic application.

Routes:

- `GET /` — built-in minimal setup page.
- `GET /api/status` — current firmware, USB, BLE, radio, and validation status.
- `GET /api/config` — configuration with the Wi-Fi password always redacted.
- `GET /api/config/export` — downloadable redacted JSON configuration backup.
- `PUT /api/config` — bounded JSON configuration update, requiring
  `Authorization: Bearer <application-provided-token>`.
- `PUT /api/config/import` — same bounded, validated JSON contract as config
  update; a blank/missing password preserves the current stored password.
- `DELETE /api/config` — authenticated factory reset to versioned defaults;
  the endpoint rejects request bodies.

The caller supplies a non-empty bearer token whose storage lifetime must
outlive the HTTP server. The component never logs credentials. It validates
SSID/password lengths, baud rate, radio profile text, and distinct nonzero CAT
ports before storing a versioned NVS blob. The app is responsible for making
the server reachable only on a trusted local network or isolated setup AP;
the HTTP server does not configure Wi-Fi or firewall policy.

The included HTML is a minimal status/setup landing page. Firmware updates,
Wi-Fi provisioning UI, and persistent backup encryption remain future work.
Exports never contain the stored Wi-Fi password. NVS encryption depends on the device's flash-encryption and NVS
encryption configuration and is not enabled by this component.
