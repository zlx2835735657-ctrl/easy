#include "iot/things/lamp.h"
#include "board.h"
#include <esp_log.h>

#define TAG "Lamp"

namespace iot {

void Lamp::InitializeGpio() {
    gpio_config_t config = {};
    config.pin_bit_mask = (1ULL << gpio_num_);
    config.mode = GPIO_MODE_OUTPUT;
    ESP_ERROR_CHECK(gpio_config(&config));
    gpio_set_level(gpio_num_, 0); // 初始电平为0（关）
}

// --- MODIFIED: 构造函数和成员变量初始化 ---
Lamp::Lamp() : Thing("Lamp", "一个测试用的灯"), power_(0) { // power_ 初始化为 0
    InitializeGpio();
    
    // --- MODIFIED: 属性类型从 Boolean 变为 Number ---
    // 将 "power" 属性改为数字类型，以返回 0 或 1
    properties_.AddNumberProperty("power", "灯的状态(0-关, 1-开)", [this]() -> int {
        return power_;
    });

    // --- MODIFIED: TurnOn 方法 ---
    methods_.AddMethod("TurnOn", "打开灯", {}, [this](const ParameterList& parameters) {
        power_ = 1; // 将状态设置为 1
        gpio_set_level(gpio_num_, 1);
    });

    // --- MODIFIED: TurnOff 方法 ---
    methods_.AddMethod("TurnOff", "关闭灯", {}, [this](const ParameterList& parameters) {
        power_ = 0; // 将状态设置为 0
        gpio_set_level(gpio_num_, 0);
    });
}

} // namespace iot

DECLARE_THING(Lamp);