#include "opencat_config.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    opencat_config_t config;
    opencat_config_defaults(&config);
    assert(opencat_config_validate(&config));
    assert(config.tcp_port == 5000 && config.rigctld_port == 4532);

    config.wifi_station_enabled = true;
    assert(!opencat_config_validate(&config));
    strcpy(config.wifi_ssid, "OpenCAT lab");
    assert(opencat_config_validate(&config));

    config.wifi_station_enabled = false;
    config.wifi_access_point_enabled = true;
    strcpy(config.wifi_password, "short");
    assert(!opencat_config_validate(&config));
    strcpy(config.wifi_password, "long-enough");
    assert(opencat_config_validate(&config));

    config.tcp_port = config.rigctld_port;
    assert(!opencat_config_validate(&config));
    config.tcp_port = 5000;
    config.baud_rate = 0;
    assert(!opencat_config_validate(&config));

    char destination[8];
    assert(opencat_config_copy_text(destination, sizeof(destination), "safe"));
    assert(strcmp(destination, "safe") == 0);
    assert(!opencat_config_copy_text(destination, sizeof(destination), "too-long-value"));
    puts("OpenCAT config tests passed.");
    return 0;
}
