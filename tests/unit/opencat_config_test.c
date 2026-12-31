#include "opencat_config.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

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
} legacy_config_v3_t;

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
    strcpy(config.wifi_ssid, "FieldNetwork");
    strcpy(config.wifi_password, "FieldPassword");
    config.wifi_station_enabled = 1U;
    legacy_config_v3_t legacy = {
        .version = 3U,
        .baud_rate = config.baud_rate,
        .tcp_port = config.tcp_port,
        .rigctld_port = config.rigctld_port,
        .data_bits = config.data_bits,
        .stop_bits = config.stop_bits,
        .wifi_station_enabled = config.wifi_station_enabled,
    };
    strcpy(legacy.wifi_ssid, config.wifi_ssid);
    strcpy(legacy.wifi_password, config.wifi_password);
    strcpy(legacy.web_username, config.web_username);
    strcpy(legacy.web_password, config.web_password);
    strcpy(legacy.radio_profile, config.radio_profile);
    opencat_config_t migrated;
    assert(opencat_config_migrate_v3(&legacy, sizeof(legacy), &migrated));
    assert(migrated.version == 4U);
    assert(strcmp(migrated.wifi_ssid, "FieldNetwork") == 0);
    assert(migrated.raw_tcp_enabled == 0U);
    assert(migrated.rigctld_enabled == 0U);
    assert(migrated.mdns_enabled == 0U);
    assert(!opencat_config_migrate_v3(&legacy, sizeof(legacy) - 1U, &migrated));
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
