# Firmware manifests

The public installer publishes only the OpenCAT bridge bundle. Its `development-bridge.json` manifest must be generated from the exact bridge ESP-IDF build's `flasher_args.json` (or a verified merged binary), with SHA-256 checksums and verified chip family, flash settings, URLs, and board compatibility. Diagnostic firmware is an engineering build and must not be copied into Pages or exposed through an installable manifest. Keep development and stable channels separate. A development manifest must not be presented as stable.
