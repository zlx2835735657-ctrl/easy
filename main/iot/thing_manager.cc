#include "thing_manager.h"
#include <esp_log.h>

#define TAG "ThingManager"

namespace iot {

// --- MODIFIED: AddThing现在使用map ---
void ThingManager::AddThing(Thing* thing) {
    if (thing == nullptr) {
        ESP_LOGE(TAG, "Attempted to add a null thing");
        return;
    }
    std::string name = thing->name();
    if (things_.count(name)) {
        ESP_LOGW(TAG, "Thing with name '%s' already exists. Overwriting.", name.c_str());
        delete things_[name];
    }
    things_[name] = thing;
    ESP_LOGI(TAG, "Thing '%s' added to manager.", name.c_str());
}

// --- NEW: GetThing方法的具体实现 ---
Thing* ThingManager::GetThing(const std::string& name) {
    auto it = things_.find(name);
    if (it != things_.end()) {
        return it->second; // 返回找到的Thing指针
    }
    return nullptr; // 未找到则返回空指针
}

// --- MODIFIED: GetDescriptorsJson的循环改为遍历map ---
std::string ThingManager::GetDescriptorsJson() {
    std::string json_str = "[";
    for (const auto& pair : things_) {
        Thing* thing = pair.second;
        json_str += thing->GetDescriptorJson() + ",";
    }
    if (!things_.empty() && json_str.back() == ',') {
        json_str.pop_back();
    }
    json_str += "]";
    return json_str;
}

// --- MODIFIED: GetStatesJson的循环改为遍历map ---
bool ThingManager::GetStatesJson(std::string& json, bool delta) {
    if (!delta) {
        last_states_.clear();
    }
    bool changed = false;
    json = "[";
    for (const auto& pair : things_) {
        Thing* thing = pair.second;
        std::string state = thing->GetStateJson();
        if (delta) {
            auto it = last_states_.find(thing->name());
            if (it != last_states_.end() && it->second == state) {
                continue;
            }
            changed = true;
            last_states_[thing->name()] = state;
        }
        json += state + ",";
    }
    if (!things_.empty() && json.back() == ',') {
        json.pop_back();
    }
    json += "]";
    return changed;
}

// --- MODIFIED: Invoke 使用 GetThing 方法，更高效 ---
void ThingManager::Invoke(const cJSON* command) {
    auto name_item = cJSON_GetObjectItem(command, "name");
    if (!name_item || !name_item->valuestring) {
        ESP_LOGE(TAG, "Invoke command missing 'name'");
        return;
    }
    std::string name_to_find = name_item->valuestring;
    
    Thing* thing = GetThing(name_to_find); // 直接调用新方法查找
    if (thing) {
        thing->Invoke(command);
    } else {
        ESP_LOGE(TAG, "Invoke failed: Thing '%s' not found.", name_to_find.c_str());
    }
}

// --- NEW: 实现析构函数以防止内存泄漏 ---
ThingManager::~ThingManager() {
    for (const auto& pair : things_) {
        delete pair.second;
    }
    things_.clear();
}

} // namespace iot