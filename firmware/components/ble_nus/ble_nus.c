#include "opencat_ble_nus.h"

#include <string.h>
#include <stdbool.h>
#include <stdio.h>

#include "ble_nus_chunks.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/stream_buffer.h"
#include "host/ble_hs.h"
#include "host/ble_hs_mbuf.h"
#include "host/ble_gatt.h"
#include "host/ble_uuid.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

static const char *TAG = "opencat_nus";
static const ble_uuid128_t service_uuid = BLE_UUID128_INIT(
    0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x01, 0x00, 0x40, 0x6e);
static const ble_uuid128_t rx_uuid = BLE_UUID128_INIT(
    0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x02, 0x00, 0x40, 0x6e);
static const ble_uuid128_t tx_uuid = BLE_UUID128_INIT(
    0x9e, 0xca, 0xdc, 0x24, 0x0e, 0xe5, 0xa9, 0xe0, 0x93, 0xf3, 0xa3, 0xb5, 0x03, 0x00, 0x40, 0x6e);

/* Canonical UUIDs are documented in docs/protocols/ble-management.md. */
static const ble_uuid128_t management_service_uuid = BLE_UUID128_INIT(
    0x00, 0x54, 0x41, 0x43, 0x50, 0x4f, 0x4f, 0x8e, 0x3d, 0x4c, 0x2b, 0x1a, 0x01, 0xc0, 0xa1, 0xd1);
static const ble_uuid128_t management_device_info_uuid = BLE_UUID128_INIT(
    0x00, 0x54, 0x41, 0x43, 0x50, 0x4f, 0x4f, 0x8e, 0x3d, 0x4c, 0x2b, 0x1a, 0x02, 0xc0, 0xa1, 0xd1);
static const ble_uuid128_t management_radio_identity_uuid = BLE_UUID128_INIT(
    0x00, 0x54, 0x41, 0x43, 0x50, 0x4f, 0x4f, 0x8e, 0x3d, 0x4c, 0x2b, 0x1a, 0x03, 0xc0, 0xa1, 0xd1);
static const ble_uuid128_t management_usb_status_uuid = BLE_UUID128_INIT(
    0x00, 0x54, 0x41, 0x43, 0x50, 0x4f, 0x4f, 0x8e, 0x3d, 0x4c, 0x2b, 0x1a, 0x04, 0xc0, 0xa1, 0xd1);
static const ble_uuid128_t management_serial_settings_uuid = BLE_UUID128_INIT(
    0x00, 0x54, 0x41, 0x43, 0x50, 0x4f, 0x4f, 0x8e, 0x3d, 0x4c, 0x2b, 0x1a, 0x05, 0xc0, 0xa1, 0xd1);
static const ble_uuid128_t management_diagnostics_uuid = BLE_UUID128_INIT(
    0x00, 0x54, 0x41, 0x43, 0x50, 0x4f, 0x4f, 0x8e, 0x3d, 0x4c, 0x2b, 0x1a, 0x06, 0xc0, 0xa1, 0xd1);
static const ble_uuid128_t management_capabilities_uuid = BLE_UUID128_INIT(
    0x00, 0x54, 0x41, 0x43, 0x50, 0x4f, 0x4f, 0x8e, 0x3d, 0x4c, 0x2b, 0x1a, 0x07, 0xc0, 0xa1, 0xd1);

static StreamBufferHandle_t rx_stream;
static uint16_t tx_value_handle;
static volatile uint16_t connection_handle = BLE_HS_CONN_HANDLE_NONE;
static volatile bool notifications_enabled;
static bool service_enabled;
static bool stack_initialized;
static bool host_synced;
static uint8_t own_address_type;
static opencat_ble_management_status_provider_t management_status_provider;
static void *management_status_context;
static int gap_event(struct ble_gap_event *event, void *argument);

typedef enum {
    MANAGEMENT_DEVICE_INFO = 1,
    MANAGEMENT_RADIO_IDENTITY,
    MANAGEMENT_USB_STATUS,
    MANAGEMENT_SERIAL_SETTINGS,
    MANAGEMENT_DIAGNOSTICS,
    MANAGEMENT_CAPABILITIES,
} management_characteristic_t;
static management_characteristic_t management_device_info_id = MANAGEMENT_DEVICE_INFO;
static management_characteristic_t management_radio_identity_id = MANAGEMENT_RADIO_IDENTITY;
static management_characteristic_t management_usb_status_id = MANAGEMENT_USB_STATUS;
static management_characteristic_t management_serial_settings_id = MANAGEMENT_SERIAL_SETTINGS;
static management_characteristic_t management_diagnostics_id = MANAGEMENT_DIAGNOSTICS;
static management_characteristic_t management_capabilities_id = MANAGEMENT_CAPABILITIES;

static int access_characteristic(uint16_t connection, uint16_t attr_handle,
                                 struct ble_gatt_access_ctxt *context, void *argument)
{
    (void)connection;
    (void)attr_handle;
    (void)argument;
    if (context->op != BLE_GATT_ACCESS_OP_WRITE_CHR || rx_stream == NULL) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    const size_t length = OS_MBUF_PKTLEN(context->om);
    uint8_t packet[OPENCAT_BLE_NUS_RX_CAPACITY];
    uint16_t copied_length = 0;
    if (length == 0U || length > sizeof(packet) ||
        ble_hs_mbuf_to_flat(context->om, packet, sizeof(packet), &copied_length) != 0 ||
        copied_length != length) {
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }
    if (xStreamBufferSend(rx_stream, packet, length, 0) != length) {
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    return 0;
}

static int deny_notify_characteristic_access(uint16_t connection, uint16_t attr_handle,
                                             struct ble_gatt_access_ctxt *context,
                                             void *argument)
{
    (void)connection;
    (void)attr_handle;
    (void)argument;
    return context->op == BLE_GATT_ACCESS_OP_READ_CHR
               ? BLE_ATT_ERR_READ_NOT_PERMITTED
               : BLE_ATT_ERR_WRITE_NOT_PERMITTED;
}

static int access_management_characteristic(uint16_t connection, uint16_t attr_handle,
                                            struct ble_gatt_access_ctxt *context,
                                            void *argument)
{
    (void)connection;
    (void)attr_handle;
    if (context->op != BLE_GATT_ACCESS_OP_READ_CHR || argument == NULL) {
        return BLE_ATT_ERR_READ_NOT_PERMITTED;
    }

    opencat_ble_management_status_t status = {
        .firmware_version = "unavailable",
        .hardware_version = "unverified",
        .radio_profile = "unresolved",
        .radio_model = "unknown",
        .detection_confidence = "none",
        .usb_status = "not connected",
        .serial_settings = "unconfigured",
        .diagnostics = "No diagnostics available",
        .capabilities = "NUS;management-read-only",
    };
    if (management_status_provider != NULL &&
        management_status_provider(&status, management_status_context) != ESP_OK) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    status.firmware_version[sizeof(status.firmware_version) - 1U] = '\0';
    status.hardware_version[sizeof(status.hardware_version) - 1U] = '\0';
    status.radio_profile[sizeof(status.radio_profile) - 1U] = '\0';
    status.radio_model[sizeof(status.radio_model) - 1U] = '\0';
    status.detection_confidence[sizeof(status.detection_confidence) - 1U] = '\0';
    status.usb_status[sizeof(status.usb_status) - 1U] = '\0';
    status.serial_settings[sizeof(status.serial_settings) - 1U] = '\0';
    status.diagnostics[sizeof(status.diagnostics) - 1U] = '\0';
    status.capabilities[sizeof(status.capabilities) - 1U] = '\0';

    char value[192];
    const management_characteristic_t characteristic =
        *(const management_characteristic_t *)argument;
    switch (characteristic) {
    case MANAGEMENT_DEVICE_INFO:
        (void)snprintf(value, sizeof(value), "firmware=%s;hardware=%s",
                       status.firmware_version, status.hardware_version);
        break;
    case MANAGEMENT_RADIO_IDENTITY:
        (void)snprintf(value, sizeof(value), "profile=%s;model=%s;confidence=%s",
                       status.radio_profile, status.radio_model,
                       status.detection_confidence);
        break;
    case MANAGEMENT_USB_STATUS:
        (void)snprintf(value, sizeof(value), "%s", status.usb_status);
        break;
    case MANAGEMENT_SERIAL_SETTINGS:
        (void)snprintf(value, sizeof(value), "%s", status.serial_settings);
        break;
    case MANAGEMENT_DIAGNOSTICS:
        (void)snprintf(value, sizeof(value), "%s", status.diagnostics);
        break;
    case MANAGEMENT_CAPABILITIES:
        (void)snprintf(value, sizeof(value), "%s", status.capabilities);
        break;
    default:
        return BLE_ATT_ERR_INVALID_HANDLE;
    }
    const size_t length = strnlen(value, sizeof(value));
    /* NimBLE calls this handler again with a non-zero offset for ATT long reads. */
    if ((size_t)context->offset > length) {
        return BLE_ATT_ERR_INVALID_OFFSET;
    }
    const size_t remaining = length - (size_t)context->offset;
    return os_mbuf_append(context->om, value + context->offset, remaining) == 0
               ? 0
               : BLE_ATT_ERR_INSUFFICIENT_RES;
}

static const struct ble_gatt_chr_def management_characteristics[] = {
    {.uuid = &management_device_info_uuid.u, .access_cb = access_management_characteristic,
     .arg = &management_device_info_id, .flags = BLE_GATT_CHR_F_READ},
    {.uuid = &management_radio_identity_uuid.u, .access_cb = access_management_characteristic,
     .arg = &management_radio_identity_id, .flags = BLE_GATT_CHR_F_READ},
    {.uuid = &management_usb_status_uuid.u, .access_cb = access_management_characteristic,
     .arg = &management_usb_status_id, .flags = BLE_GATT_CHR_F_READ},
    {.uuid = &management_serial_settings_uuid.u, .access_cb = access_management_characteristic,
     .arg = &management_serial_settings_id, .flags = BLE_GATT_CHR_F_READ},
    {.uuid = &management_diagnostics_uuid.u, .access_cb = access_management_characteristic,
     .arg = &management_diagnostics_id, .flags = BLE_GATT_CHR_F_READ},
    {.uuid = &management_capabilities_uuid.u, .access_cb = access_management_characteristic,
     .arg = &management_capabilities_id, .flags = BLE_GATT_CHR_F_READ},
    {0},
};

static const struct ble_gatt_chr_def characteristics[] = {
    {.uuid = &rx_uuid.u, .access_cb = access_characteristic,
     .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP},
    {.uuid = &tx_uuid.u, .access_cb = deny_notify_characteristic_access,
     .val_handle = &tx_value_handle, .flags = BLE_GATT_CHR_F_NOTIFY},
    {0},
};
static const struct ble_gatt_svc_def services[] = {
    {.type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = &service_uuid.u, .characteristics = characteristics},
    {.type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = &management_service_uuid.u,
     .characteristics = management_characteristics},
    {0},
};

static void advertise(void)
{
    struct ble_hs_adv_fields fields;
    memset(&fields, 0, sizeof(fields));
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (const uint8_t *)"OpenCAT";
    fields.name_len = 7;
    fields.name_is_complete = 1;
    fields.uuids128 = (ble_uuid128_t *)&service_uuid;
    fields.num_uuids128 = 1;
    fields.uuids128_is_complete = 1;
    int result = ble_gap_adv_set_fields(&fields);
    if (result != 0) {
        ESP_LOGE(TAG, "Could not set advertising fields: %d", result);
        return;
    }
    struct ble_gap_adv_params parameters;
    memset(&parameters, 0, sizeof(parameters));
    parameters.conn_mode = BLE_GAP_CONN_MODE_UND;
    parameters.disc_mode = BLE_GAP_DISC_MODE_GEN;
    result = ble_gap_adv_start(own_address_type, NULL, BLE_HS_FOREVER, &parameters, gap_event, NULL);
    if (result != 0) {
        ESP_LOGE(TAG, "Could not start advertising: %d", result);
    } else {
        ESP_LOGI(TAG, "Advertising connectably as OpenCAT with Nordic UART Service");
    }
}

static int gap_event(struct ble_gap_event *event, void *argument)
{
    (void)argument;
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            connection_handle = event->connect.conn_handle;
            notifications_enabled = false;
            ESP_LOGI(TAG, "NUS client connected");
        } else {
            if (service_enabled) advertise();
        }
        return 0;
    case BLE_GAP_EVENT_DISCONNECT:
        connection_handle = BLE_HS_CONN_HANDLE_NONE;
        notifications_enabled = false;
        if (rx_stream != NULL) {
            xStreamBufferReset(rx_stream);
        }
        ESP_LOGI(TAG, "NUS client disconnected");
        if (service_enabled) advertise();
        return 0;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if (event->subscribe.attr_handle == tx_value_handle) {
            notifications_enabled = event->subscribe.cur_notify;
            ESP_LOGI(TAG, "NUS TX notifications %s",
                     notifications_enabled ? "enabled" : "disabled");
        }
        return 0;
    case BLE_GAP_EVENT_MTU:
        return 0;
    default:
        return 0;
    }
}

static void on_sync(void)
{
    host_synced = true;
    if (service_enabled && ble_hs_id_infer_auto(0, &own_address_type) == 0) {
        advertise();
    }
}

static void host_task(void *argument)
{
    (void)argument;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t opencat_ble_nus_start(void)
{
    if (stack_initialized) {
        service_enabled = true;
        if (host_synced && connection_handle == BLE_HS_CONN_HANDLE_NONE) advertise();
        return ESP_OK;
    }
    rx_stream = xStreamBufferCreate(OPENCAT_BLE_NUS_RX_CAPACITY, 1);
    if (rx_stream == NULL) {
        return ESP_ERR_NO_MEM;
    }
    /* Per-notification NimBLE INFO logs can delay the USB serial consumer under CAT polling. */
    esp_log_level_set("NimBLE", ESP_LOG_WARN);
    esp_err_t error = nimble_port_init();
    if (error != ESP_OK) {
        vStreamBufferDelete(rx_stream);
        rx_stream = NULL;
        return error;
    }
    ble_hs_cfg.sync_cb = on_sync;
    ble_svc_gap_init();
    ble_svc_gatt_init();
    error = ble_gatts_count_cfg(services);
    if (error != 0) {
        ESP_LOGE(TAG, "Could not count GATT service attributes: %d", error);
        return ESP_FAIL;
    }
    error = ble_gatts_add_svcs(services);
    if (error != 0) {
        ESP_LOGE(TAG, "Could not register GATT services: %d", error);
        return ESP_FAIL;
    }
    error = ble_svc_gap_device_name_set("OpenCAT");
    if (error != 0) {
        ESP_LOGE(TAG, "Could not set GAP device name: %d", error);
        return ESP_FAIL;
    }
    stack_initialized = true;
    service_enabled = true;
    nimble_port_freertos_init(host_task);
    return ESP_OK;
}

esp_err_t opencat_ble_management_set_status_provider(
    opencat_ble_management_status_provider_t provider, void *context)
{
    if (stack_initialized) {
        return ESP_ERR_INVALID_STATE;
    }
    management_status_provider = provider;
    management_status_context = context;
    return ESP_OK;
}

esp_err_t opencat_ble_nus_stop(void)
{
    service_enabled = false;
    int result = ble_gap_adv_stop();
    if (result != 0 && result != BLE_HS_EALREADY) {
        return ESP_FAIL;
    }
    if (connection_handle != BLE_HS_CONN_HANDLE_NONE) {
        result = ble_gap_terminate(connection_handle, BLE_ERR_REM_USER_CONN_TERM);
        if (result != 0) {
            return ESP_FAIL;
        }
    }
    notifications_enabled = false;
    connection_handle = BLE_HS_CONN_HANDLE_NONE;
    if (rx_stream != NULL) {
        xStreamBufferReset(rx_stream);
    }
    return ESP_OK;
}

esp_err_t opencat_ble_nus_read(uint8_t *destination, size_t capacity,
                               size_t *bytes_read, uint32_t timeout_ms)
{
    if (destination == NULL || capacity == 0U || bytes_read == NULL || rx_stream == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *bytes_read = xStreamBufferReceive(rx_stream, destination, capacity, pdMS_TO_TICKS(timeout_ms));
    return *bytes_read == 0U ? ESP_ERR_TIMEOUT : ESP_OK;
}

esp_err_t opencat_ble_nus_notify(const uint8_t *data, size_t length)
{
    size_t sent = 0;
    esp_err_t error = opencat_ble_nus_notify_some(data, length, &sent);
    return error == ESP_OK && sent == length ? ESP_OK : error == ESP_OK ? ESP_FAIL : error;
}

esp_err_t opencat_ble_nus_notify_some(const uint8_t *data, size_t length, size_t *bytes_sent)
{
    if (bytes_sent == NULL) return ESP_ERR_INVALID_ARG;
    *bytes_sent = 0;
    if ((data == NULL && length != 0U) || connection_handle == BLE_HS_CONN_HANDLE_NONE || !notifications_enabled) {
        return ESP_ERR_INVALID_STATE;
    }
    const uint16_t mtu = ble_att_mtu(connection_handle);
    while (length > 0U) {
        const size_t chunk = opencat_ble_nus_chunk_size(mtu, length);
        if (chunk == 0U) return ESP_ERR_INVALID_SIZE;
        struct os_mbuf *packet = ble_hs_mbuf_from_flat(data, chunk);
        if (packet == NULL) return ESP_ERR_NO_MEM;
        const int result = ble_gatts_notify_custom(connection_handle, tx_value_handle, packet);
        if (result != 0) {
            os_mbuf_free_chain(packet);
            return ESP_FAIL;
        }
        data += chunk;
        length -= chunk;
        *bytes_sent += chunk;
    }
    return ESP_OK;
}

bool opencat_ble_nus_is_connected(void)
{
    return connection_handle != BLE_HS_CONN_HANDLE_NONE;
}

bool opencat_ble_nus_notifications_enabled(void)
{
    return opencat_ble_nus_is_connected() && notifications_enabled;
}
