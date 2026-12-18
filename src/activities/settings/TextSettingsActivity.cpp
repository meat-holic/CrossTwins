#include "TextSettingsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "ReaderFontSizes.h"
#include "ReaderLayout.h"
#include "ReaderLineSpacing.h"
#include "SdCardFontSystem.h"
#include "SettingIndent.h"
#include "SettingsList.h"
#include "TextSettingsPreview.h"
#include "components/UITheme.h"
#include "components/UiAppHost.h"
#include "components/themes/windows31/Windows31Theme.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
// Tab labels for Font | Size | Layout | Style | Access.
constexpr StrId BIONIC_IDS[] = {StrId::STR_BIONIC_0,  StrId::STR_BIONIC_20, StrId::STR_BIONIC_40,
                                StrId::STR_BIONIC_60, StrId::STR_BIONIC_80, StrId::STR_BIONIC_100};
constexpr StrId TAB_NAME_IDS[] = {StrId::STR_FONT, StrId::STR_SIZE, StrId::STR_LAYOUT, StrId::STR_STYLE,
                                  StrId::STR_READING_ASSISTANCE_TAB};

constexpr StrId LAYOUT_ROW_NAME_IDS[] = {
    StrId::STR_LINE_SPACING,          StrId::STR_WORD_SPACING, StrId::STR_CHARACTER_SPACING, StrId::STR_EXTRA_SPACING,
    StrId::STR_PARAGRAPH_INDENTATION, StrId::STR_ALIGNMENT,    StrId::STR_PARAGRAPH_WIDTH};
constexpr StrId GUIDELINE_PATTERN_IDS[] = {StrId::STR_GUIDELINE_THIN_SOLID,   StrId::STR_GUIDELINE_THICK_SOLID,
                                           StrId::STR_GUIDELINE_SPARSE_DOTS,  StrId::STR_GUIDELINE_DENSE_DOTS,
                                           StrId::STR_GUIDELINE_SHORT_DASHES, StrId::STR_GUIDELINE_LONG_DASHES};
static_assert(std::size(GUIDELINE_PATTERN_IDS) == GUIDELINE_PATTERN_COUNT);
constexpr const char* GUIDELINE_POSITION_VALUES[] = {"1", "2", "3", "4", "5"};
constexpr StrId LINE_TRACKING_MAPPING_IDS[] = {StrId::STR_LINE_TRACKING_FRONT_MAPPING,
                                               StrId::STR_LINE_TRACKING_SIDE_MAPPING};
#if CROSSPOINT_VECTOR_FONTS
constexpr StrId PUBLISHER_FONTS_IDS[] = {StrId::STR_STATE_OFF, StrId::STR_PUBLISHER_FONTS_ACCENTS,
                                         StrId::STR_PUBLISHER_FONTS_ALL};
#endif

int findCurrentFontIndex(const SdCardFontRegistry* registry, const char* sdFontFamilyName, uint8_t fontFamily) {
  if (sdFontFamilyName[0] != '\0' && registry) {
    const auto& families = registry->getFamilies();
    const auto family = std::find_if(families.begin(), families.end(), [sdFontFamilyName](const auto& candidate) {
      return candidate.name == sdFontFamilyName;
    });
    if (family != families.end()) {
      return CrossPointSettings::BUILTIN_FONT_COUNT + static_cast<int>(family - families.begin());
    }
  }

  return fontFamily < CrossPointSettings::BUILTIN_FONT_COUNT ? fontFamily : 0;
}

constexpr StrId WORD_SPACING_IDS[] = {StrId::STR_SPACING_50_PERCENT,  StrId::STR_SPACING_75_PERCENT,
                                      StrId::STR_SPACING_100_PERCENT, StrId::STR_SPACING_125_PERCENT,
                                      StrId::STR_SPACING_150_PERCENT, StrId::STR_SPACING_175_PERCENT,
                                      StrId::STR_SPACING_200_PERCENT};
constexpr StrId CHARACTER_SPACING_IDS[] = {StrId::STR_SPACING_MINUS_2, StrId::STR_SPACING_MINUS_1,
                                           StrId::STR_SPACING_ZERO, StrId::STR_SPACING_PLUS_1,
                                           StrId::STR_SPACING_PLUS_2};
constexpr StrId ALIGNMENT_IDS[] = {StrId::STR_JUSTIFY, StrId::STR_ALIGN_LEFT, StrId::STR_CENTER, StrId::STR_ALIGN_RIGHT,
                                   StrId::STR_BOOK_S_STYLE};
constexpr int MARGIN_MIN = CrossPointSettings::SCREEN_MARGIN_MIN;
constexpr int MARGIN_MAX = CrossPointSettings::SCREEN_MARGIN_MAX;
constexpr int MARGIN_STEP = CrossPointSettings::SCREEN_MARGIN_STEP;
constexpr int WORD_SPACING_MIN = CrossPointSettings::WORD_SPACING_MIN;
constexpr int WORD_SPACING_MAX = CrossPointSettings::WORD_SPACING_MAX;
constexpr int WORD_SPACING_STEP = CrossPointSettings::WORD_SPACING_STEP;
static_assert(std::size(WORD_SPACING_IDS) == (WORD_SPACING_MAX - WORD_SPACING_MIN) / WORD_SPACING_STEP + 1);

Rect windows31TextSettingsFrame(const GfxRenderer& renderer, const int topEdge) {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  return Windows31Theme::screenWindowRect(renderer, topEdge, safe.y + safe.height);
}

void setWindowBodyMargin(UiAppHost::UiScreen& screen, const GfxRenderer& renderer, const Rect body) {
  screen.setContentMarginFromScreen(fui::Insets{
      static_cast<int16_t>(body.y), static_cast<int16_t>(renderer.getScreenWidth() - body.x - body.width),
      static_cast<int16_t>(renderer.getScreenHeight() - body.y - body.height), static_cast<int16_t>(body.x)});
}
}  // namespace

TextSettingsActivity::TextSettingsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           const SdCardFontRegistry* registry, Tab initialTab)
    : UiTabListActivity("TextSettings", renderer, mappedInput), registry_(registry), tab_(initialTab) {}

const char* TextSettingsActivity::tabLabel(const int index) const { return I18N.get(TAB_NAME_IDS[index]); }

void TextSettingsActivity::onEnter() {
  UiTabListActivity::onEnter();

  metrics_ = UITheme::getInstance().getMetrics();
  const Rect safeArea = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int safeBottom = safeArea.y + safeArea.height;
  afterHeader = safeArea.y + metrics_.topPadding + metrics_.headerHeight + metrics_.verticalSpacing;
  const int usableHeight = safeBottom - afterHeader - metrics_.verticalSpacing;
  previewHeight = usableHeight * metrics_.previewHeightPercent / 100;

  fonts_.clear();
  fonts_.reserve(CrossPointSettings::BUILTIN_FONT_COUNT + (registry_ ? registry_->getFamilyCount() : 0));
  fonts_.push_back({I18N.get(StrId::STR_PRETENDARD), true, static_cast<uint8_t>(CrossPointSettings::PRETENDARD)});
  if (registry_) {
    const auto& families = registry_->getFamilies();
    for (int i = 0; i < static_cast<int>(families.size()); i++) {
      fonts_.push_back({families[i].name, false, static_cast<uint8_t>(CrossPointSettings::BUILTIN_FONT_COUNT + i)});
    }
  }

  rebuildSizeList();

  currentFamilyIndex_ = findCurrentFontIndex(registry_, SETTINGS.sdFontFamilyName, SETTINGS.fontFamily);
  // Per-tab ring positions (0 = tab bar, 1..N = row). The base reset each
  // tab's nav with followOnBuild armed, so each tab's first build shows its
  // remembered selection (Family/Size open on the current item).
  for (auto& n : tabNavs) n.selected = 1;  // default to the first list row
  tabNavs[static_cast<int>(Tab::Family)].selected = currentFamilyIndex_ + 1;
  tabNavs[static_cast<int>(Tab::Size)].selected = currentSizeIndex_ + 1;
  tabNavs[static_cast<int>(tab_)].selected = 0;  // screen opens with the tab bar focused, not a list row

  rebuildRowItems();
}

// Rebuilds rowItems_ (label + actionValue) for the active tab. Structural —
// call only when tab_ or its backing data (fonts_/sizes_) changes, never from
// buildScreen(), which just refreshes rowValues_/rowItems_[].value in place.
void TextSettingsActivity::rebuildRowItems() {
  if (tab_ == Tab::Style) {
    visibleStyleRows_.clear();
    visibleStyleRows_.reserve(static_cast<size_t>(StyleRow::Count));
    visibleStyleRows_.push_back(StyleRow::Hyphenation);
    visibleStyleRows_.push_back(StyleRow::EmbeddedStyle);
    visibleStyleRows_.push_back(StyleRow::AntiAliasing);
#if CROSSPOINT_VECTOR_FONTS
    visibleStyleRows_.push_back(StyleRow::PublisherFonts);
#endif
  } else if (tab_ == Tab::ReadingAssistance) {
    visibleAssistanceRows_.clear();
    visibleAssistanceRows_.reserve(static_cast<size_t>(AssistanceRow::Count));
    visibleAssistanceRows_.push_back(AssistanceRow::FocusReading);
    if (SETTINGS.focusReadingEnabled) visibleAssistanceRows_.push_back(AssistanceRow::BionicStrength);
    visibleAssistanceRows_.push_back(AssistanceRow::ReadingGuidelines);
    if (SETTINGS.readingGuidelinesEnabled) {
      visibleAssistanceRows_.push_back(AssistanceRow::GuidelinePattern);
      visibleAssistanceRows_.push_back(AssistanceRow::GuidelinePosition);
    }
    visibleAssistanceRows_.push_back(AssistanceRow::LineTracking);
    if (SETTINGS.lineTrackingEnabled) visibleAssistanceRows_.push_back(AssistanceRow::LineTrackingButtons);
    visibleAssistanceRows_.push_back(AssistanceRow::WidowOrphanControl);
  }

  const int count = listCount();
  rowIndentStorage_.clear();
  size_t indentBytes = 0;
  if (tab_ == Tab::ReadingAssistance) {
    for (const AssistanceRow row : visibleAssistanceRows_) {
      const uint8_t depth = assistanceRowIndentDepth(row);
      if (depth > 0) indentBytes += indentedSettingLabelSize(I18N.get(assistanceRowNameId(row)), depth);
    }
  }
  rowIndentStorage_.reserve(indentBytes);

  rowValues_.assign(count, std::string());
  rowItems_.clear();
  rowItems_.reserve(count);
  for (int i = 0; i < count; i++) {
    fui::ListItem item;
    switch (tab_) {
      case Tab::Family:
        item.label = fonts_[i].name.c_str();
        break;
      case Tab::Size:
        item.label = sizes_[i].name.c_str();
        break;
      case Tab::Layout:
        item.label = I18N.get(LAYOUT_ROW_NAME_IDS[i]);
        break;
      case Tab::Style:
        item.label = I18N.get(styleRowNameId(styleRowAt(i)));
        break;
      case Tab::ReadingAssistance: {
        const AssistanceRow row = assistanceRowAt(i);
        const char* label = I18N.get(assistanceRowNameId(row));
        const uint8_t depth = assistanceRowIndentDepth(row);
        if (depth == 0) {
          item.label = label;
        } else {
          const size_t offset = rowIndentStorage_.size();
          const size_t labelSize = indentedSettingLabelSize(label, depth);
          rowIndentStorage_.resize(offset + labelSize);
          copyIndentedSettingLabel(rowIndentStorage_.data() + offset, labelSize, label, depth);
          item.label = rowIndentStorage_.data() + offset;
        }
        if (i == 0) item.sectionHeading = I18N.get(StrId::STR_READING_ASSISTANCE);
        if (row == AssistanceRow::WidowOrphanControl) item.sectionHeading = I18N.get(StrId::STR_LAYOUT_ASSISTANCE);
        break;
      }
      case Tab::Count:
        break;
    }
    item.actionValue = static_cast<int16_t>(i);
    rowItems_.push_back(item);
  }
}

// The selectable sizes belong to the active family, so this runs on entry and
// again after every family change. A family change goes through ensureLoaded(),
// which snaps SETTINGS.fontPointSize into the new family's set — but entry does
// not, so the highlight is resolved by snapping rather than by exact match.
void TextSettingsActivity::rebuildSizeList() {
  const std::vector<uint8_t> points = readerFontPointSizes(registry_, SETTINGS.sdFontFamilyName);

  // The stored size can still sit outside this family's set — e.g. the family
  // was deleted while selected, or the card was swapped. Highlight the size the
  // reader actually renders, which getReaderFontId() resolves the same way.
  const uint8_t selectedPt = snapToNearestPointSize(points, SETTINGS.fontPointSize);

  sizes_.clear();
  sizes_.reserve(points.size());
  currentSizeIndex_ = 0;
  for (const uint8_t pt : points) {
    // "pt" is deliberately not translated: it is the typographic unit symbol,
    // written the same way in every language CrossPoint ships.
    char label[12];
    snprintf(label, sizeof(label), "%u pt", pt);
    if (pt == selectedPt) currentSizeIndex_ = static_cast<int>(sizes_.size());
    sizes_.push_back({label, pt});
  }
}

void TextSettingsActivity::onTabAction(const int index) {
  if (optionPopup_.isActive()) return;
  if (tab_ != static_cast<Tab>(index)) {
    tab_ = static_cast<Tab>(index);
    rebuildRowItems();
    auto& n = activeNav();
    n.selected = 0;          // tab taps land with the tab bar focused (legacy tap behavior)
    n.followOnBuild = true;  // pull the new tab's viewport to its remembered selection
    requestUpdate();
  }
  // The switched-to tab repaints as the selected pill; a flash overlay on top
  // of it just repaints the pill in the focused style.
  app.clearTapFlash();
}

void TextSettingsActivity::activateIndex(const int index) {
  if (optionPopup_.isActive()) return;
  // Most rows repaint a different surface (popup, preview, new value);
  // a lingering tap flash would gray an unrelated element.
  app.clearTapFlash();
  activateRow(index);
}

bool TextSettingsActivity::handleCustomInput() {
  return optionPopup_.handleInput(mappedInput, [this] { requestUpdate(); });
}

bool TextSettingsActivity::handleButtons() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return true;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (ringPos() == 0) {
      switchTab();
    } else {
      activateRow(ringPos() - 1);
    }
    return true;
  }

  return false;
}

void TextSettingsActivity::buildScreen(UiScreen& screen) {
  const Rect safeArea = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int tabTop = afterHeader + previewHeight;
  const int rightInset = renderer.getScreenWidth() - (safeArea.x + safeArea.width);
  const int bottomInset = renderer.getScreenHeight() - (safeArea.y + safeArea.height);
  const bool windows31 = UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31);
  if (windows31) {
    const Rect tabFrame = windows31TextSettingsFrame(renderer, tabTop);
    const Rect body = Windows31Theme::windowBodyRect(tabFrame, Windows31Theme::windowTitleBarHeight(renderer));
    setWindowBodyMargin(screen, renderer, body);
    buildTabBar(screen, fui::Rect{static_cast<int16_t>(body.x), static_cast<int16_t>(body.y),
                                  static_cast<int16_t>(body.width), static_cast<int16_t>(body.height)});
  } else {
    screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(tabTop), static_cast<int16_t>(rightInset),
                                                  static_cast<int16_t>(bottomInset), static_cast<int16_t>(safeArea.x)});
    buildTabBar(screen);
  }

  // rowItems_ (label/actionValue) was built by rebuildRowItems() when the tab
  // was last switched; only the live value text needs refreshing here, by
  // assigning into the existing rowValues_ strings (no vector growth) rather
  // than building a new items/values vector on every render.
  const int count = listCount();
  for (int i = 0; i < count; i++) {
    switch (tab_) {
      case Tab::Family:
        rowValues_[i] = (i == currentFamilyIndex_) ? tr(STR_SELECTED) : "";
        break;
      case Tab::Size:
        rowValues_[i] = (i == currentSizeIndex_) ? tr(STR_SELECTED) : "";
        break;
      case Tab::Layout:
        rowValues_[i] = layoutValueText(i);
        break;
      case Tab::Style:
        rowValues_[i] = styleRowValueText(styleRowAt(i));
        break;
      case Tab::ReadingAssistance:
        rowValues_[i] = assistanceRowValueText(assistanceRowAt(i));
        break;
      default:
        break;
    }
    rowItems_[i].value = rowValues_[i].empty() ? nullptr : rowValues_[i].c_str();
    if ((tab_ == Tab::Style || tab_ == Tab::ReadingAssistance) && rowValues_[i].empty()) {
      const bool checked = tab_ == Tab::Style ? styleRowChecked(i) : assistanceRowChecked(i);
      if (windows31)
        Windows31Theme::setCheckboxRow(rowItems_[i], checked);
      else
        GUI.setCheckboxRow(rowItems_[i], checked);
    } else if (tab_ == Tab::Layout && i == static_cast<int>(LayoutRow::ParaSpacing)) {
      if (windows31)
        Windows31Theme::setCheckboxRow(rowItems_[i], SETTINGS.extraParagraphSpacing);
      else
        GUI.setCheckboxRow(rowItems_[i], SETTINGS.extraParagraphSpacing);
    }
  }

  fui::ListProps props;
  props.items = rowItems_.data();
  props.count = static_cast<uint16_t>(rowItems_.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.valueInset = 8;               // air between the value and the row edge
  // Titles match the value's font size (smallText) so both sides of a row
  // read as one unit; labels that still don't fit wrap onto a second line.
  // maxLines=2 also marks the style explicitly set (see SettingsActivity).
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 2;
  if (windows31) {
    props.scrollIndicatorWidth = 6;
    props.scrollIndicatorInset = 1;
  }
  syncTabListViewport(screen, props);
  screen.list(props);
}

const char* TextSettingsActivity::confirmLabelText() const {
  if (ringPos() == 0) {
    // Confirm on the tab bar advances to the next tab.
    return I18N.get(TAB_NAME_IDS[(static_cast<int>(tab_) + 1) % static_cast<int>(Tab::Count)]);
  }
  switch (tab_) {
    case Tab::Layout:
      return ringPos() - 1 == static_cast<int>(LayoutRow::ParaSpacing) ? tr(STR_TOGGLE) : tr(STR_SELECT);
    case Tab::Style:
      if (ringPos() - 1 < 0 || ringPos() - 1 >= static_cast<int>(visibleStyleRows_.size())) return tr(STR_TOGGLE);
      switch (styleRowAt(ringPos() - 1)) {
#if CROSSPOINT_VECTOR_FONTS
        case StyleRow::PublisherFonts:
          return tr(STR_SELECT);
#endif
        default:
          break;
      }
      return tr(STR_TOGGLE);
    case Tab::ReadingAssistance:
      if (ringPos() - 1 < 0 || ringPos() - 1 >= static_cast<int>(visibleAssistanceRows_.size())) return tr(STR_TOGGLE);
      switch (assistanceRowAt(ringPos() - 1)) {
        case AssistanceRow::BionicStrength:
        case AssistanceRow::GuidelinePattern:
        case AssistanceRow::GuidelinePosition:
        case AssistanceRow::LineTrackingButtons:
          return tr(STR_SELECT);
        default:
          return tr(STR_TOGGLE);
      }
    default:
      return tr(STR_SELECT);
  }
}

void TextSettingsActivity::drawChrome() {
  const bool windows31 = UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31);
  GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer, true, false),
                 windows31 ? "" : tr(STR_TEXT_SETTINGS));

  const char* familyName = (currentFamilyIndex_ >= 0 && currentFamilyIndex_ < static_cast<int>(fonts_.size()))
                               ? fonts_[currentFamilyIndex_].name.c_str()
                               : "";
  const char* sizeName = (currentSizeIndex_ >= 0 && currentSizeIndex_ < static_cast<int>(sizes_.size()))
                             ? sizes_[currentSizeIndex_].name.c_str()
                             : "";
  char labelBuf[128];
  snprintf(labelBuf, sizeof(labelBuf), "%s \"%s, %s\"", tr(STR_PREVIEW), familyName, sizeName);
  const Rect safeArea = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect previewBounds{safeArea.x, afterHeader, safeArea.width, previewHeight};
  const auto [savedX, savedY, savedWidth, savedHeight] = renderer.getClipRect();
  const int clipLeft = std::max(previewBounds.x, savedX);
  const int clipTop = std::max(previewBounds.y, savedY);
  const int clipRight = std::min(previewBounds.x + previewBounds.width, savedX + savedWidth);
  const int clipBottom = std::min(previewBounds.y + previewBounds.height, savedY + savedHeight);
  renderer.setClipRect(clipLeft, clipTop, std::max(0, clipRight - clipLeft), std::max(0, clipBottom - clipTop));
  textsettings::renderPreview(renderer, previewLayout_, metrics_.previewPadding, metrics_.verticalSpacing,
                              previewBounds, labelBuf);
  renderer.setClipRect(savedX, savedY, savedWidth, savedHeight);
  if (windows31) {
    const int tabTop = afterHeader + previewHeight;
    Windows31Theme::drawWindowFrame(renderer, windows31TextSettingsFrame(renderer, tabTop), tr(STR_TEXT_SETTINGS),
                                    true);
  }
}

void TextSettingsActivity::drawFooter() {
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), confirmLabelText(), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  if (UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31)) {
    if (listCount() > std::max(1, activeNav().visibleRows)) {
      const int tabTop = afterHeader + previewHeight;
      const Rect frame = windows31TextSettingsFrame(renderer, tabTop);
      Windows31Theme::drawScrollArrows(
          renderer, Windows31Theme::windowBodyRect(frame, Windows31Theme::windowTitleBarHeight(renderer)));
    }
    Windows31Theme::drawWindows31ButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else {
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
}

void TextSettingsActivity::render(RenderLock&& lock) {
  if (optionPopup_.processRender(
          renderer, mappedInput,
          Windows31Theme::isActive() ? OptionPopup::ChromeStyle::Windows31 : OptionPopup::ChromeStyle::ThemeDefault))
    return;  // picker draws over everything
  UiListActivity::render(std::move(lock));
}

// Font switching runs on the main task from loop(), which deliberately holds no
// RenderLock. ensureLoaded() deletes the resident SdCardFont before loading the
// next one, and the render task walks that same object inside the preview's
// prewarmCache() — so without this lock a font switch can free the mini glyph
// arrays out from under prewarmStyle() (crash: null s.miniGlyphs mid-read/sort).
void TextSettingsActivity::applyFamily(int listIndex) {
  RenderLock lock;
  const auto& font = fonts_[listIndex];
  if (font.isBuiltin) {
    SETTINGS.fontFamily = font.settingIndex;
    SETTINGS.sdFontFamilyName[0] = '\0';
    sdFontSystem.ensureLoaded(renderer, /*retryUnavailable=*/false);
    currentFamilyIndex_ = listIndex;
  } else if (registry_) {
    if (registry_->findFamily(font.name)) {
      strncpy(SETTINGS.sdFontFamilyName, font.name.c_str(), sizeof(SETTINGS.sdFontFamilyName) - 1);
      SETTINGS.sdFontFamilyName[sizeof(SETTINGS.sdFontFamilyName) - 1] = '\0';
      sdFontSystem.ensureLoaded(renderer, /*retryUnavailable=*/false);
      currentFamilyIndex_ = listIndex;
    }
  }

  if (currentFamilyIndex_ != listIndex) return;  // switch failed — keep the old size list

  // The new family ships its own set of point sizes, and ensureLoaded() may have
  // snapped the selection into it, so the Size tab's list and its nav position
  // both have to be rebuilt.
  rebuildSizeList();
  tabNavs[static_cast<int>(Tab::Size)].selected = currentSizeIndex_ + 1;
}

void TextSettingsActivity::activateRow(int row) {
  switch (tab_) {
    case Tab::Family:
      if (row != currentFamilyIndex_ || (fonts_[row].isBuiltin && SETTINGS.sdFontFamilyName[0] != '\0')) {
        applyFamily(row);
        // Persist immediately (like SettingsActivity's per-change saves): the
        // parent's result callback only runs on a normal finish(), so relying
        // on it loses the change when this screen is left via the home
        // gesture/key or a sleep. Saved here, not inside applyFamily, so the
        // SD write happens outside its RenderLock.
        if (currentFamilyIndex_ == row) {
          SETTINGS.saveToFile();
        }
        requestUpdate();
      }
      break;
    case Tab::Size:
      if (row != currentSizeIndex_) {
        applySize(row);
        SETTINGS.saveToFile();
        requestUpdate();
      }
      break;
    case Tab::Layout:
      confirmLayoutRow(row);
      break;
    case Tab::Style:
      confirmStyleRow(row);
      break;
    case Tab::ReadingAssistance:
      confirmAssistanceRow(row);
      break;
    default:
      break;
  }
}

// Same RenderLock rationale as applyFamily(): a size change reloads the SD font
// file, which frees and replaces the SdCardFont the render task may be reading.
void TextSettingsActivity::applySize(int listIndex) {
  RenderLock lock;

  currentSizeIndex_ = listIndex;
  SETTINGS.fontPointSize = sizes_[listIndex].pointSize;
  sdFontSystem.ensureLoaded(renderer, /*retryUnavailable=*/false);
}

void TextSettingsActivity::confirmLayoutRow(int row) {
  switch (static_cast<LayoutRow>(row)) {
    case LayoutRow::ParaSpacing:
      SETTINGS.extraParagraphSpacing = !SETTINGS.extraParagraphSpacing;
      SETTINGS.saveToFile();
      requestUpdate();
      break;
    case LayoutRow::ParaIndentation: {
      optionPopup_.show(StrId::STR_PARAGRAPH_INDENTATION, paragraphIndentLabels(), SETTINGS.paragraphIndentation,
                        [](int idx) {
                          SETTINGS.paragraphIndentation = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      break;
    }
    case LayoutRow::LineSpacing:
      optionPopup_.show(StrId::STR_LINE_SPACING, LINE_SPACING_IDS, static_cast<int>(std::size(LINE_SPACING_IDS)),
                        SETTINGS.lineSpacing, [](int idx) {
                          SETTINGS.lineSpacing = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      break;
    case LayoutRow::Alignment:
      optionPopup_.show(StrId::STR_ALIGNMENT, ALIGNMENT_IDS, static_cast<int>(std::size(ALIGNMENT_IDS)),
                        SETTINGS.paragraphAlignment, [](int idx) {
                          SETTINGS.paragraphAlignment = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      break;
    case LayoutRow::WordSpacing: {
      const int cur = (std::clamp<int>(SETTINGS.wordSpacing, WORD_SPACING_MIN, WORD_SPACING_MAX) - WORD_SPACING_MIN) /
                      WORD_SPACING_STEP;
      optionPopup_.show(StrId::STR_WORD_SPACING, WORD_SPACING_IDS, static_cast<int>(std::size(WORD_SPACING_IDS)), cur,
                        [](int idx) {
                          SETTINGS.wordSpacing = static_cast<uint8_t>(WORD_SPACING_MIN + idx * WORD_SPACING_STEP);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      break;
    }
    case LayoutRow::CharacterSpacing:
      optionPopup_.show(StrId::STR_CHARACTER_SPACING, CHARACTER_SPACING_IDS,
                        static_cast<int>(std::size(CHARACTER_SPACING_IDS)), SETTINGS.characterSpacing, [](int idx) {
                          SETTINGS.characterSpacing = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      break;
    case LayoutRow::ScreenMargin: {
      std::vector<std::string> options;
      const int levelCount = readerLayout::paragraphWidthLevelCount(MARGIN_MIN, MARGIN_MAX, MARGIN_STEP);
      options.reserve(levelCount);
      for (int level = 1; level <= levelCount; ++level) {
        options.push_back(std::to_string(level));
      }
      const int currentLevel =
          readerLayout::paragraphWidthLevelFromScreenMargin(SETTINGS.screenMargin, MARGIN_MIN, MARGIN_MAX, MARGIN_STEP);
      optionPopup_.show(StrId::STR_PARAGRAPH_WIDTH, options, currentLevel - 1, [](int idx) {
        const uint8_t selectedMargin = static_cast<uint8_t>(readerLayout::screenMarginAfterParagraphWidthLevelSelection(
            SETTINGS.screenMargin, idx + 1, MARGIN_MIN, MARGIN_MAX, MARGIN_STEP));
        if (selectedMargin == SETTINGS.screenMargin) return;
        SETTINGS.screenMargin = selectedMargin;
        SETTINGS.saveToFile();
      });
      requestUpdate();
      break;
    }

    default:
      break;
  }
}

std::string TextSettingsActivity::layoutValueText(int row) const {
  switch (static_cast<LayoutRow>(row)) {
    case LayoutRow::LineSpacing: {
      const uint8_t v = SETTINGS.lineSpacing;
      return I18N.get(LINE_SPACING_IDS[v < std::size(LINE_SPACING_IDS) ? v : CrossPointSettings::LINE_SPACING_120]);
    }
    case LayoutRow::ParaIndentation: {
      const uint8_t spaces = SETTINGS.getParagraphIndentSpaces();
      return spaces == PARAGRAPH_INDENT_OFF ? tr(STR_STATE_OFF) : std::to_string(spaces);
    }
    case LayoutRow::Alignment: {
      const uint8_t v = SETTINGS.paragraphAlignment;
      return v < std::size(ALIGNMENT_IDS) ? I18N.get(ALIGNMENT_IDS[v]) : I18N.get(StrId::STR_JUSTIFY);
    }
    case LayoutRow::WordSpacing:
      return std::to_string(SETTINGS.wordSpacing) + "%";
    case LayoutRow::CharacterSpacing: {
      const uint8_t v = SETTINGS.characterSpacing;
      return v < std::size(CHARACTER_SPACING_IDS) ? I18N.get(CHARACTER_SPACING_IDS[v])
                                                  : I18N.get(StrId::STR_SPACING_ZERO);
    }
    case LayoutRow::ScreenMargin:
      return std::to_string(readerLayout::paragraphWidthLevelFromScreenMargin(SETTINGS.screenMargin, MARGIN_MIN,
                                                                              MARGIN_MAX, MARGIN_STEP));

    default:
      return "";
  }
}

TextSettingsActivity::StyleRow TextSettingsActivity::styleRowAt(const int row) const {
  return row >= 0 && row < static_cast<int>(visibleStyleRows_.size()) ? visibleStyleRows_[row] : StyleRow::Count;
}

StrId TextSettingsActivity::styleRowNameId(const StyleRow row) const {
  switch (row) {
    case StyleRow::Hyphenation:
      return StrId::STR_HYPHENATION_NO_PREVIEW;
    case StyleRow::EmbeddedStyle:
      return StrId::STR_EMBEDDED_STYLE_NO_PREVIEW;
    case StyleRow::AntiAliasing:
      return StrId::STR_TEXT_AA_NO_PREVIEW;
#if CROSSPOINT_VECTOR_FONTS
    case StyleRow::PublisherFonts:
      return StrId::STR_PUBLISHER_FONTS;
#endif
    default:
      return StrId::STR_NONE_OPT;
  }
}

std::string TextSettingsActivity::styleRowValueText(const StyleRow row) const {
  switch (row) {
#if CROSSPOINT_VECTOR_FONTS
    case StyleRow::PublisherFonts: {
      const uint8_t index = SETTINGS.publisherFonts < std::size(PUBLISHER_FONTS_IDS) ? SETTINGS.publisherFonts : 0;
      return I18N.get(PUBLISHER_FONTS_IDS[index]);
    }
#endif
    default:
      return "";
  }
}

void TextSettingsActivity::confirmStyleRow(int row) {
  const StyleRow selected = styleRowAt(row);
  switch (selected) {
    case StyleRow::Hyphenation:
      SETTINGS.hyphenationEnabled = !SETTINGS.hyphenationEnabled;
      break;
    case StyleRow::EmbeddedStyle:
      SETTINGS.embeddedStyle = !SETTINGS.embeddedStyle;
      break;
    case StyleRow::AntiAliasing:
      SETTINGS.textAntiAliasing = !SETTINGS.textAntiAliasing;
      break;
#if CROSSPOINT_VECTOR_FONTS
    case StyleRow::PublisherFonts:
      optionPopup_.show(StrId::STR_PUBLISHER_FONTS, PUBLISHER_FONTS_IDS,
                        static_cast<int>(std::size(PUBLISHER_FONTS_IDS)), SETTINGS.publisherFonts, [](int idx) {
                          SETTINGS.publisherFonts = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                        });
      requestUpdate();
      return;
#endif

    default:
      return;
  }
  SETTINGS.saveToFile();
  requestUpdate();
}

TextSettingsActivity::AssistanceRow TextSettingsActivity::assistanceRowAt(const int row) const {
  return row >= 0 && row < static_cast<int>(visibleAssistanceRows_.size()) ? visibleAssistanceRows_[row]
                                                                           : AssistanceRow::Count;
}

StrId TextSettingsActivity::assistanceRowNameId(const AssistanceRow row) const {
  switch (row) {
    case AssistanceRow::FocusReading:
      return StrId::STR_FOCUS_READING;
    case AssistanceRow::BionicStrength:
      return StrId::STR_BIONIC_STRENGTH;
    case AssistanceRow::ReadingGuidelines:
      return StrId::STR_READING_GUIDELINES;
    case AssistanceRow::GuidelinePattern:
      return StrId::STR_GUIDELINE_PATTERN;
    case AssistanceRow::GuidelinePosition:
      return StrId::STR_GUIDELINE_POSITION;
    case AssistanceRow::LineTracking:
      return StrId::STR_LINE_TRACKING;
    case AssistanceRow::LineTrackingButtons:
      return StrId::STR_LINE_TRACKING_BUTTONS;
    case AssistanceRow::WidowOrphanControl:
      return StrId::STR_WIDOW_ORPHAN_CONTROL;
    case AssistanceRow::Count:
      return StrId::STR_NONE_OPT;
  }
  return StrId::STR_NONE_OPT;
}

uint8_t TextSettingsActivity::assistanceRowIndentDepth(const AssistanceRow row) const {
  switch (row) {
    case AssistanceRow::FocusReading:
    case AssistanceRow::ReadingGuidelines:
    case AssistanceRow::LineTracking:
    case AssistanceRow::WidowOrphanControl:
      return 1;
    case AssistanceRow::BionicStrength:
    case AssistanceRow::GuidelinePattern:
    case AssistanceRow::GuidelinePosition:
    case AssistanceRow::LineTrackingButtons:
      return 2;
    case AssistanceRow::Count:
      return 0;
  }
  return 0;
}

std::string TextSettingsActivity::assistanceRowValueText(const AssistanceRow row) const {
  switch (row) {
    case AssistanceRow::BionicStrength:
      return I18N.get(BIONIC_IDS[SETTINGS.bionicReadingStage % std::size(BIONIC_IDS)]);
    case AssistanceRow::GuidelinePattern: {
      const uint8_t index =
          SETTINGS.readingGuidelinePattern < std::size(GUIDELINE_PATTERN_IDS) ? SETTINGS.readingGuidelinePattern : 0;
      return I18N.get(GUIDELINE_PATTERN_IDS[index]);
    }
    case AssistanceRow::GuidelinePosition:
      return std::to_string(std::clamp<int>(SETTINGS.readingGuidelinePosition, 1, 5));
    case AssistanceRow::LineTrackingButtons:
      return I18N.get(SETTINGS.lineTrackingButtonMapping == 0 ? StrId::STR_FRONT_BUTTONS : StrId::STR_SIDE_BUTTONS);
    default:
      return "";
  }
}

void TextSettingsActivity::confirmAssistanceRow(int row) {
  switch (assistanceRowAt(row)) {
    case AssistanceRow::FocusReading:
      SETTINGS.focusReadingEnabled = !SETTINGS.focusReadingEnabled;
      rebuildRowItems();
      activeNav().followOnBuild = true;
      break;
    case AssistanceRow::ReadingGuidelines:
      SETTINGS.readingGuidelinesEnabled = !SETTINGS.readingGuidelinesEnabled;
      rebuildRowItems();
      activeNav().followOnBuild = true;
      break;
    case AssistanceRow::LineTracking:
      SETTINGS.lineTrackingEnabled = !SETTINGS.lineTrackingEnabled;
      rebuildRowItems();
      activeNav().followOnBuild = true;
      break;
    case AssistanceRow::WidowOrphanControl:
      SETTINGS.widowOrphanControlEnabled = !SETTINGS.widowOrphanControlEnabled;
      break;
    case AssistanceRow::BionicStrength:
      optionPopup_.show(StrId::STR_BIONIC_STRENGTH, BIONIC_IDS, static_cast<int>(std::size(BIONIC_IDS)),
                        SETTINGS.bionicReadingStage, [this](int idx) {
                          if (idx < 0 || idx >= static_cast<int>(std::size(BIONIC_IDS))) return;
                          SETTINGS.bionicReadingStage = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                          requestUpdate();
                        });
      requestUpdate();
      return;
    case AssistanceRow::GuidelinePattern:
      optionPopup_.showGuidelinePatterns(I18N.get(StrId::STR_GUIDELINE_PATTERN), GUIDELINE_PATTERN_IDS,
                                         static_cast<int>(std::size(GUIDELINE_PATTERN_IDS)),
                                         SETTINGS.readingGuidelinePattern, [this](int idx) {
                                           if (idx < 0 || idx >= static_cast<int>(GUIDELINE_PATTERN_COUNT)) return;
                                           SETTINGS.readingGuidelinePattern = static_cast<uint8_t>(idx);
                                           SETTINGS.saveToFile();
                                           requestUpdate();
                                         });
      requestUpdate();
      return;
    case AssistanceRow::GuidelinePosition:
      optionPopup_.show(I18N.get(StrId::STR_GUIDELINE_POSITION), GUIDELINE_POSITION_VALUES,
                        static_cast<int>(std::size(GUIDELINE_POSITION_VALUES)),
                        std::clamp<int>(SETTINGS.readingGuidelinePosition, 1, 5) - 1, [this](int idx) {
                          if (idx < 0 || idx >= static_cast<int>(std::size(GUIDELINE_POSITION_VALUES))) return;
                          SETTINGS.readingGuidelinePosition = static_cast<uint8_t>(idx + 1);
                          SETTINGS.saveToFile();
                          requestUpdate();
                        });
      requestUpdate();
      return;
    case AssistanceRow::LineTrackingButtons:
      optionPopup_.show(StrId::STR_LINE_TRACKING_BUTTONS, LINE_TRACKING_MAPPING_IDS,
                        static_cast<int>(std::size(LINE_TRACKING_MAPPING_IDS)), SETTINGS.lineTrackingButtonMapping,
                        [this](int idx) {
                          if (idx < 0 || idx >= static_cast<int>(std::size(LINE_TRACKING_MAPPING_IDS))) return;
                          SETTINGS.lineTrackingButtonMapping = static_cast<uint8_t>(idx);
                          SETTINGS.saveToFile();
                          requestUpdate();
                        });
      requestUpdate();
      return;
    case AssistanceRow::Count:
      return;
  }
  SETTINGS.saveToFile();
  requestUpdate();
}

bool TextSettingsActivity::styleRowChecked(int row) const {
  switch (styleRowAt(row)) {
    case StyleRow::Hyphenation:
      return SETTINGS.hyphenationEnabled;
    case StyleRow::EmbeddedStyle:
      return SETTINGS.embeddedStyle;
    case StyleRow::AntiAliasing:
      return SETTINGS.textAntiAliasing;

    default:
      return false;
  }
}

bool TextSettingsActivity::assistanceRowChecked(const int row) const {
  switch (assistanceRowAt(row)) {
    case AssistanceRow::FocusReading:
      return SETTINGS.focusReadingEnabled;
    case AssistanceRow::ReadingGuidelines:
      return SETTINGS.readingGuidelinesEnabled;
    case AssistanceRow::LineTracking:
      return SETTINGS.lineTrackingEnabled;
    case AssistanceRow::WidowOrphanControl:
      return !SETTINGS.widowOrphanControlEnabled;
    default:
      return false;
  }
}

void TextSettingsActivity::switchTab(const int direction) {
  const bool onTabBar = ringPos() == 0;
  constexpr int count = static_cast<int>(Tab::Count);
  tab_ = static_cast<Tab>((static_cast<int>(tab_) + direction + count) % count);
  rebuildRowItems();
  auto& n = activeNav();
  if (onTabBar) n.selected = 0;
  n.followOnBuild = true;  // pull the new tab's viewport to its remembered selection
  requestUpdate();
}

int TextSettingsActivity::listCount() const {
  switch (tab_) {
    case Tab::Family:
      return static_cast<int>(fonts_.size());
    case Tab::Size:
      return static_cast<int>(sizes_.size());
    case Tab::Layout:
      return static_cast<int>(LayoutRow::Count);
    case Tab::Style:
      return static_cast<int>(visibleStyleRows_.size());
    case Tab::ReadingAssistance:
      return static_cast<int>(visibleAssistanceRows_.size());

    default:
      return 0;
  }
}
