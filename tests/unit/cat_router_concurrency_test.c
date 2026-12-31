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

int main(void)
{
    opencat_cat_router_t router;
    pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    test_context_t context = {.router = &router};
    opencat_cat_router_init(&router);
    assert(!opencat_cat_router_set_synchronizer(&router, lock_router, NULL, &mutex));
    assert(opencat_cat_router_set_synchronizer(&router, lock_router, unlock_router, &mutex));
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
