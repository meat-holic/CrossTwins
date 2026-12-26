#pragma once

namespace readerLayout {

constexpr int paragraphWidthLevelCount(const int minMargin, const int maxMargin, const int marginStep) {
  return marginStep > 0 && maxMargin >= minMargin ? (maxMargin - minMargin) / marginStep + 1 : 0;
}

constexpr int paragraphWidthLevelFromScreenMargin(const int screenMargin, const int minMargin, const int maxMargin,
                                                  const int marginStep) {
  const int levelCount = paragraphWidthLevelCount(minMargin, maxMargin, marginStep);
  if (levelCount == 0) return 1;

  const int clampedMargin = screenMargin < minMargin ? minMargin : screenMargin > maxMargin ? maxMargin : screenMargin;
  const int nearestMarginStep = (maxMargin - clampedMargin + marginStep / 2) / marginStep;
  const int boundedMarginStep = nearestMarginStep < 0             ? 0
                                : nearestMarginStep >= levelCount ? levelCount - 1
                                                                  : nearestMarginStep;
  return 1 + boundedMarginStep;
}

constexpr int screenMarginFromParagraphWidthLevel(const int level, const int minMargin, const int maxMargin,
                                                  const int marginStep) {
  const int levelCount = paragraphWidthLevelCount(minMargin, maxMargin, marginStep);
  if (levelCount == 0) return minMargin;

  const int clampedLevel = level < 1 ? 1 : level > levelCount ? levelCount : level;
  return maxMargin - (clampedLevel - 1) * marginStep;
}

constexpr int screenMarginAfterParagraphWidthLevelSelection(const int currentMargin, const int selectedLevel,
                                                            const int minMargin, const int maxMargin,
                                                            const int marginStep) {
  if (paragraphWidthLevelFromScreenMargin(currentMargin, minMargin, maxMargin, marginStep) == selectedLevel) {
    return currentMargin;
  }
  return screenMarginFromParagraphWidthLevel(selectedLevel, minMargin, maxMargin, marginStep);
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
