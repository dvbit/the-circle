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
  AddressableLight *output;
  AddressableLight *get_output() { return output; }
};
}  // namespace esphome::light
