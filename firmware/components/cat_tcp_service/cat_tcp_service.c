#include "cat_tcp_service.h"

#include <errno.h>
#include <string.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <unistd.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"

static const char *TAG = "opencat_tcp";

static opencat_cat_client_t service_client(const opencat_cat_tcp_service_t *service)
{
    return service->protocol == OPENCAT_TCP_PROTOCOL_RIGCTLD_READ_ONLY
               ? OPENCAT_CAT_CLIENT_RIGCTLD
               : OPENCAT_CAT_CLIENT_TCP;
}

static void release_client(opencat_cat_tcp_service_t *service)
{
    if (service->client_socket >= 0) {
        shutdown(service->client_socket, SHUT_RDWR);
        close(service->client_socket);
        service->client_socket = -1;
    }
    if (service->router != NULL &&
        opencat_cat_router_owner(service->router) == service_client(service)) {
        (void)opencat_cat_router_release(service->router, service_client(service));
    }
}

static bool send_all(int socket_fd, const uint8_t *bytes, size_t length)
{
    size_t sent = 0;
    while (sent < length) {
        int result = send(socket_fd, bytes + sent, length - sent, 0);
        if (result <= 0) {
            return false;
        }
        sent += (size_t)result;
    }
    return true;
}

static void serve_raw_cat(opencat_cat_tcp_service_t *service)
{
    uint8_t input[128];
    uint8_t output[128];
    while (service->running && service->client_socket >= 0) {
        int received = recv(service->client_socket, input, sizeof(input), 0);
        if (received == 0) {
            break;
        }
        if (received < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            break;
        }
        if (received > 0) {
            size_t offset = 0;
            while (offset < (size_t)received && service->running) {
                size_t accepted = opencat_cat_router_client_write(
                    service->router, OPENCAT_CAT_CLIENT_TCP, input + offset,
                    (size_t)received - offset);
                offset += accepted;
                if (accepted == 0) {
                    vTaskDelay(pdMS_TO_TICKS(2));
                }
            }
        }
        size_t available = opencat_cat_router_read_client(
            service->router, OPENCAT_CAT_CLIENT_TCP, output, sizeof(output));
        if (available > 0 && !send_all(service->client_socket, output, available)) {
            break;
        }
    }
}

static void serve_rigctld(opencat_cat_tcp_service_t *service)
{
    char input[OPENCAT_TCP_LINE_CAPACITY];
    char response[OPENCAT_TCP_LINE_CAPACITY];
    size_t used = 0;
    uint8_t byte = 0;
    while (service->running && service->client_socket >= 0) {
        int received = recv(service->client_socket, &byte, 1, 0);
        if (received == 0) {
            break;
        }
        if (received < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
                continue;
            }
            break;
        }
        if (byte == '\n') {
            input[used] = '\0';
            int response_size = service->rigctld_query(
                input, response, sizeof(response), service->rigctld_context);
            if (response_size <= 0 || (size_t)response_size > sizeof(response) ||
                !send_all(service->client_socket, (const uint8_t *)response,
                          (size_t)response_size)) {
                break;
            }
            used = 0;
        } else if (byte != '\r') {
            if (used + 1 >= sizeof(input)) {
                static const uint8_t error_response[] = "RPRT -1\n";
                (void)send_all(service->client_socket, error_response, sizeof(error_response) - 1);
                break;
            }
            input[used++] = (char)byte;
        }
    }
}

static void server_task(void *argument)
{
    opencat_cat_tcp_service_t *service = argument;
    while (service->running) {
        struct sockaddr_in peer = {0};
        socklen_t peer_length = sizeof(peer);
        int client = accept(service->listen_socket, (struct sockaddr *)&peer, &peer_length);
        if (client < 0) {
            if (service->running && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
                ESP_LOGW(TAG, "Accept failed: errno=%d", errno);
            }
            continue;
        }
        if (service->router != NULL &&
            !opencat_cat_router_claim(service->router, service_client(service))) {
            close(client);
            continue;
        }
        service->client_socket = client;
        struct timeval timeout = {
            .tv_sec = (time_t)(service->client_timeout_ms / 1000U),
            .tv_usec = (suseconds_t)((service->client_timeout_ms % 1000U) * 1000U),
        };
        (void)setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        if (service->protocol == OPENCAT_TCP_PROTOCOL_RAW_CAT) {
            serve_raw_cat(service);
        } else {
            serve_rigctld(service);
        }
        release_client(service);
    }
    release_client(service);
    close(service->listen_socket);
    service->listen_socket = -1;
    service->task = NULL;
    vTaskDelete(NULL);
}

int opencat_cat_tcp_service_init(opencat_cat_tcp_service_t *service,
                                 opencat_tcp_protocol_t protocol,
                                 opencat_cat_router_t *router,
                                 opencat_rigctld_query_callback_t rigctld_query,
                                 void *rigctld_context)
{
    if (service == NULL || (protocol != OPENCAT_TCP_PROTOCOL_RAW_CAT &&
                            protocol != OPENCAT_TCP_PROTOCOL_RIGCTLD_READ_ONLY) ||
        router == NULL ||
        (protocol == OPENCAT_TCP_PROTOCOL_RIGCTLD_READ_ONLY && rigctld_query == NULL)) {
        return -1;
    }
    memset(service, 0, sizeof(*service));
    service->protocol = protocol;
    service->port = protocol == OPENCAT_TCP_PROTOCOL_RAW_CAT ? OPENCAT_RAW_CAT_TCP_PORT
                                                             : OPENCAT_RIGCTLD_TCP_PORT;
    service->client_timeout_ms = 1000;
    service->bind_loopback_only = true;
    service->router = router;
    service->rigctld_query = rigctld_query;
    service->rigctld_context = rigctld_context;
    service->listen_socket = -1;
    service->client_socket = -1;
    return 0;
}

int opencat_cat_tcp_service_start(opencat_cat_tcp_service_t *service)
{
    if (service == NULL || service->task != NULL || !service->enabled_by_persisted_config) {
        return -1;
    }
    int socket_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socket_fd < 0) {
        return -1;
    }
    int reuse = 1;
    (void)setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    address.sin_port = htons(service->port);
    address.sin_addr.s_addr = htonl(service->bind_loopback_only ? INADDR_LOOPBACK : INADDR_ANY);
    if (bind(socket_fd, (struct sockaddr *)&address, sizeof(address)) < 0 || listen(socket_fd, 1) < 0) {
        close(socket_fd);
        return -1;
    }
    struct timeval timeout = {.tv_sec = 0, .tv_usec = 100000};
    (void)setsockopt(socket_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    service->listen_socket = socket_fd;
    service->running = true;
    if (xTaskCreate(server_task, "opencat_tcp", 4096, service, 5, &service->task) != pdPASS) {
        service->running = false;
        close(socket_fd);
        service->listen_socket = -1;
        service->task = NULL;
        return -1;
    }
    return 0;
}

int opencat_cat_tcp_service_apply_config(opencat_cat_tcp_service_t *service,
                                         const opencat_config_t *config)
{
    if (service == NULL || !opencat_config_validate(config) || service->task != NULL) {
        return -1;
    }
    const bool wifi_enabled = config->wifi_station_enabled || config->wifi_access_point_enabled;
    const bool service_enabled = service->protocol == OPENCAT_TCP_PROTOCOL_RAW_CAT
                                     ? config->raw_tcp_enabled != 0U
                                     : config->rigctld_enabled != 0U;
    service->enabled_by_persisted_config = wifi_enabled && service_enabled;
    service->bind_loopback_only = !service_enabled;
    if (service->protocol == OPENCAT_TCP_PROTOCOL_RAW_CAT) {
        service->port = config->tcp_port;
    } else {
        service->port = config->rigctld_port;
    }
    return service->enabled_by_persisted_config ? 1 : 0;
}

void opencat_cat_tcp_service_stop(opencat_cat_tcp_service_t *service)
{
    if (service == NULL || service->task == NULL) {
        return;
    }
    service->running = false;
    if (service->client_socket >= 0) {
        shutdown(service->client_socket, SHUT_RDWR);
    }
    if (service->listen_socket >= 0) {
        shutdown(service->listen_socket, SHUT_RDWR);
    }
}
