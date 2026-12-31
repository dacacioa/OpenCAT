#include "opencat_ble_nus.h"

#include <string.h>
#include <stdbool.h>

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

static StreamBufferHandle_t rx_stream;
static uint16_t tx_value_handle;
static volatile uint16_t connection_handle = BLE_HS_CONN_HANDLE_NONE;
static volatile bool notifications_enabled;
static bool service_enabled;
static bool stack_initialized;
static bool host_synced;
static uint8_t own_address_type;
static int gap_event(struct ble_gap_event *event, void *argument);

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

static const struct ble_gatt_chr_def characteristics[] = {
    {.uuid = &rx_uuid.u, .access_cb = access_characteristic,
     .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP},
    {.uuid = &tx_uuid.u, .val_handle = &tx_value_handle, .flags = BLE_GATT_CHR_F_NOTIFY},
    {0},
};
static const struct ble_gatt_svc_def services[] = {
    {.type = BLE_GATT_SVC_TYPE_PRIMARY, .uuid = &service_uuid.u, .characteristics = characteristics},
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
    if (error == 0) error = ble_gatts_add_svcs(services);
    if (error == 0) error = ble_svc_gap_device_name_set("OpenCAT");
    if (error != 0) {
        return ESP_FAIL;
    }
    stack_initialized = true;
    service_enabled = true;
    nimble_port_freertos_init(host_task);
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
