// 文件： D:/xiaozhi/main/services/nvs_helper.cc

#include "nvs_helper.h"
#include "nvs_flash.h"
#include <esp_log.h>
#include <cstring>
#include <inttypes.h> // <-- 必须包含的头文件

#define TAG "NvsHelper"

static const char* QUEUE_INFO_KEY = "cmd_q_info";
static const char* QUEUE_KEY_PREFIX = "cmd_key_";
static const char* QUEUE_VAL_PREFIX = "cmd_val_";
static const uint32_t QUEUE_CAPACITY = 20;

// ... ReadQueueInfo 和 WriteQueueInfo 函数的实现保持不变 ...
QueueInfo NvsHelper::ReadQueueInfo() {
    QueueInfo info = {};
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("storage", NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle!");
        return info;
    }
    size_t required_size = sizeof(QueueInfo);
    err = nvs_get_blob(nvs_handle, QUEUE_INFO_KEY, &info, &required_size);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "Queue info not found, initializing new queue.");
        info.head = 0;
        info.tail = 0;
        info.count = 0;
        info.capacity = QUEUE_CAPACITY;
    } else if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error reading queue info: %s", esp_err_to_name(err));
    }
    nvs_close(nvs_handle);
    return info;
}

void NvsHelper::WriteQueueInfo(const QueueInfo& info) {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open("storage", NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error opening NVS handle!");
        return;
    }
    err = nvs_set_blob(nvs_handle, QUEUE_INFO_KEY, &info, sizeof(QueueInfo));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Error writing queue info: %s", esp_err_to_name(err));
    } else {
        nvs_commit(nvs_handle);
    }
    nvs_close(nvs_handle);
}
// ...

bool NvsHelper::AppendCommand(const std::string& key, const std::string& value) {
    QueueInfo info = ReadQueueInfo();
    if (info.count >= info.capacity) {
        ESP_LOGE(TAG, "Command queue is full. Cannot append.");
        return false;
    }
    nvs_handle_t nvs_handle;
    if (nvs_open("storage", NVS_READWRITE, &nvs_handle) != ESP_OK) return false;

    char nvs_key[20];
    snprintf(nvs_key, sizeof(nvs_key), "%s%" PRIu32, QUEUE_KEY_PREFIX, info.tail);
    nvs_set_str(nvs_handle, nvs_key, key.c_str());

    snprintf(nvs_key, sizeof(nvs_key), "%s%" PRIu32, QUEUE_VAL_PREFIX, info.tail);
    nvs_set_str(nvs_handle, nvs_key, value.c_str());

    nvs_close(nvs_handle);

    info.tail = (info.tail + 1) % info.capacity;
    info.count++;
    WriteQueueInfo(info);
    
    ESP_LOGI(TAG, "Appended command to queue. New count: %" PRIu32, info.count);
    return true;
}

bool NvsHelper::ReadNextCommand(std::string& key_out, std::string& value_out) {
    QueueInfo info = ReadQueueInfo();
    if (info.count == 0) return false;

    nvs_handle_t nvs_handle;
    if (nvs_open("storage", NVS_READONLY, &nvs_handle) != ESP_OK) return false;

    char nvs_key[20];
    char buffer[256];
    size_t required_size;

    snprintf(nvs_key, sizeof(nvs_key), "%s%" PRIu32, QUEUE_KEY_PREFIX, info.head);
    required_size = sizeof(buffer);
    if (nvs_get_str(nvs_handle, nvs_key, buffer, &required_size) != ESP_OK) {
        nvs_close(nvs_handle);
        return false;
    }
    key_out = buffer;

    snprintf(nvs_key, sizeof(nvs_key), "%s%" PRIu32, QUEUE_VAL_PREFIX, info.head);
    required_size = sizeof(buffer);
    if (nvs_get_str(nvs_handle, nvs_key, buffer, &required_size) != ESP_OK) {
        nvs_close(nvs_handle);
        return false;
    }
    value_out = buffer;
    
    nvs_close(nvs_handle);
    return true;
}

void NvsHelper::ConsumeNextCommand() {
    QueueInfo info = ReadQueueInfo();
    if (info.count == 0) return;

    info.head = (info.head + 1) % info.capacity;
    info.count--;
    WriteQueueInfo(info);
    ESP_LOGI(TAG, "Consumed command from queue. Remaining: %" PRIu32, info.count);
}

void NvsHelper::ClearAllCommands() {
    QueueInfo info = ReadQueueInfo();
    info.head = 0;
    info.tail = 0;
    info.count = 0;
    WriteQueueInfo(info);
    ESP_LOGI(TAG, "Command queue cleared.");
}