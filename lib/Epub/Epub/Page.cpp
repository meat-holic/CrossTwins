#include "Page.h"

#include <GfxRenderer.h>
#include <GuidelinePattern.h>
#include <Logging.h>
#include <Memory.h>
#include <Serialization.h>
#include <Utf8.h>

namespace {

template <typename Predicate>
void renderFilteredPageElements(const std::vector<std::unique_ptr<PageElement>>& elements, GfxRenderer& renderer,
                                const int fontId, const int xOffset, const int yOffset, Predicate&& predicate) {
  for (const auto& element : elements) {
    if (predicate(*element)) {
      element->render(renderer, fontId, xOffset, yOffset);
    }
  }
}

bool isBorderBox(const PageElement& element) { return element.getTag() == TAG_PageBorderBox; }

void renderBoxBackgrounds(const std::vector<std::unique_ptr<PageElement>>& elements, GfxRenderer& renderer,
                          const int xOffset, const int yOffset) {
  for (const auto& element : elements) {
    if (isBorderBox(*element)) {
      static_cast<const PageBorderBox&>(*element).renderBackground(renderer, xOffset, yOffset);
    }
  }
}

// Draws one border edge as a strip along a box side.
void drawBorderEdge(const GfxRenderer& renderer, const int x, const int y, const int length, const CssBorderSide& side,
                    const bool horizontal) {
  const int thickness = side.width;
  const auto strip = [&](const int offset, const int along, const int span, const int depth) {
    if (horizontal) {
      renderer.fillRect(x + along, y + offset, span, depth, true);
    } else {
      renderer.fillRect(x + offset, y + along, depth, span, true);
    }
  };
  switch (side.style) {
    case CssBorderStyle::Double:
      if (thickness >= 3) {
        const int line = std::max(1, thickness / 3);
        strip(0, 0, length, line);
        strip(thickness - line, 0, length, line);
        return;
      }
      break;
    case CssBorderStyle::Dotted:
    case CssBorderStyle::Dashed: {
      const int dash = side.style == CssBorderStyle::Dotted ? thickness : std::max(3, thickness * 3);
      const int gap = side.style == CssBorderStyle::Dotted ? std::max(2, thickness) : std::max(2, thickness * 2);
      for (int along = 0; along < length; along += dash + gap)
        strip(0, along, std::min(dash, length - along), thickness);
      return;
    }
    default:
      break;
  }
  strip(0, 0, length, thickness);
}

}  // namespace

void PageLine::render(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset) {
  block->render(renderer, fontId, xPos + xOffset, yPos + yOffset);
}

void PageLine::renderInverted(const GfxRenderer& renderer, const int fontId, const int xOffset,
                              const int yOffset) const {
  block->render(renderer, fontId, xPos + xOffset, yPos + yOffset, false);
}

bool PageLine::serialize(HalFile& file) {
  serialization::writePod(file, xPos);
  serialization::writePod(file, yPos);

  // serialize TextBlock pointed to by PageLine
  return block->serialize(file);
}

std::unique_ptr<PageLine> PageLine::deserialize(HalFile& file) {
  int16_t xPos;
  int16_t yPos;
  serialization::readPod(file, xPos);
  serialization::readPod(file, yPos);

  auto tb = TextBlock::deserialize(file);
  if (!tb) {
    LOG_ERR("PGE", "Deserialization failed: null TextBlock");
    return nullptr;
  }

  auto line = makeUniqueNoThrow<PageLine>(std::move(tb), xPos, yPos);
  if (!line) {
    LOG_ERR("PGE", "Deserialization failed: could not allocate PageLine");
    return nullptr;
  }
  return line;
}

void PageImage::render(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset) {
  // Images don't use fontId or text rendering
  imageBlock->render(renderer, xPos + xOffset, yPos + yOffset);
}

void PageImage::renderPlaceholder(GfxRenderer& renderer, const int xOffset, const int yOffset) const {
  imageBlock->renderPlaceholder(renderer, xPos + xOffset, yPos + yOffset);
}

bool PageImage::serialize(HalFile& file) {
  serialization::writePod(file, xPos);
  serialization::writePod(file, yPos);

  // serialize ImageBlock
  return imageBlock->serialize(file);
}

std::unique_ptr<PageImage> PageImage::deserialize(HalFile& file) {
  int16_t xPos;
  int16_t yPos;
  serialization::readPod(file, xPos);
  serialization::readPod(file, yPos);

  auto ib = ImageBlock::deserialize(file);
  if (!ib) {
    LOG_ERR("PGE", "Deserialization failed: null ImageBlock");
    return nullptr;
  }
  auto image = makeUniqueNoThrow<PageImage>(std::move(ib), xPos, yPos);
  if (!image) {
    LOG_ERR("PGE", "Deserialization failed: could not allocate PageImage");
    return nullptr;
  }
  return image;
}

void PageHorizontalRule::render(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset) {
  (void)fontId;
  if (width == 0 || thickness == 0) {
    return;
  }

  renderer.drawLine(xPos + xOffset, yPos + yOffset, xPos + xOffset + width - 1, yPos + yOffset, thickness, true);
}

bool PageHorizontalRule::serialize(HalFile& file) {
  serialization::writePod(file, xPos);
  serialization::writePod(file, yPos);
  serialization::writePod(file, width);
  serialization::writePod(file, thickness);
  return true;
}

std::unique_ptr<PageHorizontalRule> PageHorizontalRule::deserialize(HalFile& file) {
  int16_t xPos = 0;
  int16_t yPos = 0;
  uint16_t width = 0;
  uint8_t thickness = 0;
  serialization::readPod(file, xPos);
  serialization::readPod(file, yPos);
  serialization::readPod(file, width);
  serialization::readPod(file, thickness);

  if (width == 0 || thickness == 0) {
    LOG_ERR("PGE", "Deserialization failed: invalid horizontal rule metadata (width=%u thickness=%u)", width,
            thickness);
    return nullptr;
  }

  auto rule = makeUniqueNoThrow<PageHorizontalRule>(width, thickness, xPos, yPos);
  if (!rule) {
    LOG_ERR("PGE", "Deserialization failed: could not allocate PageHorizontalRule");
    return nullptr;
  }
  return rule;
}

PageDropCap::PageDropCap(const int32_t fontId, const uint16_t scale256, const EpdFontFamily::Style style,
                         const char* utf8, const int16_t xPos, const int16_t yPos)
    : PageElement(xPos, yPos), fontId(fontId), scale256(scale256), style(style) {
  strncpy(text, utf8, MAX_TEXT_BYTES);
}

void PageDropCap::render(GfxRenderer& renderer, const int sectionFontId, const int xOffset, const int yOffset) {
  // A sized variant that can no longer be loaded draws from the section font instead.
  const int drawFontId = renderer.ensureFontLoaded(fontId) ? fontId : sectionFontId;
  int x = xPos + xOffset;
  const auto* cursor = reinterpret_cast<const unsigned char*>(text);
  while (const uint32_t cp = utf8NextCodepoint(&cursor)) {
    x += renderer.drawScaledCodepoint(drawFontId, cp, style, x, yPos + yOffset, scale256);
  }
}

void PageDropCap::inkBounds(const GfxRenderer& renderer, const int sectionFontId, const int yOffset, int& top,
                            int& bottom) const {
  const int drawFontId = renderer.ensureFontLoaded(fontId) ? fontId : sectionFontId;
  const int baseline = yPos + yOffset;
  top = baseline;
  bottom = baseline;
  bool hasUnmeasuredGlyph = false;
  const auto* cursor = reinterpret_cast<const unsigned char*>(text);
  while (const uint32_t cp = utf8NextCodepoint(&cursor)) {
    int32_t advanceFP = 0;
    int glyphTop = 0;
    int glyphHeight = 0;
    if (!renderer.getCodepointMetrics(drawFontId, cp, style, advanceFP, glyphTop, glyphHeight)) {
      hasUnmeasuredGlyph = true;
      continue;
    }
    const int scaledTop = glyphTop * scale256 / 256;
    const int scaledHeight = (glyphHeight * scale256 + 255) / 256;
    top = std::min(top, baseline - scaledTop - 1);
    bottom = std::max(bottom, baseline - scaledTop + scaledHeight + 1);
  }

  if (hasUnmeasuredGlyph || top == baseline) {
    const int ascent = renderer.getFontAscenderSize(drawFontId);
    const int scaledAscent = (ascent * scale256 + 255) / 256;
    top = std::min(top, baseline - scaledAscent - 1);
    bottom = std::max(bottom, baseline + 1);
  }
}

void PageDropCap::horizontalInkBounds(const GfxRenderer& renderer, const int sectionFontId, const int xOffset,
                                      int& left, int& right) const {
  const int drawFontId = renderer.ensureFontLoaded(fontId) ? fontId : sectionFontId;
  int penX = xPos + xOffset;
  left = penX;
  right = penX;
  bool hasGlyph = false;
  const auto* cursor = reinterpret_cast<const unsigned char*>(text);
  while (const uint32_t cp = utf8NextCodepoint(&cursor)) {
    int32_t advanceFP = 0;
    int glyphTop = 0;
    int glyphHeight = 0;
    int glyphLeft = 0;
    int glyphWidth = 0;
    if (!renderer.getCodepointMetrics(drawFontId, cp, style, advanceFP, glyphTop, glyphHeight, glyphLeft, glyphWidth)) {
      continue;
    }

    if (glyphWidth > 0 && glyphHeight > 0) {
      const int scaledLeft = penX + glyphLeft * scale256 / 256;
      const int scaledRight = scaledLeft + (glyphWidth * scale256 + 255) / 256;
      if (!hasGlyph) {
        left = scaledLeft;
        right = scaledRight;
        hasGlyph = true;
      } else {
        left = std::min(left, scaledLeft);
        right = std::max(right, scaledRight);
      }
    }
    penX += fp4::toPixel(advanceFP * scale256 / 256);
  }
}

bool PageDropCap::serialize(HalFile& file) {
  serialization::writePod(file, xPos);
  serialization::writePod(file, yPos);
  serialization::writePod(file, fontId);
  serialization::writePod(file, scale256);
  serialization::writePod(file, static_cast<uint8_t>(style));
  const auto length = static_cast<uint8_t>(strnlen(text, MAX_TEXT_BYTES));
  serialization::writePod(file, length);
  return file.write(text, length) == length;
}

std::unique_ptr<PageDropCap> PageDropCap::deserialize(HalFile& file) {
  int16_t xPos = 0;
  int16_t yPos = 0;
  int32_t fontId = 0;
  uint16_t scale256 = 0;
  uint8_t style = 0;
  uint8_t length = 0;
  serialization::readPod(file, xPos);
  serialization::readPod(file, yPos);
  serialization::readPod(file, fontId);
  serialization::readPod(file, scale256);
  serialization::readPod(file, style);
  serialization::readPod(file, length);
  char text[MAX_TEXT_BYTES + 1] = {};
  if (length == 0 || length > MAX_TEXT_BYTES || scale256 == 0 || file.read(text, length) != length) {
    LOG_ERR("PGE", "Deserialization failed: invalid drop cap");
    return nullptr;
  }
  auto dropCap =
      makeUniqueNoThrow<PageDropCap>(fontId, scale256, static_cast<EpdFontFamily::Style>(style), text, xPos, yPos);
  if (!dropCap) LOG_ERR("PGE", "Deserialization failed: could not allocate PageDropCap");
  return dropCap;
}

void PageBorderBox::renderBackground(GfxRenderer& renderer, const int xOffset, const int yOffset) const {
  // The B/W base already contains the fill when grayscale is an overlay.
  if (shaded && (renderer.getRenderMode() == GfxRenderer::BW || renderer.grayPlanesAreAbsolute())) {
    renderer.fillRectDither(xPos + xOffset, yPos + yOffset, width, height, Color::LightGray);
  }
}

void PageBorderBox::render(GfxRenderer& renderer, const int, const int xOffset, const int yOffset) {
  const int x = xPos + xOffset;
  const int y = yPos + yOffset;
  const CssBorderSide& top = sides[0];
  const CssBorderSide& right = sides[1];
  const CssBorderSide& bottom = sides[2];
  const CssBorderSide& left = sides[3];
  if (top.visible()) drawBorderEdge(renderer, x, y, width, top, true);
  if (bottom.visible()) drawBorderEdge(renderer, x, y + height - bottom.width, width, bottom, true);
  if (left.visible()) drawBorderEdge(renderer, x, y, height, left, false);
  if (right.visible()) drawBorderEdge(renderer, x + width - right.width, y, height, right, false);
}

bool PageBorderBox::serialize(HalFile& file) {
  serialization::writePod(file, xPos);
  serialization::writePod(file, yPos);
  serialization::writePod(file, width);
  serialization::writePod(file, height);
  for (const CssBorderSide& side : sides) {
    serialization::writePod(file, side.width);
    serialization::writePod(file, static_cast<uint8_t>(side.style));
  }
  serialization::writePod(file, shaded);
  return true;
}

std::unique_ptr<PageBorderBox> PageBorderBox::deserialize(HalFile& file) {
  int16_t xPos = 0;
  int16_t yPos = 0;
  uint16_t width = 0;
  uint16_t height = 0;
  CssBorderSide sides[4];
  bool shaded = false;
  serialization::readPod(file, xPos);
  serialization::readPod(file, yPos);
  serialization::readPod(file, width);
  serialization::readPod(file, height);
  for (CssBorderSide& side : sides) {
    uint8_t style = 0;
    serialization::readPod(file, side.width);
    serialization::readPod(file, style);
    if (style > static_cast<uint8_t>(CssBorderStyle::Dashed)) {
      LOG_ERR("PGE", "Deserialization failed: invalid border style %u", style);
      return nullptr;
    }
    side.style = static_cast<CssBorderStyle>(style);
  }
  serialization::readPod(file, shaded);
  if (width == 0 || height == 0) {
    LOG_ERR("PGE", "Deserialization failed: empty border box");
    return nullptr;
  }
  auto box = makeUniqueNoThrow<PageBorderBox>(width, height, sides, shaded, xPos, yPos);
  if (!box) LOG_ERR("PGE", "Deserialization failed: could not allocate PageBorderBox");
  return box;
}

// Backgrounds precede every border, including borders inside shaded containers.
void Page::render(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset) const {
  renderBoxBackgrounds(elements, renderer, xOffset, yOffset);
  renderFilteredPageElements(elements, renderer, fontId, xOffset, yOffset, isBorderBox);
  renderFilteredPageElements(elements, renderer, fontId, xOffset, yOffset,
                             [](const PageElement& element) { return !isBorderBox(element); });
}

bool Page::conservativeContentBottom(const GfxRenderer& renderer, const int fontId, const float lineCompression,
                                     int& contentBottom) const {
  if (elements.empty()) return false;

  // Mixed-font pages use the base origin, independent of the variant LRU state.
  const auto& loadedFonts = renderer.getFontMap();
  int bottom = 0;
  for (const auto& element : elements) {
    int elementBottom = 0;
    switch (element->getTag()) {
      case TAG_PageLine: {
        const auto& line = static_cast<const PageLine&>(*element);
        const TextBlock* block = line.getBlock();
        if (!block || !block->valid()) return false;

        const int lineFontId = block->blockFontId(fontId);
        if (lineFontId != fontId || loadedFonts.count(lineFontId) == 0) return false;
        const int spacedHeight = renderer.getLineHeight(lineFontId, lineCompression);
        const int naturalHeight = renderer.getLineHeight(lineFontId);
        if (spacedHeight <= 0 || naturalHeight <= 0) return false;

        const int blockAscender = renderer.getFontAscenderSize(lineFontId);
        if (blockAscender <= 0) return false;
        int lineAscent = blockAscender;
        for (uint16_t i = 0; i < block->wordCount(); ++i) {
          const int wordFontId = block->wordFontId(i, fontId);
          if (wordFontId != fontId || loadedFonts.count(wordFontId) == 0) return false;
          const int wordAscender = renderer.getFontAscenderSize(wordFontId);
          if (wordAscender <= 0) return false;
          lineAscent = std::max(lineAscent, wordAscender);
        }

        const int rubyShift = block->getRubyShift(blockAscender);
        const int lineContentHeight =
            spacedHeight + lineAscent - blockAscender + rubyShift + std::max(0, naturalHeight - spacedHeight);
        if (lineContentHeight <= 0) return false;
        elementBottom = line.yPos + lineContentHeight;

        for (uint16_t i = 0; i < block->wordCount(); ++i) {
          if ((block->wordStyle(i) & EpdFontFamily::UNDERLINE) == 0) continue;
          const int wordFontId = block->wordFontId(i, fontId);
          const int wordAscent = renderer.getFontAscenderSize(wordFontId);
          int wordY = line.yPos + rubyShift + lineAscent - wordAscent;
          const auto style = block->wordStyle(i);
          if ((style & EpdFontFamily::SUP) != 0) {
            wordY -= lineAscent * 2 / 5;
          } else if ((style & EpdFontFamily::SUB) != 0) {
            wordY += lineAscent / 4;
          }
          elementBottom = std::max(elementBottom, wordY + wordAscent + 3);
        }
        break;
      }
      case TAG_PageImage: {
        const auto& image = static_cast<const PageImage&>(*element).getImageBlock();
        if (image.getHeight() <= 0) return false;
        elementBottom = element->yPos + image.getHeight();
        break;
      }
      case TAG_PageHorizontalRule:
        elementBottom = static_cast<const PageHorizontalRule&>(*element).bottomY(0);
        break;
      case TAG_PageDropCap:
        // Drop cap bounds require glyph metrics; leave the page at its layout origin.
        return false;
      case TAG_PageBorderBox:
        elementBottom = static_cast<const PageBorderBox&>(*element).bottomY();
        break;
      default:
        return false;
    }
    bottom = std::max(bottom, elementBottom);
  }

  contentBottom = bottom;
  return true;
}

namespace {

void pageLineInkBounds(const PageLine& line, const GfxRenderer& renderer, const int fontId, const int yOffset,
                       const PageRenderAssistance& assistance, const size_t lineIndex, int& top, int& bottom) {
  if (assistance.lineInkBounds && lineIndex < assistance.lineInkBoundsCount) {
    top = assistance.lineInkBounds[lineIndex].top;
    bottom = assistance.lineInkBounds[lineIndex].bottom;
    return;
  }
  line.getBlock()->inkBounds(renderer, fontId, line.yPos + yOffset, top, bottom);
}

bool lineHasOverlayObstacle(const std::vector<std::unique_ptr<PageElement>>& elements, const PageLine& line,
                            const int xOffset, const int yOffset, const int top, const int bottom, const int bodyX,
                            const int bodyWidth) {
  const int bodyRight = bodyX + bodyWidth;
  for (const auto& element : elements) {
    if (element.get() == &line) continue;
    if (element->getTag() == TAG_PageImage) {
      const auto& image = static_cast<const PageImage&>(*element);
      const int left = element->xPos + xOffset;
      const int right = left + image.getImageBlock().getWidth();
      const int imageTop = element->yPos + yOffset;
      const int imageBottom = imageTop + image.getImageBlock().getHeight();
      if (left < bodyRight && right > bodyX && imageTop < bottom && imageBottom > top) return true;
    }
  }
  return false;
}

bool isEligibleBodyLine(const std::vector<std::unique_ptr<PageElement>>& elements, const PageLine& line,
                        const GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset,
                        const PageRenderAssistance& assistance, const size_t lineIndex) {
  const TextBlock& block = *line.getBlock();
  if (!block.valid() || block.isHeading() || !block.hasVisibleText() || assistance.bodyWidth <= 0 ||
      assistance.bodyHeight <= 0) {
    return false;
  }

  int top = 0;
  int bottom = 0;
  pageLineInkBounds(line, renderer, fontId, yOffset, assistance, lineIndex, top, bottom);
  const int bodyTop = std::clamp(assistance.bodyY, 0, renderer.getScreenHeight());
  const int bodyBottom = std::clamp(assistance.bodyY + assistance.bodyHeight, bodyTop, renderer.getScreenHeight());
  if (bottom <= top) return false;
  const int visibleTop = std::max(top, bodyTop);
  const int visibleBottom = std::min(bottom, bodyBottom);
  if (visibleBottom <= visibleTop) return false;
  return !lineHasOverlayObstacle(elements, line, xOffset, yOffset, visibleTop, visibleBottom, assistance.bodyX,
                                 assistance.bodyWidth);
}

bool isTrackableBodyLine(const std::vector<std::unique_ptr<PageElement>>& elements, const PageLine& line,
                         const GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset,
                         const PageRenderAssistance& assistance, size_t lineIndex);

const PageLine* bodyLineAt(const std::vector<std::unique_ptr<PageElement>>& elements, const GfxRenderer& renderer,
                           const int fontId, const int xOffset, const int yOffset,
                           const PageRenderAssistance& assistance, const int index, size_t* lineIndexOut = nullptr) {
  if (index < 0) return nullptr;
  int current = 0;
  size_t lineIndex = 0;
  for (const auto& element : elements) {
    if (element->getTag() != TAG_PageLine) continue;
    const auto& line = static_cast<const PageLine&>(*element);
    const size_t currentLineIndex = lineIndex++;
    if (!isTrackableBodyLine(elements, line, renderer, fontId, xOffset, yOffset, assistance, currentLineIndex))
      continue;
    if (current++ == index) {
      if (lineIndexOut) *lineIndexOut = currentLineIndex;
      return &line;
    }
  }
  return nullptr;
}

void drawGuidelinePatternAvoidingDropCaps(const std::vector<std::unique_ptr<PageElement>>& elements,
                                          const GfxRenderer& renderer, const int fontId, const int xOffset,
                                          const int yOffset, const int x, const int y, const int width,
                                          const uint8_t pattern) {
  if (width <= 0) return;
  const int lineThickness = pattern == 1 ? 2 : 1;
  int cursor = 0;
  while (cursor < width) {
    int nearestObstacle = width;
    int coveringObstacleEnd = cursor;
    for (const auto& element : elements) {
      if (element->getTag() != TAG_PageDropCap) continue;
      const auto& dropCap = static_cast<const PageDropCap&>(*element);
      int dropTop = 0;
      int dropBottom = 0;
      dropCap.inkBounds(renderer, fontId, yOffset, dropTop, dropBottom);
      if (dropTop >= y + lineThickness || dropBottom <= y) continue;

      int dropLeft = 0;
      int dropRight = 0;
      dropCap.horizontalInkBounds(renderer, fontId, xOffset, dropLeft, dropRight);
      dropLeft = std::max(0, dropLeft - 1 - x);
      dropRight = std::min(width, dropRight + 1 - x);
      if (dropLeft <= cursor && dropRight > cursor) {
        coveringObstacleEnd = std::max(coveringObstacleEnd, dropRight);
      } else if (dropLeft > cursor) {
        nearestObstacle = std::min(nearestObstacle, dropLeft);
      }
    }

    if (coveringObstacleEnd > cursor) {
      cursor = std::min(width, coveringObstacleEnd);
      continue;
    }

    const int visibleEnd = std::min(width, nearestObstacle);
    forEachGuidelineSegmentRange(width, pattern, cursor, visibleEnd,
                                 [&](const int offset, const int length, const int thickness) {
                                   renderer.fillRect(x + offset, y, length, thickness, true);
                                 });
    cursor = visibleEnd;
  }
}

bool guidelineYForLine(const std::vector<std::unique_ptr<PageElement>>& elements, const PageLine& line,
                       const GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset,
                       const PageRenderAssistance& assistance, const size_t lineIndex, int& guidelineY) {
  constexpr int MAX_GUIDELINE_GAP = 8;
  int inkTop = 0;
  int inkBottom = 0;
  pageLineInkBounds(line, renderer, fontId, yOffset, assistance, lineIndex, inkTop, inkBottom);
  const int bodyBottom = std::clamp(assistance.bodyY + assistance.bodyHeight, 0, renderer.getScreenHeight());
  int safeBottom = std::min(bodyBottom, inkBottom + MAX_GUIDELINE_GAP);
  int gapStart = inkBottom + 1;
  const int screenWidth = renderer.getScreenWidth();
  const int guidelineLeft = std::clamp(assistance.bodyX - 1, 0, screenWidth);
  const int guidelineRight = std::clamp(assistance.bodyX + assistance.bodyWidth + 1, guidelineLeft, screenWidth);

  size_t otherLineIndex = 0;
  for (const auto& element : elements) {
    if (element->getTag() == TAG_PageLine) {
      const size_t currentLineIndex = otherLineIndex++;
      if (element.get() == &line) continue;
      int obstacleTop = 0;
      int obstacleBottom = 0;
      const auto& other = static_cast<const PageLine&>(*element);
      pageLineInkBounds(other, renderer, fontId, yOffset, assistance, currentLineIndex, obstacleTop, obstacleBottom);
      if (obstacleBottom <= gapStart) continue;
      if (obstacleTop < gapStart) {
        gapStart = obstacleBottom;
      } else {
        safeBottom = std::min(safeBottom, obstacleTop);
      }
      continue;
    }
    int obstacleTop = 0;
    int obstacleBottom = 0;
    if (element->getTag() == TAG_PageImage) {
      const auto& image = static_cast<const PageImage&>(*element);
      const int left = element->xPos + xOffset;
      const int right = left + image.getImageBlock().getWidth();
      if (left >= guidelineRight || right <= guidelineLeft) continue;
      obstacleTop = element->yPos + yOffset;
      obstacleBottom = obstacleTop + image.getImageBlock().getHeight();
    } else if (element->getTag() == TAG_PageHorizontalRule) {
      const auto& rule = static_cast<const PageHorizontalRule&>(*element);
      obstacleTop = element->yPos + yOffset;
      obstacleBottom = rule.bottomY(yOffset);
    } else {
      continue;
    }

    if (obstacleBottom <= gapStart) continue;
    if (obstacleTop < gapStart) {
      gapStart = obstacleBottom;
    } else {
      safeBottom = std::min(safeBottom, obstacleTop);
    }
  }

  const int thickness = assistance.guidelinePattern == 1 ? 2 : 1;
  const int available = safeBottom - gapStart;
  if (available < thickness) return false;

  const int centeredY = gapStart + (available - thickness) / 2;
  const int requestedOffset = std::clamp<int>(assistance.guidelinePosition, 1, 5) - 3;
  guidelineY = std::clamp(centeredY + requestedOffset, gapStart, safeBottom - thickness);
  return true;
}

bool trackingBandForLine(const std::vector<std::unique_ptr<PageElement>>& elements, const PageLine& line,
                         const GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset,
                         const PageRenderAssistance& assistance, const size_t lineIndex, int& bandTop,
                         int& bandBottom) {
  int inkTop = 0;
  int inkBottom = 0;
  pageLineInkBounds(line, renderer, fontId, yOffset, assistance, lineIndex, inkTop, inkBottom);
  const int bodyTop = std::clamp(assistance.bodyY, 0, renderer.getScreenHeight());
  const int bodyBottom = std::clamp(assistance.bodyY + assistance.bodyHeight, bodyTop, renderer.getScreenHeight());
  bandTop = std::max(bodyTop, inkTop - 1);
  bandBottom = std::min(bodyBottom, inkBottom + 1);

  size_t otherLineIndex = 0;
  for (const auto& element : elements) {
    if (element->getTag() == TAG_PageLine) {
      const size_t currentLineIndex = otherLineIndex++;
      if (element.get() == &line) continue;
      int obstacleTop = 0;
      int obstacleBottom = 0;
      const auto& other = static_cast<const PageLine&>(*element);
      pageLineInkBounds(other, renderer, fontId, yOffset, assistance, currentLineIndex, obstacleTop, obstacleBottom);
      if (obstacleTop < inkBottom && obstacleBottom > inkTop) return false;
      if (obstacleBottom <= inkTop) bandTop = std::max(bandTop, obstacleBottom);
      if (obstacleTop >= inkBottom) bandBottom = std::min(bandBottom, obstacleTop);
      continue;
    }
    int obstacleTop = 0;
    int obstacleBottom = 0;
    if (element->getTag() == TAG_PageImage) {
      const auto& image = static_cast<const PageImage&>(*element);
      const int left = element->xPos + xOffset;
      const int right = left + image.getImageBlock().getWidth();
      if (left >= assistance.bodyX + assistance.bodyWidth || right <= assistance.bodyX) continue;
      obstacleTop = element->yPos + yOffset;
      obstacleBottom = obstacleTop + image.getImageBlock().getHeight();
      if (obstacleTop < bandBottom && obstacleBottom > bandTop) return false;
    } else if (element->getTag() == TAG_PageDropCap) {
      const auto& dropCap = static_cast<const PageDropCap&>(*element);
      int obstacleLeft = 0;
      int obstacleRight = 0;
      dropCap.inkBounds(renderer, fontId, yOffset, obstacleTop, obstacleBottom);
      dropCap.horizontalInkBounds(renderer, fontId, xOffset, obstacleLeft, obstacleRight);
      if (obstacleLeft < assistance.bodyX + assistance.bodyWidth && obstacleRight > assistance.bodyX &&
          obstacleTop < bandBottom && obstacleBottom > bandTop) {
        return false;
      }
    } else if (element->getTag() == TAG_PageHorizontalRule) {
      const auto& rule = static_cast<const PageHorizontalRule&>(*element);
      if (rule.intersectsY(bandTop, bandBottom, yOffset)) return false;
    }
  }

  if (bandBottom <= bandTop || lineHasOverlayObstacle(elements, line, xOffset, yOffset, bandTop, bandBottom,
                                                      assistance.bodyX, assistance.bodyWidth)) {
    return false;
  }
  return true;
}

bool isTrackableBodyLine(const std::vector<std::unique_ptr<PageElement>>& elements, const PageLine& line,
                         const GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset,
                         const PageRenderAssistance& assistance, const size_t lineIndex) {
  if (!isEligibleBodyLine(elements, line, renderer, fontId, xOffset, yOffset, assistance, lineIndex)) return false;
  int bandTop = 0;
  int bandBottom = 0;
  return trackingBandForLine(elements, line, renderer, fontId, xOffset, yOffset, assistance, lineIndex, bandTop,
                             bandBottom);
}

}  // namespace

size_t Page::lineCount() const {
  return static_cast<size_t>(std::count_if(elements.begin(), elements.end(),
                                           [](const auto& element) { return element->getTag() == TAG_PageLine; }));
}

void Page::fillLineInkBounds(const GfxRenderer& renderer, const int fontId, const int yOffset,
                             PageLineInkBounds* bounds, const size_t capacity) const {
  if (!bounds) return;
  size_t lineIndex = 0;
  for (const auto& element : elements) {
    if (element->getTag() != TAG_PageLine) continue;
    if (lineIndex >= capacity) return;
    int top = 0;
    int bottom = 0;
    const auto& line = static_cast<const PageLine&>(*element);
    line.getBlock()->inkBounds(renderer, fontId, line.yPos + yOffset, top, bottom);
    bounds[lineIndex++] = {top, bottom};
  }
}

void Page::prepareGuidelinePositions(const GfxRenderer& renderer, const int fontId, const int xOffset,
                                     const int yOffset, PageRenderAssistance& assistance,
                                     PageLineInkBounds* bounds) const {
  if (!assistance.guidelinesEnabled || !bounds || bounds != assistance.lineInkBounds ||
      assistance.lineInkBoundsCount != lineCount())
    return;

  assistance.guidelinePattern = std::min<uint8_t>(assistance.guidelinePattern, 5);
  size_t lineIndex = 0;
  for (const auto& element : elements) {
    if (element->getTag() != TAG_PageLine) continue;
    const auto& line = static_cast<const PageLine&>(*element);
    const size_t index = lineIndex++;
    int y = -1;
    if (isEligibleBodyLine(elements, line, renderer, fontId, xOffset, yOffset, assistance, index)) {
      guidelineYForLine(elements, line, renderer, fontId, xOffset, yOffset, assistance, index, y);
    }
    bounds[index].guidelineY = y;
  }
  assistance.guidelinePositionsPrepared = true;
}

int Page::bodyLineCount(const GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset,
                        const PageRenderAssistance& assistance) const {
  int count = 0;
  size_t lineIndex = 0;
  for (const auto& element : elements) {
    if (element->getTag() != TAG_PageLine) continue;
    const size_t currentLineIndex = lineIndex++;
    if (isTrackableBodyLine(elements, static_cast<const PageLine&>(*element), renderer, fontId, xOffset, yOffset,
                            assistance, currentLineIndex)) {
      ++count;
    }
  }
  return count;
}

void Page::renderWithAssistance(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset,
                                const PageRenderAssistance& assistance) const {
  if (!assistance.guidelinesEnabled && assistance.lineTrackingIndex < 0) {
    render(renderer, fontId, xOffset, yOffset);
    return;
  }

  renderBoxBackgrounds(elements, renderer, xOffset, yOffset);
  renderFilteredPageElements(elements, renderer, fontId, xOffset, yOffset, isBorderBox);

  size_t selectedLineIndex = 0;
  const PageLine* selected = bodyLineAt(elements, renderer, fontId, xOffset, yOffset, assistance,
                                        assistance.lineTrackingIndex, &selectedLineIndex);
  const int screenWidth = renderer.getScreenWidth();
  const int bodyLeft = std::clamp(assistance.bodyX, 0, screenWidth);
  const int bodyRight = std::clamp(assistance.bodyX + assistance.bodyWidth, bodyLeft, screenWidth);
  int selectedTop = 0;
  int selectedBottom = 0;
  const bool hasSelectedBand = selected && bodyRight > bodyLeft &&
                               trackingBandForLine(elements, *selected, renderer, fontId, xOffset, yOffset, assistance,
                                                   selectedLineIndex, selectedTop, selectedBottom);

  const int guidelineLeft = std::clamp(assistance.bodyX - 1, 0, screenWidth);
  const int guidelineRight = std::clamp(assistance.bodyX + assistance.bodyWidth + 1, guidelineLeft, screenWidth);

  for (const auto& element : elements) {
    if (isBorderBox(*element)) continue;
    if (element.get() == selected && hasSelectedBand) {
      renderer.fillRect(bodyLeft, selectedTop, bodyRight - bodyLeft, selectedBottom - selectedTop, true);
      selected->renderInverted(renderer, fontId, xOffset, yOffset);
    } else {
      element->render(renderer, fontId, xOffset, yOffset);
    }
  }

  if (!assistance.guidelinesEnabled) return;
  const uint8_t pattern = std::min<uint8_t>(assistance.guidelinePattern, 5);
  PageRenderAssistance safeAssistance = assistance;
  safeAssistance.guidelinePattern = pattern;
  size_t lineIndex = 0;
  for (const auto& element : elements) {
    if (element->getTag() != TAG_PageLine) continue;
    const auto& line = static_cast<const PageLine&>(*element);
    const size_t currentLineIndex = lineIndex++;
    int lineY = -1;
    if (assistance.guidelinePositionsPrepared) {
      lineY = assistance.lineInkBounds[currentLineIndex].guidelineY;
    } else if (isEligibleBodyLine(elements, line, renderer, fontId, xOffset, yOffset, safeAssistance,
                                  currentLineIndex)) {
      guidelineYForLine(elements, line, renderer, fontId, xOffset, yOffset, safeAssistance, currentLineIndex, lineY);
    }
    const int thickness = pattern == 1 ? 2 : 1;
    if (lineY < 0 || lineY + thickness > renderer.getScreenHeight() ||
        !renderer.glyphIntersectsStrip(guidelineLeft, lineY, guidelineRight, lineY + thickness))
      continue;
    drawGuidelinePatternAvoidingDropCaps(elements, renderer, fontId, xOffset, yOffset, guidelineLeft, lineY,
                                         guidelineRight - guidelineLeft, pattern);
  }
}

void Page::renderGuidelines(const GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset,
                            const int bodyWidth) const {
  for (const auto& element : elements) {
    if (element->getTag() != TAG_PageLine) continue;
    const TextBlock& line = *static_cast<const PageLine&>(*element).getBlock();
    const int offset = line.guidelineOffset(renderer, fontId);
    if (offset == 0) continue;
    const int width = bodyWidth - element->xPos - line.getBlockStyle().rightInset();
    renderer.fillRect(xOffset + element->xPos, yOffset + element->yPos + offset, width, 1, true);
  }
}

void Page::renderImages(GfxRenderer& renderer, const int fontId, const int xOffset, const int yOffset) const {
  renderFilteredPageElements(elements, renderer, fontId, xOffset, yOffset,
                             [](const PageElement& element) { return element.getTag() == TAG_PageImage; });
}

void Page::renderWithImagePlaceholders(GfxRenderer& renderer, const int fontId, const int xOffset,
                                       const int yOffset) const {
  renderBoxBackgrounds(elements, renderer, xOffset, yOffset);
  renderFilteredPageElements(elements, renderer, fontId, xOffset, yOffset, isBorderBox);
  for (const auto& element : elements) {
    if (isBorderBox(*element)) continue;
    if (element->getTag() == TAG_PageImage) {
      static_cast<const PageImage&>(*element).renderPlaceholder(renderer, xOffset, yOffset);
    } else {
      element->render(renderer, fontId, xOffset, yOffset);
    }
  }
}

bool Page::serialize(HalFile& file) const {
  const uint16_t count = elements.size();
  serialization::writePod(file, count);

  for (const auto& el : elements) {
    // Use getTag() method to determine type
    serialization::writePod(file, static_cast<uint8_t>(el->getTag()));

    if (!el->serialize(file)) {
      return false;
    }
  }

  // Serialize footnotes (clamp to MAX_FOOTNOTES_PER_PAGE to match addFootnote/deserialize limits)
  const uint16_t fnCount = std::min<uint16_t>(footnotes.size(), MAX_FOOTNOTES_PER_PAGE);
  serialization::writePod(file, fnCount);
  for (uint16_t i = 0; i < fnCount; i++) {
    const auto& fn = footnotes[i];
    if (file.write(fn.number, sizeof(fn.number)) != sizeof(fn.number) ||
        file.write(fn.href, sizeof(fn.href)) != sizeof(fn.href)) {
      LOG_ERR("PGE", "Failed to write footnote");
      return false;
    }
  }

  const uint16_t linkCount = std::min<uint16_t>(links.size(), MAX_LINKS_PER_PAGE);
  serialization::writePod(file, linkCount);
  for (uint16_t i = 0; i < linkCount; i++) {
    const auto& link = links[i];
    if (file.write(link.href, sizeof(link.href)) != sizeof(link.href)) {
      LOG_ERR("PGE", "Failed to write link %u", i);
      return false;
    }
    serialization::writePod(file, link.x);
    serialization::writePod(file, link.y);
    serialization::writePod(file, link.width);
    serialization::writePod(file, link.height);
  }

  return true;
}

std::unique_ptr<Page> Page::deserialize(HalFile& file) {
  auto page = makeUniqueNoThrow<Page>();
  if (!page) {
    LOG_ERR("PGE", "Deserialization failed: could not allocate Page");
    return nullptr;
  }

  uint16_t count;
  serialization::readPod(file, count);

  // Reserve up front so a page load costs one allocation for the element vector
  // instead of a grow-copy-free cycle every doubling. `count` is untrusted (it
  // comes straight off the SD cache), so clamp it: a real page holds a few dozen
  // elements, while a corrupt header could ask for 65535 * sizeof(unique_ptr) and
  // abort() on the failed allocation (vector's operator new is throwing, and this
  // firmware builds with -fno-exceptions). Under-reserving is harmless -- the
  // push_back path below still grows normally.
  static constexpr uint16_t RESERVE_CAP = 256;
  page->elements.reserve(std::min(count, RESERVE_CAP));

  for (uint16_t i = 0; i < count; i++) {
    uint8_t tag;
    serialization::readPod(file, tag);

    if (tag == TAG_PageLine) {
      auto pl = PageLine::deserialize(file);
      if (!pl) {
        return nullptr;
      }
      page->elements.push_back(std::move(pl));
    } else if (tag == TAG_PageImage) {
      auto pi = PageImage::deserialize(file);
      if (!pi) {
        return nullptr;
      }
      page->elements.push_back(std::move(pi));
    } else if (tag == TAG_PageHorizontalRule) {
      auto rule = PageHorizontalRule::deserialize(file);
      if (!rule) {
        return nullptr;
      }
      page->elements.push_back(std::move(rule));
    } else if (tag == TAG_PageDropCap) {
      auto dropCap = PageDropCap::deserialize(file);
      if (!dropCap) {
        return nullptr;
      }
      page->elements.push_back(std::move(dropCap));
    } else if (tag == TAG_PageBorderBox) {
      auto box = PageBorderBox::deserialize(file);
      if (!box) {
        return nullptr;
      }
      page->elements.push_back(std::move(box));
    } else {
      LOG_ERR("PGE", "Deserialization failed: Unknown tag %u", tag);
      return nullptr;
    }
  }

  // Deserialize footnotes
  uint16_t fnCount;
  serialization::readPod(file, fnCount);
  if (fnCount > MAX_FOOTNOTES_PER_PAGE) {
    LOG_ERR("PGE", "Invalid footnote count %u", fnCount);
    return nullptr;
  }
  page->footnotes.resize(fnCount);
  for (uint16_t i = 0; i < fnCount; i++) {
    auto& entry = page->footnotes[i];
    if (file.read(entry.number, sizeof(entry.number)) != sizeof(entry.number) ||
        file.read(entry.href, sizeof(entry.href)) != sizeof(entry.href)) {
      LOG_ERR("PGE", "Failed to read footnote %u", i);
      return nullptr;
    }
    entry.number[sizeof(entry.number) - 1] = '\0';
    entry.href[sizeof(entry.href) - 1] = '\0';
  }

  uint16_t linkCount;
  serialization::readPod(file, linkCount);
  if (linkCount > MAX_LINKS_PER_PAGE) {
    LOG_ERR("PGE", "Invalid link count %u", linkCount);
    return nullptr;
  }
  page->links.resize(linkCount);
  for (uint16_t i = 0; i < linkCount; i++) {
    auto& link = page->links[i];
    if (file.read(link.href, sizeof(link.href)) != sizeof(link.href)) {
      LOG_ERR("PGE", "Failed to read link %u", i);
      return nullptr;
    }
    link.href[sizeof(link.href) - 1] = '\0';
    serialization::readPod(file, link.x);
    serialization::readPod(file, link.y);
    serialization::readPod(file, link.width);
    serialization::readPod(file, link.height);
    if (link.href[0] == '\0' || link.width <= 0 || link.height <= 0) {
      LOG_ERR("PGE", "Invalid link geometry %u", i);
      return nullptr;
    }
  }

  return page;
}
