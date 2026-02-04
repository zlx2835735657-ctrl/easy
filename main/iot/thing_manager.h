#ifndef THING_MANAGER_H
#define THING_MANAGER_H

#include "thing.h"
#include <cJSON.h>
#include <vector>
#include <memory>
#include <functional>
#include <map>
#include <string> // --- NEW: 确保包含 string 头文件 ---

namespace iot {

class ThingManager {
public:
    static ThingManager& GetInstance() {
        static ThingManager instance;
        return instance;
    }
    ThingManager(const ThingManager&) = delete;
    ThingManager& operator=(const ThingManager&) = delete;

    void AddThing(Thing* thing);

    // --- NEW: 添加 GetThing 方法的声明 ---
    /**
     * @brief 通过Thing的name获取其指针
     *
     * @param name Thing的唯一标识符 (例如 "dht11")
     * @return Thing* 如果找到，返回指向该Thing的指针；否则返回nullptr
     */
    Thing* GetThing(const std::string& name);
    // ------------------------------------

    std::string GetDescriptorsJson();
    bool GetStatesJson(std::string& json, bool delta = false);
    void Invoke(const cJSON* command);

private:
    ThingManager() = default;
    ~ThingManager(); // --- MODIFIED: 声明析构函数，以在.cc文件中实现 ---

    // --- MODIFIED: 将存储容器从vector改为map ---
    std::map<std::string, Thing*> things_;
    // ------------------------------------------

    std::map<std::string, std::string> last_states_;
};

} // namespace iot

#endif // THING_MANAGER_H