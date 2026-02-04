#pragma once

#include <string>
#include "esp_err.h" // <-- 【添加这个关键的头文件】
#include <cstdint>
// 使用一个结构体来保存指令，未来可扩展
struct MqttCommand {
    std::string key;   // 例如 "lamp", "servo"
    std::string value; // 例如 "ON", "90"
    bool is_valid = false;
};
// 定义队列元数据结构体
struct QueueInfo {
    uint32_t head;
    uint32_t tail;
    uint32_t count;
    uint32_t capacity;
};
class NvsHelper {
public:
    /**
     * @brief 将待执行指令写入NVS
     */
    static esp_err_t WriteCommand(const MqttCommand& command);

    /**
     * @brief 从NVS读取待执行指令
     */
    static MqttCommand ReadCommand();

    /**
     * @brief 清除NVS中的待执行指令（在执行完毕后调用）
     */
    static esp_err_t ClearCommand();

    // 向队列尾部追加一条新指令
    static bool AppendCommand(const std::string& key, const std::string& value);
    // 读取队列头部的一条指令（只读，不删除）
    static bool ReadNextCommand(std::string& key_out, std::string& value_out);
    // 消费/删除队列头部的一条指令
    static void ConsumeNextCommand();
    // 清空整个指令队列（用于调试或特殊情况）
    static void ClearAllCommands();
private:
    // --- 新增的私有辅助方法 ---
    static QueueInfo ReadQueueInfo();
    static void WriteQueueInfo(const QueueInfo& info);
};