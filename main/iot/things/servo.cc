#include "iot/things/servo.h"
#include "board.h"
#include <esp_log.h>

#define TAG "Servo"

namespace iot {

void Servo::InitializeServo() {
    // ESP_LOGI(TAG, "Initializing servo...");

    // 配置 GPIO 为输出模式
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pin_bit_mask = (1ULL << gpio3_num_);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&io_conf));

    // 配置 LEDC 定时器
    ledc_timer_config_t ledc_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_14_BIT, // 使用 14 位分辨率
        .timer_num = LEDC_TIMER_2,
        .freq_hz = 50, // 50Hz
        .clk_cfg = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));

    // 配置 LEDC 通道
    servoLedcChannel = {
        .gpio_num = GPIO_NUM_11,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_2,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_2,
        .duty = 0,
        .hpoint = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&servoLedcChannel));
}

Servo::Servo() : Thing("Servo", "一个测试用的舵机"), servoAngle_(90) {
    InitializeServo();

    // 定义设备的属性
    properties_.AddNumberProperty("angle", "当前角度值", [this]() -> int {
        return servoAngle_;
    });

    // --- MODIFIED: 使用 ParameterList 正确的API ---
    // 1. 创建一个 ParameterList 对象
    ParameterList angle_params;
    // 2. 使用 AddParameter 方法添加参数
    angle_params.AddParameter(Parameter("angle", "0到180之间的整数", kValueTypeNumber, true));
    
    // 3. 将创建好的 params 对象传递给 AddMethod
    methods_.AddMethod("SetAngle", "设置角度", angle_params, 
        [this](const ParameterList& parameters) {
        
         // 1. 先用范围更大的有符号类型接收
        int requested_angle = static_cast<int>(parameters["angle"].number());
    
        // 2. 在有符号类型上进行范围检查
        if (requested_angle < 0) {
            requested_angle = 0;
        }
        if (requested_angle > 180) {
            requested_angle = 180;
        }

        // 3. 确认安全后再转换并赋值
        uint8_t angle = static_cast<uint8_t>(requested_angle);
        servoAngle_ = angle;
        uint32_t min_duty = 410;
        uint32_t max_duty = 2048;
        uint32_t duty = min_duty + (angle * (max_duty - min_duty) / 180);
        ESP_ERROR_CHECK(ledc_set_duty(servoLedcChannel.speed_mode, servoLedcChannel.channel, duty));
        ESP_ERROR_CHECK(ledc_update_duty(servoLedcChannel.speed_mode, servoLedcChannel.channel));
    });
    methods_.AddMethod("SetAngle2", "设置舵机到150度 (用于调试)", ParameterList(), 
        [this](const ParameterList& parameters) {
        
        // 这个方法会忽略所有传入的参数，直接使用一个固定的值
        uint8_t angle = 150;

        // --- 以下逻辑与 SetAngle 方法完全相同 ---
        servoAngle_ = angle;
        uint32_t min_duty = 410;
        uint32_t max_duty = 2048;
        uint32_t duty = min_duty + (angle * (max_duty - min_duty) / 180);
        ESP_ERROR_CHECK(ledc_set_duty(servoLedcChannel.speed_mode, servoLedcChannel.channel, duty));
        ESP_ERROR_CHECK(ledc_update_duty(servoLedcChannel.speed_mode, servoLedcChannel.channel));
        
        // 添加一条日志，方便我们在串口监视器中确认它是否被成功执行
        ESP_LOGI("ServoClass", "Executed SetAngle2 successfully, angle set to 150.");
    });
    // ---------------------------------------------
}

} // namespace iot

DECLARE_THING(Servo);