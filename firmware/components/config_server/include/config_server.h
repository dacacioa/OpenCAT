#pragma once

#include "esp_err.h"
#include "esp_http_server.h"
#include "opencat_config.h"

typedef struct {
    const char *authorization_token;
    httpd_handle_t http_server;
} opencat_config_server_t;

void opencat_config_server_init(opencat_config_server_t *server);
/* Loads validated settings from NVS, or returns factory defaults when absent. */
esp_err_t opencat_config_load(opencat_config_t *config);

/* Starts an HTTP server on the already-configured local network interface. */
esp_err_t opencat_config_server_start(opencat_config_server_t *server,
                                      const char *authorization_token);
esp_err_t opencat_config_server_stop(opencat_config_server_t *server);
