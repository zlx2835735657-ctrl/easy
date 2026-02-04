// // 在 main/iot/things/ 目录下创建新文件: mqtt_client.cc

// #include "iot/things/mqtt_client.h"
// #include "services/mqtt_service.h"
// #include "iot/thing_manager.h"
// #include "cJSON.h"
// #include <esp_log.h>

// // 包含所有需要上报的传感器/设备头文件
// #include "iot/things/dht11.h"
// #include "iot/things/light.h"
// #include "iot/things/servo.h"
// #include "iot/things/lamp.h"
// #include "iot/things/motor.h"

// #define TAG "MqttClientThing"

// namespace iot {

// // --- 构造函数：在这里为AI定义一个唯一的“按钮” ---
// MqttClient::MqttClient() : Thing("mqtt_uploader", "一个用于连接云平台、上报一次数据并自动断开的工具") {
//     // 【唯一的方法】: publishToCloud - 当AI调用此方法时，执行我们的核心事务
//     methods_.AddMethod("publishToCloud", "连接华为云，上报一次所有设备的状态，然后自动断开", {}, 
//         [this](const ParameterList& params) {
//             // AI调用此方法，实际执行的是我们定义的公共函数
//             this->PublishAndDisconnect();
//         });
// }


// // --- “连接-上报-断开” 核心事务逻辑 ---
// void MqttClient::PublishAndDisconnect() {
//     ESP_LOGI(TAG, "--- 开始执行MQTT上报事务 ---");
    
//     auto& mqtt = services::MqttService::GetInstance();

//     // 确保一个干净的开始
//     if (mqtt.IsConnected()) {
//         mqtt.Stop();
//         vTaskDelay(pdMS_TO_TICKS(500)); 
//     }

//     // ================= 步骤 1：配置并启动MQTT服务 =================
//     esp_mqtt_client_config_t mqtt_cfg = {};
//     // 使用您指定的1883非加密端口
//     mqtt_cfg.broker.address.uri = "a30dbdcd85.st1.iotda-device.cn-north-4.myhuaweicloud.com";
//     mqtt_cfg.broker.address.port = 1883;
//     mqtt_cfg.credentials.client_id = "6850be5dd582f20018322009_zlxesp_0_0_2025063008";
//     mqtt_cfg.credentials.username = "6850be5dd582f20018322009_zlxesp";
//     mqtt_cfg.credentials.authentication.password = "6b32a2c4b6c62bcfeb816f9e91c0469ef67963e95ad59e248a07a67cf90ecd21";
//     mqtt_cfg.session.keepalive = 30; // 短连接，心跳设置短一些即可

//     mqtt.Start(mqtt_cfg);

//     // ================= 步骤 2：等待连接成功 =================
//     // 此处依赖 MqttService 支持 WaitForConnected 方法
//     ESP_LOGI(TAG, "正在等待MQTT连接...");
//     bool connected = mqtt.WaitForConnected(pdMS_TO_TICKS(10000)); // 最长等待10秒

//     if (connected) {
//         ESP_LOGI(TAG, "MQTT连接成功，准备上报数据...");
//         // ================= 步骤 3：执行一次数据发布 =================
//         PublishSensorData();
//         vTaskDelay(pdMS_TO_TICKS(500)); // 短暂延时，确保消息有足够的时间发出
//     } else {
//         ESP_LOGE(TAG, "MQTT连接失败或超时!");
//     }

//     // ================= 步骤 4：无论成功与否，都停止并清理MQTT服务 =================
//     ESP_LOGI(TAG, "停止MQTT服务，释放资源...");
//     mqtt.Stop();
//     ESP_LOGI(TAG, "--- MQTT上报事务结束 ---");
// }

// // --- 实际的数据打包与发布逻辑 ---
// void MqttClient::PublishSensorData() {
//     // 这部分逻辑完全来自您提供的 CloudPlatformPublish_Execute
//     auto& mqtt_service = services::MqttService::GetInstance();
//     auto& thing_manager = iot::ThingManager::GetInstance();
    
//     auto* dht11_thing = static_cast<iot::Dht11*>(thing_manager.GetThing("dht11"));
//     auto* light_thing = static_cast<iot::LightSensor*>(thing_manager.GetThing("light"));
//     auto* servo_thing = static_cast<iot::Servo*>(thing_manager.GetThing("servo"));
//     auto* lamp_thing = static_cast<iot::Lamp*>(thing_manager.GetThing("lamp"));
//     auto* motor_thing = static_cast<iot::Motor*>(thing_manager.GetThing("motor"));

//     if (dht11_thing) dht11_thing->ReadSensor();
//     if (light_thing) light_thing->ReadSensor();

//     cJSON* payload_root = cJSON_CreateObject();
//     cJSON* services_array = cJSON_CreateArray();
//     cJSON_AddItemToObject(payload_root, "services", services_array);
//     cJSON* service_object = cJSON_CreateObject();
//     cJSON_AddItemToArray(services_array, service_object);
//     cJSON_AddStringToObject(service_object, "service_id", "18816472408");
//     cJSON* properties = cJSON_CreateObject();
//     cJSON_AddItemToObject(service_object, "properties", properties);
    
//     if (dht11_thing) {
//         cJSON_AddNumberToObject(properties, "temp", dht11_thing->GetTemperature());
//         cJSON_AddNumberToObject(properties, "hum", dht11_thing->GetHumidity());
//     }
//     if (light_thing) cJSON_AddNumberToObject(properties, "LightLevel", light_thing->GetLightLevel());
//     if (servo_thing) cJSON_AddNumberToObject(properties, "ServoAngle", servo_thing->GetAngle());
//     if (lamp_thing) cJSON_AddBoolToObject(properties, "LampOn", lamp_thing->IsOn());
//     if (motor_thing) cJSON_AddBoolToObject(properties, "MotorOn", motor_thing->IsOn());

//     char* payload_str = cJSON_PrintUnformatted(payload_root);
//     if (payload_str) {
//         const char* device_id = "6850be5dd582f20018322009_zlxesp";
//         std::string topic = "$oc/devices/" + std::string(device_id) + "/sys/properties/report";
        
//         mqtt_service.Publish(topic, payload_str);
//         ESP_LOGI(TAG, "成功发布到华为云: %s", payload_str);
//         free(payload_str);
//     }
//     cJSON_Delete(payload_root);
// }

// } // namespace iot

// // // 使用 DECLARE_THING 宏来让系统能够自动发现这个组件
// // DECLARE_THING(MqttClient);