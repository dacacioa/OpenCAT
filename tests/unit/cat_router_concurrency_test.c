#include "cat_router.h"

#include <assert.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>

#define TEST_BYTES 50000U

typedef struct {
    opencat_cat_router_t *router;
    atomic_size_t bytes_read;
    atomic_bool failed;
} test_context_t;

typedef struct {
    opencat_cat_router_t *router;
    opencat_cat_client_t client;
    atomic_bool *start;
    atomic_uint *successful_claims;
    atomic_int *winner;
} claim_context_t;

static void lock_router(void *context)
{
    assert(pthread_mutex_lock((pthread_mutex_t *)context) == 0);
}

static void unlock_router(void *context)
{
    assert(pthread_mutex_unlock((pthread_mutex_t *)context) == 0);
}

static void *writer_task(void *argument)
{
    test_context_t *context = argument;
    for (size_t index = 0; index < TEST_BYTES; ++index) {
        const uint8_t byte = (uint8_t)(index & 0xffU);
        while (opencat_cat_router_client_write(context->router, OPENCAT_CAT_CLIENT_BLE,
                                               &byte, 1U) == 0U) {
            sched_yield();
        }
    }
    return NULL;
}

static void *reader_task(void *argument)
{
    test_context_t *context = argument;
    size_t index = 0;
    while (index < TEST_BYTES) {
        uint8_t byte;
        if (opencat_cat_router_read_radio(context->router, &byte, 1U) == 0U) {
            sched_yield();
            continue;
        }
        if (byte != (uint8_t)(index & 0xffU)) {
            atomic_store(&context->failed, true);
        }
        ++index;
        atomic_store(&context->bytes_read, index);
    }
    return NULL;
}

static void *claim_task(void *argument)
{
    claim_context_t *context = argument;
    while (!atomic_load(context->start)) {
        sched_yield();
    }
    if (opencat_cat_router_claim(context->router, context->client)) {
        atomic_fetch_add(context->successful_claims, 1U);
        atomic_store(context->winner, (int)context->client);
    }
    return NULL;
}

int main(void)
{
    opencat_cat_router_t router;
    pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    test_context_t context = {.router = &router};
    atomic_init(&context.bytes_read, 0U);
    atomic_init(&context.failed, false);
    opencat_cat_router_init(&router);
    opencat_cat_router_set_radio_connected(&router, true);
    assert(!opencat_cat_router_set_synchronizer(&router, lock_router, NULL, &mutex));
    assert(opencat_cat_router_set_synchronizer(&router, lock_router, unlock_router, &mutex));

    atomic_bool start_claims;
    atomic_uint successful_claims;
    atomic_int winning_client;
    atomic_init(&start_claims, false);
    atomic_init(&successful_claims, 0U);
    atomic_init(&winning_client, (int)OPENCAT_CAT_CLIENT_NONE);
    claim_context_t ble_claim = {
        .router = &router,
        .client = OPENCAT_CAT_CLIENT_BLE,
        .start = &start_claims,
        .successful_claims = &successful_claims,
        .winner = &winning_client,
    };
    claim_context_t tcp_claim = ble_claim;
    tcp_claim.client = OPENCAT_CAT_CLIENT_TCP;
    pthread_t ble_claimer;
    pthread_t tcp_claimer;
    assert(pthread_create(&ble_claimer, NULL, claim_task, &ble_claim) == 0);
    assert(pthread_create(&tcp_claimer, NULL, claim_task, &tcp_claim) == 0);
    atomic_store(&start_claims, true);
    assert(pthread_join(ble_claimer, NULL) == 0);
    assert(pthread_join(tcp_claimer, NULL) == 0);
    assert(atomic_load(&successful_claims) == 1U);
    assert(opencat_cat_router_release(&router, (opencat_cat_client_t)atomic_load(&winning_client)));

    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(opencat_cat_router_owner(&router) == OPENCAT_CAT_CLIENT_BLE);

    pthread_t writer;
    pthread_t reader;
    assert(pthread_create(&reader, NULL, reader_task, &context) == 0);
    assert(pthread_create(&writer, NULL, writer_task, &context) == 0);
    assert(pthread_join(writer, NULL) == 0);
    assert(pthread_join(reader, NULL) == 0);
    assert(!atomic_load(&context.failed));
    assert(atomic_load(&context.bytes_read) == TEST_BYTES);
    assert(opencat_cat_router_release(&router, OPENCAT_CAT_CLIENT_BLE));
    assert(pthread_mutex_destroy(&mutex) == 0);
    puts("CAT router concurrency tests passed.");
    return 0;
}
