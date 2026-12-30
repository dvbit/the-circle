// Minimal stand-in for esphome/core/color.h, for the tests on a computer.
#pragma once
#include <cstdint>
namespace esphome {
struct Color {
  uint8_t r{0}, g{0}, b{0}, w{0};
  Color() = default;
  Color(uint8_t red, uint8_t green, uint8_t blue, uint8_t white = 0) : r(red), g(green), b(blue), w(white) {}
  static const Color BLACK;
};
inline const Color Color::BLACK{};
}  // namespace esphome
