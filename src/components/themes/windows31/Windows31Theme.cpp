#include "Windows31Theme.h"

#include <FreeInkUICore.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <I18n.h>
#include <components/lists/list.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>

#include "RecentBooksStore.h"
#include "Windows31CursorRaster.h"
#include "components/UIScale.h"
#include "components/UITheme.h"

namespace {
constexpr int WINDOW_SHADOW_EXTENT = 3;
constexpr std::array<uint8_t, 128> kDesktopDotTile = [] {
  std::array<uint8_t, 128> tile{};
  tile.fill(0xFF);
  for (int y = 1; y < 32; y += 4) {
    for (int x = 1; x < 32; x += 4) {
      tile[static_cast<size_t>(y) * 4U + static_cast<size_t>(x / 8)] &= static_cast<uint8_t>(~(0x80U >> (x & 7)));
    }
  }
  return tile;
}();

constexpr uint8_t kBookIcon[32] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xE7, 0xE7, 0xD7, 0xDB, 0xD7, 0xDB, 0xD7, 0xDB, 0xD7, 0xDB, 0xD7, 0xDB,
    0xD7, 0xDB, 0xD7, 0xDB, 0xD7, 0xDB, 0xD7, 0xDB, 0xD7, 0xDB, 0xD7, 0xDB, 0xE7, 0xE7, 0xFF, 0xFF,
};
constexpr uint8_t kFolderIcon[32] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xE0, 0x07, 0xC0, 0x03, 0xC0, 0x01, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00,
    0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00, 0xC0, 0x01, 0xFF, 0xFF,
};
constexpr uint8_t kLibraryIcon[32] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xC7, 0xFF, 0xC7, 0xFF, 0xC7, 0xFF, 0xC7, 0xFF, 0xC7, 0xFF, 0xC7, 0xFF,
    0xC7, 0xFF, 0xC7, 0xFF, 0xC7, 0xFF, 0xC7, 0xFF, 0xE3, 0xFF, 0xE3, 0xFF, 0xE3, 0xFF, 0xFF, 0xFF,
};
constexpr uint8_t kCatalogIcon[32] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xC0, 0x07, 0xC0, 0x07, 0xC0, 0x07, 0xFF, 0xFF, 0xCF, 0xFF, 0xCF, 0xFF,
    0xCF, 0xFF, 0xCF, 0xFF, 0xCF, 0xFF, 0xCF, 0xFF, 0xCF, 0xFF, 0xCF, 0xFF, 0xC0, 0x07, 0xFF, 0xFF,
};
constexpr uint8_t kTransferIcon[32] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xF3, 0xFF, 0xE1, 0xFF, 0xC0, 0xFF, 0x00, 0x7F, 0x00, 0x00, 0xC0, 0x00,
    0xE1, 0x00, 0xF3, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0xFF, 0xFF, 0xFF, 0xFF,
};
constexpr uint8_t kSettingsIcon[32] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xC3, 0xFF, 0xC3, 0xFF, 0xC3, 0xFF, 0xC3, 0xFF, 0x00, 0x00, 0xC3, 0xFF,
    0xC3, 0xFF, 0xC3, 0xFF, 0xC3, 0xFF, 0xFF, 0xFF, 0xC3, 0xFF, 0xC3, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};
constexpr std::array<uint8_t, 128> kDesktopTrashIcon = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x03, 0xC0, 0x00, 0x00, 0x03, 0xC0, 0x00, 0x00, 0x03, 0xC0, 0x00, 0x00, 0x1F, 0xF8,
    0x00, 0x0F, 0xFF, 0xFF, 0xF0, 0x0F, 0xFF, 0xFF, 0xF0, 0x03, 0xFF, 0xFF, 0xC0, 0x01, 0xFF, 0xFF, 0x80, 0x01, 0x08,
    0x88, 0x80, 0x01, 0x08, 0x88, 0x80, 0x01, 0x08, 0x88, 0x80, 0x01, 0x08, 0x88, 0x80, 0x01, 0x08, 0x88, 0x80, 0x01,
    0x08, 0x88, 0x80, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x88, 0x89, 0x00, 0x00, 0x88, 0x89, 0x00, 0x00, 0x88, 0x89, 0x00,
    0x00, 0x88, 0x89, 0x00, 0x00, 0x88, 0x89, 0x00, 0x00, 0x7F, 0xFE, 0x00, 0x00, 0x48, 0x8A, 0x00, 0x00, 0x48, 0x8A,
    0x00, 0x00, 0x48, 0x8A, 0x00, 0x00, 0x48, 0x8A, 0x00, 0x00, 0x48, 0x8A, 0x00, 0x00, 0x3F, 0xFC, 0x00, 0x00, 0x3F,
    0xFC, 0x00, 0x00, 0x0F, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};

constexpr std::array<uint8_t, 32> rotateLegacyIcon(const uint8_t (&bitmap)[32]) {
  std::array<uint8_t, 32> rotated{};
  rotated.fill(0xFF);
  for (int row = 0; row < 16; ++row) {
    for (int col = 0; col < 16; ++col) {
      const uint8_t byte = bitmap[row * 2 + (col >> 3)];
      if (((byte >> (7 - (col & 7))) & 1U) == 0) {
        const int x = 15 - row;
        const int y = col;
        rotated[static_cast<size_t>(y) * 2U + static_cast<size_t>(x / 8)] &= static_cast<uint8_t>(~(0x80U >> (x & 7)));
      }
    }
  }
  return rotated;
}

constexpr auto kBookListIcon = rotateLegacyIcon(kBookIcon);
constexpr auto kFolderListIcon = rotateLegacyIcon(kFolderIcon);
constexpr auto kLibraryListIcon = rotateLegacyIcon(kLibraryIcon);
constexpr auto kCatalogListIcon = rotateLegacyIcon(kCatalogIcon);
constexpr auto kTransferListIcon = rotateLegacyIcon(kTransferIcon);
constexpr auto kSettingsListIcon = rotateLegacyIcon(kSettingsIcon);

constexpr std::array<uint8_t, 32> checkboxBitmap(const bool checked) {
  std::array<uint8_t, 32> bitmap{};
  bitmap.fill(0xFF);
  const auto ink = [&bitmap](const int x, const int y) constexpr {
    bitmap[static_cast<size_t>(y) * 2U + static_cast<size_t>(x / 8)] &= static_cast<uint8_t>(~(0x80U >> (x & 7)));
  };
  for (int pos = 2; pos <= 13; ++pos) {
    ink(pos, 2);
    ink(pos, 13);
    ink(2, pos);
    ink(13, pos);
  }
  if (checked) {
    for (int offset = 0; offset < 8; ++offset) {
      ink(4 + offset, 4 + offset);
      ink(4 + offset, 11 - offset);
    }
  }
  return bitmap;
}

constexpr auto kUncheckedCheckbox = checkboxBitmap(false);
constexpr auto kCheckedCheckbox = checkboxBitmap(true);
constexpr freeink::ui::BitmapRef kUncheckedCheckboxRef{kUncheckedCheckbox.data(), 16, 16,
                                                       freeink::ui::BitmapFormat::Mask1};
constexpr freeink::ui::BitmapRef kCheckedCheckboxRef{kCheckedCheckbox.data(), 16, 16, freeink::ui::BitmapFormat::Mask1};

constexpr std::array<uint16_t, 16> kInformationIcon = {
    0x07E0, 0x1818, 0x2004, 0x4002, 0x4002, 0x4182, 0x4182, 0x4002,
    0x4182, 0x4182, 0x4182, 0x4002, 0x2004, 0x1818, 0x07E0, 0x0000,
};
constexpr std::array<uint16_t, 16> kWarningIcon = {
    0x0180, 0x0180, 0x0240, 0x0240, 0x0420, 0x05A0, 0x0810, 0x0990,
    0x1008, 0x1188, 0x2004, 0x2184, 0x4002, 0x4182, 0x7FFE, 0x0000,
};
constexpr std::array<uint16_t, 16> kErrorIcon = {
    0x07E0, 0x1818, 0x2004, 0x4002, 0x4382, 0x46C2, 0x2C64, 0x1898,
    0x19B0, 0x2660, 0x4380, 0x4002, 0x2004, 0x1818, 0x07E0, 0x0000,
};

const uint8_t* iconFor(const UIIcon icon) {
  switch (icon) {
    case Folder:
    case File:
      return kFolderIcon;
    case Book:
    case Text:
      return kBookIcon;
    case Library:
      return kLibraryIcon;
    case Plugins:
      return kCatalogIcon;
    case Transfer:
      return kTransferIcon;
    case Settings:
      return kSettingsIcon;
    default:
      return kCatalogIcon;
  }
}

void drawIcon(const GfxRenderer& renderer, const uint8_t* bitmap, const int x, const int y, const int size,
              const bool selected) {
  if (size <= 0) return;
  for (int row = 0; row < size; ++row) {
    const int sourceRow = row * 16 / size;
    for (int col = 0; col < size; ++col) {
      const int sourceCol = col * 16 / size;
      const uint8_t byte = bitmap[sourceRow * 2 + (sourceCol >> 3)];
      if (((byte >> (7 - (sourceCol & 7))) & 1U) == 0) {
        renderer.drawPixel(x + (size - 1 - row), y + col, !selected);
      }
    }
  }
}

int homeIconSize(const GfxRenderer& renderer) {
  return std::clamp((renderer.getScreenWidth() * 50 + 500) / 1000, 16, 24);
}

void drawRaisedButton(const GfxRenderer& renderer, const Rect rect, const char* label) {
  if (rect.width <= 0 || rect.height <= 0 || !label || label[0] == '\0') return;
  renderer.fillRect(rect.x, rect.y, rect.width, rect.height, false);
  renderer.drawRect(rect.x, rect.y, rect.width, rect.height, true);
  renderer.drawLine(rect.x + 1, rect.y + 1, rect.x + rect.width - 2, rect.y + 1, true);
  renderer.drawLine(rect.x + 1, rect.y + 1, rect.x + 1, rect.y + rect.height - 2, true);
  renderer.drawLine(rect.x + 1, rect.y + rect.height - 2, rect.x + rect.width - 2, rect.y + rect.height - 2, false);
  renderer.drawLine(rect.x + rect.width - 2, rect.y + 1, rect.x + rect.width - 2, rect.y + rect.height - 2, false);
  const int fontId = uiScaleSpec().smallFontId;
  const int fontHeight = renderer.getLineHeight(fontId);
  const int width = renderer.getTextWidth(fontId, label);
  const int textWidth = std::max(0, rect.width - 8);
  const auto oldClip = renderer.getClipRect();
  renderer.setClipRect(rect.x + 4, rect.y, textWidth, rect.height);
  renderer.drawText(fontId, rect.x + std::max(2, (rect.width - width) / 2),
                    rect.y + std::max(1, (rect.height - fontHeight) / 2), label, true);
  renderer.setClipRect(oldClip[0], oldClip[1], oldClip[2], oldClip[3]);
}

void drawWindowTitleBarInternal(const GfxRenderer& renderer, const Rect rect, const int titleBarHeight,
                                const char* title, const bool active) {
  if (rect.width < 24 || rect.height < titleBarHeight + 8) return;
  const int titleX = rect.x + 3;
  const int titleY = rect.y + 3;
  const int titleWidth = rect.width - 6;
  const int titleHeight = std::min(titleBarHeight, rect.height - 7);
  const auto ink = windows31_home::titleBarInk(active);
  renderer.fillRect(titleX, titleY, titleWidth, titleHeight, ink.backgroundBlack);
  renderer.drawLine(titleX, titleY + titleHeight, titleX + titleWidth - 1, titleY + titleHeight, true);

  const int controlSize = std::max(12, std::min(16, titleHeight - 5));
  const int controlY = titleY + (titleHeight - controlSize) / 2;
  const int right = titleX + titleWidth - 2;
  const int maxX = right - controlSize;
  const int minX = maxX - controlSize - 3;
  const int systemX = titleX + 3;
  const bool controlText = true;
  renderer.fillRect(systemX, controlY, controlSize, controlSize, false);
  renderer.drawRect(systemX, controlY, controlSize, controlSize, true);
  renderer.drawLine(systemX + controlSize / 4, controlY + controlSize / 2, systemX + controlSize * 3 / 4,
                    controlY + controlSize / 2, controlText);
  renderer.fillRect(minX, controlY, controlSize, controlSize, false);
  renderer.drawRect(minX, controlY, controlSize, controlSize, true);
  renderer.drawLine(minX + controlSize / 4, controlY + controlSize * 3 / 4, minX + controlSize * 3 / 4,
                    controlY + controlSize * 3 / 4, true);
  renderer.fillRect(maxX, controlY, controlSize, controlSize, false);
  renderer.drawRect(maxX, controlY, controlSize, controlSize, true);
  renderer.drawRect(maxX + controlSize / 4, controlY + controlSize / 4, controlSize / 2, controlSize / 2, true);

  const int textLeft = systemX + controlSize + 6;
  const int textRight = minX - 5;
  const int maxTextWidth = std::max(0, textRight - textLeft);
  if (maxTextWidth > 0 && title) {
    const int fontId = uiScaleSpec().smallFontId;
    const int textHeight = renderer.getLineHeight(fontId);
    const auto oldClip = renderer.getClipRect();
    renderer.setClipRect(textLeft, titleY, maxTextWidth, titleHeight);
    renderer.drawText(fontId, textLeft, titleY + (titleHeight - textHeight) / 2, title, ink.textBlack);
    renderer.setClipRect(oldClip[0], oldClip[1], oldClip[2], oldClip[3]);
  }
}

void drawWindowFrameInternal(const GfxRenderer& renderer, const Rect rect, const int titleBarHeight, const char* title,
                             const bool active) {
  if (rect.width < 24 || rect.height < titleBarHeight + 8) return;

  renderer.fillRect(rect.x + 3, rect.y + 3, rect.width, rect.height, true);
  renderer.fillRect(rect.x, rect.y, rect.width, rect.height, false);
  renderer.drawRect(rect.x, rect.y, rect.width, rect.height, true);
  renderer.drawRect(rect.x + 2, rect.y + 2, rect.width - 4, rect.height - 4, true);
  drawWindowTitleBarInternal(renderer, rect, titleBarHeight, title, active);
}

const char* recentTitle(const RecentBook& book) {
  if (!book.title.empty()) return book.title.c_str();
  const size_t separator = book.path.find_last_of("/\\");
  if (separator != std::string::npos && separator + 1 < book.path.size()) return book.path.c_str() + separator + 1;
  if (!book.path.empty()) return book.path.c_str();
  return tr(STR_LIBRARY_UNKNOWN_TITLE);
}

void drawCursor(const GfxRenderer& renderer, const Rect rect) {
  windows31_home::drawCursorPixels(windows31_home::Rect{rect.x, rect.y, rect.width, rect.height},
                                   renderer.getScreenWidth(), renderer.getScreenHeight(),
                                   [&renderer](const int x, const int y, const windows31_home::CursorPixelLayer layer) {
                                     renderer.drawPixel(x, y, layer == windows31_home::CursorPixelLayer::Outline);
                                   });
}

void drawProgramCursor(const GfxRenderer& renderer, const Rect body, const Rect cursor) {
  if (body.width <= 0 || body.height <= 0) return;
  const auto oldClip = renderer.getClipRect();
  renderer.setClipRect(body.x, body.y, body.width, body.height);
  drawCursor(renderer, cursor);
  renderer.setClipRect(oldClip[0], oldClip[1], oldClip[2], oldClip[3]);
}

void drawDotStrip(const GfxRenderer& renderer, const Rect rect) {
  if (rect.width <= 0 || rect.height <= 0) return;
  const int firstX = rect.x + ((1 - (rect.x & 3) + 4) & 3);
  const int firstY = rect.y + ((1 - (rect.y & 3) + 4) & 3);
  for (int y = firstY; y < rect.y + rect.height; y += 4) {
    for (int x = firstX; x < rect.x + rect.width; x += 4) renderer.drawPixel(x, y, true);
  }
}

void drawDesktopTrashIcon(const GfxRenderer& renderer, const Rect desktop, const Rect icon) {
  constexpr int bytesPerRow = 4;
  if (icon.width != 32 || icon.height != 32 || desktop.width <= 0 || desktop.height <= 0) return;

  const auto oldClip = renderer.getClipRect();
  renderer.setClipRect(desktop.x, desktop.y, desktop.width, desktop.height);
  for (int row = 0; row < icon.height; ++row) {
    for (int col = 0; col < icon.width; ++col) {
      const uint8_t byte = kDesktopTrashIcon[static_cast<size_t>(row * bytesPerRow + (col >> 3))];
      if ((byte & (0x80U >> (col & 7))) != 0) renderer.drawPixel(icon.x + col, icon.y + row, true);
    }
  }
  renderer.setClipRect(oldClip[0], oldClip[1], oldClip[2], oldClip[3]);
}

void drawRecentBookRow(const GfxRenderer& renderer, const Rect body, const int rowStep, const int index,
                       const std::vector<RecentBook>& recentBooks, const int progressValue, const bool selected) {
  if (index < 0 || static_cast<size_t>(index) >= recentBooks.size() || rowStep <= 0) return;
  const int rowY = body.y + index * rowStep;
  const int rowHeight = std::min(rowStep, body.y + body.height - rowY);
  if (rowHeight <= 0 || body.width <= 8) return;

  renderer.fillRect(body.x + 2, rowY + 2, body.width - 4, std::max(1, rowHeight - 4), selected);
  if (index > 0) renderer.drawLine(body.x + 8, rowY, body.x + body.width - 9, rowY, true);

  const int iconSize = std::min(homeIconSize(renderer), std::max(1, rowHeight - 4));
  const int iconX = body.x + 15;
  const int iconY = rowY + std::max(2, (rowHeight - iconSize) / 2);
  const int textX = iconX + iconSize + 12;
  const int rightEdge = body.x + body.width - 10;
  const auto fonts = uiScaleSpec();
  const int titleHeight = renderer.getLineHeight(fonts.titleFontId);
  const int smallHeight = renderer.getLineHeight(fonts.smallFontId);
  const int titleY = rowY + std::max(2, (rowHeight - titleHeight - smallHeight * 2 - 8) / 2);
  const RecentBook& book = recentBooks[static_cast<size_t>(index)];
  const int authorY = titleY + titleHeight + 2;

  drawIcon(renderer, kBookIcon, iconX, iconY, iconSize, selected);
  const auto oldClip = renderer.getClipRect();
  const int maxTextWidth = std::max(0, rightEdge - textX);
  renderer.setClipRect(textX, rowY, maxTextWidth, rowHeight);
  const char* title = recentTitle(book);
  std::string shortenedTitle;
  if (renderer.getTextWidth(fonts.titleFontId, title) > maxTextWidth) {
    shortenedTitle = renderer.truncatedText(fonts.titleFontId, title, maxTextWidth);
    title = shortenedTitle.c_str();
  }
  renderer.drawText(fonts.titleFontId, textX, titleY, title, !selected);
  if (!book.author.empty() && authorY + smallHeight < rowY + rowHeight) {
    const char* author = book.author.c_str();
    std::string shortenedAuthor;
    if (renderer.getTextWidth(fonts.smallFontId, author) > maxTextWidth) {
      shortenedAuthor = renderer.truncatedText(fonts.smallFontId, author, maxTextWidth);
      author = shortenedAuthor.c_str();
    }
    renderer.drawText(fonts.smallFontId, textX, authorY, author, !selected);
  }
  renderer.setClipRect(oldClip[0], oldClip[1], oldClip[2], oldClip[3]);

  char percentage[8];
  if (progressValue < 0) {
    std::snprintf(percentage, sizeof(percentage), "--%%");
  } else {
    std::snprintf(percentage, sizeof(percentage), "%d%%", std::clamp(progressValue, 0, 100));
  }
  const int percentageWidth = renderer.getTextWidth(fonts.smallFontId, percentage);
  const int barY = rowY + rowHeight - std::max(11, smallHeight) - 10;
  const int barX = textX;
  const int barWidth = std::max(0, rightEdge - barX - percentageWidth - 10);
  const int barHeight = std::max(5, std::min(10, smallHeight / 2));
  if (barWidth >= 8) {
    renderer.drawRect(barX, barY, barWidth, barHeight, !selected);
    if (progressValue > 0) {
      const int fillWidth = (barWidth - 2) * std::clamp(progressValue, 0, 100) / 100;
      if (fillWidth > 0) renderer.fillRect(barX + 1, barY + 1, fillWidth, std::max(1, barHeight - 2), !selected);
    }
  }
  renderer.drawText(fonts.smallFontId, rightEdge - percentageWidth, barY - std::max(1, (smallHeight - barHeight) / 2),
                    percentage, !selected);
}

void drawProgramMenuRow(const GfxRenderer& renderer, const Rect body, const int rowHeight, const int pageStart,
                        const int index, const bool selected, const std::string& label, const UIIcon icon,
                        const Rect cursor) {
  const auto row = windows31_home::menuRowRect({body.x, body.y, body.width, body.height}, rowHeight, pageStart, index);
  const int y = row.y;
  const int height = row.height;
  if (height <= 0) return;

  const auto selection = windows31_home::menuSelectionRect({body.x, body.y, body.width, body.height}, row);
  const int rowX = selection.x;
  const int rowWidth = selection.width;
  renderer.fillRect(selection.x, selection.y, selection.width, selection.height, selected);
  const int iconSize = std::min(homeIconSize(renderer), std::max(1, height - 4));
  const int iconX = rowX + 7;
  const int iconY = y + std::max(0, (height - iconSize) / 2);
  drawIcon(renderer, iconFor(icon), iconX, iconY, iconSize, selected);
  int textX = iconX + iconSize + 9;
  int textRight = rowX + rowWidth - 6;
  if (y < cursor.y + cursor.height && cursor.y < y + height) {
    if (cursor.x >= textX) {
      textRight = std::min(textRight, cursor.x - 6);
    } else if (cursor.x + cursor.width >= textX) {
      textX = std::min(textRight, cursor.x + cursor.width + 6);
    }
  }
  const int maxTextWidth = std::max(0, textRight - textX);
  const int fontId = uiScaleSpec().bodyFontId;
  const int textHeight = renderer.getLineHeight(fontId);
  const auto oldClip = renderer.getClipRect();
  renderer.setClipRect(textX, y, maxTextWidth, height);
  const char* displayLabel = label.c_str();
  std::string shortenedLabel;
  if (renderer.getTextWidth(fontId, displayLabel) > maxTextWidth) {
    shortenedLabel = renderer.truncatedText(fontId, displayLabel, maxTextWidth);
    displayLabel = shortenedLabel.c_str();
  }
  renderer.drawText(fontId, textX, y + (height - textHeight) / 2, displayLabel, !selected);
  renderer.setClipRect(oldClip[0], oldClip[1], oldClip[2], oldClip[3]);
}

}  // namespace

int Windows31Theme::windowTitleBarHeight(const GfxRenderer& renderer) {
  return windows31_home::titleBarHeightForLine(renderer.getLineHeight(uiScaleSpec().titleFontId));
}

bool Windows31Theme::isActive() { return UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31); }

void Windows31Theme::drawWindowFrame(const GfxRenderer& renderer, const Rect rect, const char* title,
                                     const bool active) {
  drawWindowFrameInternal(renderer, rect, windowTitleBarHeight(renderer), title, active);
}

void Windows31Theme::drawMessageIcon(const GfxRenderer& renderer, const Rect rect,
                                     const windows31_ui::MessageIcon icon) {
  if (rect.width <= 0 || rect.height <= 0 || icon == windows31_ui::MessageIcon::None) return;

  const std::array<uint16_t, 16>* bitmap = &kInformationIcon;
  if (icon == windows31_ui::MessageIcon::Warning) bitmap = &kWarningIcon;
  if (icon == windows31_ui::MessageIcon::Error) bitmap = &kErrorIcon;

  const int size = std::min({16, rect.width, rect.height});
  const int originX = rect.x + (rect.width - size) / 2;
  const int originY = rect.y + (rect.height - size) / 2;
  for (int y = 0; y < size; ++y) {
    const int sourceY = y * 16 / size;
    const uint16_t row = (*bitmap)[static_cast<size_t>(sourceY)];
    for (int x = 0; x < size; ++x) {
      const int sourceX = x * 16 / size;
      if ((row & (0x8000U >> sourceX)) != 0) renderer.drawPixel(originX + x, originY + y, true);
    }
  }
}

Rect Windows31Theme::screenWindowRect(const GfxRenderer& renderer, const int topEdge, const int bottomEdge,
                                      const int sideInset) {
  // Keep application windows clear of the shared button-hint band in every
  // orientation. getScreenSafeArea maps that band to the correct edge.
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int safeBottom = std::max(safe.y, safe.y + safe.height - WINDOW_SHADOW_EXTENT);
  const int top = std::clamp(topEdge, safe.y, safeBottom);
  const int bottom = std::clamp(bottomEdge, top, safeBottom);
  const int inset = std::min(std::max(0, sideInset), safe.width / 2);
  return Rect{safe.x + inset, top, std::max(0, safe.width - 2 * inset), std::max(0, bottom - top)};
}

Rect Windows31Theme::windowBodyRect(const Rect windowRect, const int titleBarHeight) {
  const auto body =
      windows31_home::windowBodyRect({windowRect.x, windowRect.y, windowRect.width, windowRect.height}, titleBarHeight);
  return Rect{body.x, body.y, body.width, body.height};
}

void Windows31Theme::drawScrollArrows(const GfxRenderer& renderer, const Rect scrollArea) {
  if (scrollArea.width < 8 || scrollArea.height < 16) return;
  const int x = scrollArea.x + scrollArea.width - 4;
  const int top = scrollArea.y + 4;
  const int bottom = scrollArea.y + scrollArea.height - 5;
  renderer.drawLine(x - 3, top + 2, x, top, true);
  renderer.drawLine(x, top, x + 3, top + 2, true);
  renderer.drawLine(x - 3, bottom - 2, x, bottom, true);
  renderer.drawLine(x, bottom, x + 3, bottom - 2, true);
}

freeink::ui::BitmapRef Windows31Theme::iconBitmap(const UIIcon icon) {
  const uint8_t* data = kCatalogListIcon.data();
  switch (icon) {
    case Folder:
      data = kFolderListIcon.data();
      break;
    case File:
    case Image:
    case Text:
    case Book:
      data = kBookListIcon.data();
      break;
    case Library:
      data = kLibraryListIcon.data();
      break;
    case Transfer:
      data = kTransferListIcon.data();
      break;
    case Settings:
      data = kSettingsListIcon.data();
      break;
    case Plugins:
    default:
      data = kCatalogListIcon.data();
      break;
  }
  return freeink::ui::BitmapRef{data, 16, 16, freeink::ui::BitmapFormat::Mask1};
}

void Windows31Theme::setCheckboxRow(freeink::ui::ListItem& item, const bool checked) {
  item.value = nullptr;
  item.toggle = false;
  item.toggleChecked = false;
  item.valueIcon = checked ? &kCheckedCheckboxRef : &kUncheckedCheckboxRef;
}

windows31_home::Layout Windows31Theme::homeLayout(const GfxRenderer& renderer, const int menuItemCount) {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, !gpio.hasTouch(), false);
  const int statusBottom = std::max(safe.y, HOME_HEADER_BOTTOM);
  const auto fonts = uiScaleSpec();
  return windows31_home::calculate({safe.x, safe.y, safe.width, safe.height}, renderer.getScreenWidth(),
                                   renderer.getScreenHeight(), statusBottom, renderer.getLineHeight(fonts.titleFontId),
                                   renderer.getLineHeight(fonts.bodyFontId), std::max(0, menuItemCount));
}

void Windows31Theme::drawDesktop(const GfxRenderer& renderer, const windows31_home::Layout& layout) {
  const Rect area{layout.desktop.x, layout.desktop.y, layout.desktop.width, layout.desktop.height};
  if (area.width <= 0 || area.height <= 0) return;
  // HomeActivity clears the framebuffer before a full desktop render.
  const int firstX = ((area.x + 31) / 32) * 32;
  const int firstY = ((area.y + 31) / 32) * 32;
  const int fullRight = firstX + std::max(0, (area.x + area.width - firstX) / 32) * 32;
  const int fullBottom = firstY + std::max(0, (area.y + area.height - firstY) / 32) * 32;
  for (int y = firstY; y + 32 <= area.y + area.height; y += 32) {
    for (int x = firstX; x + 32 <= area.x + area.width; x += 32) {
      renderer.drawImage(kDesktopDotTile.data(), x, y, 32, 32);
    }
  }
  drawDotStrip(renderer, Rect{area.x, area.y, area.width, std::max(0, firstY - area.y)});
  drawDotStrip(renderer, Rect{area.x, fullBottom, area.width, std::max(0, area.y + area.height - fullBottom)});
  drawDotStrip(renderer, Rect{area.x, firstY, std::max(0, firstX - area.x), std::max(0, fullBottom - firstY)});
  drawDotStrip(renderer,
               Rect{fullRight, firstY, std::max(0, area.x + area.width - fullRight), std::max(0, fullBottom - firstY)});
  const auto trash = windows31_home::trashIconRect(layout);
  drawDesktopTrashIcon(renderer, area, Rect{trash.x, trash.y, trash.width, trash.height});
}

void Windows31Theme::drawHomeRecentBooks(GfxRenderer& renderer, const Rect rect,
                                         const std::vector<RecentBook>& recentBooks, const int selectorIndex,
                                         const int* progress, const size_t progressCount) const {
  const auto fonts = uiScaleSpec();
  const int titleBarHeight = windowTitleBarHeight(renderer);
  drawWindowFrameInternal(renderer, rect, titleBarHeight, tr(STR_WIN31_RECENT_DOCUMENTS),
                          windows31_home::isRecentSelection(selectorIndex, static_cast<int>(recentBooks.size())));
  const Rect body = windowBodyRect(rect, titleBarHeight);
  if (body.width <= 0 || body.height <= 0) return;

  const auto previousClip = renderer.getClipRect();
  renderer.setClipRect(body.x, body.y, body.width, body.height);
  const int rowStep = body.height / RECENT_BOOKS_LIMIT;
  if (recentBooks.empty()) {
    const int lineHeight = renderer.getLineHeight(fonts.titleFontId);
    const char* emptyText = tr(STR_WIN31_EMPTY_RECENTS);
    const int textWidth = renderer.getTextWidth(fonts.titleFontId, emptyText);
    const auto oldClip = renderer.getClipRect();
    renderer.setClipRect(body.x + 8, body.y, std::max(0, body.width - 16), body.height);
    renderer.drawText(fonts.titleFontId, body.x + (body.width - textWidth) / 2,
                      body.y + std::max(0, (body.height - lineHeight) / 2), emptyText, true);
    renderer.setClipRect(oldClip[0], oldClip[1], oldClip[2], oldClip[3]);
  }

  for (int i = 0; i < RECENT_BOOKS_LIMIT; ++i) {
    const int rowY = body.y + i * rowStep;
    if (i > 0 && rowStep > 0) renderer.drawLine(body.x + 8, rowY, body.x + body.width - 9, rowY, true);
    if (static_cast<size_t>(i) >= recentBooks.size()) continue;
    const int value = progress && static_cast<size_t>(i) < progressCount ? progress[i] : -1;
    drawRecentBookRow(renderer, body, rowStep, i, recentBooks, value, selectorIndex == i);
  }
  renderer.setClipRect(previousClip[0], previousClip[1], previousClip[2], previousClip[3]);
}

bool Windows31Theme::redrawHomeSelection(const GfxRenderer& renderer, const windows31_home::Layout& layout,
                                         const std::vector<RecentBook>& recentBooks, const int* progress,
                                         const size_t progressCount, const int previousSelectorIndex,
                                         const int selectedSelectorIndex, const int menuItemCount,
                                         const std::function<std::string(int index)>& buttonLabel,
                                         const std::function<UIIcon(int index)>& rowIcon) const {
  if (previousSelectorIndex == selectedSelectorIndex) return true;

  const int recentCount = static_cast<int>(recentBooks.size());
  const int previousMenuIndex = previousSelectorIndex - recentCount;
  const int selectedMenuIndex = selectedSelectorIndex - recentCount;
  const bool previousRecent = windows31_home::isRecentSelection(previousSelectorIndex, recentCount);
  const bool selectedRecent = windows31_home::isRecentSelection(selectedSelectorIndex, recentCount);
  const bool previousMenu = windows31_home::isMenuSelection(previousMenuIndex, menuItemCount);
  const bool selectedMenu = windows31_home::isMenuSelection(selectedMenuIndex, menuItemCount);
  if (!windows31_home::canRedrawSelectionInPlace(previousSelectorIndex, selectedSelectorIndex, recentCount,
                                                 menuItemCount, layout.menuPageItems)) {
    return false;
  }

  const int previousMenuPage = previousMenu ? layout.menuPageStart(previousMenuIndex) : 0;
  const int selectedMenuPage = selectedMenu ? layout.menuPageStart(selectedMenuIndex) : 0;

  const auto previousClip = renderer.getClipRect();
  const Rect recentBody{layout.recentBody.x, layout.recentBody.y, layout.recentBody.width, layout.recentBody.height};
  if (previousRecent) {
    const int value =
        progress && static_cast<size_t>(previousSelectorIndex) < progressCount ? progress[previousSelectorIndex] : -1;
    renderer.setClipRect(recentBody.x, recentBody.y, recentBody.width, recentBody.height);
    drawRecentBookRow(renderer, recentBody, layout.recentRowStep, previousSelectorIndex, recentBooks, value, false);
  }
  if (selectedRecent) {
    const int value =
        progress && static_cast<size_t>(selectedSelectorIndex) < progressCount ? progress[selectedSelectorIndex] : -1;
    renderer.setClipRect(recentBody.x, recentBody.y, recentBody.width, recentBody.height);
    drawRecentBookRow(renderer, recentBody, layout.recentRowStep, selectedSelectorIndex, recentBooks, value, true);
  }

  const Rect programBody{layout.programBody.x, layout.programBody.y, layout.programBody.width,
                         layout.programBody.height};
  const int pageStart = selectedMenu ? selectedMenuPage : previousMenuPage;
  if (previousMenu) {
    renderer.setClipRect(programBody.x, programBody.y, programBody.width, programBody.height);
    drawProgramMenuRow(renderer, programBody, layout.menuRowHeight, pageStart, previousMenuIndex, false,
                       buttonLabel(previousMenuIndex), rowIcon(previousMenuIndex),
                       Rect{layout.cursor.x, layout.cursor.y, layout.cursor.width, layout.cursor.height});
  }
  if (selectedMenu) {
    renderer.setClipRect(programBody.x, programBody.y, programBody.width, programBody.height);
    drawProgramMenuRow(renderer, programBody, layout.menuRowHeight, pageStart, selectedMenuIndex, true,
                       buttonLabel(selectedMenuIndex), rowIcon(selectedMenuIndex),
                       Rect{layout.cursor.x, layout.cursor.y, layout.cursor.width, layout.cursor.height});
  }
  if (previousMenu || selectedMenu) {
    drawProgramCursor(renderer, programBody,
                      Rect{layout.cursor.x, layout.cursor.y, layout.cursor.width, layout.cursor.height});
  }

  const bool focusChanged =
      windows31_home::windowFocusChanged(previousRecent, selectedRecent, previousMenu, selectedMenu);
  windows31_home::restoreParentClipBeforeTitleBars(renderer, previousClip, focusChanged);
  if (previousRecent != selectedRecent) {
    const Rect rect{layout.recentWindow.x, layout.recentWindow.y, layout.recentWindow.width,
                    layout.recentWindow.height};
    drawWindowTitleBarInternal(renderer, rect, layout.titleBarHeight, tr(STR_WIN31_RECENT_DOCUMENTS), selectedRecent);
  }
  if (previousMenu != selectedMenu) {
    const Rect rect{layout.programWindow.x, layout.programWindow.y, layout.programWindow.width,
                    layout.programWindow.height};
    drawWindowTitleBarInternal(renderer, rect, layout.titleBarHeight, tr(STR_WIN31_PROGRAM_MANAGER), selectedMenu);
  }
  renderer.setClipRect(previousClip[0], previousClip[1], previousClip[2], previousClip[3]);
  return true;
}

void Windows31Theme::drawButtonMenu(GfxRenderer& renderer, const Rect rect, const int buttonCount,
                                    const int selectedIndex, const std::function<std::string(int index)>& buttonLabel,
                                    const std::function<UIIcon(int index)>& rowIcon) const {
  const windows31_home::Layout layout = homeLayout(renderer, buttonCount);
  const bool active = windows31_home::isMenuSelection(selectedIndex, buttonCount);
  drawWindowFrameInternal(renderer, rect, layout.titleBarHeight, tr(STR_WIN31_PROGRAM_MANAGER), active);
  const Rect body{layout.programBody.x, layout.programBody.y, layout.programBody.width, layout.programBody.height};
  if (body.width <= 0 || body.height <= 0 || layout.menuPageItems <= 0 || layout.menuRowHeight <= 0) return;

  const auto previousClip = renderer.getClipRect();
  renderer.setClipRect(body.x, body.y, body.width, body.height);
  const int pageStart = layout.menuPageStart(selectedIndex);
  const int visibleCount = std::min(layout.menuPageItems, buttonCount - pageStart);
  for (int visible = 0; visible < visibleCount; ++visible) {
    const int index = pageStart + visible;
    drawProgramMenuRow(renderer, body, layout.menuRowHeight, pageStart, index, index == selectedIndex,
                       buttonLabel(index), rowIcon(index),
                       Rect{layout.cursor.x, layout.cursor.y, layout.cursor.width, layout.cursor.height});
  }
  drawProgramCursor(renderer, body, Rect{layout.cursor.x, layout.cursor.y, layout.cursor.width, layout.cursor.height});
  renderer.setClipRect(previousClip[0], previousClip[1], previousClip[2], previousClip[3]);
}

void Windows31Theme::drawWindows31ButtonHints(GfxRenderer& renderer, const char* btn1, const char* btn2,
                                              const char* btn3, const char* btn4) {
  if (BaseTheme::buttonHintsHidden()) return;
  const GfxRenderer::Orientation original = renderer.getOrientation();
  renderer.setOrientation(GfxRenderer::Orientation::Portrait);

  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int sidePadding = std::max(8, width * 25 / 1000);
  const int gap = std::max(4, width * 16 / 1000);
  const int buttonHeight = std::min(34, std::max(24, UITheme::getInstance().getMetrics().buttonHintsHeight - 6));
  const int bottomPadding = std::max(4, UITheme::getInstance().getMetrics().buttonHintsHeight / 4);
  const int y = height - buttonHeight - bottomPadding;
  const int buttonWidth = std::max(0, (width - sidePadding * 2 - gap * 3) / 4);
  const char* labels[] = {btn1, btn2, btn3, btn4};
  for (int i = 0; i < 4; ++i) {
    if (!labels[i] || labels[i][0] == '\0') continue;
    drawRaisedButton(renderer, Rect{sidePadding + i * (buttonWidth + gap), y, buttonWidth, buttonHeight}, labels[i]);
  }
  renderer.setOrientation(original);
}
