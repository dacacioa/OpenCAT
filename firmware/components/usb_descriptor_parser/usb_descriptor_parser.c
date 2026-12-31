#include "usb_descriptor_parser.h"

#define USB_DESCRIPTOR_TYPE_CONFIGURATION 0x02U
#define USB_DESCRIPTOR_TYPE_INTERFACE 0x04U
#define USB_DESCRIPTOR_TYPE_ENDPOINT 0x05U
#define USB_CLASS_COMMUNICATIONS 0x02U
#define USB_CLASS_CDC_DATA 0x0AU
#define USB_CONFIGURATION_DESCRIPTOR_MIN_LENGTH 9U
#define USB_INTERFACE_DESCRIPTOR_MIN_LENGTH 9U
#define USB_ENDPOINT_DESCRIPTOR_MIN_LENGTH 7U
#define USB_DESCRIPTOR_TYPE_STRING 0x03U

static uint16_t read_le16(const uint8_t *bytes)
{
    return (uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8U);
}

static void emit_interface(
    const uint8_t *descriptor,
    opencat_usb_descriptor_visitor_t visitor,
    void *context)
{
    if (visitor == NULL) {
        return;
    }
    const opencat_usb_descriptor_event_t event = {
        .kind = OPENCAT_USB_DESCRIPTOR_INTERFACE,
        .interface_number = descriptor[2],
        .alternate_setting = descriptor[3],
        .interface_class = descriptor[5],
        .interface_subclass = descriptor[6],
        .interface_protocol = descriptor[7],
    };
    visitor(&event, context);
}

static void emit_endpoint(
    const uint8_t *descriptor,
    opencat_usb_descriptor_visitor_t visitor,
    void *context)
{
    if (visitor == NULL) {
        return;
    }
    const opencat_usb_descriptor_event_t event = {
        .kind = OPENCAT_USB_DESCRIPTOR_ENDPOINT,
        .endpoint_address = descriptor[2],
        .endpoint_attributes = descriptor[3],
        .endpoint_max_packet_size = read_le16(&descriptor[4]),
        .endpoint_interval = descriptor[6],
    };
    visitor(&event, context);
}

opencat_usb_parse_result_t opencat_usb_parse_configuration(
    const uint8_t *descriptor_bytes,
    size_t descriptor_buffer_length,
    opencat_usb_descriptor_summary_t *summary,
    opencat_usb_descriptor_visitor_t visitor,
    void *visitor_context)
{
    if (descriptor_bytes == NULL || summary == NULL) {
        return OPENCAT_USB_PARSE_INVALID_ARGUMENT;
    }
    *summary = (opencat_usb_descriptor_summary_t){0};
    if (descriptor_buffer_length < USB_CONFIGURATION_DESCRIPTOR_MIN_LENGTH ||
        descriptor_bytes[0] < USB_CONFIGURATION_DESCRIPTOR_MIN_LENGTH ||
        descriptor_bytes[1] != USB_DESCRIPTOR_TYPE_CONFIGURATION) {
        return OPENCAT_USB_PARSE_MALFORMED;
    }

    const size_t total_length = read_le16(&descriptor_bytes[2]);
    if (total_length < descriptor_bytes[0] || total_length > descriptor_buffer_length) {
        return OPENCAT_USB_PARSE_MALFORMED;
    }

    bool seen_interfaces[UINT8_MAX + 1U] = {false};
    bool seen_cdc_communication[UINT8_MAX + 1U] = {false};
    bool seen_cdc_data[UINT8_MAX + 1U] = {false};
    size_t offset = descriptor_bytes[0];
    while (offset < total_length) {
        const size_t remaining = total_length - offset;
        const uint8_t *descriptor = &descriptor_bytes[offset];
        const size_t descriptor_length = descriptor[0];
        if (remaining < 2U || descriptor_length < 2U || descriptor_length > remaining) {
            return OPENCAT_USB_PARSE_MALFORMED;
        }

        if (descriptor[1] == USB_DESCRIPTOR_TYPE_INTERFACE) {
            if (descriptor_length < USB_INTERFACE_DESCRIPTOR_MIN_LENGTH ||
                summary->interface_count == UINT8_MAX) {
                return OPENCAT_USB_PARSE_MALFORMED;
            }
            summary->interface_count++;
            const uint8_t interface_number = descriptor[2];
            if (!seen_interfaces[interface_number]) {
                seen_interfaces[interface_number] = true;
                if (summary->unique_interface_count == UINT8_MAX) {
                    return OPENCAT_USB_PARSE_MALFORMED;
                }
                if (summary->unique_interface_count == 0U) {
                    summary->first_interface_number = interface_number;
                }
                summary->unique_interface_count++;
            }
            if (descriptor[5] == USB_CLASS_COMMUNICATIONS) {
                summary->cdc_communication_interface_count++;
                if (!seen_cdc_communication[interface_number]) {
                    seen_cdc_communication[interface_number] = true;
                    if (summary->unique_cdc_communication_interface_count == UINT8_MAX) {
                        return OPENCAT_USB_PARSE_MALFORMED;
                    }
                    if (summary->unique_cdc_communication_interface_count == 0U) {
                        summary->first_cdc_communication_interface = interface_number;
                    }
                    summary->unique_cdc_communication_interface_count++;
                }
            } else if (descriptor[5] == USB_CLASS_CDC_DATA) {
                summary->cdc_data_interface_count++;
                if (!seen_cdc_data[interface_number]) {
                    seen_cdc_data[interface_number] = true;
                    if (summary->unique_cdc_data_interface_count == UINT8_MAX) {
                        return OPENCAT_USB_PARSE_MALFORMED;
                    }
                    if (summary->unique_cdc_data_interface_count == 0U) {
                        summary->first_cdc_data_interface = interface_number;
                    }
                    summary->unique_cdc_data_interface_count++;
                }
            }
            emit_interface(descriptor, visitor, visitor_context);
        } else if (descriptor[1] == USB_DESCRIPTOR_TYPE_ENDPOINT) {
            if (descriptor_length < USB_ENDPOINT_DESCRIPTOR_MIN_LENGTH ||
                summary->endpoint_count == UINT8_MAX) {
                return OPENCAT_USB_PARSE_MALFORMED;
            }
            summary->endpoint_count++;
            emit_endpoint(descriptor, visitor, visitor_context);
        }
        offset += descriptor_length;
    }
    return offset == total_length ? OPENCAT_USB_PARSE_OK : OPENCAT_USB_PARSE_MALFORMED;
}

opencat_usb_parse_result_t opencat_usb_string_descriptor_to_ascii(
    const uint8_t *descriptor_bytes,
    size_t descriptor_buffer_length,
    char *destination,
    size_t destination_capacity)
{
    if (descriptor_bytes == NULL || destination == NULL || destination_capacity == 0U) {
        return OPENCAT_USB_PARSE_INVALID_ARGUMENT;
    }
    destination[0] = '\0';
    if (descriptor_buffer_length < 2U || descriptor_bytes[0] < 2U ||
        descriptor_bytes[0] > descriptor_buffer_length ||
        descriptor_bytes[1] != USB_DESCRIPTOR_TYPE_STRING ||
        ((descriptor_bytes[0] - 2U) % 2U) != 0U) {
        return OPENCAT_USB_PARSE_MALFORMED;
    }

    const size_t character_count = (descriptor_bytes[0] - 2U) / 2U;
    if (character_count >= destination_capacity) {
        return OPENCAT_USB_PARSE_MALFORMED;
    }
    for (size_t index = 0; index < character_count; ++index) {
        const uint16_t code_point = (uint16_t)descriptor_bytes[2U + index * 2U] |
                                    ((uint16_t)descriptor_bytes[3U + index * 2U] << 8U);
        destination[index] = code_point >= 0x20U && code_point <= 0x7eU ? (char)code_point : '?';
    }
    destination[character_count] = '\0';
    return OPENCAT_USB_PARSE_OK;
}
