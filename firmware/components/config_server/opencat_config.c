#include "opencat_config.h"

#include <string.h>

#define OPENCAT_CONFIG_VERSION 4U
#define OPENCAT_CONFIG_LEGACY_VERSION 3U

typedef struct {
    uint32_t version;
    char wifi_ssid[OPENCAT_CONFIG_SSID_CAPACITY];
    char wifi_password[OPENCAT_CONFIG_PASSWORD_CAPACITY];
    char web_username[OPENCAT_CONFIG_USERNAME_CAPACITY];
    char web_password[OPENCAT_CONFIG_PASSWORD_CAPACITY];
    char radio_profile[OPENCAT_CONFIG_PROFILE_CAPACITY];
    uint32_t baud_rate;
    uint16_t usb_vendor_id;
    uint16_t usb_product_id;
    uint16_t tcp_port;
    uint16_t rigctld_port;
    uint8_t usb_interface;
    uint8_t usb_driver;
    uint8_t data_bits;
    uint8_t stop_bits;
    uint8_t parity;
    uint8_t wifi_station_enabled;
    uint8_t wifi_access_point_enabled;
} opencat_config_v3_t;

static bool supported_radio_profile(const char *profile)
{
    return strcmp(profile, "auto") == 0 || strcmp(profile, "qmx") == 0 ||
           strcmp(profile, "icom-ic7300") == 0 || strcmp(profile, "manual") == 0;
}

static bool basic_auth_text_valid(const char *text, bool username)
{
    if (text == NULL || text[0] == '\0') {
        return false;
    }
    for (const unsigned char *cursor = (const unsigned char *)text; *cursor != '\0'; ++cursor) {
        if (*cursor < 0x20U || *cursor > 0x7EU || (username && *cursor == ':')) {
            return false;
        }
    }
    return true;
}

void opencat_config_defaults(opencat_config_t *config)
{
    if (config == NULL) {
        return;
    }
    memset(config, 0, sizeof(*config));
    config->version = OPENCAT_CONFIG_VERSION;
    (void)strcpy(config->web_username, "OpenCat");
    (void)strcpy(config->web_password, "OpenCat");
    (void)strcpy(config->radio_profile, "auto");
    config->baud_rate = 9600;
    config->usb_driver = OPENCAT_CONFIG_USB_DRIVER_AUTO;
    config->data_bits = 8U;
    config->stop_bits = 1U;
    config->parity = 0U;
    config->tcp_port = 5000;
    config->rigctld_port = 4532;
}

bool opencat_config_validate(const opencat_config_t *config)
{
    if (config == NULL || config->version != OPENCAT_CONFIG_VERSION ||
        config->baud_rate < 300U || config->baud_rate > 3000000U ||
        config->tcp_port == 0U || config->rigctld_port == 0U ||
        config->tcp_port == config->rigctld_port ||
        config->usb_driver > OPENCAT_CONFIG_USB_DRIVER_CH34X ||
        config->usb_interface > 15U || config->data_bits < 5U || config->data_bits > 8U ||
        (config->stop_bits != 1U && config->stop_bits != 2U) || config->parity > 2U ||
        config->wifi_station_enabled > 1U || config->wifi_access_point_enabled > 1U) {
        return false;
    }
    if (config->raw_tcp_enabled > 1U || config->rigctld_enabled > 1U ||
        config->mdns_enabled > 1U) {
        return false;
    }
    if ((config->raw_tcp_enabled || config->rigctld_enabled || config->mdns_enabled) &&
        !(config->wifi_station_enabled || config->wifi_access_point_enabled)) {
        return false;
    }
    if ((config->usb_vendor_id == 0U) != (config->usb_product_id == 0U)) {
        return false;
    }
    if (config->usb_vendor_id == 0U &&
        config->usb_driver != OPENCAT_CONFIG_USB_DRIVER_AUTO) {
        return false;
    }
    if (strnlen(config->wifi_ssid, sizeof(config->wifi_ssid)) >= sizeof(config->wifi_ssid) ||
        strnlen(config->wifi_password, sizeof(config->wifi_password)) >= sizeof(config->wifi_password) ||
        strnlen(config->web_username, sizeof(config->web_username)) >= sizeof(config->web_username) ||
        strnlen(config->web_password, sizeof(config->web_password)) >= sizeof(config->web_password) ||
        strnlen(config->radio_profile, sizeof(config->radio_profile)) >= sizeof(config->radio_profile)) {
        return false;
    }
    if (!basic_auth_text_valid(config->web_username, true) ||
        !basic_auth_text_valid(config->web_password, false) ||
        !supported_radio_profile(config->radio_profile)) {
        return false;
    }
    if (config->wifi_station_enabled && config->wifi_ssid[0] == '\0') {
        return false;
    }
    if ((config->wifi_station_enabled || config->wifi_access_point_enabled) &&
        config->wifi_password[0] != '\0' && strlen(config->wifi_password) < 8U) {
        return false;
    }
    return true;
}

bool opencat_config_copy_text(char *destination, size_t capacity, const char *source)
{
    if (destination == NULL || source == NULL || capacity == 0U) {
        return false;
    }
    size_t length = strnlen(source, capacity);
    if (length >= capacity) {
        return false;
    }
    memcpy(destination, source, length + 1U);
    return true;
}

bool opencat_config_authorization_valid(const char *header, const char *username,
                                        const char *password)
{
    static const char prefix[] = "Basic ";
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (header == NULL || username == NULL || password == NULL || username[0] == '\0' ||
        password[0] == '\0') {
        return false;
    }
    const size_t username_length = strnlen(username, OPENCAT_CONFIG_USERNAME_CAPACITY);
    const size_t password_length = strnlen(password, OPENCAT_CONFIG_PASSWORD_CAPACITY);
    if (username_length == 0U || username_length >= OPENCAT_CONFIG_USERNAME_CAPACITY ||
        password_length == 0U || password_length >= OPENCAT_CONFIG_PASSWORD_CAPACITY) {
        return false;
    }
    uint8_t credentials[OPENCAT_CONFIG_USERNAME_CAPACITY + OPENCAT_CONFIG_PASSWORD_CAPACITY];
    memcpy(credentials, username, username_length);
    credentials[username_length] = ':';
    memcpy(&credentials[username_length + 1U], password, password_length);
    const size_t credential_length = username_length + 1U + password_length;
    char encoded[OPENCAT_CONFIG_AUTH_VALUE_MAX + 1U];
    size_t encoded_length = 0U;
    for (size_t index = 0U; index < credential_length; index += 3U) {
        const uint32_t first = credentials[index];
        const uint32_t second = index + 1U < credential_length ? credentials[index + 1U] : 0U;
        const uint32_t third = index + 2U < credential_length ? credentials[index + 2U] : 0U;
        const uint32_t block = (first << 16U) | (second << 8U) | third;
        encoded[encoded_length++] = alphabet[(block >> 18U) & 0x3FU];
        encoded[encoded_length++] = alphabet[(block >> 12U) & 0x3FU];
        encoded[encoded_length++] = index + 1U < credential_length
                                        ? alphabet[(block >> 6U) & 0x3FU]
                                        : '=';
        encoded[encoded_length++] = index + 2U < credential_length
                                        ? alphabet[block & 0x3FU]
                                        : '=';
    }
    const size_t header_length = strnlen(header, sizeof(prefix) - 1U + sizeof(encoded));
    const size_t expected_length = sizeof(prefix) - 1U + encoded_length;
    unsigned difference = (unsigned)(header_length ^ expected_length);
    for (size_t index = 0; index < expected_length; ++index) {
        unsigned actual = index < header_length ? (unsigned char)header[index] : 0U;
        unsigned expected = index < sizeof(prefix) - 1U
                                ? (unsigned char)prefix[index]
                                : (unsigned char)encoded[index - (sizeof(prefix) - 1U)];
        difference |= actual ^ expected;
    }
    memset(credentials, 0, sizeof(credentials));
    memset(encoded, 0, sizeof(encoded));
    return difference == 0U;
}

bool opencat_config_number_valid(double value, uint32_t minimum, uint32_t maximum)
{
    if (minimum > maximum || !(value >= (double)minimum && value <= (double)maximum)) {
        return false;
    }
    uint32_t integer_value = (uint32_t)value;
    return value == (double)integer_value;
}

bool opencat_config_body_length_valid(size_t length)
{
    return length > 0U && length <= OPENCAT_CONFIG_HTTP_BODY_MAX;
}

bool opencat_config_blob_valid(const void *blob, size_t length)
{
    if (blob == NULL || length != sizeof(opencat_config_t)) {
        return false;
    }
    opencat_config_t config;
    memcpy(&config, blob, sizeof(config));
    return opencat_config_validate(&config);
}

bool opencat_config_migrate_v3(const void *blob, size_t length, opencat_config_t *config)
{
    if (blob == NULL || config == NULL || length != sizeof(opencat_config_v3_t)) {
        return false;
    }
    const opencat_config_v3_t *legacy = blob;
    if (legacy->version != OPENCAT_CONFIG_LEGACY_VERSION) {
        return false;
    }
    opencat_config_defaults(config);
    memcpy(config->wifi_ssid, legacy->wifi_ssid, sizeof(config->wifi_ssid));
    memcpy(config->wifi_password, legacy->wifi_password, sizeof(config->wifi_password));
    memcpy(config->web_username, legacy->web_username, sizeof(config->web_username));
    memcpy(config->web_password, legacy->web_password, sizeof(config->web_password));
    memcpy(config->radio_profile, legacy->radio_profile, sizeof(config->radio_profile));
    config->baud_rate = legacy->baud_rate;
    config->usb_vendor_id = legacy->usb_vendor_id;
    config->usb_product_id = legacy->usb_product_id;
    config->tcp_port = legacy->tcp_port;
    config->rigctld_port = legacy->rigctld_port;
    config->usb_interface = legacy->usb_interface;
    config->usb_driver = legacy->usb_driver;
    config->data_bits = legacy->data_bits;
    config->stop_bits = legacy->stop_bits;
    config->parity = legacy->parity;
    config->wifi_station_enabled = legacy->wifi_station_enabled;
    config->wifi_access_point_enabled = legacy->wifi_access_point_enabled;
    return opencat_config_validate(config);
}
