#include "AboutActivity.h"

#include <BoardConfig.h>
#include <GfxRenderer.h>
#include <HalClock.h>
#include <HalFrontlight.h>
#include <HalMemory.h>
#include <HalStorage.h>
#include <HalSystem.h>
#include <HalTiltSensor.h>
#include <I18n.h>
#include <esp_mac.h>

#include <algorithm>
#include <cstdio>

#include "CrossPointSettings.h"
#include "FirmwareVersion.h"
#include "MappedInputManager.h"
#include "activities/RenderLock.h"
#include "components/UITheme.h"
#include "components/UiAppHost.h"
#include "components/themes/windows31/Windows31Theme.h"
#include "fontIds.h"

namespace fui = freeink::ui;

namespace {
enum MenuItem {
  ITEM_DEVICE = 0,
  ITEM_FIRMWARE,
  ITEM_CHIP,
  ITEM_FLASH,
  ITEM_SD_SIZE,
  ITEM_SD_USED,
  ITEM_SD_FREE,
  ITEM_DISPLAY,
#if FREEINK_DEVICE_PICCO
  ITEM_PANEL,
#endif
  ITEM_RESOLUTION,
  ITEM_TOUCH,
  ITEM_FRONTLIGHT,
  ITEM_RTC,
  ITEM_IMU,
  ITEM_MAC,
#if FREEINK_DEVICE_EEGO_A4
  ITEM_UID,
#endif
  ITEM_FREE_HEAP,
  ITEM_LARGEST_BLOCK,
  ITEM_ENUM_COUNT,
};
static_assert(ITEM_ENUM_COUNT == AboutActivity::TOTAL_ITEM_COUNT, "About rows and TOTAL_ITEM_COUNT differ");

// Existing About labels remain English for consistent support screenshots.
// Windows 3.1 heap labels are localized separately when that theme is active.
const char* const menuNames[AboutActivity::TOTAL_ITEM_COUNT] = {
    "Device",
    "Firmware",
    "Chip",
    "Flash",
    "SD Size",
    "SD Used",
    "SD Free",
    "Display Controller",
#if FREEINK_DEVICE_PICCO
    "Display Panel",
#endif
    "Resolution",
    "Touch",
    "Frontlight",
    "RTC",
    "Tilt Sensor (IMU)",
    "MAC Address",
#if FREEINK_DEVICE_EEGO_A4
    "UID",
#endif
    "Free Heap (Default)",
    "Largest Block (Default)",
};

Rect windows31AboutFrame(const GfxRenderer& renderer) {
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

// "14.5 GB" / "35 MB": GiB with one decimal, MiB below 1 GiB.
std::string formatBytes(const uint64_t bytes) {
  char buf[24];
  constexpr uint64_t MIB = 1024ull * 1024ull;
  constexpr uint64_t GIB = 1024ull * MIB;
  if (bytes >= GIB) {
    const uint64_t tenths = (bytes * 10 + GIB / 2) / GIB;
    snprintf(buf, sizeof(buf), "%u.%u GB", static_cast<unsigned>(tenths / 10), static_cast<unsigned>(tenths % 10));
  } else {
    snprintf(buf, sizeof(buf), "%u MB", static_cast<unsigned>((bytes + MIB / 2) / MIB));
  }
  return buf;
}

// Chip part numbers, not user prose — deliberately untranslated.
const char* displayControllerName(const BoardConfig::DisplayController c) {
  switch (c) {
    case BoardConfig::DisplayController::SSD1677:
      return "SSD1677";
    case BoardConfig::DisplayController::UC8253:
      return "UC8253";
    case BoardConfig::DisplayController::ED2208:
      return "ED2208";
    case BoardConfig::DisplayController::LgfxEpd:
      return "LovyanGFX EPD";
    case BoardConfig::DisplayController::IT8951:
      return "IT8951";
    case BoardConfig::DisplayController::UC8279:
      return "UC8279";
    case BoardConfig::DisplayController::UC8179:
      return "UC8179";
    case BoardConfig::DisplayController::UC8279C:
      return "UC8279C";
  }
  return "?";
}

const char* touchControllerName(const BoardConfig::TouchController c) {
  switch (c) {
    case BoardConfig::TouchController::None:
      return nullptr;
    case BoardConfig::TouchController::Chsc6x:
      return "CHSC6X";
    case BoardConfig::TouchController::Gt911:
      return "GT911";
    case BoardConfig::TouchController::Ft5x06:
      return "FT5x06";
    case BoardConfig::TouchController::Ft6336u:
      return "FT6336U";
    case BoardConfig::TouchController::Gslx680:
      return "GSLX680";
    case BoardConfig::TouchController::Cst816s:
      return "CST816S";
    case BoardConfig::TouchController::Tma525c:
      return "TMA525C";
  }
  return "?";
}
}  // namespace

AboutActivity::AboutActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
    : UiListActivity("About", renderer, mappedInput) {}

const char* AboutActivity::headerTitle() const { return "About"; }

int AboutActivity::listCount() const {
  return UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31) ? TOTAL_ITEM_COUNT : ITEM_COUNT;
}

void AboutActivity::onEnter() {
  UiListActivity::onEnter();
  for (int i = 0; i < listCount(); i++) {
    rowItems_[i].label = menuNames[i];
    rowItems_[i].actionValue = static_cast<int16_t>(i);
  }
  if (UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31)) {
    rowItems_[ITEM_FREE_HEAP].label = tr(STR_WIN31_ABOUT_FREE_HEAP);
    rowItems_[ITEM_LARGEST_BLOCK].label = tr(STR_WIN31_ABOUT_LARGEST_BLOCK);
  }

  char buf[32];
  // Hardware and firmware information is fixed after boot; fill it once here.
  // BoardConfig::ACTIVE reflects RUNTIME detection: selectDevice() picked the
  // profile and applyXteinkDisplayController() may have promoted the display
  // controller to the panel actually found on the bus.
  rowValues_[ITEM_DEVICE] = BoardConfig::ACTIVE.name;
#if FREEINK_DEVICE_EEGO_A4
  uint32_t uid = 0;
  if (HalSystem::getEegoUid(uid)) {
    snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(uid));
    rowValues_[ITEM_UID] = buf;
  } else {
    rowValues_[ITEM_UID] = "Error.";
  }
#endif
  rowValues_[ITEM_FIRMWARE] = CROSSTWINS_VERSION_DISPLAY;
  snprintf(buf, sizeof(buf), "%s rev %u", ESP.getChipModel(), static_cast<unsigned>(ESP.getChipRevision()));
  rowValues_[ITEM_CHIP] = buf;
  snprintf(buf, sizeof(buf), "%u MB", static_cast<unsigned>(ESP.getFlashChipSize() / (1024u * 1024u)));
  rowValues_[ITEM_FLASH] = buf;
  // The profile names a boot default; boards that probe their panel (Picco,
  // Sticky) can run another driver, and the driver knows which.
  const char* liveController = display.controllerName();
  rowValues_[ITEM_DISPLAY] =
      liveController ? liveController : displayControllerName(BoardConfig::ACTIVE.displayController);
#if FREEINK_DEVICE_PICCO
  const char* panel = display.panelName();
  rowValues_[ITEM_PANEL] = panel ? panel : "Unknown";
#endif
  snprintf(buf, sizeof(buf), "%ux%u", static_cast<unsigned>(BoardConfig::ACTIVE.displayWidth),
           static_cast<unsigned>(BoardConfig::ACTIVE.displayHeight));
  rowValues_[ITEM_RESOLUTION] = buf;
  const char* touch = touchControllerName(BoardConfig::ACTIVE.touch.controller);
  rowValues_[ITEM_TOUCH] = touch ? touch : "No";
  rowValues_[ITEM_FRONTLIGHT] = Frontlight.present() ? "Yes" : "No";
  rowValues_[ITEM_RTC] = halClock.isAvailable() ? "Yes" : "No";
  rowValues_[ITEM_IMU] = halTiltSensor.isAvailable() ? "Yes" : "No";
  uint8_t mac[6] = {0};
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  rowValues_[ITEM_MAC] = buf;

  // The used-space scan walks the whole FAT (seconds on a large card): answer the press with "Loading" first.
  // onEnter runs without the render lock; take it for the popup.
  {
    RenderLock lock;
    GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
  }
  // The firmware does not boot without a card, so About always has one.
  const uint64_t sdTotal = Storage.sdTotalBytes();
  rowValues_[ITEM_SD_SIZE] = formatBytes(sdTotal);
  uint64_t sdUsed = 0;
  if (Storage.sdUsedBytes(sdUsed)) {
    rowValues_[ITEM_SD_USED] = formatBytes(sdUsed);
    rowValues_[ITEM_SD_FREE] = formatBytes(sdUsed <= sdTotal ? sdTotal - sdUsed : 0);
  } else {
    rowValues_[ITEM_SD_USED] = rowValues_[ITEM_SD_FREE] = "Error.";
  }

  if (UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31)) {
    const HalMemory::HeapStats heap = HalMemory::getDefaultHeap();
    snprintf(buf, sizeof(buf), "%lu KiB", static_cast<unsigned long>(heap.freeBytes / 1024U));
    rowValues_[ITEM_FREE_HEAP] = buf;
    snprintf(buf, sizeof(buf), "%lu KiB", static_cast<unsigned long>(heap.largestBlockBytes / 1024U));
    rowValues_[ITEM_LARGEST_BLOCK] = buf;
  }
}

void AboutActivity::buildScreen(UiScreen& screen) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const bool windows31 = UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31);
  if (windows31) {
    const Rect frame = windows31AboutFrame(renderer);
    setWindowBodyMargin(screen, renderer,
                        Windows31Theme::windowBodyRect(frame, Windows31Theme::windowTitleBarHeight(renderer)));
  } else {
    screen.setContentMarginFromScreen(fui::Insets{static_cast<int16_t>(metrics.topPadding + metrics.headerHeight), 0,
                                                  static_cast<int16_t>(metrics.buttonHintsHeight), 0});
  }
  screen.spacer(static_cast<int16_t>(metrics.verticalSpacing));

  for (int i = 0; i < listCount(); i++) {
    rowItems_[i].value = rowValues_[i].c_str();
  }

  fui::ListProps props;
  props.items = rowItems_;
  props.count = static_cast<uint16_t>(listCount());
  props.action = ACTION_ROW;
  props.inputMask = fui::InputTouch;  // physical buttons stay in loop()
  props.valueInset = 8;
  props.labelText = screen.theme().smallText;
  props.labelText.maxLines = 1;
  if (windows31) {
    props.scrollIndicatorWidth = 6;
    props.scrollIndicatorInset = 1;
  }
  syncListViewport(screen, props);
  screen.list(props);
}

void AboutActivity::drawChrome() {
  if (!UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31)) {
    UiListActivity::drawChrome();
    return;
  }
  GUI.drawHeader(renderer, UITheme::getInstance().getHeaderRect(renderer, true, false), "");
  Windows31Theme::drawWindowFrame(renderer, windows31AboutFrame(renderer), tr(STR_WIN31_ABOUT_WINDOWS), true);
}

void AboutActivity::drawFooter() {
  if (!UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31)) {
    UiListActivity::drawFooter();
    return;
  }
  if (listCount() > std::max(1, nav.visibleRows)) {
    Windows31Theme::drawScrollArrows(
        renderer,
        Windows31Theme::windowBodyRect(windows31AboutFrame(renderer), Windows31Theme::windowTitleBarHeight(renderer)));
  }
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  Windows31Theme::drawWindows31ButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}
