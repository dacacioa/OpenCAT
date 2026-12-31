#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OPENCAT_RADIO_NAME_CAPACITY 32U
#define OPENCAT_RADIO_PROFILE_CAPACITY 16U

typedef enum {
    OPENCAT_RADIO_PROTOCOL_UNKNOWN = 0,
    OPENCAT_RADIO_PROTOCOL_KENWOOD_ASCII,
    OPENCAT_RADIO_PROTOCOL_ICOM_CIV,
} opencat_radio_protocol_t;

typedef enum {
    OPENCAT_DETECTION_NONE = 0,
    OPENCAT_DETECTION_LOW,
    OPENCAT_DETECTION_MEDIUM,
    OPENCAT_DETECTION_HIGH,
    OPENCAT_DETECTION_CONFIRMED,
} opencat_detection_confidence_t;

typedef struct {
    const char *profile_id;
    const char *manufacturer;
    const char *model;
    const char *usb_product_substring;
    uint16_t usb_vendor_id;
    uint16_t usb_product_id;
    opencat_radio_protocol_t protocol;
} opencat_radio_profile_t;

typedef struct {
    uint16_t usb_vendor_id;
    uint16_t usb_product_id;
    const char *usb_manufacturer;
    const char *usb_product;
    const char *cat_identification;
} opencat_radio_observation_t;

typedef struct {
    const opencat_radio_profile_t *profile;
    opencat_detection_confidence_t confidence;
    bool ambiguous;
    bool usb_serial_identity_only;
} opencat_radio_detection_t;

/* Returns a read-only built-in registry; it never sends a protocol probe. */
const opencat_radio_profile_t *opencat_radio_profiles(size_t *count);
/* Detects only from evidence already supplied by passive enumeration or a caller-approved safe query. */
opencat_radio_detection_t opencat_radio_detect(const opencat_radio_observation_t *observation);
const char *opencat_detection_confidence_name(opencat_detection_confidence_t confidence);

