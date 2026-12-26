#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

#include "Windows31HomeLayout.h"

namespace windows31_home {

enum class CursorPixelLayer : unsigned char { Halo, Outline, Interior };

struct CursorPixelSpan {
  int left;
  int right;
};

inline size_t cursorPolygonSpansAtY(const int* pointsX, const int* pointsY, const int pointCount, const int scanY,
                                    const int screenWidth, const int screenHeight,
                                    std::array<CursorPixelSpan, 3>& spans) {
  if (scanY < 0 || scanY >= screenHeight || screenWidth <= 0 || pointCount < 3 || pointCount > 7) return 0;

  std::array<int, 7> nodes{};
  int nodeCount = 0;
  int previous = pointCount - 1;
  for (int i = 0; i < pointCount; ++i) {
    if ((pointsY[i] < scanY && pointsY[previous] >= scanY) || (pointsY[previous] < scanY && pointsY[i] >= scanY)) {
      const int dy = pointsY[previous] - pointsY[i];
      if (dy != 0 && nodeCount < static_cast<int>(nodes.size())) {
        nodes[static_cast<size_t>(nodeCount++)] =
            pointsX[i] + (scanY - pointsY[i]) * (pointsX[previous] - pointsX[i]) / dy;
      }
    }
    previous = i;
  }

  std::sort(nodes.begin(), nodes.begin() + nodeCount);
  size_t spanCount = 0;
  for (int i = 0; i + 1 < nodeCount && spanCount < spans.size(); i += 2) {
    const int left = std::max(0, nodes[static_cast<size_t>(i)]);
    const int right = std::min(screenWidth - 1, nodes[static_cast<size_t>(i + 1)]);
    if (left <= right) spans[spanCount++] = {left, right};
  }
  return spanCount;
}

template <typename DrawPixel>
void drawCursorPixels(const Rect rect, const int screenWidth, const int screenHeight, DrawPixel&& drawPixel) {
  if (rect.width < 12 || rect.height < 18 || screenWidth <= 0 || screenHeight <= 0) return;

  constexpr int baseWidth = 16;
  constexpr int baseHeight = 20;
  constexpr int outerX[7] = {0, 0, 5, 8, 11, 8, 16};
  constexpr int outerY[7] = {0, 17, 12, 20, 18, 10, 10};
  constexpr int innerX[5] = {2, 2, 6, 8, 10};
  constexpr int innerY[5] = {4, 13, 10, 16, 16};
  int outlineX[7];
  int outlineY[7];
  int interiorX[5];
  int interiorY[5];
  for (int i = 0; i < 7; ++i) {
    outlineX[i] = rect.x + outerX[i] * rect.width / baseWidth;
    outlineY[i] = rect.y + outerY[i] * rect.height / baseHeight;
  }
  for (int i = 0; i < 5; ++i) {
    interiorX[i] = rect.x + innerX[i] * rect.width / baseWidth;
    interiorY[i] = rect.y + innerY[i] * rect.height / baseHeight;
  }

  int minY = outlineY[0];
  int maxY = outlineY[0];
  for (int i = 1; i < 7; ++i) {
    minY = std::min(minY, outlineY[i]);
    maxY = std::max(maxY, outlineY[i]);
  }
  const int firstY = std::max(0, minY - 1);
  const int lastY = std::min(screenHeight - 1, maxY + 1);
  for (int y = firstY; y <= lastY; ++y) {
    std::array<CursorPixelSpan, 3> bodySpans{};
    const size_t bodyCount = cursorPolygonSpansAtY(outlineX, outlineY, 7, y, screenWidth, screenHeight, bodySpans);

    for (int sourceY = y - 1; sourceY <= y + 1; ++sourceY) {
      std::array<CursorPixelSpan, 3> sourceSpans{};
      const size_t sourceCount =
          cursorPolygonSpansAtY(outlineX, outlineY, 7, sourceY, screenWidth, screenHeight, sourceSpans);
      for (size_t sourceIndex = 0; sourceIndex < sourceCount; ++sourceIndex) {
        const int left = std::max(0, sourceSpans[sourceIndex].left - 1);
        const int right = std::min(screenWidth - 1, sourceSpans[sourceIndex].right + 1);
        for (int x = left; x <= right; ++x) {
          bool inOutline = false;
          for (size_t bodyIndex = 0; bodyIndex < bodyCount; ++bodyIndex) {
            if (x >= bodySpans[bodyIndex].left && x <= bodySpans[bodyIndex].right) {
              inOutline = true;
              break;
            }
          }
          if (!inOutline) drawPixel(x, y, CursorPixelLayer::Halo);
        }
      }
    }

    for (size_t bodyIndex = 0; bodyIndex < bodyCount; ++bodyIndex) {
      for (int x = bodySpans[bodyIndex].left; x <= bodySpans[bodyIndex].right; ++x) {
        drawPixel(x, y, CursorPixelLayer::Outline);
      }
    }
  }

  int interiorMinY = interiorY[0];
  int interiorMaxY = interiorY[0];
  for (int i = 1; i < 5; ++i) {
    interiorMinY = std::min(interiorMinY, interiorY[i]);
    interiorMaxY = std::max(interiorMaxY, interiorY[i]);
  }
  for (int y = std::max(0, interiorMinY); y <= std::min(screenHeight - 1, interiorMaxY); ++y) {
    std::array<CursorPixelSpan, 3> spans{};
    const size_t count = cursorPolygonSpansAtY(interiorX, interiorY, 5, y, screenWidth, screenHeight, spans);
    for (size_t index = 0; index < count; ++index) {
      for (int x = spans[index].left; x <= spans[index].right; ++x) {
        drawPixel(x, y, CursorPixelLayer::Interior);
      }
    }
  }
}

}  // namespace windows31_home
