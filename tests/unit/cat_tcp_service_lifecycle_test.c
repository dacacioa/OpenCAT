#include "cat_tcp_service.h"

#include <arpa/inet.h>
#include <assert.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#ifndef INADDR_LOOPBACK
#define INADDR_LOOPBACK 0x7f000001U
#endif

typedef struct {
    TaskFunction_t function;
    void *argument;
} task_start_t;

static void *task_trampoline(void *argument)
{
    task_start_t start = *(task_start_t *)argument;
    free(argument);
    start.function(start.argument);
    return NULL;
}

BaseType_t xTaskCreate(TaskFunction_t task, const char *name, uint32_t stack_size,
                       void *argument, unsigned priority, TaskHandle_t *created_task)
{
    (void)name;
    (void)stack_size;
    (void)priority;
    task_start_t *start = malloc(sizeof(*start));
    if (start == NULL) {
        return 0;
    }
    start->function = task;
    start->argument = argument;
    pthread_t thread;
    if (pthread_create(&thread, NULL, task_trampoline, start) != 0) {
        free(start);
        return 0;
    }
    (void)pthread_detach(thread);
    *created_task = (void *)1;
    return pdPASS;
}

void vTaskDelay(uint32_t ticks)
{
    struct timespec delay = {
        .tv_sec = (time_t)(ticks / 1000U),
        .tv_nsec = (long)(ticks % 1000U) * 1000000L,
    };
    (void)nanosleep(&delay, NULL);
}

void vTaskDelete(TaskHandle_t task)
{
    (void)task;
    pthread_exit(NULL);
}

bool opencat_config_validate(const opencat_config_t *config)
{
    return config != NULL;
}

static void wait_for_owner(opencat_cat_router_t *router, opencat_cat_client_t expected)
{
    for (unsigned attempt = 0; attempt < 200U; ++attempt) {
        if (opencat_cat_router_owner(router) == expected) {
            return;
        }
        vTaskDelay(5U);
    }
    assert(opencat_cat_router_owner(router) == expected);
}

static void wait_for_service_stop(opencat_cat_tcp_service_t *service)
{
    for (unsigned attempt = 0; attempt < 200U && service->task != NULL; ++attempt) {
        vTaskDelay(5U);
    }
    assert(service->task == NULL);
}

static int connect_local(uint16_t port)
{
    int client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    assert(client >= 0);
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    assert(connect(client, (struct sockaddr *)&address, sizeof(address)) == 0);
    return client;
}

static uint16_t available_local_port(void)
{
    int probe = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    assert(probe >= 0);
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_port = 0;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    assert(bind(probe, (struct sockaddr *)&address, sizeof(address)) == 0);
    socklen_t address_length = sizeof(address);
    assert(getsockname(probe, (struct sockaddr *)&address, &address_length) == 0);
    const uint16_t port = ntohs(address.sin_port);
    close(probe);
    return port;
}

static void start_raw_service(opencat_cat_tcp_service_t *service,
                              opencat_cat_router_t *router, uint16_t port)
{
    assert(opencat_cat_tcp_service_init(service, OPENCAT_TCP_PROTOCOL_RAW_CAT,
                                        router, NULL, NULL) == 0);
    service->port = port;
    service->enabled_by_persisted_config = true;
    service->bind_loopback_only = true;
    assert(opencat_cat_tcp_service_start(service) == 0);
    vTaskDelay(20U);
}

int main(void)
{
    opencat_cat_router_t router;
    opencat_cat_tcp_service_t service;
    opencat_cat_router_init(&router);
    opencat_cat_router_set_radio_connected(&router, true);

    const uint16_t port = available_local_port();
    start_raw_service(&service, &router, port);
    int client = connect_local(service.port);
    wait_for_owner(&router, OPENCAT_CAT_CLIENT_TCP);

    static const uint8_t command[] = {'F', 'A', ';', 0x00};
    assert(send(client, command, sizeof(command), 0) == (ssize_t)sizeof(command));
    uint8_t received[sizeof(command)];
    size_t received_length = 0;
    for (unsigned attempt = 0; attempt < 200U && received_length == 0U; ++attempt) {
        received_length = opencat_cat_router_read_radio(&router, received, sizeof(received));
        if (received_length == 0U) {
            vTaskDelay(5U);
        }
    }
    assert(received_length == sizeof(command));
    assert(memcmp(received, command, sizeof(command)) == 0);

    opencat_cat_router_set_radio_connected(&router, false);
    opencat_cat_tcp_service_stop(&service);
    wait_for_service_stop(&service);
    assert(opencat_cat_router_owner(&router) == OPENCAT_CAT_CLIENT_NONE);
    assert(opencat_cat_router_claim(&router, OPENCAT_CAT_CLIENT_BLE) == false);
    close(client);

    opencat_cat_router_set_radio_connected(&router, true);
    start_raw_service(&service, &router, port);
    client = connect_local(service.port);
    wait_for_owner(&router, OPENCAT_CAT_CLIENT_TCP);
    opencat_cat_router_set_radio_connected(&router, false);
    opencat_cat_tcp_service_stop(&service);
    wait_for_service_stop(&service);
    assert(opencat_cat_router_owner(&router) == OPENCAT_CAT_CLIENT_NONE);
    close(client);

    puts("OpenCAT TCP service lifecycle tests passed.");
    return 0;
}
