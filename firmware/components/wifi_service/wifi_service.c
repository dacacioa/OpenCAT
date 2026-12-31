#include "wifi_service.h"

#include <string.h>

#include "esp_log.h"
#include "esp_netif_ip_addr.h"
#include "esp_wifi.h"
#include "mdns.h"

static const char *TAG = "opencat_wifi";

static void ip_event_handler(void *argument, esp_event_base_t event_base,
                             int32_t event_id, void *event_data)
{
    (void)argument;
    if (event_base != IP_EVENT || event_id != IP_EVENT_STA_GOT_IP || event_data == NULL) {
        return;
    }
    const ip_event_got_ip_t *event = event_data;
    ESP_LOGI(TAG, "Station configuration page address: http://" IPSTR "/", IP2STR(&event->ip_info.ip));
}

static void wifi_event_handler(void *argument, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    (void)event_data;
    opencat_wifi_service_t *service = argument;
    if (event_base != WIFI_EVENT || service == NULL ||
        !atomic_load_explicit(&service->started, memory_order_acquire)) {
        return;
    }
    if (event_id == WIFI_EVENT_STA_START) {
        esp_err_t error = esp_wifi_connect();
        if (error != ESP_OK) {
            ESP_LOGW(TAG, "Station connection request failed: %s", esp_err_to_name(error));
        }
    } else if (event_id == WIFI_EVENT_STA_CONNECTED) {
        service->reconnect_attempts = 0U;
    } else if (event_id == WIFI_EVENT_STA_DISCONNECTED &&
               service->policy == OPENCAT_WIFI_POLICY_STATION) {
        if (service->reconnect_attempts < OPENCAT_WIFI_RECONNECT_LIMIT) {
            service->reconnect_attempts++;
            esp_err_t error = esp_wifi_connect();
            if (error != ESP_OK) {
                ESP_LOGW(TAG, "Station reconnect request failed: %s", esp_err_to_name(error));
            }
        } else {
            ESP_LOGW(TAG, "Station reconnect limit reached; restart Wi-Fi to retry");
        }
    }
}

static esp_err_t release_resources(opencat_wifi_service_t *service)
{
    esp_err_t result = ESP_OK;
    atomic_store_explicit(&service->started, false, memory_order_release);
    if (service->mdns_started) {
        mdns_free();
        service->mdns_started = false;
    }
    if (service->wifi_started) {
        result = esp_wifi_stop();
        if (result == ESP_OK) {
            service->wifi_started = false;
        }
    }
    if (service->ip_handler_registered) {
        esp_err_t error = esp_event_handler_instance_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                                 service->ip_event_instance);
        if (result == ESP_OK && error != ESP_OK) {
            result = error;
        }
        service->ip_handler_registered = false;
    }
    if (service->wifi_handler_registered) {
        esp_err_t error = esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                                 service->wifi_event_instance);
        if (result == ESP_OK && error != ESP_OK) {
            result = error;
        }
        service->wifi_handler_registered = false;
    }
    if (service->owns_wifi) {
        esp_err_t error = esp_wifi_deinit();
        if (result == ESP_OK && error != ESP_OK) {
            result = error;
        }
        service->owns_wifi = false;
    }
    if (service->owns_netif && service->netif != NULL) {
        esp_netif_destroy_default_wifi(service->netif);
        service->netif = NULL;
        service->owns_netif = false;
    }
    service->started = false;
    service->initialized = false;
    return result;
}

esp_err_t opencat_wifi_service_start(opencat_wifi_service_t *service,
                                     const opencat_config_t *config)
{
    if (service == NULL || !opencat_config_validate(config)) {
        return ESP_ERR_INVALID_ARG;
    }
    if (service->initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    opencat_wifi_policy_t policy = opencat_wifi_policy_select(config);
    if (policy == OPENCAT_WIFI_POLICY_INVALID) {
        return ESP_ERR_INVALID_ARG;
    }
    if (policy == OPENCAT_WIFI_POLICY_UNSUPPORTED) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    memset(service, 0, sizeof(*service));
    atomic_init(&service->started, false);
    service->policy = policy;
    service->initialized = true;
    if (policy == OPENCAT_WIFI_POLICY_DISABLED) {
        return ESP_OK;
    }

    esp_err_t error = esp_netif_init();
    if (error != ESP_OK && error != ESP_ERR_INVALID_STATE) {
        goto fail;
    }
    error = esp_event_loop_create_default();
    if (error != ESP_OK && error != ESP_ERR_INVALID_STATE) {
        goto fail;
    }

    if (policy == OPENCAT_WIFI_POLICY_STATION) {
        service->netif = esp_netif_create_default_wifi_sta();
    } else {
        service->netif = esp_netif_create_default_wifi_ap();
    }
    if (service->netif == NULL) {
        error = ESP_ERR_NO_MEM;
        goto fail;
    }
    service->owns_netif = true;

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    error = esp_wifi_init(&init_config);
    if (error != ESP_OK) {
        goto fail;
    }
    service->owns_wifi = true;
    error = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (error != ESP_OK) {
        goto fail;
    }

    error = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                 wifi_event_handler, service,
                                                 &service->wifi_event_instance);
    if (error != ESP_OK) {
        goto fail;
    }
    service->wifi_handler_registered = true;

    if (policy == OPENCAT_WIFI_POLICY_STATION) {
        error = esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                     ip_event_handler, service,
                                                     &service->ip_event_instance);
        if (error != ESP_OK) {
            goto fail;
        }
        service->ip_handler_registered = true;
    }

    wifi_config_t wifi_config = {0};
    if (policy == OPENCAT_WIFI_POLICY_STATION) {
        memcpy(wifi_config.sta.ssid, config->wifi_ssid, strnlen(config->wifi_ssid, sizeof(config->wifi_ssid)));
        memcpy(wifi_config.sta.password, config->wifi_password,
               strnlen(config->wifi_password, sizeof(config->wifi_password)));
        error = esp_wifi_set_mode(WIFI_MODE_STA);
        if (error == ESP_OK) {
            error = esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
        }
    } else {
        size_t ssid_length = strnlen(config->wifi_ssid, sizeof(config->wifi_ssid));
        memcpy(wifi_config.ap.ssid, config->wifi_ssid, ssid_length);
        wifi_config.ap.ssid_len = (uint8_t)ssid_length;
        memcpy(wifi_config.ap.password, config->wifi_password,
               strnlen(config->wifi_password, sizeof(config->wifi_password)));
        wifi_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
        wifi_config.ap.max_connection = 2U;
        wifi_config.ap.channel = 1U;
        error = esp_wifi_set_mode(WIFI_MODE_AP);
        if (error == ESP_OK) {
            error = esp_wifi_set_config(WIFI_IF_AP, &wifi_config);
        }
    }
    if (error != ESP_OK) {
        goto fail;
    }

    atomic_store_explicit(&service->started, true, memory_order_release);
    error = esp_wifi_start();
    if (error != ESP_OK) {
        atomic_store_explicit(&service->started, false, memory_order_release);
        goto fail;
    }
    service->wifi_started = true;
    if (config->mdns_enabled != 0U) {
        error = mdns_init();
        if (error != ESP_OK) {
            goto fail;
        }
        service->mdns_started = true;
        error = mdns_hostname_set("opencat");
        if (error == ESP_OK) {
            error = mdns_instance_name_set("OpenCAT CAT Bridge");
        }
        if (error == ESP_OK) {
            error = mdns_service_add("OpenCAT configuration", "_http", "_tcp", 80U, NULL, 0U);
        }
        if (error == ESP_OK && config->raw_tcp_enabled != 0U) {
            error = mdns_service_add("OpenCAT raw CAT", "_cat", "_tcp", config->tcp_port, NULL, 0U);
        }
        if (error == ESP_OK && config->rigctld_enabled != 0U) {
            error = mdns_service_add("OpenCAT rigctld", "_rigctld", "_tcp",
                                     config->rigctld_port, NULL, 0U);
        }
        if (error != ESP_OK) {
            goto fail;
        }
        ESP_LOGI(TAG, "mDNS discovery enabled: opencat.local");
    }
    ESP_LOGI(TAG, "Wi-Fi service started in %s mode",
             policy == OPENCAT_WIFI_POLICY_STATION ? "station" : "access point");
    if (policy == OPENCAT_WIFI_POLICY_ACCESS_POINT) {
        ESP_LOGI(TAG, "Configuration page address: http://192.168.4.1/");
    }
    return ESP_OK;

fail:
    (void)release_resources(service);
    return error;
}

esp_err_t opencat_wifi_service_stop(opencat_wifi_service_t *service)
{
    if (service == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!service->initialized) {
        return ESP_OK;
    }
    return release_resources(service);
}
