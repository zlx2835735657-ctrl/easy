#include "wifi_board.h"
#include "audio_codecs/no_audio_codec.h"
#include "display/oled_display.h"
#include "system_reset.h"
#include "application.h"
#include "button.h"
#include "config.h"
#include "iot/thing_manager.h"
#include "led/single_led.h"
#include "assets/lang_config.h"
// --- NEW: 添加所有需要的头文件 ---
#include <wifi_station.h>
#include <esp_log.h>
#include <driver/i2c_master.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "cJSON.h"
#include "services/mqtt_service.h"
#include "iot/things/dht11.h"
#include "iot/things/light.h"
#include "iot/things/servo.h"
#include "iot/things/lamp.h"
#include "iot/things/motor.h"
#include "iot/things/mqtt_client.h" 
#include "esp_system.h"
#include "nvs_helper.h"

#define TAG "CompactWifiBoard"

LV_FONT_DECLARE(font_puhui_14_1);
LV_FONT_DECLARE(font_awesome_14_1);



//声明所有任务函数
class CompactWifiBoard; 
// static void CloudPlatformPublish_Execute();
// static void MqttSetupTask(void *pvParameters);
// --- 声明我们将要使用的“一次性”任务函数 ---
static void MqttTransactionTask(void *pvParameters);
static void MqttReceiveTask(void *pvParameters);

// --- 一个简单的物模型，只为给AI提供一个“上报”按钮 ---
class MqttUploader : public iot::Thing {
public:
    MqttUploader() : iot::Thing("uploader", "一个用于上报数据的工具") {
        methods_.AddMethod("publishNow", "连接云平台，上报一次数据，然后自动断开", {}, 
            [](const iot::ParameterList& parameters) {
                ESP_LOGI("MqttUploader", "AI triggered MQTT publication. Creating a one-shot task...");
                // AI调用此方法时，只做一件事：创建一次性任务，然后立刻返回，绝不阻塞！
                BaseType_t result = xTaskCreate(
                    MqttTransactionTask,    // 要执行的函数
                    "MqttTransactionTask",  // 任务名
                    4096 * 2,               // 任务栈大小
                    NULL,                   // 无需参数
                    5,                      // 任务优先级
                    NULL                    // 任务句柄
                );
                if (result != pdPASS) {
                    ESP_LOGE("MqttUploader", "Failed to create MqttTransactionTask!");
                }
            });
    }
};
class MqttCommandReceiver : public iot::Thing {
public:
    MqttCommandReceiver() : iot::Thing("cmd_receiver", "一个用于接收云端指令的工具") {
        methods_.AddMethod("checkForCommands", "连接云平台，检查下发指令，然后重启", {}, 
            [](const iot::ParameterList& parameters) {
                ESP_LOGI("MqttCommandReceiver", "AI triggered check for commands. Creating task...");
                xTaskCreate(MqttReceiveTask, "MqttReceiveTask", 4096 * 2, NULL, 5, NULL);
            });
    }
};
class CompactWifiBoard : public WifiBoard {
private:
    i2c_master_bus_handle_t display_i2c_bus_;
    esp_lcd_panel_io_handle_t panel_io_ = nullptr;
    esp_lcd_panel_handle_t panel_ = nullptr;
    Display* display_ = nullptr;
    Button boot_button_;
    Button touch_button_;
    Button volume_up_button_;
    Button volume_down_button_;
    

    void InitializeDisplayI2c() {
        i2c_master_bus_config_t bus_config = {
            .i2c_port = (i2c_port_t)0,
            .sda_io_num = DISPLAY_SDA_PIN,
            .scl_io_num = DISPLAY_SCL_PIN,
            .clk_source = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt = 7,
            .intr_priority = 0,
            .trans_queue_depth = 0,
            .flags = {
                .enable_internal_pullup = 1,
            },
        };
        ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &display_i2c_bus_));
    }

    void InitializeSsd1306Display() {
        // SSD1306 config
        esp_lcd_panel_io_i2c_config_t io_config = {
            .dev_addr = 0x3C,
            .on_color_trans_done = nullptr,
            .user_ctx = nullptr,
            .control_phase_bytes = 1,
            .dc_bit_offset = 6,
            .lcd_cmd_bits = 8,
            .lcd_param_bits = 8,
            .flags = {
                .dc_low_on_data = 0,
                .disable_control_phase = 0,
            },
            .scl_speed_hz = 400 * 1000,
        };

        ESP_ERROR_CHECK(esp_lcd_new_panel_io_i2c_v2(display_i2c_bus_, &io_config, &panel_io_));

        ESP_LOGI(TAG, "Install SSD1306 driver");
        esp_lcd_panel_dev_config_t panel_config = {};
        panel_config.reset_gpio_num = -1;
        panel_config.bits_per_pixel = 1;

        esp_lcd_panel_ssd1306_config_t ssd1306_config = {
            .height = static_cast<uint8_t>(DISPLAY_HEIGHT),
        };
        panel_config.vendor_config = &ssd1306_config;

        ESP_ERROR_CHECK(esp_lcd_new_panel_ssd1306(panel_io_, &panel_config, &panel_));
        ESP_LOGI(TAG, "SSD1306 driver installed");

        // Reset the display
        ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_));
        if (esp_lcd_panel_init(panel_) != ESP_OK) {
            ESP_LOGE(TAG, "Failed to initialize display");
            display_ = new NoDisplay();
            return;
        }

        // Set the display to on
        ESP_LOGI(TAG, "Turning display on");
        ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_, true));

        display_ = new OledDisplay(panel_io_, panel_, DISPLAY_WIDTH, DISPLAY_HEIGHT, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y,
            {&font_puhui_14_1, &font_awesome_14_1});
    }

    void InitializeButtons() {
        boot_button_.OnClick([this]() {
            auto& app = Application::GetInstance();
            if (app.GetDeviceState() == kDeviceStateStarting && !WifiStation::GetInstance().IsConnected()) {
                ResetWifiConfiguration();
            }
            app.ToggleChatState();
        });
        touch_button_.OnPressDown([this]() {
            Application::GetInstance().StartListening();
        });
        touch_button_.OnPressUp([this]() {
            Application::GetInstance().StopListening();
        });

        volume_up_button_.OnClick([this]() {
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() + 10;
            if (volume > 100) {
                volume = 100;
            }
            codec->SetOutputVolume(volume);
            GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume));
        });

        volume_up_button_.OnLongPress([this]() {
            GetAudioCodec()->SetOutputVolume(100);
            GetDisplay()->ShowNotification(Lang::Strings::MAX_VOLUME);
        });

        volume_down_button_.OnClick([this]() {
            auto codec = GetAudioCodec();
            auto volume = codec->output_volume() - 10;
            if (volume < 0) {
                volume = 0;
            }
            codec->SetOutputVolume(volume);
            GetDisplay()->ShowNotification(Lang::Strings::VOLUME + std::to_string(volume));
        });

        volume_down_button_.OnLongPress([this]() {
            GetAudioCodec()->SetOutputVolume(0);
            GetDisplay()->ShowNotification(Lang::Strings::MUTED);
        });
    }



    // 物联网初始化，添加对 AI 可见设备
    void InitializeIot() {
        auto& thing_manager = iot::ThingManager::GetInstance();
        thing_manager.AddThing(iot::CreateThing("Speaker"));
        thing_manager.AddThing(iot::CreateThing("Lamp"));
        thing_manager.AddThing(iot::CreateThing("Motor"));
        thing_manager.AddThing(iot::CreateThing("Servo"));
        thing_manager.AddThing(iot::CreateThing("Dht11"));
        thing_manager.AddThing(iot::CreateThing("LightSensor"));
        thing_manager.AddThing(new MqttUploader()); // 注册“上报器”组件
        thing_manager.AddThing(new MqttCommandReceiver());//注册“监听器"组件
    }

public:



    CompactWifiBoard() :
        boot_button_(BOOT_BUTTON_GPIO),
        touch_button_(TOUCH_BUTTON_GPIO),
        volume_up_button_(VOLUME_UP_BUTTON_GPIO),
        volume_down_button_(VOLUME_DOWN_BUTTON_GPIO) {

        ESP_LOGE("BOARD_CHECK", "My CompactWifiBoard IS BEING INITIALIZED!"); 
        InitializeDisplayI2c();
        InitializeSsd1306Display();
        InitializeButtons();
        InitializeIot();

    }



    virtual Led* GetLed() override {
        static SingleLed led(BUILTIN_LED_GPIO);
        return &led;
    }

    virtual AudioCodec* GetAudioCodec() override {
#ifdef AUDIO_I2S_METHOD_SIMPLEX
        static NoAudioCodecSimplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_SPK_GPIO_BCLK, AUDIO_I2S_SPK_GPIO_LRCK, AUDIO_I2S_SPK_GPIO_DOUT, AUDIO_I2S_MIC_GPIO_SCK, AUDIO_I2S_MIC_GPIO_WS, AUDIO_I2S_MIC_GPIO_DIN);
#else
        static NoAudioCodecDuplex audio_codec(AUDIO_INPUT_SAMPLE_RATE, AUDIO_OUTPUT_SAMPLE_RATE,
            AUDIO_I2S_GPIO_BCLK, AUDIO_I2S_GPIO_WS, AUDIO_I2S_GPIO_DOUT, AUDIO_I2S_GPIO_DIN);
#endif
        return &audio_codec;
    }

    virtual Display* GetDisplay() override {
        return display_;
    }
};



// --- “连接->上报->断开” 的一次性任务实现 ---
static void MqttTransactionTask(void *pvParameters) {
    ESP_LOGI(TAG, "--- MQTT Transaction Task Started ---");
    // 阶段一：为MQTT“借用”网络
    ESP_LOGI(TAG, "Requesting network handover from WebSocket to MQTT...");
    auto& app = Application::GetInstance();
    app.TeardownNetwork();
    vTaskDelay(pdMS_TO_TICKS(1000)); // 等待清理完成

    // 确保Wi-Fi仍然连接
    if (!WifiStation::GetInstance().IsConnected()) {
        ESP_LOGE(TAG, "Wi-Fi not connected. Aborting MQTT transaction.");
        // 在这种情况下，主WebSocket连接也已断开，需要重新启动
        ESP_LOGI(TAG, "Attempting to resume main application's WebSocket...");
        app.StartListening(); // 尝试恢复
        vTaskDelete(NULL);
        return;
    }

    auto& mqtt = services::MqttService::GetInstance();

    if (mqtt.IsConnected()) {
        mqtt.Stop();
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    // ================= 步骤 1：配置并启动MQTT服务 =================
    std::string cloud_host = "a30dbdcd85.st1.iotda-device.cn-north-4.myhuaweicloud.com";
    int cloud_port = 1883; // 使用非加密端口
    std::string client_id = "6850be5dd582f20018322009_wj_666_0_0_2025063008";
    std::string username = "6850be5dd582f20018322009_wj_666";
    std::string password = "57666f4c822c0a121b20b2f1d43840bd40b5011d143846a15c4caf0c36c7abca";

    mqtt.Start(cloud_host, cloud_port, client_id, username, password, false);

    // ================= 步骤 2：等待连接成功 =================
    ESP_LOGI(TAG, "Waiting for MQTT connection...");
    bool connected = mqtt.WaitForConnected(pdMS_TO_TICKS(10000)); // 最长等待10秒

    if (connected) {
        ESP_LOGI(TAG, "MQTT connected. Publishing data...");
        // ================= 步骤 3：执行一次数据发布 =================
        // 这部分逻辑完全来自您提供的 CloudPlatformPublish_Execute
        auto& thing_manager = iot::ThingManager::GetInstance();
        
        auto* dht11_thing = static_cast<iot::Dht11*>(thing_manager.GetThing("dht11"));
        auto* light_thing = static_cast<iot::LightSensor*>(thing_manager.GetThing("light"));
        auto* servo_thing = static_cast<iot::Servo*>(thing_manager.GetThing("Servo"));
        auto* lamp_thing = static_cast<iot::Lamp*>(thing_manager.GetThing("Lamp"));
        auto* motor_thing = static_cast<iot::Motor*>(thing_manager.GetThing("Motor"));

        if (dht11_thing) dht11_thing->ReadSensor();
        if (light_thing) light_thing->ReadSensor();

        cJSON* payload_root = cJSON_CreateObject();
        cJSON* services_array = cJSON_CreateArray();
        cJSON_AddItemToObject(payload_root, "services", services_array);
        cJSON* service_object = cJSON_CreateObject();
        cJSON_AddItemToArray(services_array, service_object);
        cJSON_AddStringToObject(service_object, "service_id", "18816472408");
        cJSON* properties = cJSON_CreateObject();
        cJSON_AddItemToObject(service_object, "properties", properties);
        
        if (dht11_thing) {
            cJSON_AddNumberToObject(properties, "hum", dht11_thing->GetTemperature());
            cJSON_AddNumberToObject(properties, "temp", dht11_thing->GetHumidity());
        }
        if (light_thing) {
            cJSON_AddNumberToObject(properties, "LightLevel", light_thing->GetLightLevel());
        }
        if (servo_thing) {
            cJSON_AddNumberToObject(properties, "ServoAngle", servo_thing->GetAngle());
        }
        if (lamp_thing) {
            cJSON_AddBoolToObject(properties, "LampOn", lamp_thing->IsOn());
        }
        if (motor_thing) {
            cJSON_AddBoolToObject(properties, "MotorOn", motor_thing->IsOn());
        }

        char* payload_str = cJSON_PrintUnformatted(payload_root);
        if (payload_str) {
            const char* device_id = "6850be5dd582f20018322009_wj_666";
            std::string topic = "$oc/devices/" + std::string(device_id) + "/sys/properties/report";
            
            mqtt.Publish(topic, payload_str);
            ESP_LOGI(TAG, "Published to Huawei Cloud: %s", payload_str);
            free(payload_str);
        }
        cJSON_Delete(payload_root);

        vTaskDelay(pdMS_TO_TICKS(2000)); // 短暂延时，确保消息有足够的时间发出
    } else {
        ESP_LOGE(TAG, "MQTT connection failed or timed out!");
    }
   
    
    // 步骤 3: 无论成功与否，都必须彻底销毁MQTT客户端
    ESP_LOGI(TAG, "Destroying MQTT client to free all resources...");
    mqtt.Stop(); // 调用新增的销毁函数，而不是Stop()

     // 阶段三：执行软件复位
    ESP_LOGI(TAG, "MQTT transaction complete. Restarting the system now...");
    
    // 短暂延时，确保日志能被完整打印出去
    vTaskDelay(pdMS_TO_TICKS(100)); 

    esp_restart(); // <--- 核心：执行软件复位

    // 步骤 5: 任务完成，自我销毁
    vTaskDelete(NULL);
}
static void mqtt_command_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
    switch (event->event_id) {
        case MQTT_EVENT_DATA: {
            ESP_LOGI("MqttReceiveTask", "Received MQTT command data");
            printf("  TOPIC: %.*s\n", event->topic_len, event->topic);
            printf("  DATA: %.*s\n", event->data_len, event->data);

            cJSON *root = cJSON_Parse(event->data);
            if (!root) {
                ESP_LOGE("MqttReceiveTask", "Failed to parse command JSON");
                break;
            }

            cJSON *content = cJSON_GetObjectItem(root, "content");
            if (content && cJSON_IsObject(content)) {
                cJSON *command_item = NULL;
                // 遍历 "content" 对象中的所有键值对
                cJSON_ArrayForEach(command_item, content) {
                    MqttCommand cmd;
                    cmd.key = command_item->string; // key是 "servo", "motor" 等

                    // 将收到的值统一转换为字符串格式
                    if (cJSON_IsNumber(command_item)) {
                        char buffer[20];
                        snprintf(buffer, sizeof(buffer), "%d", command_item->valueint);
                        cmd.value = buffer;
                    } else if (cJSON_IsString(command_item)) {
                        cmd.value = command_item->valuestring;
                    } else {
                        ESP_LOGW("MqttReceiveTask", "Unsupported value type for key: %s", cmd.key.c_str());
                        continue;
                    }
                    
                    // 将解析出的指令写入NVS，等待重启后执行
                    // NvsHelper::WriteCommand(cmd);
                    if (!NvsHelper::AppendCommand(cmd.key, cmd.value)) {
                    ESP_LOGE(TAG, "Failed to append command to NVS queue.");
                    }
                    ESP_LOGI("MqttReceiveTask", "Command '%s' -> '%s' saved to NVS.", cmd.key.c_str(), cmd.value.c_str());
                    // 当前设计只处理一个指令后就准备重启，所以找到一个就足够了
                    // 如果需要一次处理多个，这里的逻辑需要调整
                }
            }
            cJSON_Delete(root);
            break;
        }
        case MQTT_EVENT_SUBSCRIBED:
            ESP_LOGI("MqttReceiveTask", "Successfully subscribed to command topic.");
            break;
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI("MqttReceiveTask", "MQTT_EVENT_CONNECTED: Ready to subscribe.");
            break;
        default:
            // 可以在这里处理断开连接等其他事件
            break;
    }
}


/**
 * @brief 接收MQTT指令的FreeRTOS任务
 * * @param pvParameters 任务参数 (未使用)
 */
static void MqttReceiveTask(void *pvParameters) {
    auto& mqtt = services::MqttService::GetInstance();
    
    // 1. 确保MQTT客户端已停止，保证一个干净的开始
    mqtt.Stop();
    vTaskDelay(pdMS_TO_TICKS(200));

    // 2. 启动MQTT服务，并传入我们专用的事件处理器
    // !!! 请将这里的连接参数替换为您自己的真实参数 !!!
    std::string cloud_host = "a30dbdcd85.st1.iotda-device.cn-north-4.myhuaweicloud.com";
    int cloud_port = 1883; // 使用非加密端口
    std::string client_id = "6850be5dd582f20018322009_wj_666_0_0_2025070108";
    std::string username = "6850be5dd582f20018322009_wj_666";
    std::string password = "be29a91cd8092c670225378066201c40c0193af6e09389c047ac7ba8abce7cc5";
    

    // 假设您的MqttService有这样一个重载方法
    mqtt.StartWithHandler(cloud_host, cloud_port, client_id, username, password, false, mqtt_command_event_handler);

    // 3. 等待连接成功
    if (mqtt.WaitForConnected(pdMS_TO_TICKS(10000))) {
        // 4. 连接成功后，订阅指令下发主题
        // !!! 请将这里的设备ID替换为您自己的 !!!
        std::string command_topic = "$oc/devices/6850be5dd582f20018322009_wj_666/sys/messages/down";
        mqtt.Subscribe(command_topic, 0); // QoS 0

        // 5. 等待10秒，给云平台下发消息和客户端接收消息留出时间
        ESP_LOGI("MqttReceiveTask", "Waiting for commands for 10 seconds...");
        vTaskDelay(pdMS_TO_TICKS(10000)); 
    } else {
        ESP_LOGE("MqttReceiveTask", "MQTT connection failed!");
    }

    // 6. 任务结束，重启设备
    ESP_LOGI("MqttReceiveTask", "Finished command check. Restarting system...");
    vTaskDelay(pdMS_TO_TICKS(500)); // 留出时间打印日志
    esp_restart();

    // 这之后的代码不会被执行
    vTaskDelete(NULL);
}
DECLARE_BOARD(CompactWifiBoard);
