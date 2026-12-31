#include "opencat_config.h"

#include <assert.h>
#include <math.h>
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

    assert(opencat_config_authorization_valid("Bearer secret", "secret"));
    assert(!opencat_config_authorization_valid("bearer secret", "secret"));
    assert(!opencat_config_authorization_valid("Bearer secret ", "secret"));
    assert(!opencat_config_authorization_valid("Basic secret", "secret"));
    assert(!opencat_config_authorization_valid("Bearer secret", "different"));
    assert(!opencat_config_authorization_valid("Bearer secret", ""));
    assert(!opencat_config_authorization_valid("Bearer secret", NULL));

    assert(opencat_config_number_valid(5000.0, 1, 65535));
    assert(!opencat_config_number_valid(65537.0, 1, 65535));
    assert(!opencat_config_number_valid(5000.5, 1, 65535));
    assert(!opencat_config_number_valid(-1.0, 1, 65535));
    assert(!opencat_config_number_valid(NAN, 1, 65535));
    assert(opencat_config_body_length_valid(1));
    assert(opencat_config_body_length_valid(OPENCAT_CONFIG_HTTP_BODY_MAX));
    assert(!opencat_config_body_length_valid(0));
    assert(!opencat_config_body_length_valid(OPENCAT_CONFIG_HTTP_BODY_MAX + 1U));

    opencat_config_defaults(&config);
    assert(opencat_config_blob_valid(&config, sizeof(config)));
    assert(!opencat_config_blob_valid(&config, sizeof(config) - 1U));
    assert(!opencat_config_blob_valid(NULL, sizeof(config)));
    config.version = 0;
    assert(!opencat_config_blob_valid(&config, sizeof(config)));
    opencat_config_defaults(&config);
    config.wifi_station_enabled = 0xFFU;
    assert(!opencat_config_blob_valid(&config, sizeof(config)));
    puts("OpenCAT config tests passed.");
    return 0;
}
