idf_component_register(
    SRCS "usb_serial.c" "usb_serial_id.c"
    INCLUDE_DIRS "include"
    REQUIRES usb_descriptor_parser usb_host_cdc_acm usb_host_cp210x_vcp usb_host_ftdi_vcp usb_host_ch34x_vcp
)
