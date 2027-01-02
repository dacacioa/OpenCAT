# OpenCAT

OpenCAT is an open-source wireless CAT bridge for amateur radio transceivers. The project is designed around one ESP-IDF firmware architecture, a USB Host radio connection, and independent BLE and Wi-Fi transports.

The project has a passive USB Host diagnostic build and a host-side QMX CAT simulator for read-only `FA;`, `MD;`, and `IF;` queries. Separately, initial OpenCAT bridge, BLE NUS, QMX USB CDC-ACM, and HaLo CAT updates have been observed on a Freenove FNK0099 A. The simulator does not validate physical radio communication. USB-OTG VBUS voltage and protections remain unverified; see the [hardware safety guide](docs/hardware/electrical-safety.md) and [ESP32 board validation list](docs/hardware/BOARDS.md).

## Project status

The public [installer site](https://dacacioa.github.io/OpenCAT/) publishes one OpenCAT bridge firmware bundle. Passive USB diagnostics remain an engineering build and are not part of the public installer or release bundle. See the [ESP32 board compatibility and validation list](docs/hardware/BOARDS.md), [development status](docs/DEVELOPMENT_STATUS.md), and [roadmap](ROADMAP.md).

## Quick start

The project pins ESP-IDF 5.5.2 for the first firmware target. Install the ESP-IDF toolchain for that release, activate its environment, and run:

```sh
cd firmware
idf.py set-target esp32s3
idf.py build
```

To run host-side checks:

```sh
python3 -m unittest discover -s tests -p 'test_*.py' -v
python3 scripts/validate_site.py
```

For complete setup and future-agent instructions, read [the development environment guide](docs/DEVELOPMENT_ENVIRONMENT.md) and [AGENTS.md](AGENTS.md). For board safety, read the hardware guide before connecting USB peripherals.

The [QMX simulator guide](docs/radios/QMX_SIMULATOR.md) describes the tested CAT subset and limitations.

See the [HaLo integration guide](integrations/halo/README.md) for a review of the current upstream BLE serial transport and the experimental setting needed to expose its BLE radio variants.

## Initial connection model

```text
iPhone / logging application -- BLE NUS -- OpenCAT ESP32-S3 -- USB Host -- radio
```

USB audio, digital-mode processing, and remote transmission control are outside the initial diagnostic milestone. Transparent CAT forwarding can carry radio commands; do not assume it prevents transmission.

## License

OpenCAT project files are licensed under Apache-2.0. Third-party components retain their own licenses; see [the dependency and licensing notes](docs/architecture/dependencies.md).
