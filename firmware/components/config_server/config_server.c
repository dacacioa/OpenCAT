#include "config_server.h"

#include <string.h>
#include <stdio.h>

#include "cJSON.h"
#include "nvs.h"
#include "nvs_flash.h"

#define CONFIG_NAMESPACE "opencat"
#define CONFIG_KEY "settings"
#define REQUEST_LIMIT 768U

static bool authorized(httpd_req_t *request, const char *token)
{
    char header[160];
    if (token == NULL || token[0] == '\0' ||
        httpd_req_get_hdr_value_len(request, "Authorization") >= sizeof(header) ||
        httpd_req_get_hdr_value_str(request, "Authorization", header, sizeof(header)) != ESP_OK) {
        return false;
    }
    char expected[sizeof(header)];
    int count = snprintf(expected, sizeof(expected), "Bearer %s", token);
    if (count < 0 || (size_t)count >= sizeof(expected)) {
        return false;
    }
    size_t left = strlen(header);
    size_t right = strlen(expected);
    unsigned difference = (unsigned)(left ^ right);
    size_t maximum = left > right ? left : right;
    for (size_t index = 0; index < maximum; ++index) {
        unsigned a = index < left ? (unsigned char)header[index] : 0U;
        unsigned b = index < right ? (unsigned char)expected[index] : 0U;
        difference |= a ^ b;
    }
    return difference == 0U;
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
    size_t length = sizeof(*config);
    error = nvs_get_blob(handle, CONFIG_KEY, config, &length);
    nvs_close(handle);
    if (error != ESP_OK || length != sizeof(*config) || !opencat_config_validate(config)) {
        opencat_config_defaults(config);
        return ESP_OK;
    }
    return error;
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
    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        return ESP_ERR_NO_MEM;
    }
    cJSON_AddStringToObject(root, "firmware", "OpenCAT development");
    cJSON_AddStringToObject(root, "radio", "Not connected");
    cJSON_AddStringToObject(root, "usb", "Not connected");
    cJSON_AddStringToObject(root, "ble", "Stopped");
    cJSON_AddBoolToObject(root, "hardwareValidated", false);
    char *body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (body == NULL) {
        return ESP_ERR_NO_MEM;
    }
    httpd_resp_set_type(request, "application/json");
    esp_err_t result = httpd_resp_sendstr(request, body);
    cJSON_free(body);
    return result;
}

static esp_err_t config_get(httpd_req_t *request)
{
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
    cJSON_AddStringToObject(root, "radioProfile", config.radio_profile);
    cJSON_AddNumberToObject(root, "baudRate", config.baud_rate);
    cJSON_AddNumberToObject(root, "tcpPort", config.tcp_port);
    cJSON_AddNumberToObject(root, "rigctldPort", config.rigctld_port);
    cJSON_AddBoolToObject(root, "wifiStationEnabled", config.wifi_station_enabled);
    cJSON_AddBoolToObject(root, "wifiAccessPointEnabled", config.wifi_access_point_enabled);
    char *body = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    if (body == NULL) {
        return ESP_ERR_NO_MEM;
    }
    httpd_resp_set_type(request, "application/json");
    error = httpd_resp_sendstr(request, body);
    cJSON_free(body);
    return error;
}

static esp_err_t config_put(httpd_req_t *request)
{
    if (!authorized(request, ((opencat_config_server_t *)request->user_ctx)->authorization_token)) {
        httpd_resp_set_status(request, "401 Unauthorized");
        return httpd_resp_sendstr(request, "Unauthorized");
    }
    if (request->content_len == 0 || request->content_len > REQUEST_LIMIT) {
        httpd_resp_set_status(request, "413 Content Too Large");
        return httpd_resp_sendstr(request, "Invalid request size");
    }
    char body[REQUEST_LIMIT + 1U];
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
                 copy_json_string(root, "radioProfile", config.radio_profile, sizeof(config.radio_profile));
    cJSON *password = cJSON_GetObjectItemCaseSensitive(root, "wifiPassword");
    if (valid && password != NULL) {
        valid = cJSON_IsString(password) &&
                (password->valuestring[0] == '\0' ||
                 opencat_config_copy_text(config.wifi_password, sizeof(config.wifi_password),
                                          password->valuestring));
    }
    cJSON *baud = cJSON_GetObjectItemCaseSensitive(root, "baudRate");
    cJSON *tcp = cJSON_GetObjectItemCaseSensitive(root, "tcpPort");
    cJSON *rig = cJSON_GetObjectItemCaseSensitive(root, "rigctldPort");
    cJSON *station = cJSON_GetObjectItemCaseSensitive(root, "wifiStationEnabled");
    cJSON *access_point = cJSON_GetObjectItemCaseSensitive(root, "wifiAccessPointEnabled");
    valid = valid && cJSON_IsNumber(baud) && cJSON_IsNumber(tcp) && cJSON_IsNumber(rig) &&
            cJSON_IsBool(station) && cJSON_IsBool(access_point);
    if (valid) {
        valid = baud->valuedouble >= 300.0 && baud->valuedouble <= 3000000.0 &&
                tcp->valuedouble >= 1.0 && tcp->valuedouble <= 65535.0 &&
                rig->valuedouble >= 1.0 && rig->valuedouble <= 65535.0 &&
                baud->valuedouble == (double)(uint32_t)baud->valuedouble &&
                tcp->valuedouble == (double)(uint16_t)tcp->valuedouble &&
                rig->valuedouble == (double)(uint16_t)rig->valuedouble;
        if (valid) {
            config.baud_rate = (uint32_t)baud->valuedouble;
            config.tcp_port = (uint16_t)tcp->valuedouble;
            config.rigctld_port = (uint16_t)rig->valuedouble;
            config.wifi_station_enabled = cJSON_IsTrue(station);
            config.wifi_access_point_enabled = cJSON_IsTrue(access_point);
            valid = opencat_config_validate(&config);
        }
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

static esp_err_t page_get(httpd_req_t *request)
{
    static const char page[] =
        "<!doctype html><html lang=\"en\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\">"
        "<title>OpenCAT setup</title><style>body{font:1rem system-ui;max-width:42rem;margin:2rem auto;padding:0 1rem;background:#101820;color:#eef4f7}"
        "label,input,button{display:block;width:100%;margin:.4rem 0 1rem;padding:.65rem;box-sizing:border-box}input{background:#192630;color:inherit;border:1px solid #60727a}"
        "button{background:#55d6be;border:0;font-weight:bold}output{white-space:pre-wrap}</style>"
        "<h1>OpenCAT setup</h1><p id=\"status\">Loading device status…</p>"
        "<form id=\"config\"><label>Configuration token<input id=\"token\" type=\"password\" autocomplete=\"off\" required></label>"
        "<label>Wi-Fi network name<input id=\"ssid\" maxlength=\"32\"></label>"
        "<label>Wi-Fi password (leave blank to keep current)<input id=\"password\" type=\"password\" maxlength=\"64\" autocomplete=\"new-password\"></label>"
        "<label>Radio profile<input id=\"profile\" maxlength=\"23\" value=\"auto\"></label>"
        "<label>Serial baud rate<input id=\"baud\" type=\"number\" min=\"300\" max=\"3000000\" value=\"9600\"></label>"
        "<label>Raw CAT TCP port<input id=\"tcp\" type=\"number\" min=\"1\" max=\"65535\" value=\"5000\"></label>"
        "<label>rigctld TCP port<input id=\"rig\" type=\"number\" min=\"1\" max=\"65535\" value=\"4532\"></label>"
        "<label><input id=\"station\" type=\"checkbox\"> Enable Wi-Fi station mode</label>"
        "<label><input id=\"ap\" type=\"checkbox\"> Enable Wi-Fi access point mode</label>"
        "<button>Save configuration</button></form><output id=\"result\"></output>"
        "<script>const $=id=>document.getElementById(id);fetch('/api/status').then(r=>r.json()).then(s=>$('status').textContent=`${s.firmware} — USB: ${s.usb}; BLE: ${s.ble}; Radio: ${s.radio}`);"
        "fetch('/api/config').then(r=>r.json()).then(c=>{$('ssid').value=c.wifiSsid;$('profile').value=c.radioProfile;$('baud').value=c.baudRate;$('tcp').value=c.tcpPort;$('rig').value=c.rigctldPort;$('station').checked=c.wifiStationEnabled;$('ap').checked=c.wifiAccessPointEnabled});"
        "$('config').onsubmit=async e=>{e.preventDefault();const c=await (await fetch('/api/config')).json();c.wifiSsid=$('ssid').value;c.wifiPassword=$('password').value;c.radioProfile=$('profile').value;c.baudRate=Number($('baud').value);c.tcpPort=Number($('tcp').value);c.rigctldPort=Number($('rig').value);c.wifiStationEnabled=$('station').checked;c.wifiAccessPointEnabled=$('ap').checked;const r=await fetch('/api/config',{method:'PUT',headers:{'Authorization':'Bearer '+$('token').value,'Content-Type':'application/json'},body:JSON.stringify(c)});$('result').textContent=r.ok?'Saved. Restart affected services to apply changes.':'Save failed: '+await r.text()};</script></html>";
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_sendstr(request, page);
}

esp_err_t opencat_config_server_start(opencat_config_server_t *server,
                                      const char *authorization_token)
{
    if (server == NULL || authorization_token == NULL || authorization_token[0] == '\0' ||
        strlen(authorization_token) > 120U || server->http_server != NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    server->authorization_token = authorization_token;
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
        {.uri = "/api/config", .method = HTTP_PUT, .handler = config_put, .user_ctx = server},
    };
    for (size_t index = 0; index < sizeof(routes) / sizeof(routes[0]); ++index) {
        error = httpd_register_uri_handler(server->http_server, &routes[index]);
        if (error != ESP_OK) {
            (void)httpd_stop(server->http_server);
            server->http_server = NULL;
            server->authorization_token = NULL;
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

esp_err_t opencat_config_server_stop(opencat_config_server_t *server)
{
    if (server == NULL || server->http_server == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t error = httpd_stop(server->http_server);
    if (error == ESP_OK) {
        server->http_server = NULL;
        server->authorization_token = NULL;
    }
    return error;
}
