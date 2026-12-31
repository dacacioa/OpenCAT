#include "opencat_debug_log.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"

static char log_ring[OPENCAT_DEBUG_LOG_CAPACITY];
static size_t ring_head;
static size_t ring_count;
static portMUX_TYPE ring_lock = portMUX_INITIALIZER_UNLOCKED;

static void lock_ring(void)
{
    portENTER_CRITICAL(&ring_lock);
}

static void unlock_ring(void)
{
    portEXIT_CRITICAL(&ring_lock);
}

void opencat_debug_log_append(const char *text, size_t length)
{
    if (text == NULL || length == 0U) {
        return;
    }
    lock_ring();
    for (size_t index = 0U; index < length; ++index) {
        log_ring[ring_head] = text[index];
        ring_head = (ring_head + 1U) % OPENCAT_DEBUG_LOG_CAPACITY;
        if (ring_count < OPENCAT_DEBUG_LOG_CAPACITY) {
            ring_count++;
        }
    }
    unlock_ring();
}

size_t opencat_debug_log_snapshot(char *destination, size_t capacity)
{
    if (destination == NULL || capacity == 0U) {
        return 0U;
    }
    lock_ring();
    const size_t copy_length = ring_count < capacity - 1U ? ring_count : capacity - 1U;
    const size_t start = (ring_head + OPENCAT_DEBUG_LOG_CAPACITY - copy_length) %
                         OPENCAT_DEBUG_LOG_CAPACITY;
    for (size_t index = 0U; index < copy_length; ++index) {
        destination[index] = log_ring[(start + index) % OPENCAT_DEBUG_LOG_CAPACITY];
    }
    destination[copy_length] = '\0';
    unlock_ring();
    return copy_length;
}
