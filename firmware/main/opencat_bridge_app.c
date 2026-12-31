#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "opencat_ble_nus.h"
#include "usb/usb_host.h"
#include "usb_serial.h"

static const char *TAG = "opencat_bridge";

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
    uint8_t outgoing[OPENCAT_USB_SERIAL_RX_CHUNK_SIZE];
    size_t pending_radio_length = 0;
    size_t pending_client_length = 0;
    while (true) {
        size_t length = 0;
        esp_err_t error = ESP_OK;
        if (pending_client_length == 0) {
            error = opencat_ble_nus_read(incoming, sizeof(incoming), &length, 10);
            if (error == ESP_OK && length > 0) {
                pending_client_length = length;
            }
        }
        if (pending_client_length > 0) {
            error = opencat_usb_serial_write(radio_serial, incoming, pending_client_length, 250);
            if (error != ESP_OK) {
                ESP_LOGW(TAG, "Radio serial write is backpressured; retaining client data: %s",
                         esp_err_to_name(error));
                vTaskDelay(pdMS_TO_TICKS(20));
            } else {
                pending_client_length = 0;
            }
        }

        if (pending_radio_length == 0) {
            error = opencat_usb_serial_read(radio_serial, outgoing, sizeof(outgoing), 10, &length);
            if (error == ESP_OK && length > 0) {
                pending_radio_length = length;
            }
        }
        if (pending_radio_length > 0) {
            error = opencat_ble_nus_notify(outgoing, pending_radio_length);
            if (error != ESP_OK) {
                ESP_LOGW(TAG, "BLE notification is backpressured; retaining radio response chunk: %s",
                         esp_err_to_name(error));
                vTaskDelay(pdMS_TO_TICKS(20));
            } else {
                pending_radio_length = 0;
            }
        }
    }
}

static esp_err_t start_radio_serial(void)
{
    if (CONFIG_OPENCAT_BRIDGE_USB_VID == 0 || CONFIG_OPENCAT_BRIDGE_USB_PID == 0) {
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
    const opencat_usb_serial_config_t serial_config = {
#if CONFIG_OPENCAT_BRIDGE_USB_CP210X
        .driver = OPENCAT_USB_SERIAL_CP210X,
#else
        .driver = OPENCAT_USB_SERIAL_CDC_ACM,
#endif
        .vendor_id = CONFIG_OPENCAT_BRIDGE_USB_VID,
        .product_id = CONFIG_OPENCAT_BRIDGE_USB_PID,
        .device_address = CONFIG_OPENCAT_BRIDGE_USB_ADDRESS,
        .interface_index = CONFIG_OPENCAT_BRIDGE_USB_INTERFACE,
        .connection_timeout_ms = 1000,
        .line = {
            .baud_rate = CONFIG_OPENCAT_BRIDGE_BAUD_RATE,
            .data_bits = CONFIG_OPENCAT_BRIDGE_DATA_BITS,
            .stop_bits = CONFIG_OPENCAT_BRIDGE_STOP_BITS,
            .parity = CONFIG_OPENCAT_BRIDGE_PARITY,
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
    ESP_LOGW(TAG, "Bridge mode selected; transparent CAT can carry commands that cause radio transmission");
    ESP_LOGW(TAG, "The board USB VBUS circuitry and radio compatibility are not hardware validated");

    esp_err_t error = opencat_ble_nus_start();
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not start BLE NUS: %s", esp_err_to_name(error));
        return;
    }

#if CONFIG_OPENCAT_BRIDGE_RADIO_ENABLED
    error = start_radio_serial();
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Radio serial link remains inactive; BLE NUS is available without CAT forwarding");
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
