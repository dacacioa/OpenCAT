# Changelog

All notable changes to OpenCAT are documented here. Until the first release, changes are tracked under Unreleased.

## Unreleased

- Established the project specification, roadmap, safety guidance, and ESP-IDF 5.5.2 ESP32-S3 firmware scaffold.
- Added and compiled a passive USB Host diagnostic application for ESP32-S3.
- Published development build `0.1.0-dev.1` with an ESP Web Tools manifest and SHA-256 files through GitHub Pages. Physical hardware remains unvalidated.
- Extracted bounded USB configuration descriptor parsing into a portable C component and added host fixtures for CDC, composite, unknown, and malformed descriptors.
- Published `0.1.0-dev.2` with the parser update after local build, host tests, GitHub Actions CI, Pages deployment, and remote SHA-256 verification passed.
