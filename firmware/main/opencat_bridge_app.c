#include "esp_log.h"
#include "esp_err.h"
#include "opencat_ble_nus.h"

static const char *TAG = "opencat_bridge";

void app_main(void)
{
    ESP_LOGW(TAG, "Bridge application selected; radio forwarding is disabled until a reviewed profile is configured");
    ESP_LOGW(TAG, "No USB device probing, CAT commands, PTT, CW, RTS, or DTR is performed by this startup path");

    ESP_LOGI(TAG, "No radio profile configured; keeping USB radio transport inactive");

    esp_err_t error = opencat_ble_nus_start();
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Could not start BLE NUS: %s", esp_err_to_name(error));
        return;
    }
    ESP_LOGI(TAG, "BLE NUS is available; transparent CAT routing requires a configured radio adapter");
}
