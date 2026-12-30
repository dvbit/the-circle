#pragma once
#include "esphome/core/string_ref.h"
#include <functional>
#include <map>
#include <string>
#include <vector>
namespace esphome::api {
struct CustomAPIDevice {
  std::map<std::string, std::function<void(StringRef)>> subscriptions;
  template<typename T, typename... A>
  void register_service(void (T::*)(A...), const std::string &, const std::vector<std::string> &) {}
  template<typename T> void register_service(void (T::*)(), const std::string &) {}
  template<typename T>
  void subscribe_homeassistant_state(void (T::*callback)(const std::string &, StringRef), const std::string &id) {
    subscriptions[id] = [this, callback, id](StringRef s) { (static_cast<T *>(this)->*callback)(id, s); };
  }
  /// A state sent by Home Assistant
  void receive(const std::string &id, const std::string &state) {
    if (subscriptions.count(id)) subscriptions[id](StringRef{state});
  }
};
}  // namespace esphome::api
