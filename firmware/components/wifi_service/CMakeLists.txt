idf_component_register(
    SRCS "wifi_policy.c" "wifi_service.c"
    INCLUDE_DIRS "include"
    REQUIRES config_server esp_wifi esp_event esp_netif mdns
)
