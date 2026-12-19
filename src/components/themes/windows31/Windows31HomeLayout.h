#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace windows31_home {

inline constexpr int RECENT_BOOKS_LIMIT = 2;
inline constexpr int LAYOUT_SCALE_PER_MILLE = 1000;
inline constexpr int RECENT_WINDOW_SIDE_INSET_PER_MILLE = 34;
inline constexpr int PROGRAM_WINDOW_SIDE_INSET_PER_MILLE = 83;
inline constexpr int PROGRAM_WINDOW_LEFT_INSET_PER_MILLE = 21;
inline constexpr int RECENT_WINDOW_HEIGHT_PERCENT = 34;
inline constexpr int WINDOW_GAP_PER_MILLE = 20;
inline constexpr int WINDOW_BOTTOM_INSET_PER_MILLE = 35;
inline constexpr int WINDOW_FRAME_SIDE_INSET = 3;
inline constexpr int WINDOW_BODY_TOP_INSET = 4;
inline constexpr int WINDOW_BODY_BOTTOM_INSET = 3;
inline constexpr int CURSOR_CENTER_PER_MILLE = 825;
inline constexpr int CURSOR_REFERENCE_WIDTH = 34;
inline constexpr int CURSOR_REFERENCE_HEIGHT = 42;
inline constexpr int CURSOR_MAX_HEIGHT = CURSOR_REFERENCE_HEIGHT;
inline constexpr int TRASH_ICON_SIZE = 32;
inline constexpr int TRASH_WINDOW_OVERLAP = 8;
inline constexpr int TRASH_BOTTOM_OFFSET = 76;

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
  int menuRowHeight;
  int menuPageItems;

  int menuPageStart(const int selectedIndex) const {
    if (menuPageItems <= 0 || selectedIndex < 0) return 0;
    return (selectedIndex / menuPageItems) * menuPageItems;
  }
};

struct TitleBarInk {
  bool backgroundBlack;
  bool textBlack;
};

inline constexpr TitleBarInk titleBarInk(const bool active) { return {active, !active}; }

inline bool isRecentSelection(const int index, const int recentCount) { return index >= 0 && index < recentCount; }

inline bool isMenuSelection(const int index, const int menuItemCount) { return index >= 0 && index < menuItemCount; }

inline bool windowFocusChanged(const bool previousRecent, const bool selectedRecent, const bool previousMenu,
                               const bool selectedMenu) {
  return previousRecent != selectedRecent || previousMenu != selectedMenu;
}

template <typename Renderer>
inline void restoreParentClipBeforeTitleBars(const Renderer& renderer, const std::array<int, 4>& parentClip,
                                             const bool focusChanged) {
  if (!focusChanged) return;
  renderer.setClipRect(parentClip[0], parentClip[1], parentClip[2], parentClip[3]);
}

inline Rect menuRowRect(const Rect body, const int rowHeight, const int pageStart, const int index) {
  if (rowHeight <= 0 || index < pageStart) return {body.x, body.y, 0, 0};
  const int y = body.y + (index - pageStart) * rowHeight;
  const int height = std::min(rowHeight, body.y + body.height - y);
  return {body.x, y, body.width, std::max(0, height)};
}

inline Rect menuSelectionRect(const Rect body, const Rect row) {
  const int rowInset = std::max(4, body.width / 40);
  return {body.x + rowInset, row.y + 1, std::max(0, body.width - rowInset * 2), std::max(1, row.height - 2)};
}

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

inline int titleBarHeightForLine(const int titleLineHeight) { return std::max(22, positive(titleLineHeight) + 8); }

inline Rect windowBodyRect(const Rect windowRect, const int titleBarHeight) {
  return {windowRect.x + WINDOW_FRAME_SIDE_INSET, windowRect.y + titleBarHeight + WINDOW_BODY_TOP_INSET,
          std::max(0, windowRect.width - WINDOW_FRAME_SIDE_INSET * 2),
          std::max(0, windowRect.height - titleBarHeight - WINDOW_BODY_TOP_INSET - WINDOW_BODY_BOTTOM_INSET)};
}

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
  const int titleBarHeight = titleBarHeightForLine(titleLineHeight);
  const int recentInset =
      std::min(std::max(8, (safeWidth * RECENT_WINDOW_SIDE_INSET_PER_MILLE + LAYOUT_SCALE_PER_MILLE / 2) /
                               LAYOUT_SCALE_PER_MILLE),
               safeWidth / 4);
  const int programWidthInset =
      std::min(std::max(8, (safeWidth * PROGRAM_WINDOW_SIDE_INSET_PER_MILLE + LAYOUT_SCALE_PER_MILLE / 2) /
                               LAYOUT_SCALE_PER_MILLE),
               safeWidth / 3);
  // Program Manager's left edge intentionally differs from Recent Documents.
  const int programLeftInset =
      std::min(std::max(0, (safeWidth * PROGRAM_WINDOW_LEFT_INSET_PER_MILLE + LAYOUT_SCALE_PER_MILLE / 2) /
                               LAYOUT_SCALE_PER_MILLE),
               safeWidth / 3);
  const int recentX = safeLeft + recentInset;
  const int recentWidth = std::max(0, safeWidth - recentInset * 2);
  const int programX = safeLeft + programLeftInset;
  const int programWidth = std::min(std::max(0, safeWidth - programWidthInset * 2), safeRight - programX);
  const int recentY = top;
  const int desiredRecentHeight = height * RECENT_WINDOW_HEIGHT_PERCENT / 100;
  const int gap =
      std::min(std::max(8, (height * WINDOW_GAP_PER_MILLE + LAYOUT_SCALE_PER_MILLE / 2) / LAYOUT_SCALE_PER_MILLE),
               usableHeight / 5);
  const int bottomInset = std::min(
      std::max(8, (height * WINDOW_BOTTOM_INSET_PER_MILLE + LAYOUT_SCALE_PER_MILLE / 2) / LAYOUT_SCALE_PER_MILLE),
      usableHeight / 8);
  const int minimumRowHeight = std::max(22, positive(bodyLineHeight) + 8);
  const int availableForProgram = std::max(0, safeBottom - bottomInset - (recentY + gap));
  const int minimumProgramHeight = std::min(availableForProgram, titleBarHeight + 12 + minimumRowHeight);
  const int maximumRecentHeight = std::max(0, safeBottom - bottomInset - gap - recentY - minimumProgramHeight);
  const int recentHeight = std::min(std::max(titleBarHeight + 12, desiredRecentHeight), maximumRecentHeight);
  const int programY = recentY + recentHeight + gap;
  const int programHeight = std::max(0, safeBottom - bottomInset - programY);
  const Rect recentWindow{recentX, recentY, recentWidth, recentHeight};
  const Rect programWindow{programX, programY, programWidth, programHeight};
  const Rect recentBody = windowBodyRect(recentWindow, titleBarHeight);
  const Rect programBody = windowBodyRect(programWindow, titleBarHeight);
  const int recentRowStep = std::max(0, recentBody.height / RECENT_BOOKS_LIMIT);
  const int minimumMenuRows = programBody.height / minimumRowHeight;
  const int menuPageItems = menuItemCount <= 0 ? 0 : std::max(1, std::min(menuItemCount, minimumMenuRows));
  const int menuRowHeight = menuPageItems > 0 ? programBody.height / menuPageItems : 0;
  const int cursorHeight = std::min(CURSOR_MAX_HEIGHT, programBody.height);
  const int cursorWidth =
      cursorHeight > 0 ? std::min(programBody.width, cursorHeight * CURSOR_REFERENCE_WIDTH / CURSOR_REFERENCE_HEIGHT)
                       : 0;
  const int cursorCenterX =
      programX + (programWidth * CURSOR_CENTER_PER_MILLE + LAYOUT_SCALE_PER_MILLE / 2) / LAYOUT_SCALE_PER_MILLE;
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
          menuRowHeight,
          menuPageItems};
}

inline Rect trashIconRect(const Layout& layout) {
  const Rect desktop = layout.desktop;
  if (desktop.width < TRASH_ICON_SIZE || desktop.height < TRASH_ICON_SIZE) return {desktop.x, desktop.y, 0, 0};

  const int desktopRight = desktop.x + desktop.width;
  const int desktopBottom = desktop.y + desktop.height;
  const int preferredX = layout.programWindow.x + layout.programWindow.width - TRASH_WINDOW_OVERLAP;
  const int preferredY = layout.programWindow.y + layout.programWindow.height - TRASH_BOTTOM_OFFSET;
  const int x = std::clamp(preferredX, desktop.x, desktopRight - TRASH_ICON_SIZE);
  const int y = std::clamp(preferredY, desktop.y, desktopBottom - TRASH_ICON_SIZE);
  return {x, y, TRASH_ICON_SIZE, TRASH_ICON_SIZE};
}

}  // namespace windows31_home
