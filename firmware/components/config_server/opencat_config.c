#include "opencat_config.h"

#include <string.h>

#define OPENCAT_CONFIG_VERSION 1U

void opencat_config_defaults(opencat_config_t *config)
{
    if (config == NULL) {
        return;
    }
    memset(config, 0, sizeof(*config));
    config->version = OPENCAT_CONFIG_VERSION;
    (void)strcpy(config->radio_profile, "auto");
    config->baud_rate = 9600;
    config->tcp_port = 5000;
    config->rigctld_port = 4532;
}

bool opencat_config_validate(const opencat_config_t *config)
{
    if (config == NULL || config->version != OPENCAT_CONFIG_VERSION ||
        config->baud_rate < 300U || config->baud_rate > 3000000U ||
        config->tcp_port == 0U || config->rigctld_port == 0U ||
        config->tcp_port == config->rigctld_port) {
        return false;
    }
    if (strnlen(config->wifi_ssid, sizeof(config->wifi_ssid)) >= sizeof(config->wifi_ssid) ||
        strnlen(config->wifi_password, sizeof(config->wifi_password)) >= sizeof(config->wifi_password) ||
        strnlen(config->radio_profile, sizeof(config->radio_profile)) >= sizeof(config->radio_profile)) {
        return false;
    }
    if (config->wifi_station_enabled && config->wifi_ssid[0] == '\0') {
        return false;
    }
    if (config->wifi_access_point_enabled && strlen(config->wifi_password) < 8U) {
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
