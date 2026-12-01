#include <gtest/gtest.h>

#include "ReaderLayout.h"

TEST(ParagraphWidth, StoredMarginAndDisplayedWidthAreInverseAcrossSupportedRange) {
  constexpr int minimum = 5;
  constexpr int maximum = 40;
  constexpr int step = 5;

  for (int width = minimum; width <= maximum; width += step) {
    const int storedMargin = readerLayout::screenMarginFromParagraphWidth(width, minimum, maximum);
    EXPECT_EQ(readerLayout::paragraphWidthFromScreenMargin(storedMargin, minimum, maximum), width);
  }

  EXPECT_EQ(readerLayout::paragraphWidthFromScreenMargin(0, minimum, maximum), maximum);
  EXPECT_EQ(readerLayout::paragraphWidthFromScreenMargin(255, minimum, maximum), minimum);
  EXPECT_EQ(readerLayout::screenMarginFromParagraphWidth(0, minimum, maximum), maximum);
  EXPECT_EQ(readerLayout::screenMarginFromParagraphWidth(255, minimum, maximum), minimum);
}

TEST(ReaderViewport, ParagraphWidthChangesHorizontalSpaceWithoutChangingVerticalViewport) {
  constexpr int screenWidth = 800;
  constexpr int screenHeight = 480;
  constexpr int statusInset = 24;
  constexpr int minimum = 5;
  constexpr int maximum = 40;
  constexpr int step = 5;
  const readerLayout::OrientedInsets orientations[] = {
      {3, 4, 5, 6},
      {5, 6, 3, 4},
      {6, 3, 4, 5},
      {4, 5, 6, 3},
  };

  for (const auto insets : orientations) {
    const auto narrow = readerLayout::calculateViewport(
        screenWidth, screenHeight, insets, readerLayout::screenMarginFromParagraphWidth(minimum, minimum, maximum),
        statusInset);
    int previousWidth = narrow.width;
    for (int paragraphWidth = minimum + step; paragraphWidth <= maximum; paragraphWidth += step) {
      const int margin = readerLayout::screenMarginFromParagraphWidth(paragraphWidth, minimum, maximum);
      const auto viewport = readerLayout::calculateViewport(screenWidth, screenHeight, insets, margin, statusInset);
      EXPECT_GT(viewport.width, previousWidth);
      EXPECT_EQ(viewport.top, insets.top);
      EXPECT_EQ(viewport.bottom, insets.bottom + statusInset);
      EXPECT_EQ(viewport.height, screenHeight - insets.top - insets.bottom - statusInset);
      previousWidth = viewport.width;
    }
  }
}

TEST(ReaderViewport, PhysicalInsetsAndStatusLaneRemainProtected) {
  constexpr readerLayout::OrientedInsets insets{7, 9, 11, 13};
  const auto viewport = readerLayout::calculateViewport(800, 480, insets, 20, 30);

  EXPECT_EQ(viewport.top, 7);
  EXPECT_EQ(viewport.left, 33);
  EXPECT_EQ(viewport.right, 29);
  EXPECT_EQ(viewport.bottom, 41);
  EXPECT_EQ(viewport.width, 738);
  EXPECT_EQ(viewport.height, 432);
}
