#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

inline size_t indentedSettingLabelSize(const char* label, const uint8_t depth) {
  return label ? static_cast<size_t>(depth) * 2 + std::strlen(label) + 1 : 1;
}

inline void copyIndentedSettingLabel(char* destination, const size_t capacity, const char* label,
                                     const uint8_t depth) {
  if (!destination || capacity == 0) return;
  destination[0] = '\0';
  if (!label) return;

  const size_t prefix = std::min(static_cast<size_t>(depth) * 2, capacity - 1);
  std::memset(destination, ' ', prefix);
  const size_t textLength = std::strlen(label);
  const size_t copiedLength = std::min(textLength, capacity - prefix - 1);
  std::memcpy(destination + prefix, label, copiedLength);
  destination[prefix + copiedLength] = '\0';
}
