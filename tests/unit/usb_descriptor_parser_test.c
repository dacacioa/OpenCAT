#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "usb_descriptor_parser.h"

typedef struct {
    size_t interfaces;
    size_t endpoints;
    uint8_t last_interface_number;
    uint8_t last_endpoint_address;
    uint16_t last_endpoint_packet_size;
} visitor_capture_t;

static void capture_event(const opencat_usb_descriptor_event_t *event, void *context)
{
    visitor_capture_t *capture = context;
    if (event->kind == OPENCAT_USB_DESCRIPTOR_INTERFACE) {
        capture->interfaces++;
        capture->last_interface_number = event->interface_number;
    } else if (event->kind == OPENCAT_USB_DESCRIPTOR_ENDPOINT) {
        capture->endpoints++;
        capture->last_endpoint_address = event->endpoint_address;
        capture->last_endpoint_packet_size = event->endpoint_max_packet_size;
    }
}

static void set_total_length(uint8_t *descriptor, uint16_t total_length)
{
    descriptor[2] = (uint8_t)(total_length & 0xFFU);
    descriptor[3] = (uint8_t)(total_length >> 8U);
}

static void test_valid_cdc_configuration(void)
{
    uint8_t descriptor[] = {
        9, 2, 48, 0, 2, 1, 0, 0x80, 50,
        9, 4, 0, 0, 1, 2, 2, 1, 0,
        7, 5, 0x83, 3, 8, 0, 10,
        9, 4, 1, 0, 2, 0x0A, 0, 0, 0,
        7, 5, 0x02, 2, 64, 0, 0,
        7, 5, 0x81, 2, 64, 0, 0,
    };
    opencat_usb_descriptor_summary_t summary;
    visitor_capture_t capture = {0};
    const opencat_usb_parse_result_t result = opencat_usb_parse_configuration(
        descriptor, sizeof(descriptor), &summary, capture_event, &capture);

    assert(result == OPENCAT_USB_PARSE_OK);
    assert(summary.interface_count == 2);
    assert(summary.endpoint_count == 3);
    assert(summary.cdc_communication_interface_count == 1);
    assert(summary.cdc_data_interface_count == 1);
    assert(summary.unique_interface_count == 2);
    assert(summary.unique_cdc_communication_interface_count == 1);
    assert(summary.unique_cdc_data_interface_count == 1);
    assert(summary.first_interface_number == 0);
    assert(summary.first_cdc_communication_interface == 0);
    assert(summary.first_cdc_data_interface == 1);
    assert(capture.interfaces == 2);
    assert(capture.endpoints == 3);
    assert(capture.last_interface_number == 1);
    assert(capture.last_endpoint_address == 0x81);
    assert(capture.last_endpoint_packet_size == 64);
}

static void test_composite_and_unknown_descriptors(void)
{
    uint8_t descriptor[] = {
        9, 2, 20, 0, 1, 1, 0, 0x80, 25,
        2, 0x24,
        9, 4, 4, 0, 0, 0xFF, 0, 0, 0,
    };
    opencat_usb_descriptor_summary_t summary;
    assert(opencat_usb_parse_configuration(
               descriptor, sizeof(descriptor), &summary, NULL, NULL) == OPENCAT_USB_PARSE_OK);
    assert(summary.interface_count == 1);
    assert(summary.endpoint_count == 0);
    assert(summary.cdc_communication_interface_count == 0);
    assert(summary.cdc_data_interface_count == 0);
}

static void expect_malformed(uint8_t *descriptor, size_t buffer_length)
{
    opencat_usb_descriptor_summary_t summary;
    assert(opencat_usb_parse_configuration(
               descriptor, buffer_length, &summary, NULL, NULL) == OPENCAT_USB_PARSE_MALFORMED);
}

static void test_malformed_descriptors(void)
{
    uint8_t descriptor[] = {9, 2, 9, 0, 0, 1, 0, 0x80, 50};
    expect_malformed(descriptor, 8);

    descriptor[0] = 8;
    expect_malformed(descriptor, sizeof(descriptor));
    descriptor[0] = 9;
    descriptor[1] = 1;
    expect_malformed(descriptor, sizeof(descriptor));

    descriptor[1] = 2;
    set_total_length(descriptor, 10);
    expect_malformed(descriptor, sizeof(descriptor));
    set_total_length(descriptor, 8);
    expect_malformed(descriptor, sizeof(descriptor));

    uint8_t zero_length[] = {9, 2, 11, 0, 0, 1, 0, 0x80, 50, 0, 0};
    expect_malformed(zero_length, sizeof(zero_length));

    uint8_t overrun[] = {9, 2, 11, 0, 0, 1, 0, 0x80, 50, 3, 0x24};
    expect_malformed(overrun, sizeof(overrun));

    uint8_t short_interface[] = {9, 2, 17, 0, 1, 1, 0, 0x80, 50, 8, 4, 0, 0, 0, 2, 2, 1};
    expect_malformed(short_interface, sizeof(short_interface));

    uint8_t short_endpoint[] = {9, 2, 15, 0, 0, 1, 0, 0x80, 50, 6, 5, 0x81, 2, 64, 0};
    expect_malformed(short_endpoint, sizeof(short_endpoint));

    uint8_t trailing_byte[] = {9, 2, 11, 0, 0, 1, 0, 0x80, 50, 1, 0};
    expect_malformed(trailing_byte, sizeof(trailing_byte));
}

static void test_invalid_arguments(void)
{
    uint8_t descriptor[] = {9, 2, 9, 0, 0, 1, 0, 0x80, 50};
    opencat_usb_descriptor_summary_t summary;
    assert(opencat_usb_parse_configuration(NULL, sizeof(descriptor), &summary, NULL, NULL) ==
           OPENCAT_USB_PARSE_INVALID_ARGUMENT);
    assert(opencat_usb_parse_configuration(descriptor, sizeof(descriptor), NULL, NULL, NULL) ==
           OPENCAT_USB_PARSE_INVALID_ARGUMENT);
}

static void test_string_descriptor_conversion(void)
{
    const uint8_t product[] = {16, 3, 'Q', 0, 'R', 0, 'P', 0, ' ', 0, 'Q', 0, 'M', 0, 'X', 0};
    char text[32];
    assert(opencat_usb_string_descriptor_to_ascii(product, sizeof(product), text, sizeof(text)) ==
           OPENCAT_USB_PARSE_OK);
    assert(strcmp(text, "QRP QMX") == 0);

    const uint8_t non_ascii[] = {6, 3, 'A', 0, 0xE9, 0};
    assert(opencat_usb_string_descriptor_to_ascii(non_ascii, sizeof(non_ascii), text, sizeof(text)) ==
           OPENCAT_USB_PARSE_OK);
    assert(strcmp(text, "A?") == 0);

    const uint8_t odd_length[] = {5, 3, 'A', 0, 'B'};
    assert(opencat_usb_string_descriptor_to_ascii(odd_length, sizeof(odd_length), text, sizeof(text)) ==
           OPENCAT_USB_PARSE_MALFORMED);
    const uint8_t wrong_type[] = {4, 2, 'A', 0};
    assert(opencat_usb_string_descriptor_to_ascii(wrong_type, sizeof(wrong_type), text, sizeof(text)) ==
           OPENCAT_USB_PARSE_MALFORMED);
    const uint8_t too_long[] = {6, 3, 'A', 0, 'B', 0};
    assert(opencat_usb_string_descriptor_to_ascii(too_long, sizeof(too_long), text, 2) ==
           OPENCAT_USB_PARSE_MALFORMED);

    const uint8_t zero_length[] = {0, 3};
    memset(text, 'x', sizeof(text));
    assert(opencat_usb_string_descriptor_to_ascii(zero_length, sizeof(zero_length), text, sizeof(text)) ==
           OPENCAT_USB_PARSE_MALFORMED);
    assert(text[0] == '\0');

    const uint8_t one_byte_length[] = {1, 3};
    assert(opencat_usb_string_descriptor_to_ascii(one_byte_length, sizeof(one_byte_length), text, sizeof(text)) ==
           OPENCAT_USB_PARSE_MALFORMED);
    assert(text[0] == '\0');

    /* A hostile bLength must never make the parser read past the supplied byte span. */
    const uint8_t truncated[] = {8, 3, 'Q', 0};
    assert(opencat_usb_string_descriptor_to_ascii(truncated, sizeof(truncated), text, sizeof(text)) ==
           OPENCAT_USB_PARSE_MALFORMED);
    assert(text[0] == '\0');
}

int main(void)
{
    test_valid_cdc_configuration();
    test_composite_and_unknown_descriptors();
    test_malformed_descriptors();
    test_invalid_arguments();
    test_string_descriptor_conversion();
    puts("USB descriptor parser tests passed.");
    return 0;
}
