#include "MinimalTheme.h"

#include <Bitmap.h>
#include <BitmapHelpers.h>
#include <Epub/converters/PngToFramebufferConverter.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalGPIO.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr int kRecentSidePadding = 20;
constexpr int kRecentBlockPaddingX = 12;
constexpr int kRecentBlockPaddingY = 8;
constexpr int kMenuSectionGap = 18;
constexpr int kHomeHintFont = UI_10_FONT_ID;
constexpr int kRecentTitleFont = UI_12_FONT_ID;
constexpr int kRecentAuthorFont = UI_10_FONT_ID;

Rect toThemeRect(const minimal_home::Rect rect) { return Rect{rect.x, rect.y, rect.width, rect.height}; }

home_menu::Alignment menuAlignment() { return home_menu::fromSetting(SETTINGS.minimalMenuAlignment); }

std::string truncatedSingleLine(const GfxRenderer& renderer, const int fontId, const char* text, const int maxWidth) {
  std::string result = renderer.truncatedText(fontId, text, maxWidth);
  bool normalized = false;
  for (char& ch : result) {
    if (ch == '\r' || ch == '\n' || ch == '\t') {
      ch = ' ';
      normalized = true;
    }
  }
  if (normalized && renderer.getTextWidth(fontId, result.c_str()) > maxWidth) {
    result = renderer.truncatedText(fontId, result.c_str(), maxWidth);
  }
  return result;
}
}  // namespace

void MinimalTheme::drawHomeHeader(const GfxRenderer& renderer, const Rect rect) const {
  BaseTheme::drawHeader(renderer, rect, nullptr, nullptr, false);
}

MinimalHomeLayout MinimalTheme::homeLayout(const GfxRenderer& renderer, const int menuItemCount) {
  const Rect safeArea = UITheme::getInstance().getScreenSafeArea(renderer, !gpio.hasTouch(), false);
  const int recentHeight =
      renderer.getLineHeight(kRecentTitleFont) + renderer.getLineHeight(kRecentAuthorFont) + kRecentBlockPaddingY * 2;
  const int statusBottom = std::max(MinimalMetrics::values.homeTopPadding, safeArea.y);
  const auto layout = minimal_home::calculateLayout(
      minimal_home::Rect{safeArea.x, safeArea.y, safeArea.width, safeArea.height}, statusBottom, recentHeight,
      menuItemCount, UITheme::getInstance().getTheme().getMenuRowHeight(renderer), MinimalMetrics::values.menuSpacing,
      kMenuSectionGap);
  return {toThemeRect(layout.background), toThemeRect(layout.recent), toThemeRect(layout.menu)};
}

bool MinimalTheme::drawBackground(GfxRenderer& renderer, const Rect contentArea, const char* imagePath,
                                  const bool requireFullQuality) {
  if (contentArea.width <= 0 || contentArea.height <= 0 || imagePath == nullptr || imagePath[0] == '\0') return true;

  const auto clearContent = [&renderer, contentArea] {
    renderer.fillRect(contentArea.x, contentArea.y, contentArea.width, contentArea.height, false);
    return false;
  };

  if (FsHelpers::hasPngExtension(std::string_view{imagePath})) {
    PngToFramebufferConverter decoder;
    ImageDimensions dimensions{};
    if (!decoder.getDimensions(imagePath, dimensions)) {
      LOG_ERR("MIN", "%s", tr(STR_BACKGROUND_IMAGE_INVALID));
      return clearContent();
    }

    const auto placement = minimal_home::centerCropImage(
        {contentArea.x, contentArea.y, contentArea.width, contentArea.height}, dimensions.width, dimensions.height);
    if (placement.width <= 0 || placement.height <= 0) return clearContent();

    RenderConfig config{};
    config.x = placement.x;
    config.y = placement.y;
    config.maxWidth = placement.width;
    config.maxHeight = placement.height;
    config.useExactDimensions = true;
    config.useDithering = false;
    config.sourceCropX = placement.cropX;
    config.sourceCropY = placement.cropY;

    const auto previousClip = renderer.getClipRect();
    renderer.setClipRect(contentArea.x, contentArea.y, contentArea.width, contentArea.height);
    const bool drawn = renderer.getRenderMode() == GfxRenderer::BW
                           ? decoder.decodeToFramebufferAtkinson1Bit(imagePath, renderer, config)
                           : decoder.decodeToFramebuffer(imagePath, renderer, config);
    if (drawn) renderer.preserveImagePolarity(placement.x, placement.y, placement.width, placement.height);
    renderer.setClipRect(previousClip[0], previousClip[1], previousClip[2], previousClip[3]);
    if (!drawn) {
      LOG_ERR("MIN", "%s", tr(STR_BACKGROUND_IMAGE_LOAD_FAILED));
      return clearContent();
    }
    return true;
  }

  HalFile file;
  if (!Storage.openFileForRead("MINIMAL", imagePath, file) || !file) {
    LOG_DBG("MIN", "%s", tr(STR_BACKGROUND_IMAGE_LOAD_FAILED));
    return clearContent();
  }

  auto bitmap = makeUniqueNoThrow<Bitmap>(file);
  if (!bitmap) {
    LOG_ERR("MIN", "OOM: background BMP decoder");
    return clearContent();
  }

  const BmpReaderError headerError = bitmap->parseHeaders();
  if (headerError != BmpReaderError::Ok) {
    LOG_ERR("MIN", "%s: %s", tr(STR_BACKGROUND_IMAGE_INVALID), Bitmap::errorToString(headerError));
    return clearContent();
  }

  const auto placement = minimal_home::centerCropImage(
      {contentArea.x, contentArea.y, contentArea.width, contentArea.height}, bitmap->getWidth(), bitmap->getHeight());
  if (placement.width <= 0 || placement.height <= 0) {
    return clearContent();
  }

  const auto previousClip = renderer.getClipRect();
  renderer.setClipRect(contentArea.x, contentArea.y, contentArea.width, contentArea.height);
  bool drawn = false;
  if (bitmap->is1Bit() || renderer.getRenderMode() != GfxRenderer::BW) {
    drawn = renderer.drawBitmap(*bitmap, placement.x, placement.y, contentArea.width, contentArea.height,
                                placement.cropX, placement.cropY);
  } else {
    const int bitmapWidth = bitmap->getWidth();
    const int bitmapHeight = bitmap->getHeight();
    const int cropPixelsX = static_cast<int>(std::floor(bitmapWidth * placement.cropX / 2.0f));
    const int cropPixelsY = static_cast<int>(std::floor(bitmapHeight * placement.cropY / 2.0f));
    const float croppedWidth = (1.0f - placement.cropX) * bitmapWidth;
    const float croppedHeight = (1.0f - placement.cropY) * bitmapHeight;
    const float scale = std::min(1.0f, std::min(static_cast<float>(contentArea.width) / croppedWidth,
                                                static_cast<float>(contentArea.height) / croppedHeight));
    const int outputWidth = placement.width;
    const int outputHeight = placement.height;
    auto rowScratch = makeUniqueNoThrow<uint8_t[]>(static_cast<size_t>(bitmapWidth) + bitmap->getRowBytes());
    Atkinson1BitDitherer ditherer(outputWidth);
    if (!rowScratch || !ditherer.isValid()) {
      LOG_ERR("MIN", "Background dither scratch unavailable");
      if (!requireFullQuality) {
        drawn = renderer.drawBitmap(*bitmap, placement.x, placement.y, contentArea.width, contentArea.height,
                                    placement.cropX, placement.cropY);
      }
    } else {
      auto* const grayRow = rowScratch.get();
      auto* const bmpRow = grayRow + bitmapWidth;
      drawn = true;
      for (int outputY = 0; outputY < outputHeight; outputY++) {
        const int sourceY = cropPixelsY + static_cast<int>(std::floor(outputY / scale));
        if (bitmap->readRowGray(sourceY, grayRow, bmpRow) != BmpReaderError::Ok) {
          drawn = false;
          break;
        }
        for (int outputX = 0; outputX < outputWidth; outputX++) {
          const int sourceX = cropPixelsX + static_cast<int>(std::floor(outputX / scale));
          const bool black = ditherer.processPixel(grayRow[sourceX], outputX) == 0;
          renderer.drawPixel(placement.x + outputX, placement.y + outputY, black);
        }
        ditherer.nextRow();
      }
      if (drawn) renderer.preserveImagePolarity(placement.x, placement.y, outputWidth, outputHeight);
    }
  }
  renderer.setClipRect(previousClip[0], previousClip[1], previousClip[2], previousClip[3]);
  if (!drawn) {
    LOG_ERR("MIN", "%s", tr(STR_BACKGROUND_IMAGE_LOAD_FAILED));
    return clearContent();
  }
  return true;
}

void MinimalTheme::drawHomeRecentBooks(GfxRenderer& renderer, const Rect rect,
                                       const std::vector<RecentBook>& recentBooks, const int /*selectorIndex*/,
                                       const int* /*progress*/, const size_t /*progressCount*/) const {
  if (rect.width <= 0 || rect.height <= 0) return;

  // Recent-book details are informational; the separate Continue Reading menu
  // row owns the selectable state.
  const bool hasBook = !recentBooks.empty();
  const char* titleText = hasBook ? recentBooks.front().title.c_str() : tr(STR_NO_OPEN_BOOK);
  const char* authorText = hasBook ? recentBooks.front().author.c_str() : "";
  const int maxTextWidth = std::max(0, rect.width - kRecentSidePadding * 2 - kRecentBlockPaddingX * 2);
  const std::string title = truncatedSingleLine(renderer, kRecentTitleFont, titleText, maxTextWidth);
  const std::string author = authorText[0] != '\0'
                                 ? truncatedSingleLine(renderer, kRecentAuthorFont, authorText, maxTextWidth)
                                 : std::string();
  const int titleWidth = renderer.getTextWidth(kRecentTitleFont, title.c_str());
  const int authorWidth = author.empty() ? 0 : renderer.getTextWidth(kRecentAuthorFont, author.c_str());
  const int titleHeight = renderer.getLineHeight(kRecentTitleFont);
  const int authorHeight = author.empty() ? 0 : renderer.getLineHeight(kRecentAuthorFont);
  const int blockHeight = std::min(rect.height, titleHeight + authorHeight + kRecentBlockPaddingY * 2);
  const int blockWidth = std::min(std::max(0, rect.width - kRecentSidePadding * 2),
                                  std::max(titleWidth, authorWidth) + kRecentBlockPaddingX * 2);
  const auto alignment = menuAlignment();
  const int blockX = home_menu::alignedRowX(rect.x, rect.width, kRecentSidePadding, blockWidth, alignment);
  const int blockY = rect.y + (rect.height - blockHeight) / 2;
  int textY = blockY + kRecentBlockPaddingY;
  const auto previousClip = renderer.getClipRect();
  renderer.setClipRect(rect.x, rect.y, rect.width, rect.height);
  renderer.drawText(kRecentTitleFont,
                    home_menu::alignedTextX(blockX, blockWidth, titleWidth, kRecentBlockPaddingX, alignment), textY,
                    title.c_str(), true);
  if (!author.empty()) {
    textY += titleHeight;
    const int authorY = textY + (authorHeight - renderer.getLineHeight(kRecentAuthorFont)) / 2;
    renderer.drawText(kRecentAuthorFont,
                      home_menu::alignedTextX(blockX, blockWidth, authorWidth, kRecentBlockPaddingX, alignment),
                      authorY, author.c_str(), true);
  }
  renderer.setClipRect(previousClip[0], previousClip[1], previousClip[2], previousClip[3]);
}

void MinimalTheme::drawHomeButtonMenu(const GfxRenderer& renderer, const Rect rect, const int buttonCount,
                                      const int selectedIndex,
                                      const std::function<std::string(int index)>& buttonLabel) const {
  drawButtonMenuWithStyle(renderer, rect, buttonCount, selectedIndex, buttonLabel, menuAlignment(),
                          home_menu::Appearance::TEXT_CHIPS);
}

void MinimalTheme::drawButtonHints(GfxRenderer& renderer, const char* btn1, const char* btn2, const char* btn3,
                                   const char* btn4) const {
  if (gpio.hasTouch()) return;

  const Rect content = UITheme::getContentArea(renderer);
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int height = UITheme::getInstance().getMetrics().buttonHintsHeight;
  if (height <= 0 || content.width <= 0 || content.height <= 0) return;

  Rect footer{};
  int separatorX1 = 0;
  int separatorY1 = 0;
  int separatorX2 = 0;
  int separatorY2 = 0;
  const auto orientation = renderer.getOrientation();
  if (orientation == GfxRenderer::Orientation::Portrait) {
    footer =
        Rect(safe.x, safe.y + safe.height, safe.width, std::max(0, content.y + content.height - safe.y - safe.height));
    separatorX1 = footer.x;
    separatorY1 = footer.y;
    separatorX2 = footer.x + footer.width - 1;
    separatorY2 = footer.y;
  } else if (orientation == GfxRenderer::Orientation::PortraitInverted) {
    footer = Rect(safe.x, content.y, safe.width, std::max(0, safe.y - content.y));
    separatorX1 = footer.x;
    separatorY1 = footer.y + footer.height - 1;
    separatorX2 = footer.x + footer.width - 1;
    separatorY2 = separatorY1;
  } else if (orientation == GfxRenderer::Orientation::LandscapeClockwise) {
    footer = Rect(content.x, safe.y, std::max(0, safe.x - content.x), safe.height);
    separatorX1 = footer.x + footer.width - 1;
    separatorY1 = footer.y;
    separatorX2 = separatorX1;
    separatorY2 = footer.y + footer.height - 1;
  } else {
    footer =
        Rect(safe.x + safe.width, safe.y, std::max(0, content.x + content.width - safe.x - safe.width), safe.height);
    separatorX1 = footer.x;
    separatorY1 = footer.y;
    separatorX2 = separatorX1;
    separatorY2 = footer.y + footer.height - 1;
  }
  if (footer.width <= 0 || footer.height <= 0) return;

  // Keep grayscale image planes from overwriting the monochrome hints drawn in the base pass.
  if (renderer.getRenderMode() != GfxRenderer::BW && !renderer.grayPlanesAreAbsolute()) {
    renderer.fillRect(footer.x, footer.y, footer.width, footer.height, true);
    return;
  }

  renderer.drawLine(separatorX1, separatorY1, separatorX2, separatorY2, 1, true);

  const char* labels[] = {btn1, btn2, btn3, btn4};
  const bool vertical = footer.height > footer.width;
  const int cellExtent = vertical ? footer.height : footer.width;
  const int cellSize = cellExtent / 4;
  for (int i = 0; i < 4; ++i) {
    if (labels[i] == nullptr || labels[i][0] == '\0') continue;
    const int start = i * cellSize;
    const int extent = i == 3 ? cellExtent - start : cellSize;
    if (vertical) {
      const int lineHeight = renderer.getLineHeight(kHomeHintFont);
      const std::string label = renderer.truncatedText(kHomeHintFont, labels[i], std::max(0, footer.width - 4));
      const int textWidth = renderer.getTextWidth(kHomeHintFont, label.c_str());
      const int x = footer.x + (footer.width - textWidth) / 2;
      const int y = footer.y + start + (extent - lineHeight) / 2;
      renderer.drawText(kHomeHintFont, x, y, label.c_str());
    } else {
      const int x = footer.x + start;
      const int textY = footer.y + (footer.height - renderer.getLineHeight(kHomeHintFont)) / 2;
      drawHintLabel(renderer, kHomeHintFont, labels[i], x, extent, textY, renderer.getLineHeight(kHomeHintFont));
    }
  }
}

bool MinimalTheme::redrawMenuSelection(GfxRenderer& renderer, const Rect rect, const int buttonCount,
                                       const int previousIndex, const int selectedIndex,
                                       const std::function<std::string(int index)>& buttonLabel) const {
  if (previousIndex == selectedIndex) return true;
  const int rowStep = getMenuRowHeight(renderer) + MinimalMetrics::values.menuSpacing;
  const int pageItems = std::max(1, rect.height / rowStep);
  const int previousPage = std::max(0, previousIndex) / pageItems;
  const int selectedPage = std::max(0, selectedIndex) / pageItems;
  if (previousPage != selectedPage) return false;

  const int pageStartIndex = selectedPage * pageItems;
  if (previousIndex >= pageStartIndex && previousIndex < buttonCount) {
    const std::string label = buttonLabel(previousIndex);
    drawButtonMenuRowWithStyle(renderer, rect, previousIndex, pageStartIndex, false, label.c_str(), menuAlignment(),
                               home_menu::Appearance::TEXT_CHIPS);
  }
  if (selectedIndex >= pageStartIndex && selectedIndex < buttonCount) {
    const std::string label = buttonLabel(selectedIndex);
    drawButtonMenuRowWithStyle(renderer, rect, selectedIndex, pageStartIndex, true, label.c_str(), menuAlignment(),
                               home_menu::Appearance::TEXT_CHIPS);
  }
  return true;
}
