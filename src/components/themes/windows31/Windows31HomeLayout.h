#pragma once

#include <algorithm>
#include <cstdint>

namespace windows31_home {

struct Rect {
  int x;
  int y;
  int width;
  int height;
};

struct Layout {
  Rect desktop;
  Rect recentWindow;
  Rect programWindow;
  Rect recentBody;
  Rect programBody;
  Rect cursor;
  int titleBarHeight;
  int recentRowStep;
  int menuRowsTop;
  int menuRowsBottom;
  int menuRowHeight;
  int menuPageItems;

  int menuPageStart(const int selectedIndex) const {
    if (menuPageItems <= 0 || selectedIndex < 0) return 0;
    return (selectedIndex / menuPageItems) * menuPageItems;
  }
};

inline bool canRedrawSelectionInPlace(const int previousSelection, const int selectedSelection, const int recentCount,
                                      const int menuItemCount, const int menuPageItems) {
  if (previousSelection == selectedSelection) return true;
  const int previousMenuIndex = previousSelection - recentCount;
  const int selectedMenuIndex = selectedSelection - recentCount;
  const bool previousRecent = previousSelection >= 0 && previousSelection < recentCount;
  const bool selectedRecent = selectedSelection >= 0 && selectedSelection < recentCount;
  const bool previousMenu = previousMenuIndex >= 0 && previousMenuIndex < menuItemCount;
  const bool selectedMenu = selectedMenuIndex >= 0 && selectedMenuIndex < menuItemCount;
  if ((!previousRecent && !previousMenu) || (!selectedRecent && !selectedMenu)) return false;
  if ((previousMenu || selectedMenu) && menuPageItems <= 0) return false;

  const int previousMenuPage = previousMenu ? previousMenuIndex / menuPageItems : 0;
  const int selectedMenuPage = selectedMenu ? selectedMenuIndex / menuPageItems : 0;
  if (previousMenu && selectedMenu) return previousMenuPage == selectedMenuPage;
  return previousMenuPage == 0 && selectedMenuPage == 0;
}

inline int positive(const int value) { return std::max(1, value); }

inline Layout calculate(const Rect safeArea, const int screenWidth, const int screenHeight, const int statusBottom,
                        const int titleLineHeight, const int bodyLineHeight, const int menuItemCount) {
  const int width = positive(screenWidth);
  const int height = positive(screenHeight);
  const int safeLeft = std::clamp(safeArea.x, 0, width);
  const int safeTop = std::clamp(safeArea.y, 0, height);
  const int safeRight = std::clamp(safeArea.x + std::max(0, safeArea.width), safeLeft, width);
  const int safeBottom = std::clamp(safeArea.y + std::max(0, safeArea.height), safeTop, height);
  const int top = std::clamp(std::max(safeTop, statusBottom), safeTop, safeBottom);
  const int safeWidth = safeRight - safeLeft;
  const int usableHeight = std::max(0, safeBottom - top);
  const int titleBarHeight = std::max(22, positive(titleLineHeight) + 8);
  const int recentInset = std::min(std::max(8, (safeWidth * 34 + 500) / 1000), safeWidth / 4);
  const int programWidthInset = std::min(std::max(8, (safeWidth * 83 + 500) / 1000), safeWidth / 3);
  const int programLeftInset = std::min(std::max(0, (safeWidth * 21 + 500) / 1000), safeWidth / 3);
  const int recentX = safeLeft + recentInset;
  const int recentWidth = std::max(0, safeWidth - recentInset * 2);
  const int programX = safeLeft + programLeftInset;
  const int programWidth = std::min(std::max(0, safeWidth - programWidthInset * 2), safeRight - programX);
  const int recentY = top;
  const int desiredRecentHeight = height * 34 / 100;
  const int gap = std::min(std::max(8, (height * 20 + 500) / 1000), usableHeight / 5);
  const int bottomInset = std::min(std::max(8, (height * 35 + 500) / 1000), usableHeight / 8);
  const int minimumRowHeight = std::max(22, positive(bodyLineHeight) + 8);
  const int availableForProgram = std::max(0, safeBottom - bottomInset - (recentY + gap));
  const int minimumProgramHeight = std::min(availableForProgram, titleBarHeight + 12 + minimumRowHeight);
  const int maximumRecentHeight = std::max(0, safeBottom - bottomInset - gap - recentY - minimumProgramHeight);
  const int recentHeight = std::min(std::max(titleBarHeight + 12, desiredRecentHeight), maximumRecentHeight);
  const int programY = recentY + recentHeight + gap;
  const int programHeight = std::max(0, safeBottom - bottomInset - programY);
  const int bodyInset = 4;

  const Rect recentWindow{recentX, recentY, recentWidth, recentHeight};
  const Rect programWindow{programX, programY, programWidth, programHeight};
  const Rect recentBody{recentX + 3, recentY + titleBarHeight + 4, std::max(0, recentWidth - 6),
                        std::max(0, recentHeight - titleBarHeight - 7)};
  const Rect programBody{programX + 3, programY + titleBarHeight + bodyInset, std::max(0, programWidth - 6),
                         std::max(0, programHeight - titleBarHeight - bodyInset - 3)};
  const int recentRowStep = std::max(0, recentBody.height / 2);
  const int minimumMenuRows = programBody.height / minimumRowHeight;
  const int menuPageItems = menuItemCount <= 0 ? 0 : std::max(1, std::min(menuItemCount, minimumMenuRows));
  const int menuRowHeight = menuPageItems > 0 ? programBody.height / menuPageItems : 0;
  const int cursorHeight = std::min(42, programBody.height);
  const int cursorWidth = cursorHeight > 0 ? std::min(programBody.width, cursorHeight * 34 / 42) : 0;
  const int cursorCenterX = programX + (programWidth * 825 + 500) / 1000;
  const int cursorTopY = programBody.y + menuRowHeight;
  const int maxCursorX = programBody.x + std::max(0, programBody.width - cursorWidth);
  const int maxCursorY = programBody.y + std::max(0, programBody.height - cursorHeight);
  const Rect cursor{std::clamp(cursorCenterX - cursorWidth / 2, programBody.x, maxCursorX),
                    std::clamp(cursorTopY, programBody.y, maxCursorY), cursorWidth, cursorHeight};

  return {{safeLeft, top, safeWidth, std::max(0, safeBottom - top)},
          recentWindow,
          programWindow,
          recentBody,
          programBody,
          cursor,
          titleBarHeight,
          recentRowStep,
          programBody.y,
          programBody.y + programBody.height,
          menuRowHeight,
          menuPageItems};
}

inline Rect trashIconRect(const Layout& layout) {
  constexpr int iconSize = 32;
  const Rect desktop = layout.desktop;
  if (desktop.width < iconSize || desktop.height < iconSize) return {desktop.x, desktop.y, 0, 0};

  const int desktopRight = desktop.x + desktop.width;
  const int desktopBottom = desktop.y + desktop.height;
  const int preferredX = layout.programWindow.x + layout.programWindow.width - 8;
  const int preferredY = layout.programWindow.y + layout.programWindow.height - 76;
  const int x = std::clamp(preferredX, desktop.x, desktopRight - iconSize);
  const int y = std::clamp(preferredY, desktop.y, desktopBottom - iconSize);
  return {x, y, iconSize, iconSize};
}

}  // namespace windows31_home
