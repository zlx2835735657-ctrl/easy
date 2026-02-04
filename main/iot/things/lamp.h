#ifndef IOT_THING_LAMP_H
#define IOT_THING_LAMP_H

#include "iot/thing.h"
#include <driver/gpio.h>

namespace iot {
class Lamp : public Thing {
private:
#ifdef CONFIG_IDF_TARGET_ESP32
    gpio_num_t gpio_num_ = GPIO_NUM_12;
#else
    gpio_num_t gpio_num_ = GPIO_NUM_18;
#endif
    int power_;
    void InitializeGpio();
public:
    Lamp();
    int IsOn()  { return power_; }
};
}
#endif