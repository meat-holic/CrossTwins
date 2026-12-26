#include "CrossPointSettings.h"

#include <BlePageTurnerJson.h>
#include <BoardConfig.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>
#include <ObfuscationUtils.h>
#include <VectorFontSupport.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <limits>
#include <string>

#include "I18nKeys.h"
#include "ReaderFontSizes.h"
#include "ReaderLineSpacing.h"
#include "SettingsList.h"
#include "fontIds.h"
#include "util/MinimalHomeSettingsJson.h"
#include "util/PluginLocations.h"
#include "util/ReaderLineSpacingJson.h"
#include "util/UiFontSettingsJson.h"

static_assert(minimal_home_settings::kAlignmentCount == CrossPointSettings::MINIMAL_MENU_ALIGNMENT_COUNT);
static_assert(minimal_home_settings::kDefaultAlignment == CrossPointSettings::MINIMAL_MENU_ALIGN_LEFT);

namespace {

// Stack buffer for "<key>_obf" key construction — avoids a std::string
// allocation per obfuscated setting on every save and load.
constexpr size_t OBF_KEY_BUF = 64;

// Null-terminated copy into a fixed-size settings field.
void copyToField(char* dest, const char* src, const size_t maxLen) {
  strncpy(dest, src, maxLen - 1);
  dest[maxLen - 1] = '\0';
}

}  // namespace

void CrossPointSettings::validateFrontButtonMapping(CrossPointSettings& settings) {
  const uint8_t mapping[] = {settings.frontButtonBack, settings.frontButtonConfirm, settings.frontButtonLeft,
                             settings.frontButtonRight};
  // Without Left/Right keys the remap screen is hidden, so a mapping carried over
  // on the SD card from another device could not be undone on this one.
  bool valid = BoardConfig::hasHorizontalKeys();
  for (size_t i = 0; valid && i < 4; i++) {
    for (size_t j = i + 1; j < 4; j++) {
      if (mapping[i] == mapping[j]) {
        valid = false;
        break;
      }
    }
  }
  if (!valid) {
    settings.frontButtonBack = FRONT_HW_BACK;
    settings.frontButtonConfirm = FRONT_HW_CONFIRM;
    settings.frontButtonLeft = FRONT_HW_LEFT;
    settings.frontButtonRight = FRONT_HW_RIGHT;
  }
}

uint8_t CrossPointSettings::sleepTimeoutEnumToMinutes(const uint8_t legacyValue) {
  switch (legacyValue) {
    case SLEEP_1_MIN:
      return 1;
    case SLEEP_5_MIN:
      return 5;
    case SLEEP_15_MIN:
      return 15;
    case SLEEP_30_MIN:
      return 30;
    case SLEEP_10_MIN:
    default:
      return 10;
  }
}

void CrossPointSettings::toJson(JsonDocument& doc) const {
  const CrossPointSettings& s = *this;

  auto visit = [&](const SettingInfo& info) {
    if (!info.key) return;
    if (info.valuePtr == &CrossPointSettings::lineSpacing) return;
    // Dynamic entries (KOReader etc.) are stored in their own files — skip.
    if (!info.valuePtr && !info.stringOffset) return;

    if (info.stringOffset) {
      const char* strPtr = (const char*)&s + info.stringOffset;
      if (info.obfuscated) {
        char obfKey[OBF_KEY_BUF];
        snprintf(obfKey, sizeof(obfKey), "%s_obf", info.key);
        doc[obfKey] = obfuscation::obfuscateToBase64(strPtr);
      } else {
        doc[info.key] = strPtr;
      }
    } else {
      doc[info.key] = s.*(info.valuePtr);
    }
  };
  forEachBaseSetting(visit);
  reader_line_spacing::writeJson(doc, s.lineSpacing);

  // Keep old firmware readable: its 0 still means no forced indent and cannot
  // represent the new distinction between Off and numeric zero.
  const uint8_t legacyIndent = s.getParagraphIndentSpaces();
  doc["paragraphIndentSpaces"] = legacyIndent == PARAGRAPH_INDENT_OFF ? 0 : legacyIndent;

  // Front button remap — managed by RemapFrontButtons sub-activity, not in SettingsList.
  doc["frontButtonBack"] = frontButtonBack;
  doc["frontButtonConfirm"] = frontButtonConfirm;
  doc["frontButtonLeft"] = frontButtonLeft;
  doc["frontButtonRight"] = frontButtonRight;
  // Font family and size — both use dynamic getter/setters in SettingsList (the
  // option lists depend on the SD font registry), so the generic loop skips them.
  doc["fontFamily"] = STORED_PRETENDARD;
  doc["fontSize"] = fontPointSize;
  // SD card font family name — not in SettingsList, save manually
  if (sdFontFamilyName[0] != '\0') {
    doc["sdFontFamilyName"] = sdFontFamilyName;
  }
  if (uiFontFamilyName[0] || !legacyUiFontPath[0]) {
    doc["uiFontFamilyName"] = uiFontFamilyName;
  } else {
    doc["uiSdFontPath"] = legacyUiFontPath;
  }
  // Dictionary folder name — uses dynamic getter/setter in SettingsList, save manually
  if (dictionaryName[0] != '\0') {
    doc["dictionaryName"] = dictionaryName;
  }
  // The displayed option list varies by board, so this setting uses a dynamic
  // display-index mapping and is skipped by the generic persistence loop.
  doc["longPressMenuFunction"] = longPressMenuFunction;
  doc["shortPwrBtn"] = shortPwrBtn;
  // The theme picker maps display positions separately on boards without PSRAM.
  doc["uiTheme"] = uiTheme;
  minimal_home_settings::writeJson(doc, minimalMenuAlignment, minimalHomeBackgroundPath);
  doc["doublePwrBtn"] = doublePwrBtn;

  // Language -- managed by LanguageSelectActivity, not in SettingsList.
  // Stored as an ISO code string for stability across enum reorders.
  doc["language"] = (language < getLanguageCount()) ? LANGUAGE_CODES[language] : "EN";

  // A uint16_t mask, so it does not fit the uint8_t generic loop. Omitted while
  // unconfigured, so the default keeps following the UI language.
  if (keyboardLayouts != 0) {
    doc["keyboardLayouts"] = keyboardLayouts;
  }

  doc["slideshowIntervalSeconds"] = slideshowIntervalSeconds;

  bleturner::writeJson(ble, doc);
}

bool CrossPointSettings::fromJson(JsonVariantConst doc) {
  CrossPointSettings& s = *this;
  bool needsResave = false;

  auto clamp = [](uint8_t val, uint8_t maxVal, uint8_t def) -> uint8_t { return val < maxVal ? val : def; };

  auto visit = [&](const SettingInfo& info) {
    if (!info.key) return;
    if (info.valuePtr == &CrossPointSettings::lineSpacing) return;
    // Dynamic entries (KOReader etc.) are stored in their own files — skip.
    if (!info.valuePtr && !info.stringOffset) return;

    if (info.stringOffset) {
      // destPtr starts out holding the struct-initializer default; it stays that
      // way unless the document actually carries a value for this key.
      char* destPtr = (char*)&s + info.stringOffset;
      if (info.stringMaxLen == 0) {
        LOG_ERR("CPS", "Misconfigured SettingInfo: stringMaxLen is 0 for key '%s'", info.key);
        destPtr[0] = '\0';
        needsResave = true;
        return;
      }

      bool loaded = false;
      if (info.obfuscated) {
        char obfKey[OBF_KEY_BUF];
        snprintf(obfKey, sizeof(obfKey), "%s_obf", info.key);
        bool ok = false;
        bool tooLong = false;
        const std::string decoded =
            obfuscation::deobfuscateFromBase64(doc[obfKey] | "", info.stringMaxLen - 1, &ok, &tooLong);
        if (tooLong) {
          LOG_ERR("CPS", "Oversized obfuscated value for key '%s'", info.key);
          needsResave = true;
        }
        if (ok && !decoded.empty()) {
          copyToField(destPtr, decoded.c_str(), info.stringMaxLen);
          loaded = true;
        }
      }
      if (!loaded) {
        // Read as const char*, never `| std::string(...)`: ArduinoJson's
        // std::string converter drags a per-TU copy of the serializer into
        // flash. See the note in PersistableStore.h.
        const char* raw = doc[info.key].is<const char*>() ? doc[info.key].as<const char*>() : nullptr;
        if (raw) {
          // Obfuscated field recovered from a legacy plaintext value -> resave.
          if (info.obfuscated && strcmp(raw, destPtr) != 0) needsResave = true;
          copyToField(destPtr, raw, info.stringMaxLen);
        }
      }
    } else {
      const uint8_t fieldDefault = s.*(info.valuePtr);  // struct-initializer default, read before we overwrite it
      uint8_t v = doc[info.key] | fieldDefault;
      if (info.type == SettingType::ENUM) {
        v = clamp(v, (uint8_t)info.enumLabels().size(), fieldDefault);
      } else if (info.type == SettingType::TOGGLE) {
        v = clamp(v, (uint8_t)2, fieldDefault);
      } else if (info.type == SettingType::VALUE) {
        if (v < info.valueRange.min)
          v = info.valueRange.min;
        else if (v > info.valueRange.max)
          v = info.valueRange.max;
      }
      s.*(info.valuePtr) = v;
    }
  };
  forEachBaseSetting(visit);
  const uint8_t storedTheme = doc["uiTheme"] | static_cast<uint8_t>(uiTheme);
  uiTheme = clamp(storedTheme, static_cast<uint8_t>(UI_THEME_COUNT), LYRA);
  if (storedTheme != uiTheme) needsResave = true;
  needsResave |= minimal_home_settings::readJson(doc, minimalMenuAlignment, minimalHomeBackgroundPath,
                                                 sizeof(minimalHomeBackgroundPath));
  needsResave |= reader_line_spacing::readJson(doc, lineSpacing, LINE_COMPRESSION_COUNT, LINE_SPACING_120);

  // Keep landscape swapping opt-in when loading older settings.
  if (doc["sideButtonFollowOrientation"].isNull()) {
    sideButtonFollowOrientation = 0;
    needsResave = true;
  }

  // Plugin System did not exist in older settings files. Preserve the behavior
  // of users who already have SD plugins installed, while keeping the new
  // default disabled on clean installs.
  if (doc["pluginsEnabled"].isNull()) {
    pluginsEnabled = PluginLocations::anyPluginInstalledOnDisk() ? 1 : 0;
    needsResave = true;
  }

  const auto indentSpaces = doc["paragraphIndentSpaces"];
  const bool hasSavedWidth = indentSpaces.is<int>();
  const int savedWidth = hasSavedWidth ? indentSpaces.as<int>() : 0;
  const auto indentOption = doc["paragraphIndentation"];
  const bool hasSavedOption = indentOption.is<int>() && indentOption.as<int>() >= 0 &&
                              indentOption.as<int>() < PARAGRAPH_INDENT_OPTION_COUNT;
  if (!hasSavedOption) {
    paragraphIndentation = migrateParagraphIndentOption(hasSavedWidth, savedWidth, extraParagraphSpacing != 0);
    needsResave = true;
  }

  // Older files stored one combined touch mode under "touchReaderControls":
  // 0=off, 1=tap, 2=swipe, 3=inverted tap. Split it into the master toggle
  // plus the per-direction gesture pair (the generic loop above already folded
  // out-of-range toggle values back to the On default).
  if (doc["pageTurnGesture"].isNull() && doc["previousPageGesture"].isNull() &&
      doc["touchReaderControls"].is<uint8_t>()) {
    const uint8_t mode = doc["touchReaderControls"].as<uint8_t>();
    if (mode >= 1 && mode <= 3) {
      touchReaderControls = TOUCH_READER_ON;
      pageTurnGesture = mode == 1 ? TAP_ONLY : mode == 2 ? SWIPE_ONLY : INVERTED_TAP;
      previousPageGesture = pageTurnGesture;
      needsResave = true;
    }
  }

  if (doc["sleepTimeoutMinutes"].isNull() && !doc["sleepTimeout"].isNull()) {
    const uint8_t legacyValue =
        clamp(doc["sleepTimeout"] | (uint8_t)SLEEP_10_MIN, SLEEP_TIMEOUT_COUNT, (uint8_t)SLEEP_10_MIN);
    sleepTimeoutMinutes = sleepTimeoutEnumToMinutes(legacyValue);
    needsResave = true;
  }
  // Front button remap — managed by RemapFrontButtons sub-activity, not in SettingsList.
  frontButtonBack = clamp(doc["frontButtonBack"] | (uint8_t)FRONT_HW_BACK, FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_BACK);
  frontButtonConfirm =
      clamp(doc["frontButtonConfirm"] | (uint8_t)FRONT_HW_CONFIRM, FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_CONFIRM);
  frontButtonLeft = clamp(doc["frontButtonLeft"] | (uint8_t)FRONT_HW_LEFT, FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_LEFT);
  frontButtonRight =
      clamp(doc["frontButtonRight"] | (uint8_t)FRONT_HW_RIGHT, FRONT_BUTTON_HARDWARE_COUNT, FRONT_HW_RIGHT);
  validateFrontButtonMapping(s);

  // Reader font size — an actual point size since 1.5. Files written by 1.4 and
  // earlier hold the old SMALL/MEDIUM/LARGE/EXTRA_LARGE slot in 0..3; no font is
  // renderable at those sizes, so the range is unambiguous and folds to the
  // point sizes those slots used to mean. Drop this once 1.4 upgrades are done.
  uint8_t storedFontSize = doc["fontSize"] | DEFAULT_FONT_POINT_SIZE;
  if (storedFontSize <= LEGACY_FONT_SIZE_MAX) {
    storedFontSize = 12 + storedFontSize * 2;  // 0,1,2,3 -> 12,14,16,18
    needsResave = true;
  }
  fontPointSize = storedFontSize;

  // Font family — uses dynamic getter/setter in SettingsList so the generic loop skips it.
  const uint8_t storedFontFamily = doc["fontFamily"] | STORED_PRETENDARD;
  fontFamily = PRETENDARD;
  // These controls use board-specific display-index mappings and are skipped by
  // the generic settings loop. Persisted action IDs remain stable across boards.
  longPressMenuFunction = clamp(doc["longPressMenuFunction"] | (uint8_t)LP_MENU_DISABLED,
                                (uint8_t)LONG_PRESS_MENU_FUNCTION_COUNT, (uint8_t)LP_MENU_DISABLED);
  shortPwrBtn = clamp(doc["shortPwrBtn"] | (uint8_t)IGNORE, (uint8_t)SHORT_PWRBTN_COUNT, (uint8_t)IGNORE);
  const uint8_t legacyDoublePwrBtn = doc["doubleClickPwrLight"].isNull()         ? defaultDoublePwrBtn()
                                     : (doc["doubleClickPwrLight"] | (uint8_t)1) ? (uint8_t)PWR_FRONTLIGHT
                                                                                 : (uint8_t)IGNORE;
  doublePwrBtn = clamp(doc["doublePwrBtn"] | legacyDoublePwrBtn, (uint8_t)SHORT_PWRBTN_COUNT, defaultDoublePwrBtn());
  if (BoardConfig::hasHomeKey() && doc["homeButtonLongPressAction"].isNull() &&
      !doc["longPressMenuFunction"].isNull()) {
    static constexpr HomeButtonAction LEGACY[] = {HomeButtonAction::Sync,       HomeButtonAction::Ignore,
                                                  HomeButtonAction::Bookmark,   HomeButtonAction::Dictionary,
                                                  HomeButtonAction::ReaderMenu, HomeButtonAction::CreateClipping};
    if (s.longPressMenuFunction < sizeof(LEGACY) / sizeof(LEGACY[0])) {
      s.homeButtonLongPressAction = static_cast<uint8_t>(LEGACY[s.longPressMenuFunction]);
      needsResave = true;
    }
  }

  // SD card font family name — not in SettingsList, load manually
  const char* sfn = doc["sdFontFamilyName"] | "";
  strncpy(sdFontFamilyName, sfn, sizeof(sdFontFamilyName) - 1);
  sdFontFamilyName[sizeof(sdFontFamilyName) - 1] = '\0';
  const char* savedUiFont = doc["uiFontFamilyName"] | "";
  copyToField(uiFontFamilyName, strlen(savedUiFont) < sizeof(uiFontFamilyName) ? savedUiFont : "",
              sizeof(uiFontFamilyName));
  const char* legacyPath = ui_font_settings::legacyPath(doc, sizeof(uiFontFamilyName), sizeof(legacyUiFontPath));
  copyToField(legacyUiFontPath, legacyPath ? legacyPath : "", sizeof(legacyUiFontPath));
  if (sdFontFamilyName[0] == '\0') {
    switch (storedFontFamily) {
      case LEGACY_NOTOSERIF:
        copyToField(sdFontFamilyName, "NotoSerif", sizeof(sdFontFamilyName));
        break;
      case LEGACY_OPENDYSLEXIC:
        copyToField(sdFontFamilyName, "OpenDyslexic", sizeof(sdFontFamilyName));
        break;
    }
  }
  if (storedFontFamily != STORED_PRETENDARD) needsResave = true;
  // Dictionary folder name — uses dynamic getter/setter in SettingsList, load manually
  copyToField(dictionaryName, doc["dictionaryName"] | "", sizeof(dictionaryName));
  // Language -- unsupported saved codes resolve to English and are rewritten.
  if (doc["language"].is<const char*>()) {
    const char* savedLanguage = doc["language"].as<const char*>();
    const Language resolvedLanguage = I18n::languageFromCode(savedLanguage);
    language = static_cast<uint8_t>(resolvedLanguage);
    if (strcmp(savedLanguage, LANGUAGE_CODES[language]) != 0) needsResave = true;
  }

  // Absent means unconfigured, which is the default.
  if (doc["keyboardLayouts"].is<uint16_t>()) {
    keyboardLayouts = doc["keyboardLayouts"].as<uint16_t>();
  }

  slideshowIntervalSeconds = 60;
  if (doc["slideshowIntervalSeconds"].is<int>()) {
    const int saved = doc["slideshowIntervalSeconds"].as<int>();
    slideshowIntervalSeconds = static_cast<uint16_t>(std::clamp(saved, static_cast<int>(MIN_SLIDESHOW_INTERVAL_SECONDS),
                                                                static_cast<int>(MAX_SLIDESHOW_INTERVAL_SECONDS)));
  }

  if (!bleturner::readJson(ble, doc)) {
    needsResave = true;
  }

  if (needsResave && !legacyUiFontPath[0]) {
    LOG_DBG("CPS", "Resaving settings to update format");
    requestResave();
  }

  LOG_DBG("CPS", "Settings loaded from file");

  return true;
}

CrossPointSettings::StatusBarSpec CrossPointSettings::statusBarSpec() const {
  StatusBarSpec spec;
  spec.showChapterPageCount = statusBarChapterPageCount != 0;
  spec.showBookProgressPercent = statusBarBookProgressPercentage != 0;
  spec.titleMode = statusBarTitle;
  spec.showBattery = statusBarBattery != 0;
  spec.showBatteryPercent = hideBatteryPercentage == HIDE_NEVER;
  spec.clockMode = statusBarClock;
  spec.clock12h = clockFormat == 1;
  spec.progressBarMode = statusBarProgressBar;
  spec.progressBarHeightPx =
      statusBarProgressBar != HIDE_PROGRESS ? static_cast<uint8_t>((statusBarProgressBarThickness + 1) * 2) : 0;
  spec.xtcMode = xtcStatusBarMode;
  return spec;
}

ReaderRenderSpec CrossPointSettings::readerRenderSpec(const uint16_t viewportWidth,
                                                      const uint16_t viewportHeight) const {
  ReaderRenderSpec spec;
  spec.fontId = getReaderFontId();
  spec.lineCompression = getReaderLineCompression();
  spec.characterSpacing = getCharacterSpacing();
  spec.wordSpacingPercent = wordSpacing;
  spec.extraParagraphSpacing = extraParagraphSpacing != 0;
  spec.paragraphIndentSpaces = getParagraphIndentSpaces();
  spec.paragraphAlignment = paragraphAlignment;
  spec.viewportWidth = viewportWidth;
  spec.viewportHeight = viewportHeight;
  spec.hyphenationEnabled = hyphenationEnabled != 0;
  spec.embeddedStyle = embeddedStyle != 0;
  // Same layout as Display, so switching between them keeps the section cache.
  spec.imageRendering = imageRendering == IMAGES_DISPLAY_BW ? static_cast<uint8_t>(IMAGES_DISPLAY) : imageRendering;
  spec.focusReadingEnabled = focusReadingEnabled != 0;
  spec.bionicReadingStage = focusReadingEnabled ? bionicReadingStage : 5;
  spec.widowOrphanControlEnabled = widowOrphanControlEnabled != 0;
#if CROSSPOINT_VECTOR_FONTS
  if (spec.embeddedStyle && publisherFonts <= static_cast<uint8_t>(PublisherFonts::All)) {
    spec.publisherFonts = static_cast<PublisherFonts>(publisherFonts);
  }
#endif
  return spec;
}

void CrossPointSettings::migrateLegacyUiFont(const SdCardFontRegistry& registry,
                                             bool (*supportsUiFont)(const SdCardFontFamilyInfo&)) {
  if (!legacyUiFontPath[0] || uiFontFamilyName[0]) return;

  std::lock_guard<std::mutex> lock(storeMutex);
  // Patch only the UI font setting, preserving settings unknown to this firmware.
  JsonDocument doc;
  if (!readDocFromFile(getFilePath(), doc)) return;
  const char* familyName =
      ui_font_settings::migrate(doc, sizeof(uiFontFamilyName), sizeof(legacyUiFontPath), [&](const char* path) {
        char installedPath[SdCardFontFamilyInfo::PATH_BUFFER_SIZE];
        for (const auto& family : registry.getFamilies()) {
          if (family.vector || !supportsUiFont(family)) continue;
          for (const auto& file : family.files) {
            if (family.filePath(file, installedPath, sizeof(installedPath)) && strcmp(path, installedPath) == 0 &&
                Storage.exists(installedPath)) {
              return family.name.c_str();
            }
          }
        }
        return static_cast<const char*>(nullptr);
      });
  if (!familyName || !writeDocToFile(getFilePath(), doc)) return;
  copyToField(uiFontFamilyName, familyName, sizeof(uiFontFamilyName));
  legacyUiFontPath[0] = '\0';
}

float CrossPointSettings::getReaderLineCompression() const {
  return LINE_SPACING_MULTIPLIERS[lineSpacing < LINE_COMPRESSION_COUNT ? lineSpacing : LINE_SPACING_120];
}

unsigned long CrossPointSettings::getSleepTimeoutMs() const {
  if (sleepTimeoutMinutes >= SLEEP_TIMEOUT_NEVER_MINUTES) return 0UL;
  const uint8_t minutes =
      std::clamp(sleepTimeoutMinutes, MIN_SLEEP_TIMEOUT_MINUTES, static_cast<uint8_t>(SLEEP_TIMEOUT_NEVER_MINUTES - 1));
  return static_cast<unsigned long>(minutes) * 60UL * 1000UL;
}

int CrossPointSettings::getRefreshFrequency() const {
  switch (refreshFrequency) {
    case REFRESH_1:
      return 1;
    case REFRESH_5:
      return 5;
    case REFRESH_10:
      return 10;
    case REFRESH_15:
    default:
      return 15;
    case REFRESH_30:
      return 30;
    case REFRESH_NEVER:
      // Effectively disables the periodic full refresh; the page counter
      // counts down from here and never reaches the threshold in practice.
      return std::numeric_limits<int>::max();
  }
}

void CrossPointSettings::clearSdFontFamily() {
  sdFontFamilyName[0] = '\0';
  fontPointSize =
      snapToNearestPointSize(BUILTIN_READER_POINT_SIZES, std::size(BUILTIN_READER_POINT_SIZES), fontPointSize);
  saveToFile();
}

int CrossPointSettings::getReaderFontId() const { return getReaderFontId(fontPointSize); }

int CrossPointSettings::getReaderFontId(const uint8_t pointSize) const {
  // Check SD card font first
  if (sdFontFamilyName[0] != '\0' && sdFontIdResolver) {
    int id = sdFontIdResolver(sdFontResolverCtx, sdFontFamilyName, pointSize);
    if (id != 0) return id;
    // Fall through to built-in if SD font not found
  }

  // The built-in family is a single 10 pt resource. SD font resolution above
  // retains the user's selected family and point size when it is available.
  return BUILTIN_READER_FONT_ID;
}
