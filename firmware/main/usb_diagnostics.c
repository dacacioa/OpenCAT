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
#include "usb_descriptor_parser.h"
#include "radio_detection.h"
#include "usb_serial_id.h"

static const char *TAG = "opencat_usb_diag";
static QueueHandle_t event_queue;

typedef struct {
    usb_host_client_event_t event;
    uint8_t address;
    usb_device_handle_t device;
} host_event_t;
static usb_device_handle_t open_device;

static void log_descriptor_event(const opencat_usb_descriptor_event_t *event, void *context)
{
    (void)context;
    if (event->kind == OPENCAT_USB_DESCRIPTOR_INTERFACE) {
        ESP_LOGI(TAG, "Interface=%u alt=%u class=0x%02x subclass=0x%02x protocol=0x%02x",
                 event->interface_number, event->alternate_setting, event->interface_class,
                 event->interface_subclass, event->interface_protocol);
        if (event->interface_class == 0x02U) {
            ESP_LOGI(TAG, "CDC communication interface detected");
        } else if (event->interface_class == 0x0AU) {
            ESP_LOGI(TAG, "CDC data interface detected");
        }
    } else if (event->kind == OPENCAT_USB_DESCRIPTOR_ENDPOINT) {
        ESP_LOGI(TAG, "Endpoint=0x%02x attributes=0x%02x max_packet=%u interval=%u",
                 event->endpoint_address, event->endpoint_attributes,
                 event->endpoint_max_packet_size, event->endpoint_interval);
    }
}

static const char *serial_driver_name(opencat_usb_serial_driver_t driver)
{
    switch (driver) {
    case OPENCAT_USB_SERIAL_CDC_ACM: return "CDC-ACM";
    case OPENCAT_USB_SERIAL_CP210X: return "CP210x";
    case OPENCAT_USB_SERIAL_FTDI: return "FTDI";
    case OPENCAT_USB_SERIAL_CH34X: return "CH340/CH341";
    default: return "unknown";
    }
}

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

    char manufacturer[64] = "";
    char product[64] = "";
    bool manufacturer_valid = false;
    bool product_valid = false;
    usb_device_info_t device_info = {0};
    err = usb_host_device_info(device, &device_info);
    if (err == ESP_OK) {
        if (device_info.str_desc_manufacturer != NULL) {
            const uint8_t *bytes = device_info.str_desc_manufacturer->val;
            manufacturer_valid = opencat_usb_string_descriptor_to_ascii(
                                     bytes, bytes[0], manufacturer, sizeof(manufacturer)) ==
                                 OPENCAT_USB_PARSE_OK;
        }
        if (device_info.str_desc_product != NULL) {
            const uint8_t *bytes = device_info.str_desc_product->val;
            product_valid = opencat_usb_string_descriptor_to_ascii(
                                bytes, bytes[0], product, sizeof(product)) ==
                            OPENCAT_USB_PARSE_OK;
        }
        /* USB identity strings can contain user- or vendor-supplied identifying data. */
        ESP_LOGI(TAG, "USB manufacturer descriptor=%s product descriptor=%s",
                 manufacturer_valid ? "valid" : "unavailable",
                 product_valid ? "valid" : "unavailable");
    } else {
        ESP_LOGW(TAG, "Could not read USB string descriptors: %s", esp_err_to_name(err));
    }

    const opencat_radio_observation_t observation = {
        .usb_vendor_id = device_descriptor->idVendor,
        .usb_product_id = device_descriptor->idProduct,
        .usb_manufacturer = manufacturer,
        .usb_product = product,
        .cat_identification = NULL,
    };
    const opencat_radio_detection_t detection = opencat_radio_detect(&observation);
    if (detection.profile != NULL) {
        ESP_LOGI(TAG, "Passive radio profile candidate: %s (%s %s), confidence=%s",
                 detection.profile->profile_id, detection.profile->manufacturer,
                 detection.profile->model, opencat_detection_confidence_name(detection.confidence));
    } else {
        ESP_LOGI(TAG, "No radio model identified from passive USB identity (serial chipset identity is not a radio model)");
    }

    const usb_config_desc_t *configuration = NULL;
    err = usb_host_get_active_config_descriptor(device, &configuration);
    if (err == ESP_OK && configuration != NULL) {
        opencat_usb_descriptor_summary_t summary;
        const opencat_usb_parse_result_t parse_result = opencat_usb_parse_configuration(
            (const uint8_t *)configuration, configuration->wTotalLength,
            &summary, log_descriptor_event, NULL);
        if (parse_result != OPENCAT_USB_PARSE_OK) {
            ESP_LOGE(TAG, "Malformed USB configuration descriptor (result=%d)", parse_result);
        } else {
            ESP_LOGI(TAG, "Descriptor summary: interfaces=%u endpoints=%u CDC-comm=%u CDC-data=%u",
                     summary.interface_count, summary.endpoint_count,
                     summary.cdc_communication_interface_count, summary.cdc_data_interface_count);
            const opencat_usb_serial_selection_t selection = opencat_usb_serial_auto_select(
                device_descriptor->idVendor, device_descriptor->idProduct,
                summary.cdc_communication_interface_count, summary.cdc_data_interface_count);
            if (selection.result == OPENCAT_USB_SERIAL_SELECT_SELECTED) {
                ESP_LOGI(TAG, "Passive USB serial driver candidate=%s; interface selection remains manual",
                         serial_driver_name(selection.driver));
            } else if (selection.result == OPENCAT_USB_SERIAL_SELECT_AMBIGUOUS) {
                ESP_LOGW(TAG, "USB serial driver is ambiguous from CDC interface counts; manual selection required");
            } else {
                ESP_LOGI(TAG, "No supported USB serial driver identified from current descriptors");
            }
        }
    } else {
        ESP_LOGW(TAG, "Could not read active configuration descriptor: %s", esp_err_to_name(err));
    }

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
