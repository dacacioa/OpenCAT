import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SERVER_SOURCE = (ROOT / "firmware" / "components" / "config_server" / "config_server.c").read_text(
    encoding="utf-8"
)


class ConfigServerContractTests(unittest.TestCase):
    def test_password_is_never_returned_and_blank_update_preserves_it(self):
        self.assertIn('cJSON_AddStringToObject(root, "wifiPassword", "")', SERVER_SOURCE)
        self.assertIn('cJSON_AddStringToObject(root, "webPassword", "")', SERVER_SOURCE)
        self.assertIn('password->valuestring[0] == \'\\0\'', SERVER_SOURCE)
        self.assertIn('web_password->valuestring[0] == \'\\0\'', SERVER_SOURCE)

    def test_mutation_authenticates_before_reading_bounded_body(self):
        auth_check = SERVER_SOURCE.index("if (!authorized(request")
        body_size_check = SERVER_SOURCE.index("opencat_config_body_length_valid(request->content_len)")
        body_receive = SERVER_SOURCE.index("httpd_req_recv(request")
        self.assertLess(auth_check, body_size_check)
        self.assertLess(body_size_check, body_receive)

    def test_config_read_and_write_routes_are_authenticated(self):
        config_get = SERVER_SOURCE[SERVER_SOURCE.index("static esp_err_t config_get"):SERVER_SOURCE.index("static esp_err_t config_put")]
        config_put = SERVER_SOURCE[SERVER_SOURCE.index("static esp_err_t config_put"):SERVER_SOURCE.index("static esp_err_t page_get")]
        self.assertIn("authorized(request", config_get)
        self.assertIn("authorized(request", config_put)

    def test_page_uses_text_content_instead_of_html_injection_sink(self):
        self.assertIn("textContent=", SERVER_SOURCE)
        self.assertNotIn("innerHTML", SERVER_SOURCE)

    def test_radio_setup_exposes_saved_profile_and_serial_fields(self):
        for field in ("usbVendorId", "usbProductId", "usbInterface", "usbDriver",
                      "dataBits", "stopBits", "parity"):
            self.assertIn(f'"{field}"', SERVER_SOURCE)
        self.assertIn('option value=\\"qmx\\"', SERVER_SOURCE)
        self.assertIn('option value=\\"icom-ic7300\\"', SERVER_SOURCE)
        self.assertIn("Restart the bridge to apply radio and network settings.", SERVER_SOURCE)
        self.assertIn('value=\\"OpenCat\\"', SERVER_SOURCE)
        self.assertIn("'Authorization':auth()", SERVER_SOURCE)
        self.assertNotIn("Bearer ", SERVER_SOURCE)
        self.assertIn("Load current configuration", SERVER_SOURCE)
        self.assertIn("auth=()=> 'Basic '+btoa", SERVER_SOURCE)

    def test_configuration_read_is_not_cached(self):
        config_get = SERVER_SOURCE[SERVER_SOURCE.index("static esp_err_t config_get"):SERVER_SOURCE.index("static esp_err_t config_put")]
        self.assertIn('"Cache-Control", "no-store"', config_get)

    def test_live_status_is_authenticated_bounded_and_not_cached(self):
        status_get = SERVER_SOURCE[
            SERVER_SOURCE.index("static esp_err_t status_get"):
            SERVER_SOURCE.index("static esp_err_t config_get")
        ]
        for field in ("usbPresent", "radioConnected", "bleConnected", "radioProfile",
                      "radioModel", "detectionConfidence", "usbVendorId", "usbProductId",
                      "usbInterface", "serialDriver", "rawTcpEnabled", "rigctldEnabled",
                      "catOwner", "hardwareValidated"):
            self.assertIn(f'"{field}"', status_get)
        self.assertIn("authorized(request)", status_get)
        self.assertIn("server->status_provider(&status, server->status_provider_context)", status_get)
        self.assertIn('"Cache-Control", "no-store"', status_get)
        self.assertIn("status.radio_model[sizeof(status.radio_model) - 1U] = '\\0'", status_get)

    def test_live_status_page_uses_authenticated_polling_and_text_rendering(self):
        self.assertIn("fetch('/api/status',{headers:headers(),cache:'no-store'})", SERVER_SOURCE)
        self.assertIn("setInterval(refreshStatus,2000)", SERVER_SOURCE)
        self.assertIn("$('status').textContent=", SERVER_SOURCE)
        self.assertIn('aria-live=\\"polite\\">Loading device status', SERVER_SOURCE)

    def test_network_services_are_explicit_persistent_opt_ins(self):
        for field in ("rawTcpEnabled", "rigctldEnabled", "mdnsEnabled"):
            self.assertIn(f'cJSON_AddBoolToObject(root, "{field}"', SERVER_SOURCE)
            self.assertIn(f'cJSON_GetObjectItemCaseSensitive(root, "{field}")', SERVER_SOURCE)
            self.assertIn(f'id=\\"{field}\\"', SERVER_SOURCE)
        config_header = (ROOT / "firmware/components/config_server/include/opencat_config.h").read_text()
        self.assertIn("uint8_t raw_tcp_enabled;", config_header)
        self.assertIn("uint8_t rigctld_enabled;", config_header)
        self.assertIn("uint8_t mdns_enabled;", config_header)

    def test_debug_logs_are_authenticated_bounded_and_rendered_as_text(self):
        logs_get = SERVER_SOURCE[
            SERVER_SOURCE.index("static esp_err_t logs_get"):
            SERVER_SOURCE.index("static esp_err_t page_get")
        ]
        self.assertIn("authorized(request)", logs_get)
        self.assertIn('"Cache-Control", "no-store"', logs_get)
        self.assertIn('.uri = "/api/logs", .method = HTTP_GET, .handler = logs_get', SERVER_SOURCE)
        self.assertIn('id=\\"liveLogs\\"', SERVER_SOURCE)
        self.assertIn("setInterval(refreshLogs,2000)", SERVER_SOURCE)
        self.assertIn("pane.textContent=data.text", SERVER_SOURCE)

    def test_import_export_and_factory_reset_contracts_are_registered(self):
        self.assertIn('"/api/config/export"', SERVER_SOURCE)
        self.assertIn('"/api/config/import"', SERVER_SOURCE)
        self.assertIn("HTTP_DELETE, .handler = config_factory_reset", SERVER_SOURCE)
        self.assertIn("if(!c.wifiPassword)c.wifiPassword=''", SERVER_SOURCE)
        self.assertIn('"Content-Disposition", "attachment; filename=opencat-config.json"', SERVER_SOURCE)
        self.assertIn(".uri = \"/api/config/import\", .method = HTTP_PUT, .handler = config_put", SERVER_SOURCE)
        self.assertIn("Factory reset does not accept a request body", SERVER_SOURCE)

    def test_factory_reset_authenticates_and_rejects_body_before_nvs_write(self):
        handler = SERVER_SOURCE[
            SERVER_SOURCE.index("static esp_err_t config_factory_reset"):
            SERVER_SOURCE.index("static esp_err_t page_get")
        ]
        self.assertLess(handler.index("authorized(request"), handler.index("request->content_len"))
        self.assertLess(handler.index("request->content_len"), handler.index("write_config(&defaults)"))


if __name__ == "__main__":
    unittest.main()
