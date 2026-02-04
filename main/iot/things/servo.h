#ifndef IOT_THING_SERVO_H
#define IOT_THING_SERVO_H

#include "iot/thing.h"
#include <driver/gpio.h>
#include <driver/ledc.h>

namespace iot {
class Servo : public Thing {
private:
    gpio_num_t gpio3_num_ = GPIO_NUM_11;
    uint8_t servoAngle_; 
    ledc_channel_config_t servoLedcChannel;
    void InitializeServo();
public:
    Servo();
    int GetAngle() const { return servoAngle_; }
};
}
#endif