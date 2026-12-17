#pragma once

#include <string>

class Txt {
 public:
  static bool isTxtOrMd(const std::string& path) { return path.ends_with(".txt") || path.ends_with(".md"); }
  static bool validateCache(const std::string&, const std::string&, size_t) { return false; }
};
