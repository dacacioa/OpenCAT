#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "qmx_rigctld.h"
#include "qmx_router_transaction.h"

typedef struct {
    const uint8_t *reply;
    size_t reply_length;
    const char *expected_request;
    uint32_t expected_timeout;
    int result;
    unsigned calls;
} fixture_t;

static int fake_transaction(const uint8_t *request, size_t request_length,
                            uint8_t *response, size_t response_capacity,
                            size_t *response_length, uint32_t timeout_ms, void *opaque)
{
    fixture_t *fixture = opaque;
    assert(request_length == strlen(fixture->expected_request));
    assert(memcmp(request, fixture->expected_request, request_length) == 0);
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

static int invoke(const char *command, fixture_t *fixture, char *response, size_t capacity)
{
    opencat_qmx_rigctld_context_t context = {
        .transact = fake_transaction,
        .transaction_context = fixture,
        .timeout_ms = fixture->expected_timeout,
    };
    return opencat_qmx_rigctld_query(command, response, capacity, &context);
}

static void test_frequency_and_mode(void)
{
    static const uint8_t frequency_reply[] = "FA00014074000;";
    static const uint8_t mode_reply[] = "MD6;";
    fixture_t fixture = {
        .reply = frequency_reply,
        .reply_length = sizeof(frequency_reply) - 1U,
        .expected_request = "FA;",
        .expected_timeout = 300U,
    };
    char response[64];
    int length = invoke("f", &fixture, response, sizeof(response));
    assert(length > 0);
    assert(strcmp(response, "14074000\nVFOA\n") == 0);

    fixture.reply = mode_reply;
    fixture.reply_length = sizeof(mode_reply) - 1U;
    fixture.expected_request = "MD;";
    length = invoke("\\get_mode", &fixture, response, sizeof(response));
    assert(length > 0);
    assert(strcmp(response, "RTTY\n0\n") == 0);
    assert(fixture.calls == 2U);
}

static void test_bad_radio_replies_and_timeout(void)
{
    static const uint8_t malformed_frequency[] = "FA14074000;";
    static const uint8_t invalid_mode[] = "MD8;";
    fixture_t fixture = {
        .reply = malformed_frequency,
        .reply_length = sizeof(malformed_frequency) - 1U,
        .expected_request = "FA;",
        .expected_timeout = OPENCAT_QMX_RIGCTLD_TIMEOUT_MS,
    };
    char response[32];
    int length = invoke("\\get_freq", &fixture, response, sizeof(response));
    assert(length > 0 && strcmp(response, "RPRT -1\n") == 0);

    fixture.reply = invalid_mode;
    fixture.reply_length = sizeof(invalid_mode) - 1U;
    fixture.expected_request = "MD;";
    length = invoke("m", &fixture, response, sizeof(response));
    assert(length > 0 && strcmp(response, "RPRT -1\n") == 0);

    fixture.result = -1;
    fixture.expected_request = "FA;";
    length = invoke("f", &fixture, response, sizeof(response));
    assert(length < 0);
}

static void test_non_radio_queries_and_read_only_scope(void)
{
    static const uint8_t unused_reply[] = "";
    fixture_t fixture = {
        .reply = unused_reply,
        .reply_length = 0U,
        .expected_request = "",
        .expected_timeout = OPENCAT_QMX_RIGCTLD_TIMEOUT_MS,
    };
    char response[64];
    int length = invoke("v", &fixture, response, sizeof(response));
    assert(length > 0 && strcmp(response, "VFOA\n") == 0);
    length = invoke("M ?", &fixture, response, sizeof(response));
    assert(length > 0 && strcmp(response, "CW CWR RTTY RTTYR\n") == 0);
    length = invoke("F 14074000", &fixture, response, sizeof(response));
    assert(length > 0 && strcmp(response, "RPRT -1\n") == 0);
    assert(fixture.calls == 0U);
}

typedef struct {
    opencat_cat_router_t *router;
    uint64_t now_ms;
    uint8_t request[8];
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
    uint8_t outgoing[8];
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

static void test_fragmented_router_transaction_and_owner_isolation(void)
{
    static const uint8_t reply[] = "FA00014074000;";
    opencat_cat_router_t router;
    opencat_cat_router_init(&router);
    opencat_cat_router_set_radio_connected(&router, true);
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_RIGCTLD));
    assert(!opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_TCP));
    router_fixture_t fixture = {
        .router = &router,
        .radio_reply = reply,
        .radio_reply_length = sizeof(reply) - 1U,
        .fragment_size = 2U,
    };
    opencat_cat_router_transaction_t transaction = {
        .router = &router,
        .monotonic_ms = fake_now,
        .delay_ms = fake_delay,
        .clock_context = &fixture,
    };
    static const uint8_t query[] = "FA;";
    uint8_t response[32];
    size_t response_length = 0U;
    assert(opencat_qmx_router_transaction(query, sizeof(query) - 1U, response,
                                          sizeof(response), &response_length, 100U,
                                          &transaction) == 0);
    assert(fixture.request_length == sizeof(query) - 1U);
    assert(memcmp(fixture.request, query, fixture.request_length) == 0);
    assert(response_length == sizeof(reply) - 1U);
    assert(memcmp(response, reply, response_length) == 0);
    assert(opencat_cat_router_release(&router, OPENCAT_CAT_CLIENT_RIGCTLD));
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_TCP));
    assert(!opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_RIGCTLD));
}

static void test_router_transaction_timeout_and_wrong_owner(void)
{
    static const uint8_t query[] = "MD;";
    opencat_cat_router_t router;
    opencat_cat_router_init(&router);
    opencat_cat_router_set_radio_connected(&router, true);
    router_fixture_t fixture = {.router = &router};
    opencat_cat_router_transaction_t transaction = {
        .router = &router,
        .monotonic_ms = fake_now,
        .delay_ms = fake_delay,
        .clock_context = &fixture,
    };
    uint8_t response[16];
    size_t response_length = 0U;
    assert(opencat_qmx_router_transaction(query, sizeof(query) - 1U, response,
                                          sizeof(response), &response_length, 5U,
                                          &transaction) != 0);
    assert(fixture.request_length == 0U);

    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_RIGCTLD));
    assert(opencat_qmx_router_transaction(query, sizeof(query) - 1U, response,
                                          sizeof(response), &response_length, 3U,
                                          &transaction) != 0);
    assert(fixture.request_length == sizeof(query) - 1U);
}

int main(void)
{
    test_frequency_and_mode();
    test_bad_radio_replies_and_timeout();
    test_non_radio_queries_and_read_only_scope();
    test_fragmented_router_transaction_and_owner_isolation();
    test_router_transaction_timeout_and_wrong_owner();
    puts("OpenCAT QMX rigctld backend tests passed.");
    return 0;
}
