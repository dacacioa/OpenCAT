#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "icom_civ_rigctld.h"
#include "icom_civ_router_transaction.h"
#include "qmx_rigctld.h"
#include "cat_router_transaction.h"

typedef struct {
    const uint8_t *reply;
    size_t reply_length;
    uint8_t expected_command;
    uint32_t expected_timeout;
    int result;
    unsigned calls;
} civ_fixture_t;

static int fake_transaction(const uint8_t *request, size_t request_length,
                            uint8_t *response, size_t response_capacity,
                            size_t *response_length, uint32_t timeout_ms, void *opaque)
{
    civ_fixture_t *fixture = opaque;
    const uint8_t expected[] = {
        0xFEU, 0xFEU, OPENCAT_ICOM_CIV_DEFAULT_RADIO_ADDRESS,
        OPENCAT_ICOM_CIV_DEFAULT_CONTROLLER_ADDRESS,
        fixture->expected_command, 0xFDU,
    };
    assert(request_length == sizeof(expected));
    assert(memcmp(request, expected, sizeof(expected)) == 0);
    assert(timeout_ms == fixture->expected_timeout);
    fixture->calls++;
    if (fixture->result != 0) {
        return fixture->result;
    }
    assert(fixture->reply_length <= response_capacity);
    memcpy(response, fixture->reply, fixture->reply_length);
    *response_length = fixture->reply_length;
    return 0;
}

static int invoke(const char *command, civ_fixture_t *fixture, char *response, size_t capacity)
{
    opencat_icom_civ_rigctld_context_t context = {
        .transact = fake_transaction,
        .transaction_context = fixture,
        .radio_address = OPENCAT_ICOM_CIV_DEFAULT_RADIO_ADDRESS,
        .controller_address = OPENCAT_ICOM_CIV_DEFAULT_CONTROLLER_ADDRESS,
        .timeout_ms = fixture->expected_timeout,
    };
    return opencat_icom_civ_rigctld_query(command, response, capacity, &context);
}

static void test_frequency_and_mode_queries_preserve_zero_bytes(void)
{
    static const uint8_t frequency_reply[] = {
        0xFEU, 0xFEU, 0xE0U, 0x94U, 0x03U, 0x00U, 0x40U,
        0x07U, 0x14U, 0x00U, 0xFDU,
    };
    static const uint8_t mode_reply[] = {
        0xFEU, 0xFEU, 0xE0U, 0x94U, 0x04U, 0x04U, 0x01U, 0xFDU,
    };
    civ_fixture_t fixture = {
        .reply = frequency_reply,
        .reply_length = sizeof(frequency_reply),
        .expected_command = 0x03U,
        .expected_timeout = 250U,
    };
    char response[64];
    int length = invoke("f", &fixture, response, sizeof(response));
    assert(length > 0 && strcmp(response, "14074000\nVFOA\n") == 0);

    fixture.reply = mode_reply;
    fixture.reply_length = sizeof(mode_reply);
    fixture.expected_command = 0x04U;
    length = invoke("\\get_mode", &fixture, response, sizeof(response));
    assert(length > 0 && strcmp(response, "RTTY\n0\n") == 0);
    assert(fixture.calls == 2U);
}

static void test_wrong_address_bad_bcd_and_timeout(void)
{
    static const uint8_t wrong_address[] = {
        0xFEU, 0xFEU, 0xE1U, 0x94U, 0x03U, 0x00U, 0x40U,
        0x07U, 0x14U, 0x00U, 0xFDU,
    };
    static const uint8_t bad_bcd[] = {
        0xFEU, 0xFEU, 0xE0U, 0x94U, 0x03U, 0x00U, 0x4AU,
        0x07U, 0x14U, 0x00U, 0xFDU,
    };
    civ_fixture_t fixture = {
        .reply = wrong_address,
        .reply_length = sizeof(wrong_address),
        .expected_command = 0x03U,
        .expected_timeout = OPENCAT_ICOM_CIV_RIGCTLD_TIMEOUT_MS,
    };
    char response[32];
    int length = invoke("f", &fixture, response, sizeof(response));
    assert(length > 0 && strcmp(response, "RPRT -1\n") == 0);

    fixture.reply = bad_bcd;
    fixture.reply_length = sizeof(bad_bcd);
    length = invoke("f", &fixture, response, sizeof(response));
    assert(length > 0 && strcmp(response, "RPRT -1\n") == 0);

    fixture.result = -1;
    length = invoke("f", &fixture, response, sizeof(response));
    assert(length < 0);
}

static void test_unsupported_commands_do_not_touch_radio(void)
{
    civ_fixture_t fixture = {0};
    char response[32];
    int length = invoke("F 14074000", &fixture, response, sizeof(response));
    assert(length > 0 && strcmp(response, "RPRT -1\n") == 0);
    assert(fixture.calls == 0U);
}

typedef struct {
    opencat_cat_router_t *router;
    uint64_t now_ms;
    uint8_t request[16];
    size_t request_length;
    const uint8_t *radio_reply;
    size_t radio_reply_length;
    size_t radio_reply_offset;
    size_t fragment_size;
} router_fixture_t;

static uint64_t fake_now(void *opaque)
{
    return ((router_fixture_t *)opaque)->now_ms;
}

static void fake_delay(uint32_t delay_ms, void *opaque)
{
    router_fixture_t *fixture = opaque;
    fixture->now_ms += delay_ms;
    uint8_t outgoing[16];
    size_t read = opencat_cat_router_read_radio(fixture->router, outgoing, sizeof(outgoing));
    if (read > 0U) {
        assert(fixture->request_length + read <= sizeof(fixture->request));
        memcpy(fixture->request + fixture->request_length, outgoing, read);
        fixture->request_length += read;
    }
    if (fixture->radio_reply_offset < fixture->radio_reply_length) {
        size_t remaining = fixture->radio_reply_length - fixture->radio_reply_offset;
        size_t count = remaining < fixture->fragment_size ? remaining : fixture->fragment_size;
        size_t written = opencat_cat_router_radio_write(
            fixture->router, fixture->radio_reply + fixture->radio_reply_offset, count);
        fixture->radio_reply_offset += written;
    }
}

static void test_fragmented_civ_frame_and_zero_data_byte_through_router(void)
{
    static const uint8_t reply[] = {
        0xFEU, 0xFEU, 0xE0U, 0x94U, 0x03U, 0x00U, 0x40U,
        0x07U, 0x14U, 0x00U, 0xFDU,
    };
    opencat_cat_router_t router;
    opencat_cat_router_init(&router);
    opencat_cat_router_set_radio_connected(&router, true);
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_RIGCTLD));
    router_fixture_t fixture = {
        .router = &router,
        .radio_reply = reply,
        .radio_reply_length = sizeof(reply),
        .fragment_size = 3U,
    };
    opencat_cat_router_transaction_t transaction = {
        .router = &router,
        .monotonic_ms = fake_now,
        .delay_ms = fake_delay,
        .clock_context = &fixture,
    };
    opencat_icom_civ_rigctld_context_t context = {
        .transact = opencat_icom_civ_router_transaction,
        .transaction_context = &transaction,
        .radio_address = 0x94U,
        .controller_address = 0xE0U,
        .timeout_ms = 100U,
    };
    char response[64];
    int length = opencat_icom_civ_rigctld_query("f", response, sizeof(response), &context);
    assert(length > 0 && strcmp(response, "14074000\nVFOA\n") == 0);
    const uint8_t expected_request[] = {0xFEU, 0xFEU, 0x94U, 0xE0U, 0x03U, 0xFDU};
    assert(fixture.request_length == sizeof(expected_request));
    assert(memcmp(fixture.request, expected_request, sizeof(expected_request)) == 0);
    assert(fixture.radio_reply_offset == sizeof(reply));
}

static void test_router_transaction_timeout_closes_backend_call(void)
{
    opencat_cat_router_t router;
    opencat_cat_router_init(&router);
    opencat_cat_router_set_radio_connected(&router, true);
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_RIGCTLD));
    router_fixture_t fixture = {.router = &router};
    opencat_cat_router_transaction_t transaction = {
        .router = &router,
        .monotonic_ms = fake_now,
        .delay_ms = fake_delay,
        .clock_context = &fixture,
    };
    opencat_icom_civ_rigctld_context_t context = {
        .transact = opencat_icom_civ_router_transaction,
        .transaction_context = &transaction,
        .radio_address = 0x94U,
        .controller_address = 0xE0U,
        .timeout_ms = 5U,
    };
    char response[32];
    assert(opencat_icom_civ_rigctld_query("f", response, sizeof(response), &context) < 0);
    assert(fixture.request_length == 6U);
}

int main(void)
{
    test_frequency_and_mode_queries_preserve_zero_bytes();
    test_wrong_address_bad_bcd_and_timeout();
    test_unsupported_commands_do_not_touch_radio();
    test_fragmented_civ_frame_and_zero_data_byte_through_router();
    test_router_transaction_timeout_closes_backend_call();
    puts("OpenCAT IC-7300 CI-V rigctld backend tests passed.");
    return 0;
}
