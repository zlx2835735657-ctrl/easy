#include "iot/things/motor.h"
#include "board.h"
#include "audio_codec.h"
#include <esp_log.h>

#define TAG "Motor"

namespace iot {

void Motor::InitializeGpio() {
    // GPIO 初始化代码保持不变...
    gpio_config_t config1 = {
        .pin_bit_mask = (1ULL << gpio1_num_),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&config1));
    gpio_set_level(gpio1_num_, 0);

    gpio_config_t config2 = {
        .pin_bit_mask = (1ULL << gpio2_num_),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&config2));
    gpio_set_level(gpio2_num_, 0);
}

// --- MODIFIED: 全面更新构造函数以使用新的状态模型 ---
Motor::Motor() : Thing("Motor", "一个测试用的电机"), state_(STOP) { // 初始化 state_ 为 STOP
    InitializeGpio();

    // --- MODIFIED: 属性从 Boolean 变为 Number, 以便上报 0, 1, 2 ---
    properties_.AddNumberProperty("state", "电机状态(0:停,1:正,2:反)", [this]() -> int {
        // 返回 state_ 枚举对应的整数值
        return static_cast<int>(state_);
    });

    // --- MODIFIED: 更新 TurnOn 方法 (现在代表正转) ---
    methods_.AddMethod("TurnOn", "电机正转", ParameterList(), [this](const ParameterList& parameters) {
        state_ = FORWARD; // 设置状态为正转
        gpio_set_level(gpio1_num_, 1);
        gpio_set_level(gpio2_num_, 0);
    });

    // --- MODIFIED: 更新 TurnOff 方法 (现在代表停止) ---
    methods_.AddMethod("TurnOff", "关闭电机", ParameterList(), [this](const ParameterList& parameters) {
        state_ = STOP; // 设置状态为停止
        gpio_set_level(gpio1_num_, 0);
        gpio_set_level(gpio2_num_, 0);
    });

    // --- MODIFIED: 更新 motor_reversal 方法 (现在代表反转) ---
    methods_.AddMethod("motor_reversal", "电机反转", ParameterList(), [this](const ParameterList& parameters) {
        state_ = REVERSE; // 设置状态为反转
        gpio_set_level(gpio1_num_, 0);
        gpio_set_level(gpio2_num_, 1);
    });
}
    
} // namespace iot

DECLARE_THING(Motor);