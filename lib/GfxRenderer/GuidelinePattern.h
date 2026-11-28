#pragma once

#include <algorithm>
#include <cstdint>

inline constexpr uint8_t GUIDELINE_PATTERN_COUNT = 6;

// The same segment geometry is used in the reader and in the pattern picker.
template <typename Visitor>
inline void forEachGuidelineSegmentRange(const int width, const uint8_t pattern, const int visibleStart,
                                         const int visibleEnd, Visitor&& visit) {
  if (width <= 0) return;
  const int start = std::clamp(visibleStart, 0, width);
  const int end = std::clamp(visibleEnd, start, width);
  if (start >= end) return;
  if (pattern <= 1) {
    visit(start, end - start, pattern == 1 ? 2 : 1);
    return;
  }

  int dash = 1;
  int gap = 5;
  switch (pattern) {
    case 2:
      gap = 6;
      break;
    case 3:
      gap = 2;
      break;
    case 4:
      dash = 3;
      gap = 3;
      break;
    case 5:
      dash = 8;
      gap = 4;
      break;
    default:
      gap = 5;
      break;
  }

  const int step = dash + gap;
  for (int offset = (start / step) * step; offset < end; offset += step) {
    const int segmentStart = std::max(offset, start);
    const int segmentEnd = std::min({offset + dash, end, width});
    if (segmentStart < segmentEnd) visit(segmentStart, segmentEnd - segmentStart, 1);
  }
}

template <typename Visitor>
inline void forEachGuidelineSegment(const int width, const uint8_t pattern, Visitor&& visit) {
  forEachGuidelineSegmentRange(width, pattern, 0, width,
                               [&](const int offset, const int length, const int thickness) {
                                 visit(offset, length, thickness);
                               });
}
