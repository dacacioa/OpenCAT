#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "opencat_config.h"

typedef enum {
    OPENCAT_WIFI_POLICY_DISABLED = 0,
    OPENCAT_WIFI_POLICY_STATION,
    OPENCAT_WIFI_POLICY_ACCESS_POINT,
    OPENCAT_WIFI_POLICY_UNSUPPORTED,
    OPENCAT_WIFI_POLICY_INVALID,
} opencat_wifi_policy_t;

opencat_wifi_policy_t opencat_wifi_policy_select(const opencat_config_t *config);

