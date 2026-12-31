#include "radio_detection.h"

#include <assert.h>
#include <string.h>

int main(void)
{
    size_t count = 0;
    const opencat_radio_profile_t *profiles = opencat_radio_profiles(&count);
    assert(profiles != NULL && count == 2U);

    const opencat_radio_observation_t qmx = {
        .usb_product = "QRP Labs QMX transceiver",
        .cat_identification = "IF;TS-480-compatible",
    };
    opencat_radio_detection_t detection = opencat_radio_detect(&qmx);
    assert(detection.profile != NULL);
    assert(strcmp(detection.profile->profile_id, "qmx") == 0);
    assert(detection.confidence == OPENCAT_DETECTION_HIGH);
    assert(detection.profile->protocol == OPENCAT_RADIO_PROTOCOL_KENWOOD_ASCII);

    const opencat_radio_observation_t same_manufacturer_other_radio = {
        .usb_manufacturer = "QRP Labs",
        .usb_product = "QDX transceiver",
    };
    detection = opencat_radio_detect(&same_manufacturer_other_radio);
    assert(detection.profile == NULL);
    assert(detection.confidence == OPENCAT_DETECTION_NONE);

    const opencat_radio_observation_t chipset_only = {
        .usb_vendor_id = 0x10c4,
        .usb_product_id = 0xea60,
        .usb_manufacturer = "Silicon Labs",
    };
    detection = opencat_radio_detect(&chipset_only);
    assert(detection.profile == NULL);
    assert(detection.usb_serial_identity_only);
    assert(!detection.ambiguous);

    const opencat_radio_observation_t unknown = {
        .usb_product = "USB Serial Device",
        .cat_identification = "TS-480",
    };
    detection = opencat_radio_detect(&unknown);
    assert(detection.profile == NULL);
    assert(detection.confidence == OPENCAT_DETECTION_NONE);

    assert(strcmp(opencat_detection_confidence_name(OPENCAT_DETECTION_HIGH), "high") == 0);
    assert(strcmp(opencat_detection_confidence_name((opencat_detection_confidence_t)99), "none") == 0);
    return 0;
}
