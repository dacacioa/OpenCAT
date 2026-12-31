idf_component_register(SRCS "usb_diagnostics.c"
                       INCLUDE_DIRS "."
                       REQUIRES usb usb_descriptor_parser usb_serial cat_tcp_service ble_nus config_server)
