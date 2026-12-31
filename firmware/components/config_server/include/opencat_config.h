#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OPENCAT_CONFIG_SSID_CAPACITY 33U
#define OPENCAT_CONFIG_PASSWORD_CAPACITY 65U
#define OPENCAT_CONFIG_PROFILE_CAPACITY 24U
#define OPENCAT_CONFIG_AUTH_TOKEN_MAX 120U
#define OPENCAT_CONFIG_HTTP_BODY_MAX 768U

typedef struct {
    uint32_t version;
    char wifi_ssid[OPENCAT_CONFIG_SSID_CAPACITY];
    char wifi_password[OPENCAT_CONFIG_PASSWORD_CAPACITY];
    char radio_profile[OPENCAT_CONFIG_PROFILE_CAPACITY];
    uint32_t baud_rate;
    uint16_t tcp_port;
    uint16_t rigctld_port;
    uint8_t wifi_station_enabled;
    uint8_t wifi_access_point_enabled;
} opencat_config_t;

void opencat_config_defaults(opencat_config_t *config);
bool opencat_config_validate(const opencat_config_t *config);
bool opencat_config_copy_text(char *destination, size_t capacity, const char *source);
bool opencat_config_authorization_valid(const char *header, const char *token);
bool opencat_config_number_valid(double value, uint32_t minimum, uint32_t maximum);
bool opencat_config_body_length_valid(size_t length);
bool opencat_config_blob_valid(const void *blob, size_t length);
