#include "SettingsListActivity.h"

#include <GfxRenderer.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "FirmwareVersion.h"
#include "MappedInputManager.h"
#include "SettingsActivity.h"
#include "components/UITheme.h"
#include "components/UiAppHelpers.h"
#include "components/UiAppHost.h"
#include "components/themes/windows31/Windows31Theme.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
constexpr int16_t ICON_SIZE = 32;
// Row icons, indexed by SettingsSection.
constexpr const freeink::Icon* SECTION_ICONS[SETTINGS_SECTION_COUNT] = {
    &icon_settings_32, &icon_smartphone_32, &icon_book_open_32, &icon_pointer_32, &icon_library_32, &icon_wifi_32,
};

constexpr UIIcon SECTION_WINDOWS31_ICONS[SETTINGS_SECTION_COUNT] = {
    Settings, Image, Book, Plugins, Library, Wifi,
};

Rect windows31SettingsFrame(const GfxRenderer& renderer) {
  auto& theme = UITheme::getInstance();
  const Rect safe = theme.getScreenSafeArea(renderer, true, false);
  const Rect header = theme.getHeaderRect(renderer, true, false);
  return Windows31Theme::screenWindowRect(renderer, header.y + header.height, safe.y + safe.height);
}

void setWindowBodyMargin(UiAppHost::UiScreen& screen, const GfxRenderer& renderer, const Rect body) {
  screen.setContentMarginFromScreen(fui::Insets{
      static_cast<int16_t>(body.y), static_cast<int16_t>(renderer.getScreenWidth() - body.x - body.width),
      static_cast<int16_t>(renderer.getScreenHeight() - body.y - body.height), static_cast<int16_t>(body.x)});
}
}  // namespace

SettingsListActivity::SettingsListActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                           const SettingsSection openSection)
    : UiListActivity("SettingsList", renderer, mappedInput), pendingSection(openSection) {}

void SettingsListActivity::onEnter() {
  UiListActivity::onEnter();
  rebuildRows();
}

void SettingsListActivity::onExit() {
  UiListActivity::onExit();
  UITheme::getInstance().reload();  // Re-apply theme in case it was changed
}

void SettingsListActivity::loop() {
  if (pendingSection != SettingsSection::End) {
    const SettingsSection section = pendingSection;
    pendingSection = SettingsSection::End;
    openSection(section);
    return;
  }
  UiListActivity::loop();
}

// Rebuilds row labels; call when entering and after a section returns (the
// UI language may have changed).
void SettingsListActivity::rebuildRows() {
  for (size_t i = 0; i < SETTINGS_SECTION_COUNT; ++i) {
    auto& item = rowItems_[i];
    item.label = I18N.get(SETTINGS_SECTION_TITLES[i]);
    item.icon = UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31)
                    ? Windows31Theme::iconBitmap(SECTION_WINDOWS31_ICONS[i])
                    : fui::bitmapFromIcon(*SECTION_ICONS[i]);
    item.actionValue = static_cast<int16_t>(i);
  }
}

void SettingsListActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  if (UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31)) {
    const Rect frame = windows31SettingsFrame(renderer);
    setWindowBodyMargin(screen, renderer,
                        Windows31Theme::windowBodyRect(frame, Windows31Theme::windowTitleBarHeight(renderer)));
  } else {
    // Content below the GUI.drawHeader band, above the button hints.
    screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                  static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  }
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  fui::ListProps props;
  props.items = rowItems_.data();
  props.count = static_cast<uint16_t>(rowItems_.size());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  // Rows are as tall as a label plus a small second line, giving the icons air.
  const auto& theme = screen.theme();
  const int16_t textHeight = static_cast<int16_t>(screen.target().lineHeight(theme.bodyText.font) +
                                                  screen.target().lineHeight(theme.smallText.font));
  const int16_t paddingY = mappedInput.hasTouch() ? theme.listTouchRowPaddingY : theme.listRowPaddingY;
  props.rowHeight = static_cast<int16_t>(std::max<int16_t>(textHeight, ICON_SIZE) + 2 * paddingY);
  syncListViewport(screen, props);
  screen.list(props);
}

void SettingsListActivity::activateIndex(const int index) {
  // The section screen replaces this one; a lingering flash would gray an
  // unrelated element on return.
  app.clearTapFlash();
  openSection(static_cast<SettingsSection>(index));
}

void SettingsListActivity::openSection(const SettingsSection section) {
  nav.selected = static_cast<int>(section);
  auto activity = makeUniqueNoThrow<SettingsActivity>(renderer, mappedInput, section);
  if (!activity) {
    LOG_ERR("SETTINGS", "OOM: SettingsActivity");
    return;
  }
  startActivityForResult(std::move(activity), [this](const ActivityResult&) {
    rebuildRows();
    // A theme change inside the section must restyle this screen too.
    resetUi();
    requestUpdate();
  });
}

void SettingsListActivity::onBackButton() { onGoHome(); }

void SettingsListActivity::drawChrome() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  // Version rides in the header's trailing label slot: the footer position
  // conflicts with button hints on non-touch devices.
  const bool windows31 = UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31);
  const Rect header = windows31 ? UITheme::getInstance().getHeaderRect(renderer, true, false)
                                : Rect{0, metrics.topPadding, renderer.getScreenWidth(), metrics.headerHeight};
  if (windows31) {
    GUI.drawHeader(renderer, header, "", CROSSTWINS_VERSION_DISPLAY);
    Windows31Theme::drawWindowFrame(renderer, windows31SettingsFrame(renderer), tr(STR_WIN31_CONTROL_PANEL), true);
  } else {
    GUI.drawHeader(renderer, header, tr(STR_SETTINGS_TITLE), CROSSTWINS_VERSION_DISPLAY);
  }
}

void SettingsListActivity::drawFooter() {
  if (!UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31)) {
    UiListActivity::drawFooter();
    return;
  }
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  Windows31Theme::drawWindows31ButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}
