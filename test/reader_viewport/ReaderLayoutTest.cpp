#include <gtest/gtest.h>

#include "ReaderLayout.h"

TEST(ParagraphWidth, EightLevelsMapToTheExpectedStoredMargins) {
  constexpr int minimum = 5;
  constexpr int maximum = 40;
  constexpr int step = 5;
  constexpr int expectedMargins[] = {40, 35, 30, 25, 20, 15, 10, 5};

  ASSERT_EQ(readerLayout::paragraphWidthLevelCount(minimum, maximum, step), 8);
  for (int level = 1; level <= 8; ++level) {
    const int storedMargin = readerLayout::screenMarginFromParagraphWidthLevel(level, minimum, maximum, step);
    EXPECT_EQ(storedMargin, expectedMargins[level - 1]);
    EXPECT_EQ(readerLayout::paragraphWidthLevelFromScreenMargin(storedMargin, minimum, maximum, step), level);
  }

  EXPECT_EQ(readerLayout::paragraphWidthLevelFromScreenMargin(0, minimum, maximum, step), 8);
  EXPECT_EQ(readerLayout::paragraphWidthLevelFromScreenMargin(255, minimum, maximum, step), 1);
  EXPECT_EQ(readerLayout::screenMarginFromParagraphWidthLevel(0, minimum, maximum, step), maximum);
  EXPECT_EQ(readerLayout::screenMarginFromParagraphWidthLevel(9, minimum, maximum, step), minimum);
}

TEST(ParagraphWidth, NonstandardStoredMarginIsDisplayedAtNearestLevelWithoutNormalization) {
  constexpr int minimum = 5;
  constexpr int maximum = 40;
  constexpr int step = 5;
  constexpr int storedMargin = 17;

  const int displayedLevel = readerLayout::paragraphWidthLevelFromScreenMargin(storedMargin, minimum, maximum, step);

  EXPECT_EQ(displayedLevel, 6);
  EXPECT_EQ(storedMargin, 17);
  EXPECT_EQ(readerLayout::screenMarginFromParagraphWidthLevel(displayedLevel, minimum, maximum, step), 15);
  EXPECT_EQ(
      readerLayout::screenMarginAfterParagraphWidthLevelSelection(storedMargin, displayedLevel, minimum, maximum, step),
      storedMargin);
  EXPECT_EQ(readerLayout::screenMarginAfterParagraphWidthLevelSelection(storedMargin, displayedLevel - 1, minimum,
                                                                        maximum, step),
            20);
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
        screenWidth, screenHeight, insets, readerLayout::screenMarginFromParagraphWidthLevel(1, minimum, maximum, step),
        statusInset);
    int previousWidth = narrow.width;
    for (int level = 2; level <= 8; ++level) {
      const int margin = readerLayout::screenMarginFromParagraphWidthLevel(level, minimum, maximum, step);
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
