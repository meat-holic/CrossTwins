#pragma once

#include <ArduinoJson.h>

#include "util/ParagraphIndentMigration.h"

namespace paragraph_indent {

inline constexpr char LEGACY_KEY[] = "paragraphIndentSpaces";
inline constexpr char CURRENT_KEY[] = "paragraphIndentation";
inline constexpr int LEGACY_MAX_WIDTH = PARAGRAPH_INDENT_OPTION_FIVE - PARAGRAPH_INDENT_OPTION_ZERO;

constexpr uint8_t legacyWidth(const uint8_t option) {
  const auto width = paragraphIndentWidth(option);
  return width == PARAGRAPH_INDENT_OFF ? 0 : width;
}

inline void writeJson(JsonDocument& doc, const uint8_t option) {
  doc[CURRENT_KEY] = option;
  doc[LEGACY_KEY] = legacyWidth(option);
}

// Returns true when the stored keys need to be rewritten together.
inline bool readJson(const JsonVariantConst doc, uint8_t& option, const bool extraParagraphSpacing) {
  const auto legacy = doc[LEGACY_KEY];
  const auto current = doc[CURRENT_KEY];
  if (current.is<uint8_t>() && current.as<uint8_t>() < PARAGRAPH_INDENT_OPTION_COUNT) {
    option = current.as<uint8_t>();
    return !legacy.is<int>() || legacy.as<int>() != legacyWidth(option);
  }
  option = migrateParagraphIndentOption(legacy.is<int>(), legacy.as<int>(), extraParagraphSpacing);
  return true;
}

inline bool readWebRequest(const JsonVariantConst doc, uint8_t& option) {
  const auto current = doc[CURRENT_KEY];
  if (current.is<uint8_t>() && current.as<uint8_t>() < PARAGRAPH_INDENT_OPTION_COUNT) {
    option = current.as<uint8_t>();
    return true;
  }
  const auto legacy = doc[LEGACY_KEY];
  if (!legacy.is<uint8_t>() || legacy.as<uint8_t>() > LEGACY_MAX_WIDTH) return false;
  option = legacy.as<uint8_t>() + PARAGRAPH_INDENT_OPTION_ZERO;
  return true;
}

inline void writeLegacyWebSetting(JsonDocument& doc, const uint8_t option, const char* name) {
  // A row without a category is visible to API clients and hidden on the settings page.
  doc["key"] = LEGACY_KEY;
  doc["name"] = name;
  doc["type"] = "value";
  doc["value"] = legacyWidth(option);
  doc["min"] = 0;
  doc["max"] = LEGACY_MAX_WIDTH;
  doc["step"] = 1;
}

}  // namespace paragraph_indent
