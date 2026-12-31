# Security Policy

## Reporting a vulnerability

Please report security issues privately through GitHub's **Report a vulnerability** option on the OpenCAT repository. Include affected versions, impact, and reproduction steps. Do not publish radio credentials, Wi-Fi credentials, access tokens, or sensitive station information in an issue.

## Security scope

OpenCAT can forward CAT commands to a radio. Transparent CAT transports may carry commands that cause transmission; initial releases do not promise to block PTT, CW, or other transmit behavior. Do not expose CAT TCP services to the public Internet.

The embedded configuration service requires a bearer token for reading and writing settings. It currently uses HTTP without TLS, so it must only be used on a trusted local network. Wi-Fi credentials are stored in NVS and are not returned by the configuration API; NVS encryption is not enabled by this project yet. BLE NUS does not currently enforce pairing or encryption. These controls are not claims of hardware or security validation.

Firmware integrity, credential handling, malformed input, buffer limits, dependency updates, and denial-of-service are part of the project security review. Reported issues should be assessed before promoting a firmware build to stable.
