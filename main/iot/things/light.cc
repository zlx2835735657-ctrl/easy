#include "iot/things/light.h" // --- MODIFIED: 包含我们新建的头文件 ---

namespace iot
{

void LightSensor::InitializeAdc() {
    adc_oneshot_unit_init_cfg_t init_config = { .unit_id = ADC_UNIT_1 };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init_config, &adc_handle_));

    adc_oneshot_chan_cfg_t config = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle_, adc_channel_, &config));
}

// LightSensor 构造函数
LightSensor::LightSensor() : Thing("light", "光敏电阻传感器") {
    InitializeAdc();

    // 属性（Properties）: 用于上报光照强度状态
    properties_.AddNumberProperty("level", "光照强度等级", [this]() -> int { return light_value_; });

    // --- 【新增】 ---
    // 方法（Methods）: 用于接收AI的读取指令
    methods_.AddMethod("readSensor", "读取当前的光照强度", {}, [this](const ParameterList& parameters) {
        ESP_LOGI(TAG_LIGHT, "AI triggered a sensor read.");
        // 直接调用已有的ReadSensor()成员函数
        this->ReadSensor();
    });
}

LightSensor::~LightSensor() {
    if (adc_handle_) {
        ESP_ERROR_CHECK(adc_oneshot_del_unit(adc_handle_));
    }
}

void LightSensor::ReadSensor() {
    int raw_value = 0;
    if (adc_oneshot_read(adc_handle_, adc_channel_, &raw_value) == ESP_OK) {
        light_value_ = raw_value;
    } else {
        ESP_LOGE(TAG_LIGHT, "Failed to read from light sensor");
    }
}

} // namespace iot

DECLARE_THING(LightSensor);