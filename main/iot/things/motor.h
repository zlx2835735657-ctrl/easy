#ifndef IOT_THING_MOTOR_H
#define IOT_THING_MOTOR_H

#include "iot/thing.h"
#include <driver/gpio.h>

namespace iot {

class Motor : public Thing {
public:
    /**
     * @brief 定义电机的运行状态
     */
    enum State {
        STOP = 0,    // 停止
        FORWARD = 1, // 正转
        REVERSE = 2  // 反转
    };

private:
    gpio_num_t gpio1_num_ = GPIO_NUM_13;
    gpio_num_t gpio2_num_ = GPIO_NUM_14;

    State state_ = STOP;

    void InitializeGpio();

public:
    Motor();

    // --- MODIFIED: 将 IsOn() 的返回值从 bool 修改为 int ---
    /**
     * @brief 获取电机是否在转动 (以整数形式)
     * @return int 1 表示在转动 (正转或反转), 0 表示停止
     */
    int IsOn() const { return (state_ != STOP) ? 1 : 0; }
    // -----------------------------------------------------------

    /**
     * @brief 获取电机当前详细状态 (停止, 正转, 或反转)
     * @return State 当前的状态枚举值
     */
    State GetState() const { return state_; }
};

} // namespace iot

#endif // IOT_THING_MOTOR_H