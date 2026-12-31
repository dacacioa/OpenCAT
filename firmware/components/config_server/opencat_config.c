#include "opencat_config.h"

#include <string.h>

#define OPENCAT_CONFIG_VERSION 2U

static bool supported_radio_profile(const char *profile)
{
    return strcmp(profile, "auto") == 0 || strcmp(profile, "qmx") == 0 ||
           strcmp(profile, "icom-ic7300") == 0 || strcmp(profile, "manual") == 0;
}

void opencat_config_defaults(opencat_config_t *config)
{
    if (config == NULL) {
        return;
    }
    memset(config, 0, sizeof(*config));
    config->version = OPENCAT_CONFIG_VERSION;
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
    if ((config->usb_vendor_id == 0U) != (config->usb_product_id == 0U)) {
        return false;
    }
    if (config->usb_vendor_id == 0U &&
        config->usb_driver != OPENCAT_CONFIG_USB_DRIVER_AUTO) {
        return false;
    }
    if (strnlen(config->wifi_ssid, sizeof(config->wifi_ssid)) >= sizeof(config->wifi_ssid) ||
        strnlen(config->wifi_password, sizeof(config->wifi_password)) >= sizeof(config->wifi_password) ||
        strnlen(config->radio_profile, sizeof(config->radio_profile)) >= sizeof(config->radio_profile)) {
        return false;
    }
    if (!supported_radio_profile(config->radio_profile)) {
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

bool opencat_config_authorization_valid(const char *header, const char *token)
{
    static const char prefix[] = "Bearer ";
    if (header == NULL || token == NULL || token[0] == '\0') {
        return false;
    }
    size_t token_length = strnlen(token, OPENCAT_CONFIG_AUTH_TOKEN_MAX + 1U);
    if (token_length == 0U || token_length > OPENCAT_CONFIG_AUTH_TOKEN_MAX) {
        return false;
    }
    size_t header_length = strnlen(header, sizeof(prefix) - 1U + OPENCAT_CONFIG_AUTH_TOKEN_MAX + 1U);
    size_t expected_length = sizeof(prefix) - 1U + token_length;
    unsigned difference = (unsigned)(header_length ^ expected_length);
    for (size_t index = 0; index < expected_length; ++index) {
        unsigned actual = index < header_length ? (unsigned char)header[index] : 0U;
        unsigned expected = index < sizeof(prefix) - 1U
                                ? (unsigned char)prefix[index]
                                : (unsigned char)token[index - (sizeof(prefix) - 1U)];
        difference |= actual ^ expected;
    }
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
