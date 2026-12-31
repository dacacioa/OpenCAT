#include "opencat_debug_log.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char snapshot[OPENCAT_DEBUG_LOG_CAPACITY + 1U];
    assert(opencat_debug_log_snapshot(snapshot, sizeof(snapshot)) == 0U);

    opencat_debug_log_append("boot\n", 5U);
    assert(opencat_debug_log_snapshot(snapshot, sizeof(snapshot)) == 5U);
    assert(strcmp(snapshot, "boot\n") == 0);

    char source[OPENCAT_DEBUG_LOG_CAPACITY + 16U];
    memset(source, 'x', sizeof(source));
    memcpy(&source[sizeof(source) - 6U], "latest", 6U);
    opencat_debug_log_append(source, sizeof(source));
    assert(opencat_debug_log_snapshot(snapshot, sizeof(snapshot)) == OPENCAT_DEBUG_LOG_CAPACITY);
    assert(memcmp(&snapshot[OPENCAT_DEBUG_LOG_CAPACITY - 6U], "latest", 6U) == 0);
    assert(snapshot[OPENCAT_DEBUG_LOG_CAPACITY] == '\0');

    char small[9];
    assert(opencat_debug_log_snapshot(small, sizeof(small)) == sizeof(small) - 1U);
    assert(small[0] == 'x' && small[1] == 'x');
    assert(memcmp(&small[2], "latest", 6U) == 0);
    puts("OpenCAT debug log ring tests passed.");
    return 0;
}
