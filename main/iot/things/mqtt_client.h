// // 在 main/iot/things/ 目录下创建或替换: mqtt_client.h

// #pragma once

// #include "iot/thing.h"

// namespace iot {

// class MqttClient : public Thing {
// public:
//     MqttClient();
//     virtual ~MqttClient() = default;

//     // 我们提供一个公共方法来执行核心事务，就像 Servo 的 GetAngle 一样
//     void PublishAndDisconnect();

// private:
//     // 将JSON打包和发布的具体实现作为私有方法
//     void PublishSensorData();
// };

// } // namespace iot