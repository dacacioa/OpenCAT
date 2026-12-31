#include "config_server.h"

#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "opencat_debug_log.h"

#define CONFIG_NAMESPACE "opencat"
#define CONFIG_KEY "settings"
static esp_err_t read_config(opencat_config_t *config);
static esp_err_t write_config(const opencat_config_t *config);

static bool authorized(httpd_req_t *request)
{
    char header[160];
    if (httpd_req_get_hdr_value_len(request, "Authorization") >= sizeof(header) ||
        httpd_req_get_hdr_value_str(request, "Authorization", header, sizeof(header)) != ESP_OK) {
        return false;
    }
    opencat_config_t config;
    if (read_config(&config) != ESP_OK) {
        return false;
    }
    return opencat_config_authorization_valid(header, config.web_username,
                                               config.web_password);
}

static esp_err_t read_config(opencat_config_t *config)
{
    nvs_handle_t handle;
    esp_err_t error = nvs_open(CONFIG_NAMESPACE, NVS_READONLY, &handle);
    if (error == ESP_ERR_NVS_NOT_FOUND) {
        opencat_config_defaults(config);
        return ESP_OK;
    }
    if (error != ESP_OK) {
        return error;
    }
    size_t length = 0U;
    error = nvs_get_blob(handle, CONFIG_KEY, NULL, &length);
    if (error != ESP_OK) {
        nvs_close(handle);
        return error;
    }
    if (length != sizeof(*config)) {
        uint8_t legacy_blob[sizeof(*config)];
        size_t legacy_length = sizeof(legacy_blob);
        error = nvs_get_blob(handle, CONFIG_KEY, legacy_blob, &legacy_length);
        nvs_close(handle);
        if (error != ESP_OK ||
            !opencat_config_migrate_v3(legacy_blob, legacy_length, config)) {
            opencat_config_defaults(config);
            return ESP_OK;
        }
        return write_config(config);
    }
    error = nvs_get_blob(handle, CONFIG_KEY, config, &length);
    nvs_close(handle);
    if (error == ESP_ERR_NVS_NOT_FOUND) {
        opencat_config_defaults(config);
        return ESP_OK;
    }
    if (error != ESP_OK) {
        return error;
    }
    if (!opencat_config_blob_valid(config, length)) {
        opencat_config_defaults(config);
        return ESP_OK;
    }
    return error;
}

esp_err_t opencat_config_load(opencat_config_t *config)
{
    if (config == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    return read_config(config);
}

static esp_err_t write_config(const opencat_config_t *config)
{
    nvs_handle_t handle;
    esp_err_t error = nvs_open(CONFIG_NAMESPACE, NVS_READWRITE, &handle);
    if (error != ESP_OK) {
        return error;
    }
    error = nvs_set_blob(handle, CONFIG_KEY, config, sizeof(*config));
    if (error == ESP_OK) {
        error = nvs_commit(handle);
    }
    nvs_close(handle);
    return error;
}

static bool copy_json_string(cJSON *root, const char *key, char *destination, size_t capacity)
{
    cJSON *item = cJSON_GetObjectItemCaseSensitive(root, key);
    return item != NULL && cJSON_IsString(item) &&
           opencat_config_copy_text(destination, capacity, item->valuestring);
}

static esp_err_t status_get(httpd_req_t *request)
{
    if (!authorized(request)) {
        httpd_resp_set_status(request, "401 Unauthorized");
        return httpd_resp_sendstr(request, "Unauthorized");
    }
    opencat_config_server_t *server = request->user_ctx;
    opencat_runtime_status_t status = {0};
    if (server != NULL && server->status_provider != NULL) {
        server->status_provider(&status, server->status_provider_context);
    }
    status.radio_profile[sizeof(status.radio_profile) - 1U] = '\0';
    status.radio_model[sizeof(status.radio_model) - 1U] = '\0';
    status.detection_confidence[sizeof(status.detection_confidence) - 1U] = '\0';
    status.serial_driver[sizeof(status.serial_driver) - 1U] = '\0';
    status.cat_owner[sizeof(status.cat_owner) - 1U] = '\0';

    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddStringToObject(root, "firmware", "OpenCAT development");
    cJSON_AddBoolToObject(root, "usbPresent", status.usb_present);
    cJSON_AddBoolToObject(root, "radioConnected", status.radio_connected);
    cJSON_AddBoolToObject(root, "bleConnected", status.ble_connected);
    cJSON_AddBoolToObject(root, "rawTcpEnabled", status.raw_tcp_enabled);
    cJSON_AddBoolToObject(root, "rigctldEnabled", status.rigctld_enabled);
    cJSON_AddNumberToObject(root, "usbVendorId", status.usb_vendor_id);
    cJSON_AddNumberToObject(root, "usbProductId", status.usb_product_id);
    cJSON_AddNumberToObject(root, "usbInterface", status.usb_interface);
    cJSON_AddStringToObject(root, "radioProfile", status.radio_profile);
    cJSON_AddStringToObject(root, "radioModel", status.radio_model);
    cJSON_AddStringToObject(root, "detectionConfidence", status.detection_confidence);
    cJSON_AddStringToObject(root, "serialDriver", status.serial_driver);
    cJSON_AddStringToObject(root, "catOwner", status.cat_owner);
    cJSON_AddBoolToObject(root, "hardwareValidated", false);
    char *body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (body == NULL) {
        return ESP_ERR_NO_MEM;
    }
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    esp_err_t result = httpd_resp_sendstr(request, body);
    cJSON_free(body);
    return result;
}

static esp_err_t config_get(httpd_req_t *request)
{
    if (!authorized(request)) {
        httpd_resp_set_status(request, "401 Unauthorized");
        return httpd_resp_sendstr(request, "Unauthorized");
    }
    opencat_config_t config;
    esp_err_t error = read_config(&config);
    if (error != ESP_OK) {
        return error;
    }
    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddStringToObject(root, "wifiSsid", config.wifi_ssid);
    cJSON_AddStringToObject(root, "wifiPassword", "");
    cJSON_AddStringToObject(root, "webUsername", config.web_username);
    cJSON_AddStringToObject(root, "webPassword", "");
    cJSON_AddStringToObject(root, "radioProfile", config.radio_profile);
    cJSON_AddNumberToObject(root, "baudRate", config.baud_rate);
    cJSON_AddNumberToObject(root, "usbVendorId", config.usb_vendor_id);
    cJSON_AddNumberToObject(root, "usbProductId", config.usb_product_id);
    cJSON_AddNumberToObject(root, "usbInterface", config.usb_interface);
    cJSON_AddNumberToObject(root, "usbDriver", config.usb_driver);
    cJSON_AddNumberToObject(root, "dataBits", config.data_bits);
    cJSON_AddNumberToObject(root, "stopBits", config.stop_bits);
    cJSON_AddNumberToObject(root, "parity", config.parity);
    cJSON_AddNumberToObject(root, "tcpPort", config.tcp_port);
    cJSON_AddNumberToObject(root, "rigctldPort", config.rigctld_port);
    cJSON_AddBoolToObject(root, "wifiStationEnabled", config.wifi_station_enabled);
    cJSON_AddBoolToObject(root, "wifiAccessPointEnabled", config.wifi_access_point_enabled);
    cJSON_AddBoolToObject(root, "rawTcpEnabled", config.raw_tcp_enabled);
    cJSON_AddBoolToObject(root, "rigctldEnabled", config.rigctld_enabled);
    cJSON_AddBoolToObject(root, "mdnsEnabled", config.mdns_enabled);
    char *body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (body == NULL) {
        return ESP_ERR_NO_MEM;
    }
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    if (strcmp(request->uri, "/api/config/export") == 0) {
        httpd_resp_set_hdr(request, "Content-Disposition", "attachment; filename=opencat-config.json");
    }
    error = httpd_resp_sendstr(request, body);
    cJSON_free(body);
    return error;
}

static esp_err_t config_put(httpd_req_t *request)
{
    if (!authorized(request)) {
        httpd_resp_set_status(request, "401 Unauthorized");
        return httpd_resp_sendstr(request, "Unauthorized");
    }
    if (!opencat_config_body_length_valid(request->content_len)) {
        httpd_resp_set_status(request, "413 Content Too Large");
        return httpd_resp_sendstr(request, "Invalid request size");
    }
    char body[OPENCAT_CONFIG_HTTP_BODY_MAX + 1U];
    size_t offset = 0;
    while (offset < request->content_len) {
        int received = httpd_req_recv(request, body + offset, request->content_len - offset);
        if (received <= 0) {
            httpd_resp_set_status(request, "400 Bad Request");
            return httpd_resp_sendstr(request, "Request body incomplete");
        }
        offset += (size_t)received;
    }
    body[offset] = '\0';
    cJSON *root = cJSON_ParseWithLength(body, offset);
    if (root == NULL || !cJSON_IsObject(root)) {
        cJSON_Delete(root);
        httpd_resp_set_status(request, "400 Bad Request");
        return httpd_resp_sendstr(request, "Invalid JSON");
    }
    opencat_config_t config;
    esp_err_t error = read_config(&config);
    bool valid = error == ESP_OK &&
                 copy_json_string(root, "wifiSsid", config.wifi_ssid, sizeof(config.wifi_ssid)) &&
                 copy_json_string(root, "radioProfile", config.radio_profile, sizeof(config.radio_profile)) &&
                 copy_json_string(root, "webUsername", config.web_username, sizeof(config.web_username));
    cJSON *password = cJSON_GetObjectItemCaseSensitive(root, "wifiPassword");
    if (valid && password != NULL) {
        valid = cJSON_IsString(password) &&
                (password->valuestring[0] == '\0' ||
                 opencat_config_copy_text(config.wifi_password, sizeof(config.wifi_password),
                                          password->valuestring));
    }
    cJSON *web_password = cJSON_GetObjectItemCaseSensitive(root, "webPassword");
    if (valid && web_password != NULL) {
        valid = cJSON_IsString(web_password) &&
                (web_password->valuestring[0] == '\0' ||
                 opencat_config_copy_text(config.web_password, sizeof(config.web_password),
                                          web_password->valuestring));
    }
    cJSON *baud = cJSON_GetObjectItemCaseSensitive(root, "baudRate");
    cJSON *usb_vendor = cJSON_GetObjectItemCaseSensitive(root, "usbVendorId");
    cJSON *usb_product = cJSON_GetObjectItemCaseSensitive(root, "usbProductId");
    cJSON *usb_interface = cJSON_GetObjectItemCaseSensitive(root, "usbInterface");
    cJSON *usb_driver = cJSON_GetObjectItemCaseSensitive(root, "usbDriver");
    cJSON *data_bits = cJSON_GetObjectItemCaseSensitive(root, "dataBits");
    cJSON *stop_bits = cJSON_GetObjectItemCaseSensitive(root, "stopBits");
    cJSON *parity = cJSON_GetObjectItemCaseSensitive(root, "parity");
    cJSON *tcp = cJSON_GetObjectItemCaseSensitive(root, "tcpPort");
    cJSON *rig = cJSON_GetObjectItemCaseSensitive(root, "rigctldPort");
    cJSON *station = cJSON_GetObjectItemCaseSensitive(root, "wifiStationEnabled");
    cJSON *access_point = cJSON_GetObjectItemCaseSensitive(root, "wifiAccessPointEnabled");
    cJSON *raw_tcp = cJSON_GetObjectItemCaseSensitive(root, "rawTcpEnabled");
    cJSON *rigctld = cJSON_GetObjectItemCaseSensitive(root, "rigctldEnabled");
    cJSON *mdns = cJSON_GetObjectItemCaseSensitive(root, "mdnsEnabled");
    valid = valid && cJSON_IsNumber(baud) && cJSON_IsNumber(usb_vendor) &&
            cJSON_IsNumber(usb_product) && cJSON_IsNumber(usb_interface) &&
            cJSON_IsNumber(usb_driver) && cJSON_IsNumber(data_bits) &&
            cJSON_IsNumber(stop_bits) && cJSON_IsNumber(parity) &&
            cJSON_IsNumber(tcp) && cJSON_IsNumber(rig) &&
            cJSON_IsBool(station) && cJSON_IsBool(access_point) && cJSON_IsBool(raw_tcp) &&
            cJSON_IsBool(rigctld) && cJSON_IsBool(mdns);
    valid = valid && opencat_config_number_valid(baud->valuedouble, 300U, 3000000U) &&
            opencat_config_number_valid(usb_vendor->valuedouble, 0U, UINT16_MAX) &&
            opencat_config_number_valid(usb_product->valuedouble, 0U, UINT16_MAX) &&
            opencat_config_number_valid(usb_interface->valuedouble, 0U, 15U) &&
            opencat_config_number_valid(usb_driver->valuedouble, 0U, 4U) &&
            opencat_config_number_valid(data_bits->valuedouble, 5U, 8U) &&
            opencat_config_number_valid(stop_bits->valuedouble, 1U, 2U) &&
            opencat_config_number_valid(parity->valuedouble, 0U, 2U) &&
            opencat_config_number_valid(tcp->valuedouble, 1U, UINT16_MAX) &&
            opencat_config_number_valid(rig->valuedouble, 1U, UINT16_MAX);
    if (valid) {
        config.baud_rate = (uint32_t)baud->valuedouble;
        config.usb_vendor_id = (uint16_t)usb_vendor->valuedouble;
        config.usb_product_id = (uint16_t)usb_product->valuedouble;
        config.usb_interface = (uint8_t)usb_interface->valuedouble;
        config.usb_driver = (uint8_t)usb_driver->valuedouble;
        config.data_bits = (uint8_t)data_bits->valuedouble;
        config.stop_bits = (uint8_t)stop_bits->valuedouble;
        config.parity = (uint8_t)parity->valuedouble;
        config.tcp_port = (uint16_t)tcp->valuedouble;
        config.rigctld_port = (uint16_t)rig->valuedouble;
        config.wifi_station_enabled = cJSON_IsTrue(station);
        config.wifi_access_point_enabled = cJSON_IsTrue(access_point);
        config.raw_tcp_enabled = cJSON_IsTrue(raw_tcp);
        config.rigctld_enabled = cJSON_IsTrue(rigctld);
        config.mdns_enabled = cJSON_IsTrue(mdns);
        valid = opencat_config_validate(&config);
    }
    cJSON_Delete(root);
    if (!valid) {
        httpd_resp_set_status(request, "400 Bad Request");
        return httpd_resp_sendstr(request, "Configuration rejected");
    }
    error = write_config(&config);
    if (error != ESP_OK) {
        httpd_resp_set_status(request, "500 Internal Server Error");
        return httpd_resp_sendstr(request, "Configuration could not be saved");
    }
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_sendstr(request, "{\"saved\":true}");
}

static esp_err_t config_factory_reset(httpd_req_t *request)
{
    if (!authorized(request)) {
        httpd_resp_set_status(request, "401 Unauthorized");
        return httpd_resp_sendstr(request, "Unauthorized");
    }
    if (request->content_len != 0U) {
        httpd_resp_set_status(request, "400 Bad Request");
        return httpd_resp_sendstr(request, "Factory reset does not accept a request body");
    }
    opencat_config_t defaults;
    opencat_config_defaults(&defaults);
    esp_err_t error = write_config(&defaults);
    if (error != ESP_OK) {
        httpd_resp_set_status(request, "500 Internal Server Error");
        return httpd_resp_sendstr(request, "Factory reset could not be saved");
    }
    httpd_resp_set_status(request, "204 No Content");
    return httpd_resp_send(request, NULL, 0);
}

static esp_err_t logs_get(httpd_req_t *request)
{
    if (!authorized(request)) {
        httpd_resp_set_status(request, "401 Unauthorized");
        return httpd_resp_sendstr(request, "Unauthorized");
    }
    char *logs = malloc(4096U);
    if (logs == NULL) {
        return ESP_ERR_NO_MEM;
    }
    const size_t length = opencat_debug_log_snapshot(logs, 4096U);
    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        free(logs);
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddStringToObject(root, "text", logs);
    cJSON_AddNumberToObject(root, "bytes", (double)length);
    free(logs);
    char *body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (body == NULL) {
        return ESP_ERR_NO_MEM;
    }
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    esp_err_t error = httpd_resp_sendstr(request, body);
    cJSON_free(body);
    return error;
}

static esp_err_t page_get(httpd_req_t *request)
{
    static const char page_header[] =
        "<!doctype html><html lang=\"en\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\">"
        "<title>OpenCAT setup</title><style>body{font:1rem system-ui;max-width:42rem;margin:2rem auto;padding:0 1rem;background:#101820;color:#eef4f7}"
        "label,input,button{display:block;width:100%;margin:.4rem 0 1rem;padding:.65rem;box-sizing:border-box}input{background:#192630;color:inherit;border:1px solid #60727a}"
        "button{background:#55d6be;border:0;font-weight:bold}output{white-space:pre-wrap}pre{white-space:pre-wrap;overflow:auto;max-height:24rem;padding:.8rem;background:#080d11;border:1px solid #60727a}</style>"
        "<h1>OpenCAT setup</h1><section><h2>Live runtime status</h2><pre id=\"status\" aria-live=\"polite\">Loading device status…</pre></section>"
        "<form id=\"config\"><h2>Web login</h2><label>Username<input id=\"authUser\" value=\"OpenCat\" autocomplete=\"username\" required></label>"
        "<label>Password<input id=\"authPassword\" type=\"password\" value=\"OpenCat\" autocomplete=\"current-password\" required></label>"
        "<h2>Change web credentials</h2><label>New username<input id=\"webUser\" maxlength=\"32\" value=\"OpenCat\"></label>"
        "<label>New password (leave blank to keep current)<input id=\"webPassword\" type=\"password\" maxlength=\"64\" autocomplete=\"new-password\"></label>"
        "<label>Wi-Fi network name<input id=\"ssid\" maxlength=\"32\"></label>"
        "<label>Wi-Fi password (leave blank to keep current)<input id=\"password\" type=\"password\" maxlength=\"64\" autocomplete=\"new-password\"></label>"
        "<label>Radio profile<select id=\"profile\"><option value=\"auto\">Automatic (passive detection)</option><option value=\"qmx\">QRP Labs QMX</option><option value=\"icom-ic7300\">Icom IC-7300</option><option value=\"manual\">Manual / other radio</option></select></label>"
        "<p>Automatic detection uses USB descriptors. Unknown or ambiguous radios may require manual VID/PID, driver, and interface settings. A matching USB serial chipset does not by itself identify a radio model.</p>"
        "<label>USB vendor ID (hex, without 0x)<input id=\"vid\" inputmode=\"text\" maxlength=\"4\" placeholder=\"For example: 10c4\"></label>"
        "<label>USB product ID (hex, without 0x)<input id=\"pid\" inputmode=\"text\" maxlength=\"4\" placeholder=\"For example: ea60\"></label>"
        "<label>USB serial driver<select id=\"driver\"><option value=\"0\">Automatic from USB identity</option><option value=\"1\">CDC-ACM</option><option value=\"2\">CP210x</option><option value=\"3\">FTDI</option><option value=\"4\">CH340 / CH341</option></select></label>"
        "<label>USB interface number<input id=\"interface\" type=\"number\" min=\"0\" max=\"15\" value=\"0\"></label>"
        "<label>Serial baud rate<input id=\"baud\" type=\"number\" min=\"300\" max=\"3000000\" value=\"9600\"></label>"
        "<label>Data bits<select id=\"dataBits\"><option>8</option><option>7</option><option>6</option><option>5</option></select></label>"
        "<label>Stop bits<select id=\"stopBits\"><option>1</option><option>2</option></select></label>"
        "<label>Parity<select id=\"parity\"><option value=\"0\">None</option><option value=\"1\">Odd</option><option value=\"2\">Even</option></select></label>"
        "<label>Raw CAT TCP port<input id=\"tcp\" type=\"number\" min=\"1\" max=\"65535\" value=\"5000\"></label>"
        "<label>rigctld TCP port<input id=\"rig\" type=\"number\" min=\"1\" max=\"65535\" value=\"4532\"></label>"
        "<label><input id=\"station\" type=\"checkbox\"> Enable Wi-Fi station mode</label>"
        "<label><input id=\"ap\" type=\"checkbox\"> Enable Wi-Fi access point mode</label>"
        "<h2>Local network services</h2><p>Services are disabled by default. Enabling them makes them reachable on the configured Wi-Fi network. Do not forward these ports to the Internet.</p>"
        "<label><input id=\"rawTcpEnabled\" type=\"checkbox\"> Enable raw CAT TCP</label>"
        "<label><input id=\"rigctldEnabled\" type=\"checkbox\"> Enable read-only rigctld</label>"
        "<label><input id=\"mdnsEnabled\" type=\"checkbox\"> Advertise OpenCAT with mDNS</label>"
        "<button id=\"load\" type=\"button\">Load current configuration</button>"
        "<button>Save configuration</button></form><h2>Backup and reset</h2>"
        "<button id=\"export\" type=\"button\">Export redacted configuration</button>"
        "<label>Import configuration file<input id=\"import\" type=\"file\" accept=\"application/json,.json\"></label>"
        "<button id=\"reset\" type=\"button\">Factory reset</button><output id=\"result\"></output>"
        "<section><h2>Debug logs</h2><label><input id=\"liveLogs\" type=\"checkbox\" checked> Refresh logs automatically</label>"
        "<button id=\"refreshLogs\" type=\"button\">Refresh logs now</button><pre id=\"logs\" aria-live=\"polite\">Waiting for logs…</pre></section><script>";
    static const char page_script[] =
        "const $=id=>document.getElementById(id),auth=()=> 'Basic '+btoa($('authUser').value+':'+$('authPassword').value),headers=()=>({'Authorization':auth()});"
        "async function refreshStatus(){const r=await fetch('/api/status',{headers:headers(),cache:'no-store'});if(!r.ok){$('status').textContent='Status unavailable: '+r.status;return}const s=await r.json(),hex=n=>'0x'+Number(n).toString(16).padStart(4,'0');$('status').textContent=[s.firmware,'USB device: '+(s.usbPresent?'connected':'not connected'),'Radio link: '+(s.radioConnected?'connected':'not connected'),'Radio: '+(s.radioModel||'unresolved')+' ('+(s.radioProfile||'no profile')+')','Detection confidence: '+(s.detectionConfidence||'none'),'USB VID:PID: '+hex(s.usbVendorId)+':'+hex(s.usbProductId)+'; interface '+s.usbInterface+'; driver '+(s.serialDriver||'unknown'),'BLE: '+(s.bleConnected?'connected':'not connected'),'Raw CAT TCP enabled: '+s.rawTcpEnabled,'rigctld enabled: '+s.rigctldEnabled,'CAT owner: '+(s.catOwner||'none'),'Hardware validated: '+s.hardwareValidated].join('\\n')}"
        "$('load').onclick=async()=>{const r=await fetch('/api/config',{headers:headers()});if(!r.ok){$('result').textContent='Load failed: '+await r.text();return}const c=await r.json();$('ssid').value=c.wifiSsid;$('profile').value=c.radioProfile;$('webUser').value=c.webUsername;$('baud').value=c.baudRate;$('vid').value=c.usbVendorId.toString(16).padStart(4,'0');$('pid').value=c.usbProductId.toString(16).padStart(4,'0');$('driver').value=c.usbDriver;$('interface').value=c.usbInterface;$('dataBits').value=c.dataBits;$('stopBits').value=c.stopBits;$('parity').value=c.parity;$('tcp').value=c.tcpPort;$('rig').value=c.rigctldPort;$('station').checked=c.wifiStationEnabled;$('ap').checked=c.wifiAccessPointEnabled;$('rawTcpEnabled').checked=c.rawTcpEnabled;$('rigctldEnabled').checked=c.rigctldEnabled;$('mdnsEnabled').checked=c.mdnsEnabled;$('password').value='';$('webPassword').value='';$('result').textContent='Current configuration loaded. Stored passwords remain hidden.'};"
        "$('config').onsubmit=async e=>{e.preventDefault();const authHeaders={...headers(),'Content-Type':'application/json'},current=await fetch('/api/config',{headers:authHeaders});if(!current.ok){$('result').textContent='Login failed. Check the current web username and password.';return}const c=await current.json();const parseHex=id=>{const v=$(id).value.trim();if(v===''||v==='0000')return 0;if(!/^[0-9a-fA-F]{1,4}$/.test(v))return NaN;return Number.parseInt(v,16)};c.wifiSsid=$('ssid').value;c.wifiPassword=$('password').value;c.webUsername=$('webUser').value;c.webPassword=$('webPassword').value;c.radioProfile=$('profile').value;c.baudRate=Number($('baud').value);c.usbVendorId=parseHex('vid');c.usbProductId=parseHex('pid');c.usbDriver=Number($('driver').value);c.usbInterface=Number($('interface').value);c.dataBits=Number($('dataBits').value);c.stopBits=Number($('stopBits').value);c.parity=Number($('parity').value);c.tcpPort=Number($('tcp').value);c.rigctldPort=Number($('rig').value);c.wifiStationEnabled=$('station').checked;c.wifiAccessPointEnabled=$('ap').checked;c.rawTcpEnabled=$('rawTcpEnabled').checked;c.rigctldEnabled=$('rigctldEnabled').checked;c.mdnsEnabled=$('mdnsEnabled').checked;if(!Number.isInteger(c.usbVendorId)||!Number.isInteger(c.usbProductId)||c.usbVendorId>65535||c.usbProductId>65535){$('result').textContent='USB IDs must be hexadecimal values from 0000 to FFFF.';return}if((c.usbVendorId===0)!==(c.usbProductId===0)){$('result').textContent='Enter both USB IDs or leave both at zero.';return}const r=await fetch('/api/config',{method:'PUT',headers:authHeaders,body:JSON.stringify(c)});$('result').textContent=r.ok?'Saved. Restart the bridge to apply radio and network settings.':'Save failed: '+await r.text();if(r.ok){if($('webPassword').value)$('authPassword').value=$('webPassword').value;$('authUser').value=$('webUser').value;$('password').value='';$('webPassword').value=''}};"
        "$('export').onclick=async()=>{const r=await fetch('/api/config/export',{headers:headers()});if(!r.ok){$('result').textContent='Export failed: '+await r.text();return}const a=document.createElement('a');a.href=URL.createObjectURL(await r.blob());a.download='opencat-config.json';a.click();URL.revokeObjectURL(a.href)};"
        "$('import').onchange=async e=>{const f=e.target.files[0];if(!f)return;if(f.size>768){$('result').textContent='Import rejected: file exceeds 768 bytes.';e.target.value='';return}try{const c=JSON.parse(await f.text());if(!c||typeof c!=='object'||Array.isArray(c))throw Error('Expected a JSON object');if(!c.wifiPassword)c.wifiPassword='';if(!c.webPassword)c.webPassword='';const r=await fetch('/api/config/import',{method:'PUT',headers:{...headers(),'Content-Type':'application/json'},body:JSON.stringify(c)});$('result').textContent=r.ok?'Configuration imported.':'Import rejected: '+await r.text()}catch(err){$('result').textContent='Import rejected: invalid JSON.'}e.target.value=''};"
        "$('reset').onclick=async()=>{if(!confirm('Reset OpenCAT configuration to factory defaults?'))return;const r=await fetch('/api/config',{method:'DELETE',headers:headers()});$('result').textContent=r.ok?'Factory defaults saved. Log in again with OpenCat / OpenCat.':'Reset failed: '+await r.text();if(r.ok){$('authUser').value='OpenCat';$('authPassword').value='OpenCat'}};"
        "async function refreshLogs(){if(!$('liveLogs').checked)return;const r=await fetch('/api/logs',{headers:headers(),cache:'no-store'});if(!r.ok){$('logs').textContent='Log request failed: '+r.status;return}const data=await r.json();const pane=$('logs');const wasAtBottom=pane.scrollHeight-pane.scrollTop-pane.clientHeight<24;pane.textContent=data.text||'(No logs captured yet.)';if(wasAtBottom)pane.scrollTop=pane.scrollHeight}"
        "$('refreshLogs').onclick=()=>{const enabled=$('liveLogs').checked;$('liveLogs').checked=true;refreshLogs();$('liveLogs').checked=enabled};setInterval(refreshStatus,2000);refreshStatus();setInterval(refreshLogs,2000);refreshLogs();</script></html>";
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    esp_err_t error = httpd_resp_send_chunk(request, page_header, HTTPD_RESP_USE_STRLEN);
    if (error != ESP_OK) {
        return error;
    }
    error = httpd_resp_send_chunk(request, page_script, HTTPD_RESP_USE_STRLEN);
    if (error != ESP_OK) {
        return error;
    }
    return httpd_resp_send_chunk(request, NULL, 0);
}

esp_err_t opencat_config_server_start(opencat_config_server_t *server)
{
    if (server == NULL || server->http_server != NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.max_uri_handlers = 8;
    esp_err_t error = httpd_start(&server->http_server, &config);
    if (error != ESP_OK) {
        return error;
    }
    const httpd_uri_t routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = page_get, .user_ctx = server},
        {.uri = "/api/status", .method = HTTP_GET, .handler = status_get, .user_ctx = server},
        {.uri = "/api/config", .method = HTTP_GET, .handler = config_get, .user_ctx = server},
        {.uri = "/api/config/export", .method = HTTP_GET, .handler = config_get, .user_ctx = server},
        {.uri = "/api/config", .method = HTTP_PUT, .handler = config_put, .user_ctx = server},
        {.uri = "/api/config/import", .method = HTTP_PUT, .handler = config_put, .user_ctx = server},
        {.uri = "/api/config", .method = HTTP_DELETE, .handler = config_factory_reset, .user_ctx = server},
        {.uri = "/api/logs", .method = HTTP_GET, .handler = logs_get, .user_ctx = server},
    };
    for (size_t index = 0; index < sizeof(routes) / sizeof(routes[0]); ++index) {
        error = httpd_register_uri_handler(server->http_server, &routes[index]);
        if (error != ESP_OK) {
            (void)httpd_stop(server->http_server);
            server->http_server = NULL;
            return error;
        }
    }
    return ESP_OK;
}

void opencat_config_server_init(opencat_config_server_t *server)
{
    if (server != NULL) {
        memset(server, 0, sizeof(*server));
    }
}

void opencat_config_server_set_status_provider(opencat_config_server_t *server,
                                               opencat_config_status_provider_t provider,
                                               void *context)
{
    if (server == NULL) {
        return;
    }
    server->status_provider = provider;
    server->status_provider_context = context;
}

esp_err_t opencat_config_server_stop(opencat_config_server_t *server)
{
    if (server == NULL || server->http_server == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t error = httpd_stop(server->http_server);
    if (error == ESP_OK) {
        server->http_server = NULL;
    }
    return error;
}
