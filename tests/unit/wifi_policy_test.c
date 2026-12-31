#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "opencat_config.h"
#include "opencat_wifi_policy.h"

int main(void)
{
    opencat_config_t config;
    opencat_config_defaults(&config);
    assert(opencat_wifi_policy_select(&config) == OPENCAT_WIFI_POLICY_DISABLED);

    config.wifi_station_enabled = 1U;
    (void)strcpy(config.wifi_ssid, "Field network");
    assert(opencat_wifi_policy_select(&config) == OPENCAT_WIFI_POLICY_STATION);

    config.wifi_station_enabled = 0U;
    config.wifi_access_point_enabled = 1U;
    assert(opencat_wifi_policy_select(&config) == OPENCAT_WIFI_POLICY_INVALID);
    (void)strcpy(config.wifi_password, "secure-pass");
    assert(opencat_wifi_policy_select(&config) == OPENCAT_WIFI_POLICY_ACCESS_POINT);
    (void)memset(config.wifi_password, 'x', sizeof(config.wifi_password) - 1U);
    config.wifi_password[sizeof(config.wifi_password) - 1U] = '\0';
    assert(opencat_wifi_policy_select(&config) == OPENCAT_WIFI_POLICY_INVALID);
    (void)strcpy(config.wifi_password, "secure-pass");

    config.wifi_station_enabled = 1U;
    assert(opencat_wifi_policy_select(&config) == OPENCAT_WIFI_POLICY_UNSUPPORTED);

    config.wifi_station_enabled = 0U;
    config.wifi_access_point_enabled = 0U;
    config.version++;
    assert(opencat_wifi_policy_select(&config) == OPENCAT_WIFI_POLICY_INVALID);

    puts("OpenCAT Wi-Fi policy tests passed.");
    return 0;
}
