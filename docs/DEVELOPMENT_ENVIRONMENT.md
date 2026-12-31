# Development Environment Setup

## ESP-IDF baseline

The initial firmware baseline is ESP-IDF `v5.5.2`, target `esp32s3`. Keep the toolchain at this version until a reviewed migration updates `firmware/idf_component.yml`, CI, and this guide together.

On macOS, follow the official ESP-IDF installation guide for the operating system and CPU architecture. Check out the `v5.5.2` tag, install the ESP32-S3 tools, and activate `export.sh` in each shell:

```sh
mkdir -p "$HOME/esp"
git clone --branch v5.5.2 --recursive https://github.com/espressif/esp-idf.git "$HOME/esp/esp-idf"
cd "$HOME/esp/esp-idf"
./install.sh esp32s3
. ./export.sh
```

The toolchain needs Python, CMake, Ninja, Git, and the Espressif Xtensa compiler. On macOS, use the tool requirements from the pinned ESP-IDF release; do not install a different ESP-IDF version to work around a build error without recording the change.

## Build and inspect size

```sh
cd firmware
idf.py set-target esp32s3
idf.py build
idf.py size
```

The generated `build/flasher_args.json` is the authoritative flash image map for installer manifests. Never hard-code offsets from another ESP-IDF build.

## Host-side validation

```sh
python3 scripts/validate_site.py
python3 -m unittest discover -s tests -p 'test_*.py' -v
```

## Hardware restriction

Build success does not validate the FNK0085 board, USB VBUS, device enumeration, or radio compatibility. Do not run `idf.py flash` or connect a radio unless the user has authorized the physical operation and the electrical safety procedure has been completed.

## References

- ESP-IDF installation guide: https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/get-started/index.html
- ESP-IDF repository/tag: https://github.com/espressif/esp-idf/tree/v5.5.2
