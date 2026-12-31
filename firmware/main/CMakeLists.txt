idf_component_register(SRCS "usb_diagnostics.c"
                       INCLUDE_DIRS "."
                       REQUIRES usb esp_driver_gpio)
