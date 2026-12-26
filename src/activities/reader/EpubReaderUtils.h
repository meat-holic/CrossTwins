#pragma once

#include <CrossPointSettings.h>
#include <Epub.h>
#include <Epub/Page.h>
#include <Epub/PageLink.h>
#include <GfxRenderer.h>
#include <Logging.h>

#include <algorithm>
#include <optional>
#include <vector>

#include "ProgressFile.h"

namespace EpubReaderUtils {

// Persists reader progress for an EPUB to its cache directory. Returns true on success.
inline bool saveProgress(const Epub& epub, int spineIndex, int pageNumber, int pageCount,
                         std::optional<uint32_t> visibleTextOffset = std::nullopt) {
  if (spineIndex < 0 || spineIndex > 0xFFFF || pageNumber < 0 || pageNumber > 0xFFFF || pageCount < 0 ||
      pageCount > 0xFFFF) {
    LOG_ERR("ERS", "Progress values out of range: spine=%d page=%d count=%d", spineIndex, pageNumber, pageCount);
    return false;
  }
  uint8_t data[10];
  data[0] = spineIndex & 0xFF;
  data[1] = (spineIndex >> 8) & 0xFF;
  data[2] = pageNumber & 0xFF;
  data[3] = (pageNumber >> 8) & 0xFF;
  data[4] = pageCount & 0xFF;
  data[5] = (pageCount >> 8) & 0xFF;
  size_t dataSize = 6;
  if (visibleTextOffset.has_value()) {
    data[6] = *visibleTextOffset & 0xFF;
    data[7] = (*visibleTextOffset >> 8) & 0xFF;
    data[8] = (*visibleTextOffset >> 16) & 0xFF;
    data[9] = (*visibleTextOffset >> 24) & 0xFF;
    dataSize = sizeof(data);
  }
  if (!ProgressFile::writeAtomic(epub.getCachePath(), data, dataSize)) {
    return false;
  }
  LOG_DBG("ERS", "Progress saved: spine=%d offset=%u page=%d", spineIndex, visibleTextOffset.value_or(0), pageNumber);
  return true;
}

inline void renderClipPage(GfxRenderer& renderer, const Page& page, const int fontId, const int x, const int y,
                           const int bodyLeft, const int bodyTop, const int bodyWidth, const int bodyHeight) {
  if (!SETTINGS.readingGuidelinesEnabled) {
    page.render(renderer, fontId, x, y);
    return;
  }
  PageRenderAssistance assistance;
  assistance.guidelinesEnabled = true;
  assistance.guidelinePattern = SETTINGS.readingGuidelinePattern;
  assistance.guidelinePosition = SETTINGS.readingGuidelinePosition;
  assistance.bodyX = bodyLeft;
  assistance.bodyY = bodyTop;
  assistance.bodyWidth = bodyWidth;
  assistance.bodyHeight = bodyHeight;
  page.renderWithAssistance(renderer, fontId, x, y, assistance);
}

inline void renderPage(GfxRenderer& renderer, const Page& page, const int fontId, const int x, const int y) {
  if (!SETTINGS.readingGuidelinesEnabled) {
    page.render(renderer, fontId, x, y);
    return;
  }
  int top, right, bottom, left;
  renderer.getOrientedViewableTRBL(&top, &right, &bottom, &left);
  const int bodyWidth = renderer.getScreenWidth() - left - right - 2 * SETTINGS.screenMargin;
  const int bodyHeight = renderer.getScreenHeight() - bottom - y;
  renderClipPage(renderer, page, fontId, x, y, x, y, bodyWidth, bodyHeight);
}

inline const PageLink* linkAtPoint(const std::vector<PageLink>& links, const int x, const int y, const int marginLeft,
                                   const int marginTop) {
  // Finger slop, plus a floor on the target width: a note marker is often a single superscript
  // digit only a few pixels wide. The box is never grown vertically beyond its own line, so
  // taps on the lines above and below still reach the page-turn zones.
  constexpr int TOUCH_SLOP = 6;
  constexpr int MIN_TOUCH_WIDTH = 28;
  const int pageX = x - marginLeft;
  const int pageY = y - marginTop;
  const auto it = std::find_if(links.begin(), links.end(), [pageX, pageY](const PageLink& link) {
    return link.contains(pageX, pageY, TOUCH_SLOP, MIN_TOUCH_WIDTH);
  });
  return it != links.end() ? &*it : nullptr;
}

}  // namespace EpubReaderUtils
