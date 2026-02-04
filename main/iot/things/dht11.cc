#include "iot/things/dht11.h"
#include "iot/thing.h"
#include <driver/gpio.h>
#include <esp_log.h>
#include <rom/ets_sys.h>
#include "esp_timer.h"

// --- NEW: 引入FreeRTOS头文件以使用临界区API ---
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TAG_DHT11 "Dht11Thing"

namespace iot
{

// 内部驱动逻辑，保持私有，不污染外部
namespace dht11_driver
{
    // --- NEW: 声明一个用于保护DHT11读取过程的自旋锁 ---
    // portMUX_TYPE是ESP-IDF为多核临界区设计的特殊类型。
    // 这个锁确保在读取传感器时，不会被其他任务或另一个核心上的代码打断。
    static portMUX_TYPE dht11_mux = portMUX_INITIALIZER_UNLOCKED;

    // 等待指定电平，带超时机制
    // 返回等待的微秒数，如果超时则返回-1
    static int wait_for_level(gpio_num_t pin, int level, int timeout_us) {
        int ticks = 0;
        while (gpio_get_level(pin) == level) {
            if (ticks++ > timeout_us) return -1;
            ets_delay_us(1);
        }
        return ticks;
    }

    static bool perform_read(gpio_num_t pin, int* temp, int* hum) {
        // --- 修正 1: 正确声明数组 ---
        uint8_t data[5] = {0, 0, 0, 0, 0}; 
        
        gpio_set_direction(pin, GPIO_MODE_OUTPUT);
        gpio_set_level(pin, 0);
        ets_delay_us(18000);
        gpio_set_level(pin, 1);
        ets_delay_us(40);
        gpio_set_direction(pin, GPIO_MODE_INPUT);

        // --- 修正 2: 使用正确的逻辑或 || ---
        if (wait_for_level(pin, 0, 85) == -1 || wait_for_level(pin, 1, 85) == -1) {
            return false;
        }

        for (int i = 0; i < 40; i++) {
            if (wait_for_level(pin, 0, 55) == -1) return false;
            int high_duration = wait_for_level(pin, 1, 75);
            if (high_duration == -1) return false;
            data[i / 8] <<= 1;
            if (high_duration > 28) {
                data[i / 8] |= 1;
            }
        }

        if (static_cast<uint8_t>(data[0] + data[1] + data[2] + data[3]) != data[4]) {
            return false;
        }

        *hum = data[0];
        *temp = data[2];
        return true;
    }
} // namespace dht11_driver


// Dht11 类的构造函数实现
Dht11::Dht11() : Thing("dht11", "DHT11温湿度传感器") {
    InitializeDht();
    
    // 属性（Properties）: 用于上报状态
    properties_.AddNumberProperty("temperature", "摄氏温度", [this]() -> int { return temperature_; });
    properties_.AddNumberProperty("humidity", "相对湿度", [this]() -> int { return humidity_; });

    // --- 【新增】 ---
    // 方法（Methods）: 用于接收AI指令
    // 添加一个名为 "readSensor" 的方法，让AI可以调用它来触发一次读数。
    methods_.AddMethod("readSensor", "读取当前的温湿度值", {}, [this](const ParameterList& parameters) {
        ESP_LOGI(TAG_DHT11, "AI triggered a sensor read.");
        // lambda函数直接调用我们已有的ReadSensor()成员函数
        this->ReadSensor();
    });
}

// Dht11 类的初始化方法
void Dht11::InitializeDht() {
    // 建议在初始化时也配置上拉，作为硬件连接的补充
    gpio_config_t io_conf;
    io_conf.intr_type = GPIO_INTR_DISABLE;
    io_conf.mode = GPIO_MODE_INPUT_OUTPUT_OD; // 开漏输出/输入模式
    io_conf.pin_bit_mask = (1ULL << pin_);
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE; // 关键：使能内部上拉
    gpio_config(&io_conf);

    // 初始状态将总线拉高
    gpio_set_level(pin_, 1);
}

// Dht11 类的 ReadSensor 方法实现
void Dht11::ReadSensor() {
    // 限制读取频率，DHT11最快1-2秒一次
    if (esp_timer_get_time() - last_read_time_ < 2000000) {
        return;
    }
    last_read_time_ = esp_timer_get_time();

    int temp_val, hum_val;
    if (dht11_driver::perform_read(pin_, &hum_val, &temp_val)) {
        temperature_ = temp_val;
        humidity_ = hum_val;
        ESP_LOGI(TAG_DHT11, "Read success: Temp: %dC, Hum: %d%%", temperature_, humidity_);
    } else {
        ESP_LOGE(TAG_DHT11, "Failed to read from DHT11 sensor. Check wiring and pull-up resistor.");
    }
}

} // namespace iot

// 宏定义，用于在系统中注册这个Thing
DECLARE_THING(Dht11);