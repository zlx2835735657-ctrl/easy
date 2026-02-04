#ifndef IOT_THING_DHT11_H
#define IOT_THING_DHT11_H

#include "iot/thing.h"
#include <driver/gpio.h>
#include "esp_timer.h" // 【新增】为了 int64_t 类型，包含对应的头文件
namespace iot
{

class Dht11 : public Thing
{
public:
    Dht11(); // 构造函数声明

    // 公开的读取方法，供外部任务调用
    void ReadSensor();
    
    // 公开的Getter方法
    int GetTemperature() const { return temperature_; }
    int GetHumidity() const { return humidity_; }

private:
    //!!! 重要: 请根据您的硬件连接修改此GPIO引脚!!!
    // 例如，如果您连接到GPIO 4，请修改为 GPIO_NUM_4
    const gpio_num_t pin_ = GPIO_NUM_10; 
    
    int temperature_ = 0;
    int humidity_ = 0;
    // 使用-2000000来确保第一次调用ReadSensor时可以立即读取
    int64_t last_read_time_ = -2000000; 

    void InitializeDht();

};

} // namespace iot

#endif // IOT_THING_DHT11_H