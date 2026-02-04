#ifndef IOT_THING_LIGHT_H
#define IOT_THING_LIGHT_H

#include "iot/thing.h"
#include <esp_log.h>
#include <esp_adc/adc_oneshot.h>

#define TAG_LIGHT "LightSensorThing"

namespace iot
{

class LightSensor : public Thing
{
private:
    // !!! 重要: 请根据您的硬件连接修改此ADC通道和引脚 !!!
    const adc_channel_t adc_channel_ = ADC_CHANNEL_0; // e.g. GPIO_NUM_1
    adc_oneshot_unit_handle_t adc_handle_ = nullptr;
    int light_value_ = 0;

    void InitializeAdc();

public:
    LightSensor();
    ~LightSensor();

    void ReadSensor();
    int GetLightLevel() const { return light_value_; }
};

} // namespace iot

#endif // IOT_THING_LIGHT_H