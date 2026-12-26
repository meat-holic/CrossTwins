#pragma once

#include <cstdint>
#include <optional>

enum class LineTrackingDirection : int8_t { Previous = -1, Next = 1 };

struct LineTrackingStep {
  int targetIndex;
  bool crossesPage;
};

constexpr LineTrackingStep lineTrackingStep(const int currentIndex, const int lineCount,
                                            const LineTrackingDirection direction) {
  if (lineCount <= 0) return {0, true};
  const int target = currentIndex + static_cast<int>(direction);
  return target >= 0 && target < lineCount ? LineTrackingStep{target, false}
                                           : LineTrackingStep{currentIndex, true};
}

constexpr int lineTrackingEntryIndex(const int lineCount,
                                     const std::optional<LineTrackingDirection> direction) {
  if (lineCount <= 0) return -1;
  return direction == LineTrackingDirection::Previous ? lineCount - 1 : 0;
}
