# Security Policy

## Reporting a vulnerability

Please report security issues privately through GitHub's **Report a vulnerability** option on the OpenCAT repository. Include affected versions, impact, and reproduction steps. Do not publish radio credentials, Wi-Fi credentials, access tokens, or sensitive station information in an issue.

## Security scope

OpenCAT can forward CAT commands to a radio. Transparent CAT transports may carry commands that cause transmission; initial releases do not promise to block PTT, CW, or other transmit behavior. Do not expose CAT TCP services to the public Internet. Configuration interfaces and BLE access control are under development.

Firmware integrity, credential handling, malformed input, buffer limits, dependency updates, and denial-of-service are part of the project security review. Reported issues should be assessed before promoting a firmware build to stable.
