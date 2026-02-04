// In file: services/mqtt_service.h

#ifndef SERVICES_MQTT_SERVICE_H_
#define SERVICES_MQTT_SERVICE_H_

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_event.h" // 需要这个头文件来声明 esp_event_handler_t
#include "mqtt_client.h"
#include <string>

namespace services {

class MqttService {
public:
    static MqttService& GetInstance();
    
    // 原有的 Start 方法
    void Start(const std::string& host, int port, const std::string& client_id, const std::string& username, const std::string& password, bool use_websocket = false);

    // 【新增】一个允许传入自定义事件处理器的重载版本
    void StartWithHandler(const std::string& host, int port, const std::string& client_id, const std::string& username, const std::string& password, bool use_websocket, esp_event_handler_t custom_handler);
    
    // 【修正】Stop() 现在应该负责销毁客户端，防止内存泄漏
    void Stop();

    void Publish(const std::string& topic, const std::string& payload, int qos = 0, bool retain = false);
    void Subscribe(const std::string& topic, int qos = 0);
    bool IsConnected() const;
    bool WaitForConnected(TickType_t timeout_ticks);

private:
    MqttService(); // 构造函数设为私有
    ~MqttService();
    MqttService(const MqttService&) = delete;
    MqttService& operator=(const MqttService&) = delete;

    esp_mqtt_client_handle_t client_handle_ = nullptr;
    EventGroupHandle_t mqtt_event_group_ = nullptr;
    bool is_connected_ = false;

    // 【新增】用于保存外部传入的自定义事件处理器
    esp_event_handler_t custom_event_handler_ = nullptr;

    // 声明为友元函数，以便它可以访问私有成员
    friend void mqtt_event_handler(void* handler_args, esp_event_base_t base, int32_t event_id, void* event_data);
};

} // namespace services

#endif // SERVICES_MQTT_SERVICE_H_