if(CONFIG_OPENCAT_APP_BRIDGE)
    idf_component_register(SRCS "opencat_bridge_app.c"
                           INCLUDE_DIRS "."
                           REQUIRES usb usb_serial cat_router radio_detection cat_tcp_service rigctld_backend ble_nus config_server wifi_service debug_log esp_timer esp_app_format)
else()
    idf_component_register(SRCS "usb_diagnostics.c"
                           INCLUDE_DIRS "."
                           REQUIRES usb usb_descriptor_parser usb_serial cat_router radio_detection cat_tcp_service rigctld_backend ble_nus config_server wifi_service debug_log esp_app_format)
endif()
