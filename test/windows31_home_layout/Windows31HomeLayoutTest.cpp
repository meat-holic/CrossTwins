#include <gtest/gtest.h>

#include "src/components/themes/windows31/Windows31HomeLayout.h"

namespace {
bool contains(const windows31_home::Rect outer, const windows31_home::Rect inner) {
  return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.width <= outer.x + outer.width &&
         inner.y + inner.height <= outer.y + outer.height;
}
}  // namespace

TEST(Windows31HomeLayout, MatchesApprovedX4PortraitComposition) {
  const auto layout = windows31_home::calculate({0, 0, 480, 760}, 480, 800, 52, 18, 15, 5);
  EXPECT_EQ(layout.recentWindow.x, 16);
  EXPECT_EQ(layout.recentWindow.y, 52);
  EXPECT_EQ(layout.recentWindow.width, 448);
  EXPECT_EQ(layout.recentWindow.height, 272);
  EXPECT_EQ(layout.programWindow.x, 40);
  EXPECT_EQ(layout.programWindow.y, 382);
  EXPECT_EQ(layout.programWindow.width, 400);
  EXPECT_EQ(layout.programWindow.height, 350);
}

TEST(Windows31HomeLayout, RecentCountCannotMoveTheProgramWindowOrCursor) {
  const auto baseline = windows31_home::calculate({0, 0, 480, 760}, 480, 800, 52, 18, 15, 5);
  for (int recentCount = 0; recentCount <= 2; ++recentCount) {
    const int menuItemCount = 5 - recentCount;
    const auto layout = windows31_home::calculate({0, 0, 480, 760}, 480, 800, 52, 18, 15, menuItemCount);
    EXPECT_EQ(layout.recentWindow.x, baseline.recentWindow.x);
    EXPECT_EQ(layout.recentWindow.y, baseline.recentWindow.y);
    EXPECT_EQ(layout.recentWindow.width, baseline.recentWindow.width);
    EXPECT_EQ(layout.recentWindow.height, baseline.recentWindow.height);
    EXPECT_EQ(layout.programWindow.x, baseline.programWindow.x);
    EXPECT_EQ(layout.programWindow.y, baseline.programWindow.y);
    EXPECT_EQ(layout.programWindow.width, baseline.programWindow.width);
    EXPECT_EQ(layout.programWindow.height, baseline.programWindow.height);
    EXPECT_EQ(layout.cursor.x, baseline.cursor.x);
    EXPECT_EQ(layout.cursor.y, baseline.cursor.y);
  }
}

TEST(Windows31HomeLayout, LandscapeViewportKeepsWindowsInsideSafeAreaAndOneMenuReachable) {
  const auto layout = windows31_home::calculate({8, 8, 784, 424}, 800, 480, 52, 22, 19, 5);
  EXPECT_TRUE(contains({8, 8, 784, 424}, layout.desktop));
  EXPECT_TRUE(contains({8, 8, 784, 424}, layout.recentWindow));
  EXPECT_TRUE(contains({8, 8, 784, 424}, layout.programWindow));
  EXPECT_GE(layout.menuPageItems, 1);
  EXPECT_GT(layout.menuRowHeight, 0);
}

TEST(Windows31HomeLayout, EmptyMenuHasNoRowsAndCursorStaysBetweenWindows) {
  const auto layout = windows31_home::calculate({0, 0, 480, 760}, 480, 800, 52, 18, 15, 0);
  EXPECT_EQ(layout.menuPageItems, 0);
  EXPECT_EQ(layout.menuPageStart(0), 0);
  EXPECT_EQ(layout.cursor.width, 34);
  EXPECT_EQ(layout.cursor.height, 42);
  EXPECT_GE(layout.cursor.y, layout.recentWindow.y + layout.recentWindow.height);
  EXPECT_LE(layout.cursor.y + layout.cursor.height, layout.programWindow.y);
}

TEST(Windows31HomeLayout, SelectionRedrawKeepsRecentAndFirstMenuPageInPlace) {
  EXPECT_TRUE(windows31_home::canRedrawSelectionInPlace(0, 1, 2, 5, 4));
  EXPECT_TRUE(windows31_home::canRedrawSelectionInPlace(1, 2, 2, 5, 4));
  EXPECT_TRUE(windows31_home::canRedrawSelectionInPlace(2, 3, 2, 5, 4));
  EXPECT_TRUE(windows31_home::canRedrawSelectionInPlace(3, 4, 2, 5, 4));
}

TEST(Windows31HomeLayout, SelectionRedrawFallsBackWhenTheProgramPageChanges) {
  EXPECT_FALSE(windows31_home::canRedrawSelectionInPlace(5, 6, 2, 7, 4));
  EXPECT_FALSE(windows31_home::canRedrawSelectionInPlace(6, 1, 2, 7, 4));
  EXPECT_FALSE(windows31_home::canRedrawSelectionInPlace(-1, 0, 0, 5, 4));
  EXPECT_FALSE(windows31_home::canRedrawSelectionInPlace(0, 1, 0, 5, 0));
}
