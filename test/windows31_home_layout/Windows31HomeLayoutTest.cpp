#include <gtest/gtest.h>

#include <algorithm>
#include <array>

#include "components/themes/windows31/Windows31ScreenLayout.h"
#include "components/themes/windows31/Windows31Theme.h"
#include "src/components/themes/windows31/Windows31CursorRaster.h"
#include "src/components/themes/windows31/Windows31HomeLayout.h"

namespace {
bool contains(const windows31_home::Rect outer, const windows31_home::Rect inner) {
  return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.width <= outer.x + outer.width &&
         inner.y + inner.height <= outer.y + outer.height;
}
}  // namespace

TEST(Windows31ThemeMetrics, KeepsBaseMenuSpacingForReaderSelectionUi) {
  EXPECT_EQ(Windows31Metrics::values.menuSpacing, BaseMetrics::values.menuSpacing);
}

TEST(Windows31ScreenLayout, ConvertsBodyRectToScreenEdgeInsets) {
  const auto insets = windows31_ui::bodyInsets(Rect{2, 3, 80, 40}, 100, 60);
  EXPECT_EQ(insets.top, 3);
  EXPECT_EQ(insets.right, 18);
  EXPECT_EQ(insets.bottom, 17);
  EXPECT_EQ(insets.left, 2);
}

TEST(Windows31HomeLayout, MatchesApprovedX4PortraitComposition) {
  const auto layout = windows31_home::calculate({0, 0, 480, 760}, 480, 800, 52, 18, 15, 5);
  EXPECT_EQ(layout.recentWindow.x, 16);
  EXPECT_EQ(layout.recentWindow.y, 52);
  EXPECT_EQ(layout.recentWindow.width, 448);
  EXPECT_EQ(layout.recentWindow.height, 272);
  EXPECT_EQ(layout.programWindow.x, 10);
  EXPECT_EQ(layout.programWindow.y, 340);
  EXPECT_EQ(layout.programWindow.width, 400);
  EXPECT_EQ(layout.programWindow.height, 392);
  EXPECT_EQ(layout.programWindow.x - layout.recentWindow.x, -6);
  EXPECT_EQ(layout.programWindow.y + layout.programWindow.height, 732);
  EXPECT_EQ(480 - (layout.programWindow.x + layout.programWindow.width), 70);
  EXPECT_EQ(layout.programWindow.y - (layout.recentWindow.y + layout.recentWindow.height), 16);
  EXPECT_EQ(layout.menuRowHeight, 71);
  EXPECT_EQ(layout.cursor.x, 323);
  EXPECT_EQ(layout.cursor.y, 441);
  EXPECT_EQ(layout.cursor.width, 34);
  EXPECT_EQ(layout.cursor.height, 42);
  EXPECT_TRUE(contains(layout.programBody, layout.cursor));
  EXPECT_EQ(layout.cursor.y, layout.programBody.y + layout.menuRowHeight);
  EXPECT_NEAR((layout.cursor.x + layout.cursor.width / 2.0 - layout.programWindow.x) / layout.programWindow.width,
              0.825, 0.01);

  const auto trash = windows31_home::trashIconRect(layout);
  EXPECT_EQ(trash.x, 402);
  EXPECT_EQ(trash.y, 656);
  EXPECT_EQ(trash.width, 32);
  EXPECT_EQ(trash.height, 32);
  EXPECT_EQ(layout.programWindow.x + layout.programWindow.width - trash.x, 8);
  EXPECT_EQ(layout.programWindow.x + layout.programWindow.width + 3 - trash.x, 11);
  EXPECT_TRUE(contains(layout.desktop, trash));
}

TEST(Windows31HomeLayout, UsesSharedTitleAndBodyGeometry) {
  const auto layout = windows31_home::calculate({0, 0, 480, 760}, 480, 800, 52, 18, 15, 5);
  EXPECT_EQ(layout.titleBarHeight, windows31_home::titleBarHeightForLine(18));
  EXPECT_EQ(layout.recentBody.x, windows31_home::windowBodyRect(layout.recentWindow, layout.titleBarHeight).x);
  EXPECT_EQ(layout.recentBody.y, windows31_home::windowBodyRect(layout.recentWindow, layout.titleBarHeight).y);
  EXPECT_EQ(layout.recentBody.width, windows31_home::windowBodyRect(layout.recentWindow, layout.titleBarHeight).width);
  EXPECT_EQ(layout.recentBody.height,
            windows31_home::windowBodyRect(layout.recentWindow, layout.titleBarHeight).height);
  EXPECT_EQ(layout.programBody.x, windows31_home::windowBodyRect(layout.programWindow, layout.titleBarHeight).x);
  EXPECT_EQ(layout.programBody.y, windows31_home::windowBodyRect(layout.programWindow, layout.titleBarHeight).y);
  EXPECT_EQ(layout.programBody.width,
            windows31_home::windowBodyRect(layout.programWindow, layout.titleBarHeight).width);
  EXPECT_EQ(layout.programBody.height,
            windows31_home::windowBodyRect(layout.programWindow, layout.titleBarHeight).height);
  EXPECT_EQ(layout.recentRowStep, layout.recentBody.height / windows31_home::RECENT_BOOKS_LIMIT);
}

TEST(Windows31HomeLayout, RenderedMenuRowsUseTheProgramBodyTouchGrid) {
  const auto layout = windows31_home::calculate({0, 0, 480, 760}, 480, 800, 52, 18, 15, 5);
  for (int index = 0; index < layout.menuPageItems; ++index) {
    const auto row = windows31_home::menuRowRect(layout.programBody, layout.menuRowHeight, 0, index);
    EXPECT_EQ(row.y, layout.programBody.y + index * layout.menuRowHeight);
    EXPECT_EQ(row.height, layout.menuRowHeight);
    EXPECT_EQ(row.width, layout.programBody.width);
  }
}

TEST(Windows31HomeLayout, RecentCountCannotMoveTheProgramWindowOrCursor) {
  const auto baseline = windows31_home::calculate({0, 0, 480, 760}, 480, 800, 52, 18, 15, 4);
  for (int recentCount = 0; recentCount <= 2; ++recentCount) {
    const int menuItemCount = (4 + recentCount) - recentCount;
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
    EXPECT_TRUE(contains(layout.programBody, layout.cursor));
  }
}

TEST(Windows31HomeLayout, CursorHotspotTracksBrowseAndLibraryBoundaryForFourOrFiveRows) {
  for (int menuItemCount = 4; menuItemCount <= 5; ++menuItemCount) {
    const auto layout = windows31_home::calculate({0, 0, 480, 760}, 480, 800, 52, 18, 15, menuItemCount);
    EXPECT_EQ(layout.cursor.y, layout.programBody.y + layout.menuRowHeight);
    EXPECT_TRUE(contains(layout.programBody, layout.cursor));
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

TEST(Windows31HomeLayout, EmptyMenuHasNoRowsAndCursorRemainsInsideProgramManagerBounds) {
  const auto layout = windows31_home::calculate({0, 0, 480, 760}, 480, 800, 52, 18, 15, 0);
  EXPECT_EQ(layout.menuPageItems, 0);
  EXPECT_EQ(layout.menuPageStart(0), 0);
  EXPECT_EQ(layout.cursor.width, 34);
  EXPECT_EQ(layout.cursor.height, 42);
  EXPECT_TRUE(contains(layout.programBody, layout.cursor));
}

TEST(Windows31HomeLayout, SelectionRedrawKeepsRecentAndFirstMenuPageInPlace) {
  EXPECT_TRUE(windows31_home::canRedrawSelectionInPlace(0, 1, 2, 5, 4));
  EXPECT_TRUE(windows31_home::canRedrawSelectionInPlace(1, 2, 2, 5, 4));
  EXPECT_TRUE(windows31_home::canRedrawSelectionInPlace(2, 3, 2, 5, 4));
  EXPECT_TRUE(windows31_home::canRedrawSelectionInPlace(3, 4, 2, 5, 4));
}

TEST(Windows31HomeLayout, FocusTransitionsRestoreTheParentClipBeforeTitleBars) {
  struct ClipRecorder {
    mutable std::array<int, 4> clip{};
    mutable int setCount = 0;
    void setClipRect(const int x, const int y, const int width, const int height) const {
      clip = {x, y, width, height};
      ++setCount;
    }
  } renderer;
  const std::array<int, 4> parentClip{7, 11, 91, 103};

  EXPECT_TRUE(windows31_home::windowFocusChanged(false, true, true, false));
  windows31_home::restoreParentClipBeforeTitleBars(renderer, parentClip, true);
  EXPECT_EQ(renderer.clip, parentClip);
  EXPECT_EQ(renderer.setCount, 1);

  EXPECT_TRUE(windows31_home::windowFocusChanged(true, false, false, true));
  windows31_home::restoreParentClipBeforeTitleBars(renderer, parentClip, true);
  EXPECT_EQ(renderer.setCount, 2);

  EXPECT_FALSE(windows31_home::windowFocusChanged(false, false, true, true));
  windows31_home::restoreParentClipBeforeTitleBars(renderer, parentClip, false);
  EXPECT_EQ(renderer.setCount, 2);
}

TEST(Windows31HomeLayout, FocusSelectionAndTitleInkAreMutuallyConsistent) {
  EXPECT_TRUE(windows31_home::isRecentSelection(0, 2));
  EXPECT_TRUE(windows31_home::isRecentSelection(1, 2));
  EXPECT_FALSE(windows31_home::isRecentSelection(0, 0));
  EXPECT_TRUE(windows31_home::isMenuSelection(0, 5));
  EXPECT_FALSE(windows31_home::isMenuSelection(5, 5));

  const auto recentActive = windows31_home::titleBarInk(true);
  const auto recentInactive = windows31_home::titleBarInk(false);
  EXPECT_TRUE(recentActive.backgroundBlack);
  EXPECT_FALSE(recentActive.textBlack);
  EXPECT_FALSE(recentInactive.backgroundBlack);
  EXPECT_TRUE(recentInactive.textBlack);
}

TEST(Windows31HomeLayout, SelectionRedrawFallsBackWhenTheProgramPageChanges) {
  EXPECT_FALSE(windows31_home::canRedrawSelectionInPlace(5, 6, 2, 7, 4));
  EXPECT_FALSE(windows31_home::canRedrawSelectionInPlace(6, 1, 2, 7, 4));
  EXPECT_FALSE(windows31_home::canRedrawSelectionInPlace(-1, 0, 0, 5, 4));
  EXPECT_FALSE(windows31_home::canRedrawSelectionInPlace(0, 1, 0, 5, 0));
}

TEST(Windows31CursorRaster, HaloIsTheOnePixelEightConnectedOutlineOfTheCursorSilhouette) {
  constexpr int screenWidth = 64;
  constexpr int screenHeight = 80;
  constexpr windows31_home::Rect cursor{12, 10, 34, 42};
  constexpr size_t pixelCount = static_cast<size_t>(screenWidth * screenHeight);
  std::array<bool, pixelCount> outline{};
  std::array<bool, pixelCount> halo{};
  std::array<bool, pixelCount> interior{};
  const auto index = [](const int x, const int y) { return static_cast<size_t>(y * screenWidth + x); };

  windows31_home::drawCursorPixels(
      cursor, screenWidth, screenHeight,
      [&outline, &halo, &interior, &index](const int x, const int y, const windows31_home::CursorPixelLayer layer) {
        if (layer == windows31_home::CursorPixelLayer::Halo) {
          halo[index(x, y)] = true;
        } else if (layer == windows31_home::CursorPixelLayer::Outline) {
          outline[index(x, y)] = true;
        } else {
          interior[index(x, y)] = true;
        }
      });

  std::array<bool, pixelCount> expectedHalo{};
  for (int y = 0; y < screenHeight; ++y) {
    for (int x = 0; x < screenWidth; ++x) {
      if (outline[index(x, y)]) continue;
      for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
          const int neighborX = x + dx;
          const int neighborY = y + dy;
          if ((dx != 0 || dy != 0) && neighborX >= 0 && neighborX < screenWidth && neighborY >= 0 &&
              neighborY < screenHeight && outline[index(neighborX, neighborY)]) {
            expectedHalo[index(x, y)] = true;
          }
        }
      }
    }
  }

  EXPECT_TRUE(halo == expectedHalo);
  EXPECT_FALSE(halo[index(cursor.x - 1, cursor.y - 1)]);
  EXPECT_TRUE(std::any_of(interior.begin(), interior.end(), [](const bool pixel) { return pixel; }));

  int minX = screenWidth;
  int maxX = -1;
  int minY = screenHeight;
  int maxY = -1;
  int haloMinX = screenWidth;
  int haloMaxX = -1;
  int haloMinY = screenHeight;
  int haloMaxY = -1;
  for (int y = 0; y < screenHeight; ++y) {
    for (int x = 0; x < screenWidth; ++x) {
      if (outline[index(x, y)]) {
        minX = std::min(minX, x);
        maxX = std::max(maxX, x);
        minY = std::min(minY, y);
        maxY = std::max(maxY, y);
      }
      if (halo[index(x, y)]) {
        haloMinX = std::min(haloMinX, x);
        haloMaxX = std::max(haloMaxX, x);
        haloMinY = std::min(haloMinY, y);
        haloMaxY = std::max(haloMaxY, y);
      }
    }
  }
  EXPECT_EQ(haloMinX, minX - 1);
  EXPECT_EQ(haloMaxX, maxX + 1);
  EXPECT_EQ(haloMinY, minY - 1);
  EXPECT_EQ(haloMaxY, maxY + 1);
}

TEST(Windows31CursorRaster, CursorHaloRemainsVisibleOnWhiteAndBlackSelectionPixels) {
  constexpr int screenWidth = 72;
  constexpr int screenHeight = 64;
  constexpr windows31_home::Rect cursor{18, 8, 34, 42};
  constexpr size_t pixelCount = static_cast<size_t>(screenWidth * screenHeight);
  std::array<bool, pixelCount> onWhite{};
  std::array<bool, pixelCount> onBlack{};
  onBlack.fill(true);
  const auto index = [](const int x, const int y) { return static_cast<size_t>(y * screenWidth + x); };
  windows31_home::drawCursorPixels(
      cursor, screenWidth, screenHeight,
      [&onWhite, &onBlack, &index](const int x, const int y, const windows31_home::CursorPixelLayer layer) {
        const bool black = layer == windows31_home::CursorPixelLayer::Outline;
        onWhite[index(x, y)] = black;
        onBlack[index(x, y)] = black;
      });

  EXPECT_TRUE(onWhite[index(cursor.x, cursor.y + 20)]);
  EXPECT_TRUE(onBlack[index(cursor.x, cursor.y + 20)]);
  EXPECT_FALSE(onBlack[index(cursor.x - 1, cursor.y + 20)]);
}

TEST(Windows31CursorRaster, PartialSelectionRedrawMatchesTheFullRenderAroundTheCursor) {
  constexpr int screenWidth = 72;
  constexpr int screenHeight = 64;
  constexpr windows31_home::Rect cursor{18, 8, 34, 42};
  constexpr size_t pixelCount = static_cast<size_t>(screenWidth * screenHeight);
  std::array<bool, pixelCount> full{};
  std::array<bool, pixelCount> partial{};
  const auto paintRow = [](std::array<bool, pixelCount>& pixels, const windows31_home::Rect body, const int rowHeight,
                           const int index, const bool selected) {
    const auto row = windows31_home::menuRowRect(body, rowHeight, 0, index);
    const auto selection = windows31_home::menuSelectionRect(body, row);
    for (int y = selection.y; y < selection.y + selection.height; ++y) {
      for (int x = selection.x; x < selection.x + selection.width; ++x) {
        pixels[static_cast<size_t>(y * screenWidth + x)] = selected;
      }
    }
  };
  const auto paintCursor = [=](std::array<bool, pixelCount>& pixels) {
    windows31_home::drawCursorPixels(cursor, screenWidth, screenHeight,
                                     [&pixels](const int x, const int y, const windows31_home::CursorPixelLayer layer) {
                                       pixels[static_cast<size_t>(y * screenWidth + x)] =
                                           layer == windows31_home::CursorPixelLayer::Outline;
                                     });
  };

  constexpr windows31_home::Rect body{8, 0, 56, 56};
  paintRow(full, body, 31, 1, true);
  paintCursor(full);
  paintRow(partial, body, 31, 0, true);
  paintCursor(partial);
  paintRow(partial, body, 31, 0, false);
  paintRow(partial, body, 31, 1, true);
  paintCursor(partial);

  EXPECT_TRUE(partial == full);
}
