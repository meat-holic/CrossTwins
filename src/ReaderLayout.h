#pragma once

namespace readerLayout {

constexpr int paragraphWidthFromScreenMargin(const int screenMargin, const int minMargin, const int maxMargin) {
  const int clamped = screenMargin < minMargin ? minMargin : screenMargin > maxMargin ? maxMargin : screenMargin;
  return minMargin + maxMargin - clamped;
}

constexpr int screenMarginFromParagraphWidth(const int paragraphWidth, const int minMargin, const int maxMargin) {
  const int clamped = paragraphWidth < minMargin ? minMargin : paragraphWidth > maxMargin ? maxMargin : paragraphWidth;
  return minMargin + maxMargin - clamped;
}

struct OrientedInsets {
  int top;
  int right;
  int bottom;
  int left;
};

struct Viewport {
  int top;
  int right;
  int bottom;
  int left;
  int width;
  int height;
};

constexpr Viewport calculateViewport(const int screenWidth, const int screenHeight, const OrientedInsets insets,
                                     const int horizontalMargin, const int bottomStatusInset) {
  const int right = insets.right + horizontalMargin;
  const int bottom = insets.bottom + bottomStatusInset;
  const int left = insets.left + horizontalMargin;
  const int width = screenWidth - left - right;
  const int height = screenHeight - insets.top - bottom;
  return {insets.top, right, bottom, left, width > 0 ? width : 0, height > 0 ? height : 0};
}

}  // namespace readerLayout
