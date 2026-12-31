// Minimal stand-in for esphome/core/automation.h: counts the triggers.
#pragma once
namespace esphome {
template<typename... Ts> struct Trigger {
  int count{0};
  void trigger(Ts...) { count++; }
};
}  // namespace esphome
