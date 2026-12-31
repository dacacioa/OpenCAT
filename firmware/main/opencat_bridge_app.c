#include "esp_err.h"
#include "esp_log.h"
#include "esp_random.h"
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "opencat_ble_nus.h"
#include "cat_router.h"
#include "cat_tcp_service.h"
#include "config_server.h"
#include "nvs_flash.h"
#include "wifi_service.h"
#include "usb/usb_host.h"
#include "usb_serial.h"

static const char *TAG = "opencat_bridge";
static opencat_cat_router_t cat_router;
static opencat_cat_tcp_service_t raw_cat_service;
static portMUX_TYPE cat_router_mux = portMUX_INITIALIZER_UNLOCKED;
static opencat_config_t bridge_config;
static opencat_wifi_service_t wifi_service = OPENCAT_WIFI_SERVICE_INITIALIZER;
static opencat_config_server_t config_server;
static char config_token[OPENCAT_CONFIG_AUTH_TOKEN_MAX + 1U];

static void generate_setup_secrets(opencat_config_t *config)
{
    uint8_t random_bytes[16];
    esp_fill_random(random_bytes, sizeof(random_bytes));
    (void)snprintf(config->wifi_ssid, sizeof(config->wifi_ssid), "OpenCAT-Setup");
    (void)snprintf(config->wifi_password, sizeof(config->wifi_password),
                   "OC-%02x%02x%02x%02x%02x%02x", (unsigned)random_bytes[0],
                   (unsigned)random_bytes[1], (unsigned)random_bytes[2],
                   (unsigned)random_bytes[3], (unsigned)random_bytes[4],
                   (unsigned)random_bytes[5]);
    for (size_t index = 0; index < sizeof(random_bytes); ++index) {
        (void)snprintf(&config_token[index * 2U], 3U, "%02x", (unsigned)random_bytes[index]);
    }
    config->wifi_station_enabled = 0U;
    config->wifi_access_point_enabled = 1U;
    memset(random_bytes, 0, sizeof(random_bytes));
}

static esp_err_t start_local_setup(void)
{
    if (bridge_config.wifi_station_enabled == 0U &&
        bridge_config.wifi_access_point_enabled == 0U) {
        generate_setup_secrets(&bridge_config);
        ESP_LOGW(TAG, "First-run setup AP credentials (read locally over USB-UART): SSID=%s password=%s",
                 bridge_config.wifi_ssid, bridge_config.wifi_password);
    } else {
        uint8_t random_bytes[16];
        esp_fill_random(random_bytes, sizeof(random_bytes));
        for (size_t index = 0; index < sizeof(random_bytes); ++index) {
            (void)snprintf(&config_token[index * 2U], 3U, "%02x", (unsigned)random_bytes[index]);
        }
        memset(random_bytes, 0, sizeof(random_bytes));
    }

    esp_err_t error = opencat_wifi_service_start(&wifi_service, &bridge_config);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not start local configuration network: %s", esp_err_to_name(error));
        return error;
    }
    opencat_config_server_init(&config_server);
    error = opencat_config_server_start(&config_server, config_token);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not start local configuration page: %s", esp_err_to_name(error));
        (void)opencat_wifi_service_stop(&wifi_service);
        return error;
    }
    ESP_LOGI(TAG, "Configuration page is available on the configured local network");
    ESP_LOGI(TAG, "Temporary configuration bearer token (read locally over USB-UART): %s", config_token);
    return ESP_OK;
}

static void cat_router_lock(void *context)
{
    portENTER_CRITICAL((portMUX_TYPE *)context);
}

static void cat_router_unlock(void *context)
{
    portEXIT_CRITICAL((portMUX_TYPE *)context);
}

#if CONFIG_OPENCAT_BRIDGE_RADIO_ENABLED
static opencat_usb_serial_device_t *radio_serial;

static void usb_host_library_task(void *argument)
{
    (void)argument;
    while (true) {
        uint32_t events = 0;
        esp_err_t error = usb_host_lib_handle_events(portMAX_DELAY, &events);
        if (error != ESP_OK) {
            ESP_LOGE(TAG, "USB Host event loop failed: %s", esp_err_to_name(error));
        }
    }
}

static void byte_bridge_task(void *argument)
{
    (void)argument;
    uint8_t incoming[OPENCAT_USB_SERIAL_RX_CHUNK_SIZE];
    uint8_t to_radio[OPENCAT_USB_SERIAL_RX_CHUNK_SIZE];
    uint8_t from_radio[OPENCAT_USB_SERIAL_RX_CHUNK_SIZE];
    uint8_t to_client[OPENCAT_USB_SERIAL_RX_CHUNK_SIZE];
    size_t pending_client_length = 0;
    size_t pending_client_offset = 0;
    size_t pending_to_radio_length = 0;
    size_t pending_from_radio_length = 0;
    size_t pending_from_radio_offset = 0;
    size_t pending_to_client_length = 0;
    size_t pending_to_client_offset = 0;
    bool owns_session = false;
    bool warned_busy = false;
    opencat_cat_client_t observed_owner = OPENCAT_CAT_CLIENT_NONE;
    while (true) {
        const bool connected = opencat_ble_nus_is_connected();
        if (connected && !owns_session) {
            owns_session = opencat_cat_router_claim(&cat_router, OPENCAT_CAT_CLIENT_BLE);
            if (!owns_session && !warned_busy) {
                ESP_LOGW(TAG, "BLE client could not acquire the CAT session; another transport owns it");
                warned_busy = true;
            }
        } else if (!connected && owns_session) {
            (void)opencat_cat_router_release(&cat_router, OPENCAT_CAT_CLIENT_BLE);
            owns_session = false;
            pending_client_length = pending_client_offset = 0;
            pending_to_client_length = pending_to_client_offset = 0;
            warned_busy = false;
        }

        size_t length = 0;
        esp_err_t error = ESP_OK;
        if (owns_session && pending_client_offset == pending_client_length) {
            pending_client_length = pending_client_offset = 0;
            error = opencat_ble_nus_read(incoming, sizeof(incoming), &length, 10);
            if (error == ESP_OK && length > 0) {
                pending_client_length = length;
            }
        }
        if (owns_session && pending_client_length > 0) {
            size_t accepted = opencat_cat_router_client_write(
                &cat_router, OPENCAT_CAT_CLIENT_BLE, incoming + pending_client_offset,
                pending_client_length - pending_client_offset);
            pending_client_offset += accepted;
        }

        const opencat_cat_client_t owner = opencat_cat_router_owner(&cat_router);
        if (owner != observed_owner) {
            observed_owner = owner;
            pending_to_radio_length = 0;
            pending_from_radio_length = pending_from_radio_offset = 0;
            pending_to_client_length = pending_to_client_offset = 0;
        }
        if (owner == OPENCAT_CAT_CLIENT_NONE) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        if (pending_to_radio_length == 0) {
            pending_to_radio_length = opencat_cat_router_read_radio(
                &cat_router, to_radio, sizeof(to_radio));
        }
        if (pending_to_radio_length > 0) {
            if (opencat_cat_router_owner(&cat_router) != owner) {
                pending_to_radio_length = 0;
            } else {
                error = opencat_usb_serial_write(radio_serial, to_radio, pending_to_radio_length, 250);
                if (error == ESP_OK) {
                    pending_to_radio_length = 0;
                } else {
                    ESP_LOGW(TAG, "Radio serial write is backpressured; retaining router chunk: %s",
                             esp_err_to_name(error));
                }
            }
        }

        if (pending_from_radio_offset == pending_from_radio_length) {
            pending_from_radio_length = pending_from_radio_offset = 0;
            error = opencat_usb_serial_read(radio_serial, from_radio, sizeof(from_radio), 10, &length);
            if (error == ESP_OK && length > 0) {
                pending_from_radio_length = length;
            }
        }
        if (pending_from_radio_offset < pending_from_radio_length) {
            /* Do not leak a late radio response into the next owner's session. */
            if (opencat_cat_router_owner(&cat_router) != owner) {
                pending_from_radio_length = pending_from_radio_offset = 0;
            } else {
                size_t accepted = opencat_cat_router_radio_write(
                    &cat_router, from_radio + pending_from_radio_offset,
                    pending_from_radio_length - pending_from_radio_offset);
                pending_from_radio_offset += accepted;
            }
        }

        if (owns_session && pending_to_client_offset == pending_to_client_length) {
            pending_to_client_length = pending_to_client_offset = 0;
            pending_to_client_length = opencat_cat_router_read_client(
                &cat_router, OPENCAT_CAT_CLIENT_BLE, to_client, sizeof(to_client));
        }
        if (owns_session && pending_to_client_offset < pending_to_client_length) {
            size_t sent = 0;
            error = opencat_ble_nus_notify_some(to_client + pending_to_client_offset,
                                                pending_to_client_length - pending_to_client_offset,
                                                &sent);
            pending_to_client_offset += sent;
            if (error != ESP_OK) {
                vTaskDelay(pdMS_TO_TICKS(20));
            }
        }
    }
}

static esp_err_t start_radio_serial(void)
{
    const uint16_t vendor_id = bridge_config.usb_vendor_id != 0U
                                   ? bridge_config.usb_vendor_id
                                   : CONFIG_OPENCAT_BRIDGE_USB_VID;
    const uint16_t product_id = bridge_config.usb_product_id != 0U
                                    ? bridge_config.usb_product_id
                                    : CONFIG_OPENCAT_BRIDGE_USB_PID;
    if (vendor_id == 0 || product_id == 0) {
        ESP_LOGE(TAG, "Radio USB VID and PID must be explicitly configured");
        return ESP_ERR_INVALID_ARG;
    }

    const usb_host_config_t host_config = {
        .skip_phy_setup = false,
        .intr_flags = ESP_INTR_FLAG_LEVEL1,
    };
    esp_err_t error = usb_host_install(&host_config);
    if (error != ESP_OK) {
        return error;
    }
    if (xTaskCreate(usb_host_library_task, "usb_host_lib", 4096, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }

    error = opencat_usb_serial_driver_install();
    if (error != ESP_OK) {
        return error;
    }
    opencat_usb_serial_driver_t driver = OPENCAT_USB_SERIAL_CDC_ACM;
    if (bridge_config.usb_driver != OPENCAT_CONFIG_USB_DRIVER_AUTO) {
        driver = (opencat_usb_serial_driver_t)(bridge_config.usb_driver - 1U);
    } else {
        const opencat_usb_serial_selection_t selection = opencat_usb_serial_auto_select(
            vendor_id, product_id, 0U, 0U);
        if (selection.result == OPENCAT_USB_SERIAL_SELECT_SELECTED) {
            driver = selection.driver;
        } else {
#if CONFIG_OPENCAT_BRIDGE_USB_CP210X
            driver = OPENCAT_USB_SERIAL_CP210X;
#elif CONFIG_OPENCAT_BRIDGE_USB_FTDI
            driver = OPENCAT_USB_SERIAL_FTDI;
#elif CONFIG_OPENCAT_BRIDGE_USB_CH34X
            driver = OPENCAT_USB_SERIAL_CH34X;
#elif CONFIG_OPENCAT_BRIDGE_USB_CDC
            driver = OPENCAT_USB_SERIAL_CDC_ACM;
#else
            ESP_LOGE(TAG, "Saved USB IDs do not identify a supported chipset; choose a driver explicitly");
            return ESP_ERR_NOT_SUPPORTED;
#endif
        }
    }
    const opencat_usb_serial_config_t serial_config = {
        .driver = driver,
        .vendor_id = vendor_id,
        .product_id = product_id,
        .device_address = CONFIG_OPENCAT_BRIDGE_USB_ADDRESS,
        .interface_index = bridge_config.usb_interface,
        .connection_timeout_ms = 1000,
        .line = {
            .baud_rate = bridge_config.baud_rate,
            .data_bits = bridge_config.data_bits,
            .stop_bits = bridge_config.stop_bits,
            .parity = bridge_config.parity,
        },
    };
    error = opencat_usb_serial_open(&serial_config, &radio_serial);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not open explicitly configured USB serial radio: %s", esp_err_to_name(error));
        return error;
    }
    return ESP_OK;
}
#endif

void app_main(void)
{
    esp_err_t error = nvs_flash_init();
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not initialize NVS: %s", esp_err_to_name(error));
        return;
    }
    error = opencat_config_load(&bridge_config);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not load saved configuration: %s", esp_err_to_name(error));
        return;
    }
    error = start_local_setup();
    if (error != ESP_OK) {
        ESP_LOGW(TAG, "BLE CAT can start, but local configuration is unavailable");
    }
    ESP_LOGW(TAG, "Bridge mode selected; transparent CAT can carry commands that cause radio transmission");
    ESP_LOGW(TAG, "The board USB VBUS circuitry and radio compatibility are not hardware validated");

    error = opencat_ble_nus_start();
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not start BLE NUS: %s", esp_err_to_name(error));
        return;
    }

#if CONFIG_OPENCAT_BRIDGE_RADIO_ENABLED
    opencat_cat_router_init(&cat_router);
    if (!opencat_cat_router_set_synchronizer(&cat_router, cat_router_lock,
                                             cat_router_unlock, &cat_router_mux)) {
        ESP_LOGE(TAG, "Could not initialize CAT router synchronization");
        return;
    }
    error = start_radio_serial();
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Radio serial link remains inactive; BLE NUS is available without CAT forwarding");
        return;
    }
    if (opencat_cat_tcp_service_init(&raw_cat_service, OPENCAT_TCP_PROTOCOL_RAW_CAT,
                                     &cat_router, NULL, NULL) != 0 ||
        opencat_cat_tcp_service_start(&raw_cat_service) != 0) {
        ESP_LOGE(TAG, "Could not start loopback-only raw CAT TCP service");
        (void)opencat_usb_serial_close(radio_serial);
        radio_serial = NULL;
        return;
    }
    if (xTaskCreate(byte_bridge_task, "opencat_byte_bridge", 4096, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Could not create byte bridge task");
        (void)opencat_usb_serial_close(radio_serial);
        radio_serial = NULL;
    }
#else
    ESP_LOGI(TAG, "Radio link disabled; configure a manual USB VID/PID and serial profile to enable forwarding");
#endif
}
