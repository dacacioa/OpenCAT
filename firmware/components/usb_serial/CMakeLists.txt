idf_component_register(
    SRCS "usb_serial.c"
    INCLUDE_DIRS "include"
    REQUIRES usb_host_cdc_acm usb_host_cp210x_vcp usb_host_ftdi_vcp
)
