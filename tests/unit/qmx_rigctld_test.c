#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "qmx_rigctld.h"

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
    assert(length > 0 && strcmp(response, "RPRT -1\n") == 0);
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

int main(void)
{
    test_frequency_and_mode();
    test_bad_radio_replies_and_timeout();
    test_non_radio_queries_and_read_only_scope();
    puts("OpenCAT QMX rigctld backend tests passed.");
    return 0;
}
