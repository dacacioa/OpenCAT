#pragma once

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    OPENCAT_USB_PARSE_OK = 0,
    OPENCAT_USB_PARSE_INVALID_ARGUMENT,
    OPENCAT_USB_PARSE_MALFORMED,
} opencat_usb_parse_result_t;

typedef enum {
    OPENCAT_USB_DESCRIPTOR_INTERFACE,
    OPENCAT_USB_DESCRIPTOR_ENDPOINT,
} opencat_usb_descriptor_kind_t;

typedef struct {
    opencat_usb_descriptor_kind_t kind;
    uint8_t interface_number;
    uint8_t alternate_setting;
    uint8_t interface_class;
    uint8_t interface_subclass;
    uint8_t interface_protocol;
    uint8_t endpoint_address;
    uint8_t endpoint_attributes;
    uint16_t endpoint_max_packet_size;
    uint8_t endpoint_interval;
} opencat_usb_descriptor_event_t;

typedef struct {
    uint8_t interface_count;
    uint8_t endpoint_count;
    uint8_t cdc_communication_interface_count;
    uint8_t cdc_data_interface_count;
    uint8_t unique_interface_count;
    uint8_t unique_cdc_communication_interface_count;
    uint8_t unique_cdc_data_interface_count;
    uint8_t first_interface_number;
    uint8_t first_cdc_communication_interface;
    uint8_t first_cdc_data_interface;
} opencat_usb_descriptor_summary_t;

typedef void (*opencat_usb_descriptor_visitor_t)(
    const opencat_usb_descriptor_event_t *event,
    void *context);

/* CDC class counts are descriptor indicators, not proof of driver support. */
opencat_usb_parse_result_t opencat_usb_parse_configuration(
    const uint8_t *descriptor_bytes,
    size_t descriptor_buffer_length,
    opencat_usb_descriptor_summary_t *summary,
    opencat_usb_descriptor_visitor_t visitor,
    void *visitor_context);

/* Convert a USB UTF-16LE string descriptor to printable ASCII for logs and profile matching. */
opencat_usb_parse_result_t opencat_usb_string_descriptor_to_ascii(
    const uint8_t *descriptor_bytes,
    size_t descriptor_buffer_length,
    char *destination,
    size_t destination_capacity);
