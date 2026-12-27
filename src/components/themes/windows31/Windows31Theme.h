#pragma once

#include <cstdint>

#include "components/themes/BaseTheme.h"
#include "components/themes/windows31/Windows31HomeLayout.h"

class GfxRenderer;

namespace windows31_ui {
enum class MessageIcon : uint8_t { None, Information, Warning, Error };
enum class ChromeStyle : uint8_t { ThemeDefault, Windows31 };
}  // namespace windows31_ui

namespace Windows31Metrics {
constexpr ThemeMetrics values = [] {
  ThemeMetrics metrics = BaseMetrics::values;
  metrics.homeCoverHeight = 0;
  metrics.homeCoverTileHeight = 0;
  metrics.homeRecentBooksCount = windows31_home::RECENT_BOOKS_LIMIT;
  metrics.homeContinueReadingInMenu = false;
  return metrics;
}();
}  // namespace Windows31Metrics

class Windows31Theme final : public BaseTheme {
 public:
  static constexpr int RECENT_BOOKS_LIMIT = windows31_home::RECENT_BOOKS_LIMIT;
  static constexpr int HOME_HEADER_BOTTOM = 52;

  static windows31_home::Layout homeLayout(const GfxRenderer& renderer, int menuItemCount);
  static bool isActive();
  static int windowTitleBarHeight(const GfxRenderer& renderer);
  static void drawWindowFrame(const GfxRenderer& renderer, Rect rect, const char* title, bool active);
  static void drawMessageIcon(const GfxRenderer& renderer, Rect rect, windows31_ui::MessageIcon icon);
  static Rect screenWindowRect(const GfxRenderer& renderer, int topEdge, int bottomEdge, int sideInset = 8);
  static Rect windowBodyRect(Rect windowRect, int titleBarHeight);
  static void drawScrollArrows(const GfxRenderer& renderer, Rect scrollArea);
  static freeink::ui::BitmapRef iconBitmap(UIIcon icon);
  static void setCheckboxRow(freeink::ui::ListItem& item, bool checked);
  static void drawDesktop(const GfxRenderer& renderer, const windows31_home::Layout& layout);

  void drawHomeRecentBooks(GfxRenderer& renderer, Rect rect, const std::vector<RecentBook>& recentBooks,
                           int selectorIndex, const int* progress, size_t progressCount) const override;
  bool redrawHomeSelection(const GfxRenderer& renderer, const windows31_home::Layout& layout,
                           const std::vector<RecentBook>& recentBooks, const int* progress, size_t progressCount,
                           int previousSelectorIndex, int selectedSelectorIndex, int menuItemCount,
                           const std::function<std::string(int index)>& buttonLabel,
                           const std::function<UIIcon(int index)>& rowIcon) const;
  void drawButtonMenu(GfxRenderer& renderer, Rect rect, int buttonCount, int selectedIndex,
                      const std::function<std::string(int index)>& buttonLabel,
                      const std::function<UIIcon(int index)>& rowIcon) const override;
  static void drawWindows31ButtonHints(GfxRenderer& renderer, const char* btn1, const char* btn2, const char* btn3,
                                       const char* btn4);
  bool usesHomeCoverImages() const override { return false; }
};
