#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OPENCAT_CONFIG_SSID_CAPACITY 33U
#define OPENCAT_CONFIG_PASSWORD_CAPACITY 65U
#define OPENCAT_CONFIG_USERNAME_CAPACITY 33U
#define OPENCAT_CONFIG_PROFILE_CAPACITY 24U
#define OPENCAT_CONFIG_AUTH_VALUE_MAX 140U
#define OPENCAT_CONFIG_HTTP_BODY_MAX 768U

typedef enum {
    OPENCAT_CONFIG_USB_DRIVER_AUTO = 0,
    OPENCAT_CONFIG_USB_DRIVER_CDC_ACM = 1,
    OPENCAT_CONFIG_USB_DRIVER_CP210X = 2,
    OPENCAT_CONFIG_USB_DRIVER_FTDI = 3,
    OPENCAT_CONFIG_USB_DRIVER_CH34X = 4,
} opencat_config_usb_driver_t;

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
    uint8_t raw_tcp_enabled;
    uint8_t rigctld_enabled;
    uint8_t mdns_enabled;
} opencat_config_t;

void opencat_config_defaults(opencat_config_t *config);
bool opencat_config_validate(const opencat_config_t *config);
bool opencat_config_copy_text(char *destination, size_t capacity, const char *source);
bool opencat_config_authorization_valid(const char *header, const char *username,
                                        const char *password);
bool opencat_config_number_valid(double value, uint32_t minimum, uint32_t maximum);
bool opencat_config_body_length_valid(size_t length);
bool opencat_config_blob_valid(const void *blob, size_t length);
bool opencat_config_migrate_v3(const void *blob, size_t length, opencat_config_t *config);
