// 在文件: services/mqtt_service.cc

#include "services/mqtt_service.h"
#include "esp_log.h"
#include "mqtt_client.h"

#define TAG "MqttService"
#define MQTT_CONNECTED_BIT BIT0 // 定义一个事件位

namespace services {

// --- 事件处理函数 ---
void mqtt_event_handler(void* handler_args, esp_event_base_t base, int32_t event_id, void* event_data) {
    MqttService* service = static_cast<MqttService*>(handler_args);
    esp_mqtt_event_handle_t event = static_cast<esp_mqtt_event_handle_t>(event_data);

    // 首先，执行MqttService内部的逻辑，来管理is_connected_状态和事件组
    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "Internal Handler: MQTT_EVENT_CONNECTED");
            service->is_connected_ = true;
            if (service->mqtt_event_group_) {
                xEventGroupSetBits(service->mqtt_event_group_, MQTT_CONNECTED_BIT);
            }
            break;
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "Internal Handler: MQTT_EVENT_DISCONNECTED");
            service->is_connected_ = false;
            if (service->mqtt_event_group_) {
                xEventGroupClearBits(service->mqtt_event_group_, MQTT_CONNECTED_BIT);
            }
            break;
        case MQTT_EVENT_ERROR:
             ESP_LOGE(TAG, "Internal Handler: MQTT_EVENT_ERROR");
            if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
                ESP_LOGE(TAG, "Last error code from transport: 0x%x", event->error_handle->esp_transport_sock_errno);
            }
            break;
        default:
            break;
    }

    // 【新增的核心逻辑】
    // 然后，检查是否有外部传入的自定义处理器，如果有，就调用它
    if (service->custom_event_handler_ != nullptr) {
        service->custom_event_handler_(handler_args, base, event_id, event_data);
    }
}

MqttService& MqttService::GetInstance() {
    static MqttService instance;
    return instance;
}

// --- 【补上缺失的构造函数和析构函数】 ---
MqttService::MqttService() {
    mqtt_event_group_ = xEventGroupCreate();
    if (mqtt_event_group_ == nullptr) {
        ESP_LOGE(TAG, "Failed to create MQTT event group");
    }
}

MqttService::~MqttService() {
    if (client_handle_ != nullptr) {
        esp_mqtt_client_destroy(client_handle_);
    }
    if (mqtt_event_group_ != nullptr) {
        vEventGroupDelete(mqtt_event_group_);
    }
}

// 原有的Start方法现在调用新的StartWithHandler，并传入nullptr作为处理器
void MqttService::Start(const std::string& host, int port, const std::string& client_id, const std::string& username, const std::string& password, bool use_websocket) {
    StartWithHandler(host, port, client_id, username, password, use_websocket, nullptr);
}

// 这是我们新的、更灵活的Start方法
void MqttService::StartWithHandler(const std::string& host, int port, const std::string& client_id, const std::string& username, const std::string& password, bool use_websocket, esp_event_handler_t custom_handler) {
    if (client_handle_ != nullptr) {
        ESP_LOGW(TAG, "MQTT Service already started. Stopping first.");
        Stop();
    }

    // 保存传入的自定义处理器
    custom_event_handler_ = custom_handler;

    ESP_LOGI(TAG, "Starting MQTT Service...");
    esp_mqtt_client_config_t mqtt_cfg = {};
    std::string uri = use_websocket ? "wss://" + host : "mqtt://" + host;
    
    mqtt_cfg.broker.address.uri = uri.c_str();
    mqtt_cfg.broker.address.port = port;
    mqtt_cfg.credentials.client_id = client_id.c_str();
    mqtt_cfg.credentials.username = username.c_str();
    mqtt_cfg.credentials.authentication.password = password.c_str();

    client_handle_ = esp_mqtt_client_init(&mqtt_cfg);
    // 注册我们内部的“调度员”处理器
    esp_mqtt_client_register_event(client_handle_, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, mqtt_event_handler, this);
    esp_mqtt_client_start(client_handle_);
}

// --- 【补上缺失的等待函数】 ---
bool MqttService::WaitForConnected(TickType_t timeout_ticks) {
    if (mqtt_event_group_ == nullptr) return false;
    ESP_LOGI(TAG, "Waiting for MQTT connection event...");
    EventBits_t bits = xEventGroupWaitBits(
        mqtt_event_group_, MQTT_CONNECTED_BIT, pdFALSE, pdFALSE, timeout_ticks
    );
    return (bits & MQTT_CONNECTED_BIT) != 0;
}

void MqttService::Stop() {
    if (client_handle_) {
        ESP_LOGI(TAG, "Stopping and destroying MQTT client...");
        esp_mqtt_client_stop(client_handle_); // 先停止
        esp_mqtt_client_destroy(client_handle_); // 再销毁
        client_handle_ = nullptr;
    }
    is_connected_ = false;
    custom_event_handler_ = nullptr; // 清理自定义处理器
    if (mqtt_event_group_) {
        xEventGroupClearBits(mqtt_event_group_, MQTT_CONNECTED_BIT);
    }
}

// --- 【新增的 Subscribe 函数】 ---
void MqttService::Subscribe(const std::string& topic, int qos) {
    if (!is_connected_) {
        ESP_LOGE(TAG, "Cannot subscribe, MQTT not connected.");
        return;
    }
    esp_mqtt_client_subscribe(client_handle_, topic.c_str(), qos);
}


void MqttService::Publish(const std::string& topic, const std::string& payload, int qos, bool retain) {
    if (!is_connected_) {
        ESP_LOGE(TAG, "Cloud Platform MQTT not connected. Cannot publish.");
        return;
    }
    if (client_handle_ == nullptr) {
        ESP_LOGE(TAG, "MQTT client not initialized.");
        return;
    }
    
    esp_mqtt_client_publish(
        static_cast<esp_mqtt_client_handle_t>(client_handle_),
        topic.c_str(),
        payload.c_str(),
        payload.length(),
        qos,
        retain
    );
}

bool MqttService::IsConnected() const {
    return is_connected_;
}

} // namespace services