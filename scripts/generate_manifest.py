#!/usr/bin/env python3
"""Publish an ESP Web Tools manifest from verified ESP-IDF flash metadata."""

import argparse
import hashlib
import json
import shutil
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--web-dir", type=Path, required=True)
    parser.add_argument("--version", required=True)
    parser.add_argument("--variant", choices=("diagnostics", "bridge"), default="diagnostics")
    parser.add_argument("--summary")
    args = parser.parse_args()

    build_dir = args.build_dir.resolve()
    web_dir = args.web_dir.resolve()
    metadata_path = build_dir / "flasher_args.json"
    metadata = json.loads(metadata_path.read_text(encoding="utf-8"))
    chip = metadata.get("extra_esptool_args", {}).get("chip")
    if chip != "esp32s3":
        raise SystemExit(f"Expected ESP32-S3 build metadata, found {chip!r}")
    flash_files = metadata.get("flash_files")
    if not isinstance(flash_files, dict) or len(flash_files) < 3:
        raise SystemExit("flasher_args.json must contain bootloader, partition table, and application images")

    output_dir = web_dir / "firmware" / "development"
    if args.variant == "bridge":
        output_dir = output_dir / "bridge"
    output_dir.mkdir(parents=True, exist_ok=True)
    parts = []
    checksums = []
    for offset_text, relative_file in sorted(flash_files.items(), key=lambda item: int(item[0], 16)):
        offset = int(offset_text, 16)
        source = (build_dir / relative_file).resolve()
        if build_dir not in source.parents or not source.is_file():
            raise SystemExit(f"Missing or unsafe ESP-IDF flash output: {relative_file}")
        destination = output_dir / Path(relative_file).name
        shutil.copy2(source, destination)
        digest = hashlib.sha256(destination.read_bytes()).hexdigest()
        relative_output = destination.relative_to(web_dir)
        parts.append({"path": f"../{relative_output.as_posix()}", "offset": offset})
        checksums.append(f"{digest}  {destination.name}")

    is_bridge = args.variant == "bridge"
    manifest = {
        "$schema": "https://esphome.github.io/esp-web-tools/manifest.schema.json",
        "name": "OpenCAT Bridge" if is_bridge else "OpenCAT USB Diagnostics",
        "version": args.version,
        "summary": args.summary or (
            "Development BLE CAT bridge; USB radio settings may require manual setup."
            if is_bridge else "Development passive USB Host diagnostics."
        ),
        "release_url": "https://github.com/dacacioa/OpenCAT/actions",
        "new_install_prompt_erase": True,
        "builds": [{"chipFamily": "ESP32-S3", "serialType": "uart", "parts": parts}],
    }
    manifest_name = "development-bridge.json" if is_bridge else "development.json"
    manifest_path = web_dir / "manifests" / manifest_name
    manifest_path.parent.mkdir(parents=True, exist_ok=True)
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    (output_dir / "SHA256SUMS").write_text("\n".join(checksums) + "\n", encoding="utf-8")
    print(f"Generated {manifest_path.relative_to(web_dir)} from {metadata_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
