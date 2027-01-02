#include "usb_serial.h"

#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "usb/cdc_acm_host.h"
#include "usb/vcp_cp210x.h"
#include "usb/vcp_ftdi.h"
#include "usb/vcp_ch34x.h"

static const char *TAG = "opencat_usb_serial";

typedef struct {
    size_t length;
    uint8_t bytes[OPENCAT_USB_SERIAL_RX_CHUNK_SIZE];
} receive_chunk_t;

struct opencat_usb_serial_device {
    cdc_acm_dev_hdl_t handle;
    QueueHandle_t receive_queue;
    atomic_bool receive_enabled;
    bool receive_queue_saturated;
};

static bool receive_callback(const uint8_t *data, size_t data_len, void *user_arg)
{
    opencat_usb_serial_device_t *device = user_arg;
    if (device == NULL || data == NULL || data_len == 0) {
        return false;
    }
    /* The CDC driver polls immediately; discard unsolicited startup bytes until line setup is done. */
    if (!atomic_load_explicit(&device->receive_enabled, memory_order_acquire)) {
        return true;
    }
    if (data_len > OPENCAT_USB_SERIAL_RX_CHUNK_SIZE) {
        ESP_LOGE(TAG, "CDC RX callback received oversized chunk: %u bytes", (unsigned)data_len);
        return false;
    }
    receive_chunk_t chunk = {.length = data_len};
    memcpy(chunk.bytes, data, data_len);
    if (xQueueSend(device->receive_queue, &chunk, 0) != pdTRUE) {
        if (!device->receive_queue_saturated) {
            ESP_LOGW(TAG, "CDC RX queue saturated at %u/%u chunks",
                     (unsigned)uxQueueMessagesWaiting(device->receive_queue),
                     (unsigned)OPENCAT_USB_SERIAL_RX_QUEUE_DEPTH);
            device->receive_queue_saturated = true;
        }
        return false;
    }
    device->receive_queue_saturated = false;
    return true;
}

static bool valid_config(const opencat_usb_serial_config_t *config)
{
    return config != NULL && config->line.baud_rate > 0 && config->line.data_bits >= 5 &&
           config->line.data_bits <= 8 && (config->line.stop_bits == 1 || config->line.stop_bits == 2) &&
           config->line.parity <= 2 &&
           opencat_usb_serial_id_matches(config->driver, config->vendor_id, config->product_id);
}

esp_err_t opencat_usb_serial_driver_install(void)
{
    const cdc_acm_host_driver_config_t driver_config = {
        .driver_task_stack_size = 4096,
        .driver_task_priority = 5,
        .xCoreID = 0,
        .new_dev_cb = NULL,
    };
    return cdc_acm_host_install(&driver_config);
}

esp_err_t opencat_usb_serial_driver_uninstall(void)
{
    return cdc_acm_host_uninstall();
}

esp_err_t opencat_usb_serial_open(const opencat_usb_serial_config_t *config,
                                  opencat_usb_serial_device_t **device_out)
{
    if (!valid_config(config) || device_out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *device_out = NULL;
    opencat_usb_serial_device_t *device = calloc(1, sizeof(*device));
    if (device == NULL) {
        return ESP_ERR_NO_MEM;
    }
    device->receive_queue = xQueueCreate(OPENCAT_USB_SERIAL_RX_QUEUE_DEPTH, sizeof(receive_chunk_t));
    if (device->receive_queue == NULL) {
        free(device);
        return ESP_ERR_NO_MEM;
    }
    atomic_init(&device->receive_enabled, false);

    const cdc_acm_host_device_config_t device_config = {
        .connection_timeout_ms = config->connection_timeout_ms,
        .out_buffer_size = OPENCAT_USB_SERIAL_RX_CHUNK_SIZE,
        .in_buffer_size = OPENCAT_USB_SERIAL_RX_CHUNK_SIZE,
        .event_cb = NULL,
        .data_cb = receive_callback,
        .user_arg = device,
    };
    esp_err_t err;
    if (config->driver == OPENCAT_USB_SERIAL_CP210X) {
        err = cp210x_vcp_open(config->product_id, config->interface_index,
                              &device_config, &device->handle);
    } else if (config->driver == OPENCAT_USB_SERIAL_FTDI) {
        err = ftdi_vcp_open(config->product_id, config->interface_index,
                            &device_config, &device->handle);
    } else if (config->driver == OPENCAT_USB_SERIAL_CH34X) {
        err = ch34x_vcp_open(config->product_id, config->interface_index,
                             &device_config, &device->handle);
    } else {
        const cdc_acm_host_open_config_t open_config = {
            .vid = config->vendor_id,
            .pid = config->product_id,
            .interface_idx = config->interface_index,
            .dev_addr = config->device_address == 0 ? CDC_HOST_ANY_DEV_ADDR : config->device_address,
            .connection_timeout_ms = config->connection_timeout_ms,
            .out_buffer_size = OPENCAT_USB_SERIAL_RX_CHUNK_SIZE,
            .in_buffer_size = OPENCAT_USB_SERIAL_RX_CHUNK_SIZE,
            .event_cb = NULL,
            .data_cb = receive_callback,
            .user_arg = device,
        };
        err = cdc_acm_host_open(&open_config, &device->handle);
    }
    if (err != ESP_OK) {
        vQueueDelete(device->receive_queue);
        free(device);
        return err;
    }

    cdc_acm_line_coding_t line = {
        .dwDTERate = config->line.baud_rate,
        .bCharFormat = config->line.stop_bits == 1U ? 0U : 2U,
        .bParityType = config->line.parity,
        .bDataBits = config->line.data_bits,
    };
    err = cdc_acm_host_line_coding_set(device->handle, &line);
    if (err == ESP_OK) {
        /* Never assert modem-control lines automatically. */
        err = cdc_acm_host_set_control_line_state(device->handle, false, false);
    }
    if (err != ESP_OK) {
        cdc_acm_host_close(device->handle);
        vQueueDelete(device->receive_queue);
        free(device);
        return err;
    }
    *device_out = device;
    return ESP_OK;
}

esp_err_t opencat_usb_serial_receive_enable(opencat_usb_serial_device_t *device)
{
    if (device == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    atomic_store_explicit(&device->receive_enabled, true, memory_order_release);
    return ESP_OK;
}

esp_err_t opencat_usb_serial_write(opencat_usb_serial_device_t *device, const uint8_t *data,
                                   size_t length, uint32_t timeout_ms)
{
    if (device == NULL || data == NULL || length == 0) {
        return ESP_ERR_INVALID_ARG;
    }
    return cdc_acm_host_data_tx_blocking(device->handle, data, length, timeout_ms);
}

esp_err_t opencat_usb_serial_read(opencat_usb_serial_device_t *device, uint8_t *data,
                                  size_t capacity, uint32_t timeout_ms, size_t *bytes_read)
{
    if (device == NULL || data == NULL || capacity == 0 || bytes_read == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *bytes_read = 0;
    receive_chunk_t chunk;
    if (xQueuePeek(device->receive_queue, &chunk, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    if (capacity < chunk.length) {
        return ESP_ERR_INVALID_SIZE;
    }
    if (xQueueReceive(device->receive_queue, &chunk, 0) != pdTRUE) {
        return ESP_ERR_INVALID_STATE;
    }
    memcpy(data, chunk.bytes, chunk.length);
    *bytes_read = chunk.length;
    return ESP_OK;
}

esp_err_t opencat_usb_serial_close(opencat_usb_serial_device_t *device)
{
    if (device == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err = cdc_acm_host_close(device->handle);
    if (err == ESP_OK) {
        vQueueDelete(device->receive_queue);
        free(device);
    }
    return err;
}
