// Minimal stand-in for esphome/core/preferences.h: a flash kept in a map, with
// the counters the tests need. As on ESP32, make_preference() allocates an
// object that is never freed and save() keeps a copy in RAM until sync().
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>
#define USE_PREFERENCE_KEY_LOOKUP
#define ESP_LOGI(...)
#define ESP_LOGW(...)
#define ESP_LOGE(...)
namespace esphome {
struct Flash {
  std::map<uint32_t, std::vector<uint8_t>> stored, pending;
  int objects{0}, writes{0};
  size_t max_pending{0};
  bool broken{false};
};
extern Flash flash;
class ESPPreferenceObject {
 public:
  ESPPreferenceObject() = default;
  explicit ESPPreferenceObject(uint32_t key) : key_(key), valid_(true) {}
  template<typename T> bool save(const T *src) {
    if (!valid_) return false;
    auto *b = reinterpret_cast<const uint8_t *>(src);
    flash.pending[key_] = std::vector<uint8_t>(b, b + sizeof(T));
    if (flash.pending.size() > flash.max_pending) flash.max_pending = flash.pending.size();
    return true;
  }
  template<typename T> bool load(T *dest) {
    auto it = flash.stored.find(key_);
    if (!valid_ || it == flash.stored.end() || it->second.size() != sizeof(T)) return false;
    memcpy(dest, it->second.data(), sizeof(T));
    return true;
  }
  bool sync() {
    if (!valid_ || flash.broken) return false;
    auto it = flash.pending.find(key_);
    if (it == flash.pending.end()) return true;
    flash.stored[key_] = it->second;
    flash.pending.erase(it);
    flash.writes++;
    return true;
  }
 private:
  uint32_t key_{0};
  bool valid_{false};
};
struct Preferences {
  template<typename T> ESPPreferenceObject make_preference(uint32_t key) {
    flash.objects++;
    return ESPPreferenceObject(key);
  }
  bool load_from_key(uint32_t key, uint8_t *data, size_t len) {
    auto it = flash.stored.find(key);
    if (it == flash.stored.end() || it->second.size() != len) return false;
    memcpy(data, it->second.data(), len);
    return true;
  }
};
extern Preferences *global_preferences;
}  // namespace esphome
