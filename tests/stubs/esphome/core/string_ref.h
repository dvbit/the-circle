#pragma once
#include <string>
namespace esphome {
struct StringRef {
  std::string s;
  const char *c_str() const { return s.c_str(); }
  bool operator==(const char *o) const { return s == o; }
};
}  // namespace esphome
