"""Static contract checks for paragraph indent Off/zero persistence and UI mapping."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]


class ParagraphIndentSettingTest(unittest.TestCase):
    def test_new_setting_key_and_legacy_migration_are_preserved(self):
        header = (ROOT / "src/CrossPointSettings.h").read_text(encoding="utf-8")
        settings_list = (ROOT / "src/SettingsList.cpp").read_text(encoding="utf-8")
        settings_list_h = (ROOT / "src/SettingsList.h").read_text(encoding="utf-8")
        settings_cpp = (ROOT / "src/CrossPointSettings.cpp").read_text(encoding="utf-8")
        migration = (ROOT / "src/util/ParagraphIndentMigration.h").read_text(encoding="utf-8")

        self.assertIn("uint8_t paragraphIndentation = PARAGRAPH_INDENT_OPTION_TWO;", header)
        self.assertIn("uint8_t getParagraphIndentSpaces() const", header)
        self.assertIn('"paragraphIndentation"', settings_list)
        self.assertIn("PARAGRAPH_INDENT_OPTION_COUNT - 1", settings_list)
        self.assertIn("paragraphIndentLabels()", settings_list_h)
        self.assertIn("s.type = SettingType::ENUM;", settings_list_h)
        self.assertIn('doc["paragraphIndentation"]', settings_cpp)
        self.assertIn('doc["paragraphIndentSpaces"]', settings_cpp)
        self.assertIn("migrateParagraphIndentOption", settings_cpp)
        self.assertIn("doc[\"paragraphIndentSpaces\"] = legacyIndent == PARAGRAPH_INDENT_OFF ? 0 : legacyIndent;", settings_cpp)
        self.assertIn("PARAGRAPH_INDENT_OPTION_OFF", migration)
        self.assertIn("PARAGRAPH_INDENT_OPTION_ZERO", migration)

    def test_device_ui_distinguishes_off_and_zero_and_uses_effective_width(self):
        activity = (ROOT / "src/activities/settings/TextSettingsActivity.cpp").read_text(encoding="utf-8")
        settings_cpp = (ROOT / "src/CrossPointSettings.cpp").read_text(encoding="utf-8")
        preview_cpp = (ROOT / "src/activities/settings/TextSettingsPreview.cpp").read_text(encoding="utf-8")
        dictionary_cpp = (ROOT / "src/util/DictHtmlPages.cpp").read_text(encoding="utf-8")
        settings_list_h = (ROOT / "src/SettingsList.h").read_text(encoding="utf-8")

        self.assertIn("paragraphIndentLabels()", activity)
        self.assertIn("options.emplace_back(I18N.get(StrId::STR_STATE_OFF));", settings_list_h)
        self.assertIn("std::to_string(paragraphIndentWidth(option))", settings_list_h)
        self.assertIn("SETTINGS.paragraphIndentation", activity)
        self.assertIn("SETTINGS.getParagraphIndentSpaces()", activity)
        self.assertIn("spec.paragraphIndentSpaces = getParagraphIndentSpaces();", settings_cpp)
        self.assertIn("SETTINGS.getParagraphIndentSpaces()", preview_cpp)
        self.assertIn("SETTINGS.getParagraphIndentSpaces()", dictionary_cpp)


if __name__ == "__main__":
    unittest.main()
