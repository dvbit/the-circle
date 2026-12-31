/**
 * @file pads.h
 * @brief Tells one touch pad from two pads pressed together.
 *
 * A press waits PAIR_MS for a second pad. Without this wait, two pads together
 * would also change the profile.
 *
 * Ref: docs/SPEC.md – "Release 3.5"
 */

#pragma once

#include <cstdint>

namespace esphome {
namespace the_circle {

class Pads {
 public:
  static const uint32_t PAIR_MS = 250;   // longest time between the two presses
  static const uint32_t REST_MS = 1000;  // after a pair, a third finger does nothing

  /// A pad was pressed. True if it makes a pair with another pad.
  bool press(int pad, int step, uint32_t now) {
    if (this->resting_ && now - this->pair_ms_ < REST_MS) return false;
    this->resting_ = false;
    if (this->waiting_ && pad != this->pad_ && now - this->press_ms_ <= PAIR_MS) {
      this->waiting_ = false;
      this->resting_ = true;
      this->pair_ms_ = now;
      return true;
    }
    // The same pad again within the wait is a bounce: keep the first press
    if (this->waiting_ && pad == this->pad_) return false;
    this->waiting_ = true;
    this->pad_ = pad;
    this->step_ = step;
    this->press_ms_ = now;
    return false;
  }

  /// Once the wait is over: +1 or -1 for a pad pressed alone, otherwise 0.
  int take_single(uint32_t now) {
    if (!this->waiting_ || now - this->press_ms_ <= PAIR_MS) return 0;
    this->waiting_ = false;
    return this->step_;
  }

 private:
  bool waiting_{false};
  bool resting_{false};
  int pad_{0};
  int step_{0};
  uint32_t press_ms_{0};
  uint32_t pair_ms_{0};
};

}  // namespace the_circle
}  // namespace esphome
