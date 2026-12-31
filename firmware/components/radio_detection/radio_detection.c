#include "radio_detection.h"

#include <string.h>

/* QMX product-string matching is stronger than its Kenwood-compatible TS-480 CAT ID. */
static const opencat_radio_profile_t profiles[] = {
    {"qmx", "QRP Labs", "QMX", "QMX", 0U, 0U, OPENCAT_RADIO_PROTOCOL_KENWOOD_ASCII},
    {"icom-ic7300", "Icom", "IC-7300", "IC-7300", 0U, 0U, OPENCAT_RADIO_PROTOCOL_ICOM_CIV},
};

const opencat_radio_profile_t *opencat_radio_profiles(size_t *count)
{
    if (count != NULL) {
        *count = sizeof(profiles) / sizeof(profiles[0]);
    }
    return profiles;
}

static bool contains_case_insensitive(const char *text, const char *needle)
{
    if (text == NULL || needle == NULL || needle[0] == '\0') {
        return false;
    }
    const size_t needle_length = strlen(needle);
    for (const char *start = text; *start != '\0'; ++start) {
        size_t index = 0;
        while (index < needle_length && start[index] != '\0') {
            char left = start[index];
            char right = needle[index];
            if (left >= 'A' && left <= 'Z') {
                left = (char)(left - 'A' + 'a');
            }
            if (right >= 'A' && right <= 'Z') {
                right = (char)(right - 'A' + 'a');
            }
            if (left != right) {
                break;
            }
            ++index;
        }
        if (index == needle_length) {
            return true;
        }
    }
    return false;
}

opencat_radio_detection_t opencat_radio_detect(const opencat_radio_observation_t *observation)
{
    opencat_radio_detection_t result = {0};
    if (observation == NULL) {
        return result;
    }

    const opencat_radio_profile_t *candidate = NULL;
    unsigned candidate_score = 0U;
    bool ambiguous = false;
    for (size_t index = 0; index < sizeof(profiles) / sizeof(profiles[0]); ++index) {
        const opencat_radio_profile_t *profile = &profiles[index];
        unsigned score = 0U;
        if (profile->usb_vendor_id != 0U && profile->usb_product_id != 0U &&
            observation->usb_vendor_id == profile->usb_vendor_id &&
            observation->usb_product_id == profile->usb_product_id) {
            score += 100U;
        }
        if (contains_case_insensitive(observation->usb_product, profile->usb_product_substring)) {
            score += 80U;
        }
        if (score > candidate_score) {
            candidate = profile;
            candidate_score = score;
            ambiguous = false;
        } else if (score != 0U && score == candidate_score) {
            ambiguous = true;
        }
    }

    /* CAT identifiers are not used to distinguish models: QMX intentionally identifies as TS-480. */
    if (candidate == NULL || ambiguous) {
        result.ambiguous = ambiguous;
        result.usb_serial_identity_only = observation->usb_vendor_id != 0U || observation->usb_product_id != 0U;
        return result;
    }
    result.profile = candidate;
    result.confidence = candidate_score >= 80U ? OPENCAT_DETECTION_HIGH : OPENCAT_DETECTION_MEDIUM;
    return result;
}

const char *opencat_detection_confidence_name(opencat_detection_confidence_t confidence)
{
    static const char *const names[] = {"none", "low", "medium", "high", "confirmed"};
    if ((unsigned)confidence >= sizeof(names) / sizeof(names[0])) {
        return "none";
    }
    return names[confidence];
}
