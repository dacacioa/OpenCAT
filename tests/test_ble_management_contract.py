import re
import unittest
import uuid as uuidlib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
BLE_SOURCE = ROOT / "firmware" / "components" / "ble_nus" / "ble_nus.c"
BLE_HEADER = ROOT / "firmware" / "components" / "ble_nus" / "include" / "opencat_ble_nus.h"
PROTOCOL_DOC = ROOT / "docs" / "protocols" / "ble-management.md"
BRIDGE_SOURCE = ROOT / "firmware" / "main" / "opencat_bridge_app.c"
BRIDGE_CMAKE = ROOT / "firmware" / "main" / "CMakeLists.txt"


class BleManagementContractTests(unittest.TestCase):
    def test_management_service_uses_documented_uuid_sequence(self):
        source = BLE_SOURCE.read_text(encoding="utf-8")
        protocol = PROTOCOL_DOC.read_text(encoding="utf-8")
        canonical_uuids = [f"d1a1c00{index}-1a2b-4c3d-8e4f-4f5043415400" for index in range(1, 8)]
        for uuid in canonical_uuids:
            self.assertIn(f"`{uuid}`", protocol)
        self.assertIn("management_service_uuid", source)
        for name in (
            "management_device_info_uuid",
            "management_radio_identity_uuid",
            "management_usb_status_uuid",
            "management_serial_settings_uuid",
            "management_diagnostics_uuid",
            "management_capabilities_uuid",
        ):
            self.assertIn(name, source)

        # NimBLE stores UUID bytes in little-endian order in BLE_UUID128_INIT.
        for index, uuid_name in enumerate(
            (
                "management_service_uuid",
                "management_device_info_uuid",
                "management_radio_identity_uuid",
                "management_usb_status_uuid",
                "management_serial_settings_uuid",
                "management_diagnostics_uuid",
                "management_capabilities_uuid",
            ),
            start=1,
        ):
            canonical = canonical_uuids[index - 1]
            match = re.search(
                rf"{uuid_name}\s*=\s*BLE_UUID128_INIT\((.*?)\);",
                source,
                flags=re.DOTALL,
            )
            self.assertIsNotNone(match, uuid_name)
            actual_bytes = bytes(int(value, 16) for value in re.findall(r"0x([0-9a-fA-F]{2})", match.group(1)))
            self.assertEqual(actual_bytes, uuidlib.UUID(canonical).bytes[::-1], uuid_name)

    def test_management_characteristics_are_read_only(self):
        source = BLE_SOURCE.read_text(encoding="utf-8")
        match = re.search(
            r"static const struct ble_gatt_chr_def management_characteristics\[\] = \{(.*?)\n\};",
            source,
            flags=re.DOTALL,
        )
        self.assertIsNotNone(match)
        definitions = match.group(1)
        self.assertEqual(definitions.count("BLE_GATT_CHR_F_READ"), 6)
        self.assertNotIn("BLE_GATT_CHR_F_WRITE", definitions)
        self.assertNotIn("BLE_GATT_CHR_F_NOTIFY", definitions)
        self.assertIn("BLE_GATT_ACCESS_OP_READ_CHR", source)

    def test_nus_advertising_and_management_provider_contract_are_present(self):
        source = BLE_SOURCE.read_text(encoding="utf-8")
        header = BLE_HEADER.read_text(encoding="utf-8")
        self.assertIn("fields.uuids128 = (ble_uuid128_t *)&service_uuid;", source)
        self.assertIn("fields.num_uuids128 = 1;", source)
        self.assertIn("management_status_provider", source)
        self.assertIn("opencat_ble_management_set_status_provider", header)
        self.assertIn("OPENCAT_BLE_MANAGEMENT_DIAGNOSTICS_CAPACITY", header)
        self.assertIn("OPENCAT_BLE_MANAGEMENT_CAPABILITIES_CAPACITY", header)
        self.assertIn('"unverified"', source)

    def test_management_reads_support_att_long_read_offsets(self):
        source = BLE_SOURCE.read_text(encoding="utf-8")
        protocol = PROTOCOL_DOC.read_text(encoding="utf-8")
        self.assertIn("context->offset", source)
        self.assertIn("BLE_ATT_ERR_INVALID_OFFSET", source)
        self.assertIn("value + context->offset", source)
        self.assertIn("GATT long-read procedure", protocol)

    def test_bridge_reports_reset_reason_and_flags_brownout(self):
        source = BRIDGE_SOURCE.read_text(encoding="utf-8")
        self.assertIn("bridge_boot_reset_reason = esp_reset_reason();", source)
        self.assertIn("ESP_RST_BROWNOUT", source)
        self.assertIn("Brownout reset detected", source)
        self.assertIn(";reset=%d", source)

    def test_device_info_uses_the_compiled_esp_app_version(self):
        source = BRIDGE_SOURCE.read_text(encoding="utf-8")
        cmake = BRIDGE_CMAKE.read_text(encoding="utf-8")
        self.assertIn('#include "esp_app_desc.h"', source)
        self.assertIn("esp_app_get_description()", source)
        self.assertIn('application->version[0] != \'\\0\'', source)
        self.assertIn(': "unknown"', source)
        self.assertIn("esp_app_format", cmake)


if __name__ == "__main__":
    unittest.main()
