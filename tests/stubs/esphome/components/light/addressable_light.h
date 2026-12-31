#pragma once
#include "esphome/core/color.h"
#include <vector>
namespace esphome::light {
struct AddressableLight {
  std::vector<Color> leds;
  int size() const { return leds.size(); }
  Color &get(int i) { return leds[i]; }
  void schedule_show() {}
};
struct LightState {
  struct Values { bool on; bool is_on() const { return on; } };
  struct Call {
    LightState *light; bool on;
    void perform() { light->remote_values.on = on; }
  };
  AddressableLight *output;
  Values remote_values{false};
  Call turn_on() { return {this, true}; }
  Call turn_off() { return {this, false}; }
  AddressableLight *get_output() { return output; }
};
}  // namespace esphome::light
