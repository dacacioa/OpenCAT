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
    assert(config.raw_tcp_enabled == 0U);
    assert(config.rigctld_enabled == 0U);
    assert(config.mdns_enabled == 0U);
    assert(config.tcp_port == 5000 && config.rigctld_port == 4532);
    assert(config.usb_driver == OPENCAT_CONFIG_USB_DRIVER_AUTO);
    assert(config.data_bits == 8U && config.stop_bits == 1U && config.parity == 0U);
    assert(strcmp(config.web_username, "OpenCat") == 0);
    assert(strcmp(config.web_password, "OpenCat") == 0);

    strcpy(config.web_username, "bad:name");
    assert(!opencat_config_validate(&config));

    opencat_config_defaults(&config);
    config.raw_tcp_enabled = 1U;
    assert(!opencat_config_validate(&config));
    config.wifi_access_point_enabled = 1U;
    assert(opencat_config_validate(&config));
    config.mdns_enabled = 2U;
    assert(!opencat_config_validate(&config));
    opencat_config_defaults(&config);

    config.usb_vendor_id = 0x10C4U;
    assert(!opencat_config_validate(&config));
    config.usb_product_id = 0xEA60U;
    assert(opencat_config_validate(&config));
    config.usb_interface = 16U;
    assert(!opencat_config_validate(&config));
    config.usb_interface = 0U;
    config.usb_driver = OPENCAT_CONFIG_USB_DRIVER_CH34X + 1U;
    assert(!opencat_config_validate(&config));
    opencat_config_defaults(&config);
    strcpy(config.radio_profile, "unregistered-radio");
    assert(!opencat_config_validate(&config));
    opencat_config_defaults(&config);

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

    assert(opencat_config_authorization_valid("Basic T3BlbkNhdDpPcGVuQ2F0", "OpenCat", "OpenCat"));
    assert(!opencat_config_authorization_valid("basic T3BlbkNhdDpPcGVuQ2F0", "OpenCat", "OpenCat"));
    assert(!opencat_config_authorization_valid("Basic T3BlbkNhdDpPcGVuQ2F0 ", "OpenCat", "OpenCat"));
    assert(!opencat_config_authorization_valid("Basic T3BlbkNhdDpPcGVuQ2F0", "OpenCat", "wrong"));
    assert(!opencat_config_authorization_valid("Basic T3BlbkNhdDpPcGVuQ2F0", "", "OpenCat"));
    assert(!opencat_config_authorization_valid("Basic T3BlbkNhdDpPcGVuQ2F0", "OpenCat", NULL));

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
