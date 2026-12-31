#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "usb/usb_host.h"

static const char *TAG = "opencat_usb_diag";
static QueueHandle_t event_queue;

typedef struct {
    usb_host_client_event_t event;
    uint8_t address;
    usb_device_handle_t device;
} host_event_t;
static usb_device_handle_t open_device;

static void host_library_task(void *argument)
{
    (void)argument;
    while (true) {
        uint32_t event_flags = 0;
        esp_err_t err = usb_host_lib_handle_events(portMAX_DELAY, &event_flags);
        if (err == ESP_OK && (event_flags & USB_HOST_LIB_EVENT_FLAGS_NO_CLIENTS)) {
            ESP_LOGI(TAG, "USB host has no registered clients");
        } else if (err != ESP_OK) {
            ESP_LOGE(TAG, "USB host event handling failed: %s", esp_err_to_name(err));
        }
    }
}

static void client_event_callback(const usb_host_client_event_msg_t *message, void *argument)
{
    (void)argument;
    host_event_t event = {.event = message->event};
    if (message->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
        event.address = message->new_dev.address;
    } else if (message->event == USB_HOST_CLIENT_EVENT_DEV_GONE) {
        event.device = message->dev_gone.dev_hdl;
    }
    if (xQueueSend(event_queue, &event, 0) != pdTRUE) {
        ESP_LOGE(TAG, "Diagnostic event queue is full; event %d was dropped", message->event);
    }
}

static void report_device(usb_host_client_handle_t client, uint8_t address)
{
    if (open_device != NULL) {
        ESP_LOGW(TAG, "Only one USB device is tracked by this diagnostic build; skipping address %u", address);
        return;
    }
    usb_device_handle_t device = NULL;
    esp_err_t err = usb_host_device_open(client, address, &device);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Could not open USB address %u: %s", address, esp_err_to_name(err));
        return;
    }

    const usb_device_desc_t *device_descriptor = NULL;
    err = usb_host_get_device_descriptor(device, &device_descriptor);
    if (err != ESP_OK || device_descriptor == NULL) {
        ESP_LOGE(TAG, "Could not read device descriptor at address %u: %s", address, esp_err_to_name(err));
        usb_host_device_close(client, device);
        return;
    }

    ESP_LOGI(TAG, "USB device address=%u VID=0x%04x PID=0x%04x class=0x%02x", address,
             device_descriptor->idVendor, device_descriptor->idProduct, device_descriptor->bDeviceClass);
    ESP_LOGI(TAG, "Descriptor indices: manufacturer=%u product=%u serial=%u configurations=%u",
             device_descriptor->iManufacturer, device_descriptor->iProduct,
             device_descriptor->iSerialNumber, device_descriptor->bNumConfigurations);

    const usb_config_desc_t *configuration = NULL;
    err = usb_host_get_active_config_descriptor(device, &configuration);
    if (err == ESP_OK && configuration != NULL) {
        const uint8_t *cursor = (const uint8_t *)configuration;
        const uint8_t *end = cursor + configuration->wTotalLength;
        while (cursor + 2 <= end && cursor[0] >= 2 && cursor + cursor[0] <= end) {
            if (cursor[1] == USB_B_DESCRIPTOR_TYPE_INTERFACE && cursor[0] >= sizeof(usb_intf_desc_t)) {
                const usb_intf_desc_t *interface = (const usb_intf_desc_t *)cursor;
                ESP_LOGI(TAG, "Interface=%u alt=%u class=0x%02x subclass=0x%02x protocol=0x%02x endpoints=%u",
                         interface->bInterfaceNumber, interface->bAlternateSetting, interface->bInterfaceClass,
                         interface->bInterfaceSubClass, interface->bInterfaceProtocol, interface->bNumEndpoints);
                if (interface->bInterfaceClass == USB_CLASS_COMM) {
                    ESP_LOGI(TAG, "CDC communication interface detected");
                }
                if (interface->bInterfaceClass == USB_CLASS_CDC_DATA) {
                    ESP_LOGI(TAG, "CDC data interface detected");
                }
            } else if (cursor[1] == USB_B_DESCRIPTOR_TYPE_ENDPOINT && cursor[0] >= sizeof(usb_ep_desc_t)) {
                const usb_ep_desc_t *endpoint = (const usb_ep_desc_t *)cursor;
                ESP_LOGI(TAG, "Endpoint=0x%02x attributes=0x%02x max_packet=%u interval=%u",
                         endpoint->bEndpointAddress, endpoint->bmAttributes,
                         endpoint->wMaxPacketSize, endpoint->bInterval);
            }
            cursor += cursor[0];
        }
    } else {
        ESP_LOGW(TAG, "Could not read active configuration descriptor: %s", esp_err_to_name(err));
    }

    ESP_LOGI(TAG, "String descriptors are not requested during passive discovery");
    ESP_LOGI(TAG, "No USB payloads, CAT commands, PTT, CW, RTS or DTR signals are sent");
    open_device = device;
}

static void usb_client_event_task(void *argument)
{
    usb_host_client_handle_t client = (usb_host_client_handle_t)argument;
    while (true) {
        esp_err_t err = usb_host_client_handle_events(client, portMAX_DELAY);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "USB client event handling failed: %s", esp_err_to_name(err));
        }
    }
}

static void usb_client_task(void *argument)
{
    (void)argument;
    const usb_host_client_config_t client_config = {
        .is_synchronous = false,
        .max_num_event_msg = 8,
        .async = {.client_event_callback = client_event_callback, .callback_arg = NULL},
    };
    usb_host_client_handle_t client = NULL;
    ESP_ERROR_CHECK(usb_host_client_register(&client_config, &client));
    xTaskCreate(usb_client_event_task, "usb_client_events", 4096, client, 5, NULL);

    while (true) {
        host_event_t event;
        if (xQueueReceive(event_queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        switch (event.event) {
        case USB_HOST_CLIENT_EVENT_NEW_DEV:
            ESP_LOGI(TAG, "Device connected at USB address %u", event.address);
            report_device(client, event.address);
            break;
        case USB_HOST_CLIENT_EVENT_DEV_GONE:
            ESP_LOGI(TAG, "USB device disconnected");
            if (event.device != NULL) {
                ESP_ERROR_CHECK(usb_host_device_close(client, event.device));
                if (event.device == open_device) {
                    open_device = NULL;
                }
            }
            break;
        default:
            ESP_LOGW(TAG, "Unhandled USB client event: %d", event.event);
            break;
        }
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "OpenCAT passive USB Host diagnostics starting");
    esp_reset_reason_t reset_reason = esp_reset_reason();
    ESP_LOGI(TAG, "Reset reason: %d", reset_reason);
    if (reset_reason == ESP_RST_BROWNOUT) {
        ESP_LOGE(TAG, "Last reset was caused by brownout; inspect supply voltage and USB load");
    }
    ESP_LOGW(TAG, "Board VBUS power switching and protection have not been electrically verified");

    event_queue = xQueueCreate(8, sizeof(host_event_t));
    ESP_ERROR_CHECK(event_queue == NULL ? ESP_ERR_NO_MEM : ESP_OK);

    const usb_host_config_t host_config = {
        .skip_phy_setup = false,
        .intr_flags = ESP_INTR_FLAG_LEVEL1,
    };
    ESP_ERROR_CHECK(usb_host_install(&host_config));
    xTaskCreate(host_library_task, "usb_host_lib", 4096, NULL, 5, NULL);
    xTaskCreate(usb_client_task, "usb_diag_client", 4096, NULL, 4, NULL);
}
