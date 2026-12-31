idf_component_register(
    SRCS "opencat_config.c" "config_server.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_http_server nvs_flash json debug_log
)
