#!/usr/bin/env python3
"""Validate static OpenCAT site files and any published firmware manifests."""

import hashlib
import json
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
ERRORS: list[str] = []


def fail(message: str) -> None:
    ERRORS.append(message)


def main() -> int:
    index = WEB / "index.html"
    css = WEB / "styles" / "site.css"
    installer_script = WEB / "scripts" / "installer.js"
    if not index.is_file():
        fail("Missing web/index.html")
    if not css.is_file():
        fail("Missing web/styles/site.css")
    if not installer_script.is_file():
        fail("Missing web/scripts/installer.js")
    if index.is_file():
        content = index.read_text(encoding="utf-8")
        if '<html lang="en">' not in content:
            fail("The website must declare English as its document language")
        installer_source = installer_script.read_text(encoding="utf-8") if installer_script.is_file() else ""
        if "currently available" not in installer_source:
            fail("The site must clearly show unavailable firmware until a real image exists")
        if "dacacioa/OpenCAT" not in content:
            fail("The website should link to the OpenCAT repository")
        if "docs/hardware/BOARDS.md" not in content:
            fail("The website must link to the ESP32 board validation list")
        if "No firmware is currently available to install." not in content:
            fail("The installer must have an explicit unavailable-firmware state")
        radio_rows = content.count("<tr><td>")
        unvalidated_labels = content.count("Not hardware validated</td>")
        hardware_tested_labels = content.count("Hardware tested; extended validation pending</td>")
        if radio_rows == 0 or radio_rows != unvalidated_labels + hardware_tested_labels:
            fail("Every listed radio must have an explicit hardware validation status")
        if hardware_tested_labels != 1 or "Hardware tested: QRP Labs QMX." not in content:
            fail("Only the QRP Labs QMX should have initial Hardware tested status")
        firmware_section = content.find('id="install-heading"')
        installation_guide = content.find("<h2>Installation guide</h2>")
        project_information = content.find('aria-label="Project information"')
        if not (0 <= firmware_section < installation_guide < project_information):
            fail("The installation guide must appear directly after the firmware installer")
        if 'id="firmware-type"' in content:
            fail("The public installer must expose only the OpenCAT bridge firmware")
        for required_setup_text in ("OpenCAT-Setup", "http://192.168.4.1/", "OpenCAT"):
            if required_setup_text not in content:
                fail(f"The bridge setup guide is missing {required_setup_text!r}")
    if installer_script.is_file():
        source = installer_script.read_text(encoding="utf-8")
        if 'manifests/${channel}-bridge.json' not in source:
            fail("The installer must resolve only the OpenCAT bridge manifest")
        if '"development"' not in source or '"stable"' not in source:
            fail("The installer must keep development and stable channels distinct")

    manifests = sorted((WEB / "manifests").glob("*.json")) if (WEB / "manifests").exists() else []
    if any(path.name != "development-bridge.json" for path in manifests):
        fail("Only the OpenCAT bridge firmware manifest may be published")
    for path in manifests:
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError) as error:
            fail(f"{path.relative_to(ROOT)}: invalid JSON: {error}")
            continue
        if not isinstance(data, dict) or not data.get("name") or not data.get("version"):
            fail(f"{path.relative_to(ROOT)}: name and version are required")
            continue
        builds = data.get("builds")
        if not isinstance(builds, list) or not builds:
            fail(f"{path.relative_to(ROOT)}: builds must be a non-empty list")
            continue
        for build in builds:
            if build.get("chipFamily") != "ESP32-S3":
                fail(f"{path.relative_to(ROOT)}: every build must use chipFamily ESP32-S3")
            parts = build.get("parts")
            if not isinstance(parts, list) or not parts:
                fail(f"{path.relative_to(ROOT)}: every build needs non-empty parts")
                continue
            for part in parts:
                offset, file_name = part.get("offset"), part.get("path")
                if not isinstance(offset, int) or offset < 0:
                    fail(f"{path.relative_to(ROOT)}: invalid firmware offset {offset!r}")
                if not isinstance(file_name, str) or not file_name:
                    fail(f"{path.relative_to(ROOT)}: each part needs a path")
                    continue
                artifact = (path.parent / file_name).resolve()
                if WEB.resolve() not in artifact.parents or not artifact.is_file():
                    fail(f"{path.relative_to(ROOT)}: firmware artifact is missing or outside web/: {file_name}")
                    continue
                checksum_file = artifact.parent / "SHA256SUMS"
                if not checksum_file.is_file():
                    fail(f"{path.relative_to(ROOT)}: missing checksum file for {file_name}")
                    continue
                expected = next(
                    (line.split()[0] for line in checksum_file.read_text(encoding="utf-8").splitlines()
                     if len(line.split()) == 2 and line.split()[1] == artifact.name),
                    None,
                )
                actual = hashlib.sha256(artifact.read_bytes()).hexdigest()
                if expected != actual:
                    fail(f"{path.relative_to(ROOT)}: SHA-256 mismatch or missing checksum for {file_name}")
    if ERRORS:
        for error in ERRORS:
            print(f"ERROR: {error}", file=sys.stderr)
        return 1
    print(f"Site validation passed; checked {len(manifests)} firmware manifest(s).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
