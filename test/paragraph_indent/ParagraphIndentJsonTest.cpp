#include <ArduinoJson.h>
#include <gtest/gtest.h>

#include <string>

#include "util/ParagraphIndentJson.h"

namespace {

std::string serialize(const JsonDocument& doc) {
  std::string result;
  serializeJson(doc, result);
  return result;
}

}  // namespace

TEST(ParagraphIndentJson, MigratesLegacyWidthsAndUsesExistingDefaults) {
  JsonDocument doc;
  uint8_t option = PARAGRAPH_INDENT_OPTION_OFF;
  for (int width = 0; width <= 5; ++width) {
    ASSERT_FALSE(deserializeJson(doc, "{\"paragraphIndentSpaces\":" + std::to_string(width) + "}"));
    EXPECT_TRUE(paragraph_indent::readJson(doc.as<JsonVariantConst>(), option, false));
    EXPECT_EQ(paragraphIndentWidth(option), width);
  }
  for (const auto* invalid : {"null", "true", "1.5", "\"2\"", "{}", "[]", "2147483648"}) {
    ASSERT_FALSE(deserializeJson(doc, std::string("{\"paragraphIndentSpaces\":") + invalid + "}"));
    EXPECT_TRUE(paragraph_indent::readJson(doc.as<JsonVariantConst>(), option, false));
    EXPECT_EQ(option, PARAGRAPH_INDENT_OPTION_TWO);
    EXPECT_TRUE(paragraph_indent::readJson(doc.as<JsonVariantConst>(), option, true));
    EXPECT_EQ(option, PARAGRAPH_INDENT_OPTION_ZERO);
  }
  ASSERT_FALSE(deserializeJson(doc, "{}"));
  EXPECT_TRUE(paragraph_indent::readJson(doc.as<JsonVariantConst>(), option, false));
  EXPECT_EQ(option, PARAGRAPH_INDENT_OPTION_TWO);
  EXPECT_TRUE(paragraph_indent::readJson(doc.as<JsonVariantConst>(), option, true));
  EXPECT_EQ(option, PARAGRAPH_INDENT_OPTION_ZERO);
}

TEST(ParagraphIndentJson, RetainsCurrentSelectionsAndRepairsCompatibilityKeyOnce) {
  for (uint8_t index = 0; index < 7; ++index) {
    SCOPED_TRACE(index);
    const int expectedWidth = index == 0 ? 0 : index - 1;
    for (const auto* legacy : {"", ",\"paragraphIndentSpaces\":255", ",\"paragraphIndentSpaces\":\"0\""}) {
      JsonDocument doc;
      ASSERT_FALSE(deserializeJson(doc, "{\"paragraphIndentation\":" + std::to_string(index) + legacy + "}"));
      uint8_t option = PARAGRAPH_INDENT_OPTION_TWO;
      EXPECT_TRUE(paragraph_indent::readJson(doc.as<JsonVariantConst>(), option, false));
      EXPECT_EQ(option, index);

      JsonDocument saved;
      paragraph_indent::writeJson(saved, option);
      ASSERT_FALSE(deserializeJson(doc, serialize(saved)));
      EXPECT_EQ(doc["paragraphIndentation"].as<int>(), index);
      EXPECT_EQ(doc["paragraphIndentSpaces"].as<int>(), expectedWidth);
      option = PARAGRAPH_INDENT_OPTION_TWO;
      EXPECT_FALSE(paragraph_indent::readJson(doc.as<JsonVariantConst>(), option, false));
      EXPECT_EQ(option, index);
    }
  }
}

TEST(ParagraphIndentJson, BadCurrentKeyFallsBackToSavedWidth) {
  JsonDocument doc;
  for (const auto* invalid : {"null", "true", "1.5", "\"2\"", "{}", "[]", "-1", "7", "255", "256"}) {
    ASSERT_FALSE(deserializeJson(doc, std::string("{\"paragraphIndentSpaces\":4,\"paragraphIndentation\":") +
                                          invalid + "}"));
    uint8_t option = PARAGRAPH_INDENT_OPTION_OFF;
    EXPECT_TRUE(paragraph_indent::readJson(doc.as<JsonVariantConst>(), option, false));
    EXPECT_EQ(option, PARAGRAPH_INDENT_OPTION_FOUR);
  }
}

TEST(ParagraphIndentJson, LegacyFirmwareResaveDropsCurrentKey) {
  for (uint8_t index = 0; index < 7; ++index) {
    SCOPED_TRACE(index);
    JsonDocument saved;
    paragraph_indent::writeJson(saved, index);
    JsonDocument rebooted;
    ASSERT_FALSE(deserializeJson(rebooted, serialize(saved)));
    const int legacyWidth = rebooted["paragraphIndentSpaces"].as<int>();
    EXPECT_EQ(legacyWidth, index == 0 ? 0 : index - 1);

    uint8_t option = PARAGRAPH_INDENT_OPTION_TWO;
    EXPECT_FALSE(paragraph_indent::readJson(rebooted.as<JsonVariantConst>(), option, false));
    EXPECT_EQ(option, index);

    // Older firmware writes only the numeric key into a fresh document.
    for (int changedWidth = 0; changedWidth <= 5; ++changedWidth) {
      JsonDocument oldSave;
      oldSave["paragraphIndentSpaces"] = changedWidth;
      oldSave["extraParagraphSpacing"] = 1;
      ASSERT_FALSE(deserializeJson(rebooted, serialize(oldSave)));
      EXPECT_TRUE(paragraph_indent::readJson(rebooted.as<JsonVariantConst>(), option, true));
      EXPECT_EQ(paragraphIndentWidth(option), changedWidth);
      if (changedWidth == legacyWidth) {
        EXPECT_EQ(option, index == 0 ? PARAGRAPH_INDENT_OPTION_ZERO : index);
      }
    }
  }
}

TEST(ParagraphIndentJson, WebApiPreservesBothContracts) {
  JsonDocument request;
  for (uint8_t index = 0; index < 7; ++index) {
    SCOPED_TRACE(index);
    JsonDocument response;
    paragraph_indent::writeLegacyWebSetting(response, index, "Paragraph Indentation");
    ASSERT_FALSE(deserializeJson(request, serialize(response)));
    EXPECT_STREQ(request["key"].as<const char*>(), "paragraphIndentSpaces");
    EXPECT_STREQ(request["type"].as<const char*>(), "value");
    EXPECT_EQ(request["value"].as<int>(), index == 0 ? 0 : index - 1);
    EXPECT_EQ(request["min"].as<int>(), 0);
    EXPECT_EQ(request["max"].as<int>(), 5);
    EXPECT_EQ(request["step"].as<int>(), 1);
    EXPECT_TRUE(request["category"].isNull());

    uint8_t option = PARAGRAPH_INDENT_OPTION_TWO;
    ASSERT_FALSE(deserializeJson(request, "{\"paragraphIndentSpaces\":" + std::to_string(index ? index - 1 : 0) +
                                              "}"));
    EXPECT_TRUE(paragraph_indent::readWebRequest(request.as<JsonVariantConst>(), option));
    EXPECT_EQ(option, index ? index : PARAGRAPH_INDENT_OPTION_ZERO);
    for (const auto* legacy : {"", ",\"paragraphIndentSpaces\":5", ",\"paragraphIndentSpaces\":\"5\""}) {
      ASSERT_FALSE(deserializeJson(request, "{\"paragraphIndentation\":" + std::to_string(index) + legacy + "}"));
      EXPECT_TRUE(paragraph_indent::readWebRequest(request.as<JsonVariantConst>(), option));
      EXPECT_EQ(option, index);
    }
  }
}

TEST(ParagraphIndentJson, InvalidOrUnrelatedWebRequestsDoNotOverwriteSetting) {
  JsonDocument request;
  ASSERT_FALSE(deserializeJson(request, R"({"extraParagraphSpacing":1})"));
  uint8_t option = PARAGRAPH_INDENT_OPTION_FOUR;
  EXPECT_FALSE(paragraph_indent::readWebRequest(request.as<JsonVariantConst>(), option));
  EXPECT_EQ(option, PARAGRAPH_INDENT_OPTION_FOUR);
  for (const auto* invalid : {"null", "true", "1.5", "\"2\"", "{}", "[]", "-1", "7", "255", "256",
                              "18446744073709551615"}) {
    ASSERT_FALSE(deserializeJson(request, std::string("{\"paragraphIndentation\":") + invalid +
                                              ",\"paragraphIndentSpaces\":" + invalid + "}"));
    option = PARAGRAPH_INDENT_OPTION_FOUR;
    EXPECT_FALSE(paragraph_indent::readWebRequest(request.as<JsonVariantConst>(), option));
    EXPECT_EQ(option, PARAGRAPH_INDENT_OPTION_FOUR);

    ASSERT_FALSE(deserializeJson(request, std::string("{\"paragraphIndentation\":") + invalid +
                                              ",\"paragraphIndentSpaces\":2}"));
    EXPECT_TRUE(paragraph_indent::readWebRequest(request.as<JsonVariantConst>(), option));
    EXPECT_EQ(option, PARAGRAPH_INDENT_OPTION_TWO);
  }
  ASSERT_FALSE(deserializeJson(request, R"({"paragraphIndentSpaces":6})"));
  EXPECT_FALSE(paragraph_indent::readWebRequest(request.as<JsonVariantConst>(), option));
  EXPECT_EQ(option, PARAGRAPH_INDENT_OPTION_TWO);
}
