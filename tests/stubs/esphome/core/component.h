#pragma once
#include "esphome/core/log.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
namespace esphome {
inline uint32_t stub_now = 0;
inline uint32_t millis() { return stub_now; }
template<typename T> T clamp(T v, T lo, T hi) { return std::min(hi, std::max(lo, v)); }
namespace setup_priority { static const float AFTER_CONNECTION = 100.0f; }
struct Component {
  virtual void setup() {}
  virtual void loop() {}
  virtual void on_safe_shutdown() {}
  virtual float get_setup_priority() const { return 0; }
};
}  // namespace esphome
