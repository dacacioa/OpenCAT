#include "esp_err.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "opencat_ble_nus.h"
#include "cat_router.h"
#include "cat_tcp_service.h"
#include "config_server.h"
#include "opencat_debug_log.h"
#include "nvs_flash.h"
#include "wifi_service.h"
#include "usb/usb_host.h"
#include "usb_descriptor_parser.h"
#include "radio_detection.h"
#include "usb_serial.h"
#include "esp_timer.h"
#include "qmx_rigctld.h"
#include "qmx_router_transaction.h"
#include "icom_civ_rigctld.h"
#include "icom_civ_router_transaction.h"
#include "usb_serial_id.h"
#include "esp_system.h"
#include "esp_app_desc.h"

static const char *TAG = "opencat_bridge";
#define OPENCAT_RADIO_STARTUP_SETTLE_MS 500U
static opencat_cat_router_t cat_router;
static opencat_cat_tcp_service_t raw_cat_service;
static opencat_cat_tcp_service_t rigctld_service;
static portMUX_TYPE cat_router_mux = portMUX_INITIALIZER_UNLOCKED;
static opencat_config_t bridge_config;
static opencat_wifi_service_t wifi_service = OPENCAT_WIFI_SERVICE_INITIALIZER;
static opencat_config_server_t config_server;
static opencat_cat_router_transaction_t rigctld_transaction;
static opencat_qmx_rigctld_context_t qmx_rigctld_context;
static opencat_icom_civ_rigctld_context_t icom_rigctld_context;
static char resolved_radio_profile[OPENCAT_CONFIG_PROFILE_CAPACITY];
static opencat_runtime_status_t runtime_status;
static portMUX_TYPE runtime_status_mux = portMUX_INITIALIZER_UNLOCKED;
static bool cat_router_initialized;
static esp_reset_reason_t bridge_boot_reset_reason;

static void configure_first_run_ap(opencat_config_t *config)
{
    (void)snprintf(config->wifi_ssid, sizeof(config->wifi_ssid), "OpenCat");
    (void)snprintf(config->wifi_password, sizeof(config->wifi_password), "OpenCAT-Setup");
    config->wifi_station_enabled = 0U;
    config->wifi_access_point_enabled = 1U;
}

static void runtime_status_provider(opencat_runtime_status_t *status, void *context)
{
    (void)context;
    if (status == NULL) {
        return;
    }
    portENTER_CRITICAL(&runtime_status_mux);
    *status = runtime_status;
    portEXIT_CRITICAL(&runtime_status_mux);
    status->ble_connected = opencat_ble_nus_is_connected();
    if (cat_router_initialized) {
        const opencat_cat_client_t owner = opencat_cat_router_owner(&cat_router);
        const char *owner_name = "none";
        if (owner == OPENCAT_CAT_CLIENT_BLE) {
            owner_name = "ble";
        } else if (owner == OPENCAT_CAT_CLIENT_TCP) {
            owner_name = "raw-tcp";
        } else if (owner == OPENCAT_CAT_CLIENT_RIGCTLD) {
            owner_name = "rigctld";
        }
        (void)snprintf(status->cat_owner, sizeof(status->cat_owner), "%s", owner_name);
    }
}

static esp_err_t ble_management_status_provider(opencat_ble_management_status_t *status,
                                                void *context)
{
    (void)context;
    if (status == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    opencat_runtime_status_t runtime = {0};
    runtime_status_provider(&runtime, NULL);
    const esp_app_desc_t *application = esp_app_get_description();
    const char *firmware_version = application != NULL && application->version[0] != '\0'
                                       ? application->version
                                       : "unknown";
    (void)snprintf(status->firmware_version, sizeof(status->firmware_version), "%.23s",
                   firmware_version);
    (void)snprintf(status->hardware_version, sizeof(status->hardware_version),
                   "FNK0099 N8R8 (unverified)");
    (void)snprintf(status->radio_profile, sizeof(status->radio_profile), "%s",
                   runtime.radio_profile[0] != '\0' ? runtime.radio_profile : "unresolved");
    (void)snprintf(status->radio_model, sizeof(status->radio_model), "%s",
                   runtime.radio_model[0] != '\0' ? runtime.radio_model : "unknown");
    (void)snprintf(status->detection_confidence, sizeof(status->detection_confidence), "%s",
                   runtime.detection_confidence[0] != '\0'
                       ? runtime.detection_confidence
                       : "none");
    (void)snprintf(status->usb_status, sizeof(status->usb_status),
                   "%s;VID:PID=%04X:%04X;IF=%u",
                   runtime.usb_present ? "connected" : "not connected",
                   (unsigned)runtime.usb_vendor_id, (unsigned)runtime.usb_product_id,
                   (unsigned)runtime.usb_interface);
    (void)snprintf(status->serial_settings, sizeof(status->serial_settings),
                   "%s;baud=%lu;data=%u;stop=%u;parity=%u;driver=%s;IF=%u",
                   runtime.radio_connected ? "connected" : "inactive",
                   (unsigned long)bridge_config.baud_rate, (unsigned)bridge_config.data_bits,
                   (unsigned)bridge_config.stop_bits, (unsigned)bridge_config.parity,
                   runtime.serial_driver, (unsigned)runtime.usb_interface);
    (void)snprintf(status->diagnostics, sizeof(status->diagnostics),
                   "USB=%s;radio=%s;BLE=%s;owner=%s;reset=%d",
                   runtime.usb_present ? "present" : "absent",
                   runtime.radio_connected ? "connected" : "disconnected",
                   runtime.ble_connected ? "connected" : "disconnected",
                   runtime.cat_owner, (int)bridge_boot_reset_reason);
    (void)snprintf(status->capabilities, sizeof(status->capabilities),
                   "BLE-NUS;USB-serial;raw-TCP=%s;rigctld-read-only=%s",
                   runtime.raw_tcp_enabled ? "enabled" : "disabled",
                   runtime.rigctld_enabled ? "enabled" : "disabled");
    return ESP_OK;
}

static void update_runtime_status(const opencat_runtime_status_t *update)
{
    if (update == NULL) {
        return;
    }
    portENTER_CRITICAL(&runtime_status_mux);
    runtime_status = *update;
    portEXIT_CRITICAL(&runtime_status_mux);
}

static esp_err_t start_local_setup(void)
{
    if (bridge_config.wifi_station_enabled == 0U &&
        bridge_config.wifi_access_point_enabled == 0U) {
        configure_first_run_ap(&bridge_config);
        ESP_LOGI(TAG, "First-run setup AP is OpenCat; open http://192.168.4.1/");
    }

    esp_err_t error = opencat_wifi_service_start(&wifi_service, &bridge_config);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not start local configuration network: %s", esp_err_to_name(error));
        return error;
    }
    opencat_config_server_init(&config_server);
    opencat_config_server_set_status_provider(&config_server, runtime_status_provider, NULL);
    error = opencat_config_server_start(&config_server);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not start local configuration page: %s", esp_err_to_name(error));
        (void)opencat_wifi_service_stop(&wifi_service);
        return error;
    }
    ESP_LOGI(TAG, "Configuration page is available on the configured local network");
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
static void usb_host_library_task(void *argument);
static opencat_usb_serial_device_t *radio_serial;
static SemaphoreHandle_t radio_serial_mutex;
static QueueHandle_t usb_event_queue;
static usb_device_handle_t tracked_usb_device;
static usb_host_client_handle_t bridge_usb_client;
static bool tcp_service_started;
static bool rigctld_service_started;

static const char *usb_driver_name(opencat_usb_serial_driver_t driver)
{
    switch (driver) {
    case OPENCAT_USB_SERIAL_CDC_ACM:
        return "CDC-ACM";
    case OPENCAT_USB_SERIAL_CP210X:
        return "CP210x";
    case OPENCAT_USB_SERIAL_FTDI:
        return "FTDI";
    case OPENCAT_USB_SERIAL_CH34X:
        return "CH34x";
    default:
        return "unknown";
    }
}

static void set_usb_presence(bool present, uint16_t vendor_id, uint16_t product_id)
{
    portENTER_CRITICAL(&runtime_status_mux);
    runtime_status.usb_present = present;
    if (vendor_id != 0U || product_id != 0U) {
        runtime_status.usb_vendor_id = vendor_id;
        runtime_status.usb_product_id = product_id;
    }
    if (!present) {
        runtime_status.radio_connected = false;
        runtime_status.usb_vendor_id = 0U;
        runtime_status.usb_product_id = 0U;
        runtime_status.usb_interface = 0U;
        runtime_status.radio_profile[0] = '\0';
        runtime_status.radio_model[0] = '\0';
        runtime_status.detection_confidence[0] = 'n';
        runtime_status.detection_confidence[1] = 'o';
        runtime_status.detection_confidence[2] = 'n';
        runtime_status.detection_confidence[3] = 'e';
        runtime_status.detection_confidence[4] = '\0';
        runtime_status.serial_driver[0] = 'u';
        runtime_status.serial_driver[1] = 'n';
        runtime_status.serial_driver[2] = 'k';
        runtime_status.serial_driver[3] = 'n';
        runtime_status.serial_driver[4] = 'o';
        runtime_status.serial_driver[5] = 'w';
        runtime_status.serial_driver[6] = 'n';
        runtime_status.serial_driver[7] = '\0';
    }
    portEXIT_CRITICAL(&runtime_status_mux);
}

static void set_radio_detection(const opencat_radio_profile_t *profile,
                                opencat_radio_detection_t detection)
{
    char profile_id[OPENCAT_STATUS_PROFILE_CAPACITY];
    char model[OPENCAT_STATUS_MODEL_CAPACITY];
    char confidence[OPENCAT_STATUS_CONFIDENCE_CAPACITY];
    (void)snprintf(profile_id, sizeof(profile_id), "%s",
                   profile != NULL ? profile->profile_id : "manual");
    (void)snprintf(model, sizeof(model), "%s", profile != NULL ? profile->model : "");
    (void)snprintf(confidence, sizeof(confidence), "%s",
                   opencat_detection_confidence_name(detection.confidence));
    portENTER_CRITICAL(&runtime_status_mux);
    memcpy(runtime_status.radio_profile, profile_id, sizeof(runtime_status.radio_profile));
    memcpy(runtime_status.radio_model, model, sizeof(runtime_status.radio_model));
    memcpy(runtime_status.detection_confidence, confidence,
           sizeof(runtime_status.detection_confidence));
    portEXIT_CRITICAL(&runtime_status_mux);
}

static void set_radio_link(bool connected, uint16_t vendor_id, uint16_t product_id,
                           uint8_t interface_index, opencat_usb_serial_driver_t driver)
{
    char driver_name[OPENCAT_STATUS_DRIVER_CAPACITY];
    (void)snprintf(driver_name, sizeof(driver_name), "%s", usb_driver_name(driver));
    portENTER_CRITICAL(&runtime_status_mux);
    runtime_status.radio_connected = connected;
    runtime_status.usb_vendor_id = vendor_id;
    runtime_status.usb_product_id = product_id;
    runtime_status.usb_interface = interface_index;
    memcpy(runtime_status.serial_driver, driver_name, sizeof(runtime_status.serial_driver));
    portEXIT_CRITICAL(&runtime_status_mux);
}

typedef struct {
    usb_host_client_event_t event;
    uint8_t address;
    usb_device_handle_t device;
} usb_bridge_event_t;

typedef struct {
    bool seen_interfaces[UINT8_MAX + 1U];
    uint8_t interface_numbers[16];
    uint8_t interface_count;
} usb_interface_inventory_t;

static bool radio_is_available(void)
{
    if (radio_serial_mutex == NULL ||
        xSemaphoreTake(radio_serial_mutex, pdMS_TO_TICKS(50)) != pdTRUE) {
        return false;
    }
    const bool available = radio_serial != NULL;
    xSemaphoreGive(radio_serial_mutex);
    return available;
}

static esp_err_t radio_serial_write(const uint8_t *data, size_t length, uint32_t timeout_ms)
{
    if (radio_serial_mutex == NULL ||
        xSemaphoreTake(radio_serial_mutex, pdMS_TO_TICKS(timeout_ms + 50U)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    const esp_err_t error = radio_serial != NULL
                                ? opencat_usb_serial_write(radio_serial, data, length, timeout_ms)
                                : ESP_ERR_INVALID_STATE;
    xSemaphoreGive(radio_serial_mutex);
    return error;
}

static esp_err_t radio_serial_read(uint8_t *data, size_t capacity, uint32_t timeout_ms,
                                   size_t *bytes_read)
{
    if (radio_serial_mutex == NULL ||
        xSemaphoreTake(radio_serial_mutex, pdMS_TO_TICKS(timeout_ms + 50U)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    const esp_err_t error = radio_serial != NULL
                                ? opencat_usb_serial_read(radio_serial, data, capacity, timeout_ms,
                                                          bytes_read)
                                : ESP_ERR_INVALID_STATE;
    xSemaphoreGive(radio_serial_mutex);
    return error;
}

static esp_err_t radio_serial_receive_enable(void)
{
    if (radio_serial_mutex == NULL ||
        xSemaphoreTake(radio_serial_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    const esp_err_t error = radio_serial != NULL
                                ? opencat_usb_serial_receive_enable(radio_serial)
                                : ESP_ERR_INVALID_STATE;
    xSemaphoreGive(radio_serial_mutex);
    return error;
}

static void radio_serial_close(void)
{
    if (radio_serial_mutex == NULL || xSemaphoreTake(radio_serial_mutex, portMAX_DELAY) != pdTRUE) {
        return;
    }
    if (radio_serial != NULL) {
        const esp_err_t error = opencat_usb_serial_close(radio_serial);
        if (error != ESP_OK) {
            ESP_LOGW(TAG, "USB serial close returned %s", esp_err_to_name(error));
        }
        radio_serial = NULL;
    }
    xSemaphoreGive(radio_serial_mutex);
}

static void inventory_descriptor_event(const opencat_usb_descriptor_event_t *event,
                                       void *context)
{
    usb_interface_inventory_t *inventory = context;
    if (event->kind != OPENCAT_USB_DESCRIPTOR_INTERFACE ||
        inventory->seen_interfaces[event->interface_number]) {
        return;
    }
    inventory->seen_interfaces[event->interface_number] = true;
    if (inventory->interface_count < sizeof(inventory->interface_numbers)) {
        inventory->interface_numbers[inventory->interface_count++] = event->interface_number;
    }
}

static void bridge_usb_client_callback(const usb_host_client_event_msg_t *message, void *argument)
{
    (void)argument;
    usb_bridge_event_t event = {.event = message->event};
    if (message->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
        event.address = message->new_dev.address;
    } else if (message->event == USB_HOST_CLIENT_EVENT_DEV_GONE) {
        event.device = message->dev_gone.dev_hdl;
    }
    if (usb_event_queue == NULL || xQueueSend(usb_event_queue, &event, 0) != pdTRUE) {
        ESP_LOGE(TAG, "USB event queue is full; event %d was dropped", message->event);
    }
}

static bool interface_exists(const usb_interface_inventory_t *inventory, uint8_t interface_number)
{
    for (size_t index = 0U; index < inventory->interface_count; ++index) {
        if (inventory->interface_numbers[index] == interface_number) {
            return true;
        }
    }
    return false;
}

static const opencat_radio_profile_t *radio_profile_by_id(const char *profile_id)
{
    size_t count = 0U;
    const opencat_radio_profile_t *profiles = opencat_radio_profiles(&count);
    for (size_t index = 0U; index < count; ++index) {
        if (strcmp(profiles[index].profile_id, profile_id) == 0) {
            return &profiles[index];
        }
    }
    return NULL;
}

static bool open_resolved_radio(uint8_t address, const usb_device_desc_t *device_descriptor,
                                const char *manufacturer, const char *product,
                                const opencat_usb_descriptor_summary_t *summary,
                                const usb_interface_inventory_t *inventory)
{
    const uint16_t vendor_id = device_descriptor->idVendor;
    const uint16_t product_id = device_descriptor->idProduct;
    const uint16_t configured_vendor_id = bridge_config.usb_vendor_id != 0U
                                              ? bridge_config.usb_vendor_id
                                              : CONFIG_OPENCAT_BRIDGE_USB_VID;
    const uint16_t configured_product_id = bridge_config.usb_product_id != 0U
                                               ? bridge_config.usb_product_id
                                               : CONFIG_OPENCAT_BRIDGE_USB_PID;
    const bool saved_usb_identity = configured_vendor_id != 0U && configured_product_id != 0U;
    if (saved_usb_identity && (vendor_id != configured_vendor_id || product_id != configured_product_id)) {
        ESP_LOGW(TAG, "Connected USB identity differs from saved radio identity; manual confirmation is required");
        return false;
    }

    const opencat_radio_observation_t observation = {
        .usb_vendor_id = vendor_id,
        .usb_product_id = product_id,
        .usb_manufacturer = manufacturer,
        .usb_product = product,
        .cat_identification = NULL,
    };
    const opencat_radio_detection_t detection = opencat_radio_detect(&observation);
    const bool automatic_profile = strcmp(bridge_config.radio_profile, "auto") == 0;
    const bool manual_profile = strcmp(bridge_config.radio_profile, "manual") == 0;
    const opencat_radio_profile_t *profile = NULL;
    if (automatic_profile) {
        if (detection.profile != NULL && detection.confidence >= OPENCAT_DETECTION_HIGH) {
            profile = detection.profile;
        } else if (!saved_usb_identity) {
            ESP_LOGW(TAG, "Radio model is unresolved from passive USB descriptors; use the local setup page for manual selection");
            return false;
        }
    } else if (!manual_profile) {
        profile = radio_profile_by_id(bridge_config.radio_profile);
        if (profile == NULL) {
            ESP_LOGE(TAG, "Saved radio profile is not present in the profile registry");
            return false;
        }
        if (detection.profile != NULL && strcmp(detection.profile->profile_id, profile->profile_id) != 0) {
            ESP_LOGW(TAG, "Selected radio profile conflicts with passive USB product evidence");
            return false;
        }
    } else if (!saved_usb_identity) {
        ESP_LOGW(TAG, "Manual radio profile requires saved USB VID and PID");
        return false;
    }
    set_radio_detection(profile, detection);

    opencat_usb_serial_selection_t selection = opencat_usb_serial_auto_select_descriptors(
        vendor_id, product_id, summary);
    opencat_usb_serial_driver_t driver = OPENCAT_USB_SERIAL_CDC_ACM;
    uint8_t interface_index = 0U;
    if (bridge_config.usb_driver != OPENCAT_CONFIG_USB_DRIVER_AUTO) {
        driver = (opencat_usb_serial_driver_t)(bridge_config.usb_driver - 1U);
        interface_index = bridge_config.usb_interface;
        if (!interface_exists(inventory, interface_index)) {
            ESP_LOGW(TAG, "Saved serial interface %u is absent from the connected USB device", interface_index);
            return false;
        }
    } else if (selection.result == OPENCAT_USB_SERIAL_SELECT_SELECTED) {
        driver = selection.driver;
        interface_index = selection.interface_index;
    } else {
        ESP_LOGW(TAG, "USB serial driver or interface is unknown/ambiguous; select both explicitly in local setup");
        return false;
    }

    const opencat_usb_serial_config_t serial_config = {
        .driver = driver,
        .vendor_id = vendor_id,
        .product_id = product_id,
        .device_address = address,
        .interface_index = interface_index,
        .connection_timeout_ms = 2000U,
        .line = {
            .baud_rate = bridge_config.baud_rate,
            .data_bits = bridge_config.data_bits,
            .stop_bits = bridge_config.stop_bits,
            .parity = bridge_config.parity,
        },
    };
    opencat_usb_serial_device_t *opened = NULL;
    const esp_err_t error = opencat_usb_serial_open(&serial_config, &opened);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not open resolved USB serial interface: %s", esp_err_to_name(error));
        return false;
    }
    if (xSemaphoreTake(radio_serial_mutex, portMAX_DELAY) != pdTRUE) {
        (void)opencat_usb_serial_close(opened);
        return false;
    }
    radio_serial = opened;
    xSemaphoreGive(radio_serial_mutex);
    set_radio_link(true, vendor_id, product_id, interface_index, driver);
    opencat_cat_router_set_radio_connected(&cat_router, true);

    if (profile != NULL) {
        (void)snprintf(resolved_radio_profile, sizeof(resolved_radio_profile), "%s",
                       profile->profile_id);
        ESP_LOGI(TAG, "Detected radio profile %s (%s %s), confidence=%s, USB driver=%u interface=%u",
                 profile->profile_id, profile->manufacturer, profile->model,
                 opencat_detection_confidence_name(detection.confidence), (unsigned)driver,
                 interface_index);
    } else {
        (void)snprintf(resolved_radio_profile, sizeof(resolved_radio_profile), "manual");
        ESP_LOGW(TAG, "Radio model remains unresolved; applying the saved manual USB serial configuration");
    }
    return true;
}

static uint64_t rigctld_monotonic_ms(void *context)
{
    (void)context;
    return (uint64_t)esp_timer_get_time() / 1000U;
}

static void rigctld_delay_ms(uint32_t delay_ms, void *context)
{
    (void)context;
    vTaskDelay(pdMS_TO_TICKS(delay_ms));
}

static int rigctld_radio_query(const char *line, char *response,
                               size_t response_capacity, void *context)
{
    (void)context;
    if (strcmp(resolved_radio_profile, "qmx") == 0) {
        qmx_rigctld_context.transact = opencat_qmx_router_transaction;
        qmx_rigctld_context.transaction_context = &rigctld_transaction;
        qmx_rigctld_context.timeout_ms = OPENCAT_QMX_RIGCTLD_TIMEOUT_MS;
        return opencat_qmx_rigctld_query(line, response, response_capacity,
                                          &qmx_rigctld_context);
    }
    if (strcmp(resolved_radio_profile, "icom-ic7300") == 0) {
        icom_rigctld_context.transact = opencat_icom_civ_router_transaction;
        icom_rigctld_context.transaction_context = &rigctld_transaction;
        icom_rigctld_context.radio_address = OPENCAT_ICOM_CIV_DEFAULT_RADIO_ADDRESS;
        icom_rigctld_context.controller_address = OPENCAT_ICOM_CIV_DEFAULT_CONTROLLER_ADDRESS;
        icom_rigctld_context.timeout_ms = OPENCAT_ICOM_CIV_RIGCTLD_TIMEOUT_MS;
        return opencat_icom_civ_rigctld_query(line, response, response_capacity,
                                               &icom_rigctld_context);
    }
    static const char unsupported[] = "RPRT -11\n";
    if (response_capacity < sizeof(unsupported) - 1U) {
        return -1;
    }
    memcpy(response, unsupported, sizeof(unsupported) - 1U);
    return (int)(sizeof(unsupported) - 1U);
}

static void stop_tcp_service(opencat_cat_tcp_service_t *service, bool *started)
{
    if (!*started) {
        return;
    }
    opencat_cat_tcp_service_stop(service);
    while (service->task != NULL) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    *started = false;
}

static void stop_radio_tcp_services(void)
{
    stop_tcp_service(&raw_cat_service, &tcp_service_started);
    stop_tcp_service(&rigctld_service, &rigctld_service_started);
}

static void start_configured_radio_tcp_services(void)
{
    if (opencat_cat_tcp_service_init(&raw_cat_service, OPENCAT_TCP_PROTOCOL_RAW_CAT,
                                     &cat_router, NULL, NULL) == 0) {
        const int configured = opencat_cat_tcp_service_apply_config(&raw_cat_service,
                                                                    &bridge_config);
        if (configured > 0 && opencat_cat_tcp_service_start(&raw_cat_service) == 0) {
            tcp_service_started = true;
            ESP_LOGI(TAG, "Configured raw CAT TCP service is listening on port %u",
                     raw_cat_service.port);
        } else if (configured == 0) {
            ESP_LOGI(TAG, "Raw CAT TCP service is disabled in saved configuration");
        } else {
            ESP_LOGW(TAG, "Configured raw CAT TCP service could not start");
        }
    }

    if (strcmp(resolved_radio_profile, "qmx") != 0 &&
        strcmp(resolved_radio_profile, "icom-ic7300") != 0) {
        if (bridge_config.rigctld_enabled != 0U) {
            ESP_LOGW(TAG, "rigctld is enabled, but the detected/manual profile has no read-only backend");
        }
        return;
    }
    if (opencat_cat_tcp_service_init(&rigctld_service,
                                     OPENCAT_TCP_PROTOCOL_RIGCTLD_READ_ONLY,
                                     &cat_router, rigctld_radio_query, NULL) == 0) {
        const int configured = opencat_cat_tcp_service_apply_config(&rigctld_service,
                                                                    &bridge_config);
        if (configured > 0 && opencat_cat_tcp_service_start(&rigctld_service) == 0) {
            rigctld_service_started = true;
            ESP_LOGI(TAG, "Configured read-only rigctld service is listening on port %u",
                     rigctld_service.port);
        } else if (configured == 0) {
            ESP_LOGI(TAG, "rigctld service is disabled in saved configuration");
        } else {
            ESP_LOGW(TAG, "Configured rigctld service could not start");
        }
    }
}

static void usb_host_client_events_task(void *argument)
{
    usb_host_client_handle_t client = (usb_host_client_handle_t)argument;
    while (true) {
        const esp_err_t error = usb_host_client_handle_events(client, portMAX_DELAY);
        if (error != ESP_OK) {
            ESP_LOGE(TAG, "USB client event handling failed: %s", esp_err_to_name(error));
        }
    }
}

static void inspect_and_resolve_device(uint8_t address)
{
    set_usb_presence(true, 0U, 0U);
    if (tracked_usb_device != NULL) {
        ESP_LOGW(TAG, "One USB device is already tracked; ignoring address %u", address);
        return;
    }
    usb_device_handle_t device = NULL;
    esp_err_t error = usb_host_device_open(bridge_usb_client, address, &device);
    if (error != ESP_OK) {
        ESP_LOGW(TAG, "Could not open USB address %u: %s", address, esp_err_to_name(error));
        return;
    }
    const usb_device_desc_t *descriptor = NULL;
    error = usb_host_get_device_descriptor(device, &descriptor);
    if (error != ESP_OK || descriptor == NULL) {
        ESP_LOGW(TAG, "Could not inspect USB address %u: %s", address, esp_err_to_name(error));
        (void)usb_host_device_close(bridge_usb_client, device);
        return;
    }
    set_usb_presence(true, descriptor->idVendor, descriptor->idProduct);
    char manufacturer[64] = "";
    char product[64] = "";
    usb_device_info_t info = {0};
    if (usb_host_device_info(device, &info) == ESP_OK) {
        if (info.str_desc_manufacturer != NULL) {
            const uint8_t *bytes = info.str_desc_manufacturer->val;
            (void)opencat_usb_string_descriptor_to_ascii(bytes, bytes[0], manufacturer,
                                                         sizeof(manufacturer));
        }
        if (info.str_desc_product != NULL) {
            const uint8_t *bytes = info.str_desc_product->val;
            (void)opencat_usb_string_descriptor_to_ascii(bytes, bytes[0], product,
                                                         sizeof(product));
        }
    }
    ESP_LOGI(TAG, "USB connected: address=%u VID=0x%04x PID=0x%04x; strings %s/%s",
             address, descriptor->idVendor, descriptor->idProduct,
             manufacturer[0] != '\0' ? "available" : "unavailable",
             product[0] != '\0' ? "available" : "unavailable");

    const usb_config_desc_t *configuration = NULL;
    error = usb_host_get_active_config_descriptor(device, &configuration);
    if (error != ESP_OK || configuration == NULL) {
        ESP_LOGW(TAG, "USB configuration descriptor unavailable: %s", esp_err_to_name(error));
        (void)usb_host_device_close(bridge_usb_client, device);
        return;
    }
    opencat_usb_descriptor_summary_t summary = {0};
    usb_interface_inventory_t inventory = {0};
    const opencat_usb_parse_result_t parsed = opencat_usb_parse_configuration(
        (const uint8_t *)configuration, configuration->wTotalLength, &summary,
        inventory_descriptor_event, &inventory);
    if (parsed != OPENCAT_USB_PARSE_OK) {
        ESP_LOGW(TAG, "USB configuration is malformed (parser result %d); leaving radio unresolved",
                 (int)parsed);
        (void)usb_host_device_close(bridge_usb_client, device);
        return;
    }
    ESP_LOGI(TAG, "USB interfaces=%u, CDC communication=%u, CDC data=%u",
             summary.unique_interface_count, summary.unique_cdc_communication_interface_count,
             summary.unique_cdc_data_interface_count);

    tracked_usb_device = device;
    if (open_resolved_radio(address, descriptor, manufacturer, product, &summary, &inventory)) {
        start_configured_radio_tcp_services();
        ESP_LOGI(TAG, "USB serial radio link is ready; discovery sent no CAT payloads or modem-control signals");
    } else {
        ESP_LOGW(TAG, "USB device is connected but unresolved; set radio profile, driver and interface in local setup, then reconnect USB");
    }
}

static void usb_bridge_client_task(void *argument)
{
    (void)argument;
    const usb_host_client_config_t client_config = {
        .is_synchronous = false,
        .max_num_event_msg = 8,
        .async = {.client_event_callback = bridge_usb_client_callback, .callback_arg = NULL},
    };
    esp_err_t error = usb_host_client_register(&client_config, &bridge_usb_client);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not register USB Host client: %s", esp_err_to_name(error));
        vTaskDelete(NULL);
        return;
    }
    if (xTaskCreate(usb_host_client_events_task, "usb_client_events", 4096,
                    bridge_usb_client, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Could not create USB client event handler");
        vTaskDelete(NULL);
        return;
    }
    while (true) {
        usb_bridge_event_t event;
        if (xQueueReceive(usb_event_queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (event.event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
            inspect_and_resolve_device(event.address);
        } else if (event.event == USB_HOST_CLIENT_EVENT_DEV_GONE) {
            if (event.device == tracked_usb_device) {
                ESP_LOGI(TAG, "Tracked USB radio disconnected; closing serial and releasing CAT ownership");
                opencat_cat_router_set_radio_connected(&cat_router, false);
                stop_radio_tcp_services();
                radio_serial_close();
                tracked_usb_device = NULL;
                set_usb_presence(false, 0U, 0U);
                (void)usb_host_device_close(bridge_usb_client, event.device);
                (void)opencat_cat_router_release(&cat_router, OPENCAT_CAT_CLIENT_BLE);
                ESP_LOGI(TAG, "Radio link is waiting for USB reconnect");
            } else if (event.device != NULL) {
                set_usb_presence(false, 0U, 0U);
                (void)usb_host_device_close(bridge_usb_client, event.device);
            }
        }
    }
}

static esp_err_t start_usb_discovery(void)
{
    const usb_host_config_t host_config = {
        .skip_phy_setup = false,
        .intr_flags = ESP_INTR_FLAG_LEVEL1,
    };
    esp_err_t error = usb_host_install(&host_config);
    if (error != ESP_OK) {
        return error;
    }
    radio_serial_mutex = xSemaphoreCreateMutex();
    usb_event_queue = xQueueCreate(8, sizeof(usb_bridge_event_t));
    if (radio_serial_mutex == NULL || usb_event_queue == NULL) {
        return ESP_ERR_NO_MEM;
    }
    error = opencat_usb_serial_driver_install();
    if (error != ESP_OK) {
        return error;
    }
    if (xTaskCreate(usb_host_library_task, "usb_host_lib", 4096, NULL, 5, NULL) != pdPASS ||
        xTaskCreate(usb_bridge_client_task, "usb_bridge_client", 5120, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "USB Host discovery is active; waiting for a radio or serial adapter");
    return ESP_OK;
}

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
    bool warned_notify_backpressure = false;
    bool radio_receive_enabled = false;
    bool radio_availability_seen = false;
    uint64_t radio_available_since_ms = 0U;
    opencat_cat_client_t observed_owner = OPENCAT_CAT_CLIENT_NONE;
    while (true) {
        const bool radio_available = radio_is_available();
        const uint64_t now_ms = (uint64_t)esp_timer_get_time() / 1000U;
        if (!radio_available) {
            radio_availability_seen = false;
            radio_receive_enabled = false;
        } else if (!radio_availability_seen) {
            radio_availability_seen = true;
            radio_available_since_ms = now_ms;
            ESP_LOGI(TAG, "Waiting %u ms for USB radio startup output to settle",
                     (unsigned)OPENCAT_RADIO_STARTUP_SETTLE_MS);
        }
        const bool radio_ready = radio_available && radio_availability_seen &&
                                 now_ms - radio_available_since_ms >= OPENCAT_RADIO_STARTUP_SETTLE_MS;
        const bool connected = opencat_ble_nus_notifications_enabled() && radio_ready;
        if (connected && !owns_session) {
            owns_session = opencat_cat_router_claim(&cat_router, OPENCAT_CAT_CLIENT_BLE);
            if (owns_session) {
                ESP_LOGI(TAG, "BLE NUS acquired the CAT session");
            }
            if (!owns_session && !warned_busy) {
                ESP_LOGW(TAG, "BLE client could not acquire the CAT session; another transport owns it");
                warned_busy = true;
            }
        } else if (!connected && owns_session) {
            (void)opencat_cat_router_release(&cat_router, OPENCAT_CAT_CLIENT_BLE);
            ESP_LOGI(TAG, "BLE NUS released the CAT session");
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
        if (radio_available && !radio_ready) {
            /* Keep RX disabled and hold CAT requests until the radio's startup burst has passed. */
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (owner != OPENCAT_CAT_CLIENT_NONE && !radio_receive_enabled) {
            if (radio_serial_receive_enable() == ESP_OK) {
                radio_receive_enabled = true;
                ESP_LOGI(TAG, "USB serial RX enabled for the active CAT owner");
            }
        }
        if (owner != observed_owner) {
            observed_owner = owner;
            pending_to_radio_length = 0;
            pending_from_radio_length = pending_from_radio_offset = 0;
            pending_to_client_length = pending_to_client_offset = 0;
        }
        if (owner == OPENCAT_CAT_CLIENT_NONE) {
            if (radio_available) {
                /* Discard unsolicited radio output while no subscribed CAT client owns the session. */
                for (size_t drained = 0U; drained < OPENCAT_USB_SERIAL_RX_QUEUE_DEPTH; ++drained) {
                    size_t discarded_length = 0U;
                    if (radio_serial_read(from_radio, sizeof(from_radio), 0U,
                                          &discarded_length) != ESP_OK) {
                        break;
                    }
                }
            }
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (!radio_available) {
            pending_to_radio_length = 0U;
            pending_from_radio_length = pending_from_radio_offset = 0U;
            pending_to_client_length = pending_to_client_offset = 0U;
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
                error = radio_serial_write(to_radio, pending_to_radio_length, 250U);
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
            error = radio_serial_read(from_radio, sizeof(from_radio), 10U, &length);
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
                if (!warned_notify_backpressure) {
                    ESP_LOGW(TAG, "BLE NUS notification queue is backpressured: %s",
                             esp_err_to_name(error));
                    warned_notify_backpressure = true;
                }
                vTaskDelay(pdMS_TO_TICKS(20));
            } else if (pending_to_client_offset == pending_to_client_length) {
                warned_notify_backpressure = false;
            }
        }
    }
}

#endif

void app_main(void)
{
    opencat_debug_log_start();
    bridge_boot_reset_reason = esp_reset_reason();
    ESP_LOGI(TAG, "Reset reason: %d", (int)bridge_boot_reset_reason);
    if (bridge_boot_reset_reason == ESP_RST_BROWNOUT) {
        ESP_LOGE(TAG, "Brownout reset detected; inspect the board supply and USB load");
    }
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
    opencat_runtime_status_t initial_status = {
        .raw_tcp_enabled = bridge_config.raw_tcp_enabled != 0U,
        .rigctld_enabled = bridge_config.rigctld_enabled != 0U,
    };
    update_runtime_status(&initial_status);
    error = start_local_setup();
    if (error != ESP_OK) {
        ESP_LOGW(TAG, "BLE CAT can start, but local configuration is unavailable");
    }
    ESP_LOGW(TAG, "Bridge mode selected; transparent CAT can carry commands that cause radio transmission");
    ESP_LOGW(TAG, "The board USB VBUS circuitry and radio compatibility are not hardware validated");

    error = opencat_ble_management_set_status_provider(ble_management_status_provider, NULL);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not register BLE management status provider: %s",
                 esp_err_to_name(error));
        return;
    }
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
    cat_router_initialized = true;
    rigctld_transaction.router = &cat_router;
    rigctld_transaction.monotonic_ms = rigctld_monotonic_ms;
    rigctld_transaction.delay_ms = rigctld_delay_ms;
    rigctld_transaction.clock_context = NULL;
    opencat_cat_router_set_radio_connected(&cat_router, false);
    error = start_usb_discovery();
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "USB discovery could not start; BLE NUS remains available without CAT forwarding: %s",
                 esp_err_to_name(error));
        return;
    }
    if (xTaskCreate(byte_bridge_task, "opencat_byte_bridge", 6144, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Could not create byte bridge task");
    }
#else
    ESP_LOGI(TAG, "Radio link disabled; configure a manual USB VID/PID and serial profile to enable forwarding");
#endif
}
