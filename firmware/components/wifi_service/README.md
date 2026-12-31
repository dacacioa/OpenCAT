# Wi-Fi service

This ESP-IDF component provides an opt-in Wi-Fi lifecycle adapter for the
existing `opencat_config_t` settings. It supports station mode or secured
access-point mode. The service defaults to disabled when both mode flags are
false and does not start Wi-Fi by itself; the application must call its start
function explicitly. Declare its state with `OPENCAT_WIFI_SERVICE_INITIALIZER`
or `{0}` before the first call.

The current configuration schema contains one SSID/password pair. Station and
access-point modes therefore cannot be enabled together. The service rejects
that combination instead of silently reusing one credential pair for two
different networks. For station mode, an empty password is allowed for an open
network. Access-point mode requires a non-empty SSID and a WPA2-compatible
password of 8 through 63 characters; it never creates an open access point.

Station reconnection is limited to five attempts after a disconnect. A later
explicit stop/start resets the retry counter. Credentials are copied into the
ESP-IDF Wi-Fi configuration in RAM and are never logged. This component does
not alter NVS storage or encryption; configuration persistence remains the
responsibility of `config_server`.

The service creates the default ESP-NETIF and event loop when needed, but does
not tear down the process-wide event loop or ESP-NETIF core. It does destroy
the default Wi-Fi interface and deinitialize the Wi-Fi driver when stopped.
It does not configure mDNS, DNS names, TCP listener binding, or the embedded
configuration HTTP server. The parent application must coordinate those
services and must not run a second owner of the default Wi-Fi driver/netif.

Portable policy tests run with:

```sh
python3 -m unittest discover -s tests -p 'test_wifi_policy.py' -v
```

Firmware compilation is performed by the repository's ESP-IDF CI matrix. No
physical Wi-Fi association or access-point test has been performed.
