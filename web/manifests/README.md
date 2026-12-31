# Firmware manifests

Do not add an installable manifest until a real ESP-IDF firmware build has completed. Generate the binary address map from that build's `flasher_args.json` (or a verified merged binary), calculate SHA-256, and confirm the chip family, flash settings, URLs, and board compatibility. Keep development and stable channels separate. A development manifest must not be presented as stable.
