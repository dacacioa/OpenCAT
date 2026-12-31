#include "opencat_wifi_policy.h"

#include <string.h>

opencat_wifi_policy_t opencat_wifi_policy_select(const opencat_config_t *config)
{
    if (!opencat_config_validate(config)) {
        return OPENCAT_WIFI_POLICY_INVALID;
    }
    if (config->wifi_station_enabled && config->wifi_access_point_enabled) {
        /* The current config schema has only one SSID/password pair. */
        return OPENCAT_WIFI_POLICY_UNSUPPORTED;
    }
    if (config->wifi_station_enabled) {
        return OPENCAT_WIFI_POLICY_STATION;
    }
    if (config->wifi_access_point_enabled) {
        const size_t password_length = strnlen(config->wifi_password,
                                               sizeof(config->wifi_password));
        if (config->wifi_ssid[0] == '\0' || password_length < 8U || password_length > 63U) {
            return OPENCAT_WIFI_POLICY_INVALID;
        }
        return OPENCAT_WIFI_POLICY_ACCESS_POINT;
    }
    return OPENCAT_WIFI_POLICY_DISABLED;
}
