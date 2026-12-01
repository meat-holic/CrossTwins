"""Source contract checks for the reader width and shared viewport settings."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]


class ReaderLayoutContractTest(unittest.TestCase):
    def test_paragraph_width_keeps_the_existing_persisted_setting(self):
        settings_header = (ROOT / "src/CrossPointSettings.h").read_text(encoding="utf-8")
        settings_list = (ROOT / "src/SettingsList.cpp").read_text(encoding="utf-8")
        text_activity = (ROOT / "src/activities/settings/TextSettingsActivity.cpp").read_text(encoding="utf-8")
        web_server = (ROOT / "src/network/CrossPointWebServer.cpp").read_text(encoding="utf-8")
        web_settings = (ROOT / "src/network/html/SettingsPage.html").read_text(encoding="utf-8")
        english = (ROOT / "lib/I18n/translations/english.yaml").read_text(encoding="utf-8")
        korean = (ROOT / "lib/I18n/translations/korean.yaml").read_text(encoding="utf-8")

        self.assertIn("SCREEN_MARGIN_MIN = 5", settings_header)
        self.assertIn("SCREEN_MARGIN_MAX = 40", settings_header)
        self.assertIn("screenMargin = SCREEN_MARGIN_MIN", settings_header)
        self.assertIn(
            'SettingInfo::Value(StrId::STR_PARAGRAPH_WIDTH, &CrossPointSettings::screenMargin,', settings_list
        )
        self.assertIn('"screenMargin", StrId::STR_CAT_READER)', settings_list)
        self.assertIn("optionPopup_.show(StrId::STR_PARAGRAPH_WIDTH", text_activity)
        self.assertIn("readerLayout::paragraphWidthLevelFromScreenMargin", text_activity)
        self.assertIn("screenMarginAfterParagraphWidthLevelSelection", text_activity)
        self.assertIn("if (selectedMargin == SETTINGS.screenMargin) return;", text_activity)
        self.assertIn("std::to_string(level)", text_activity)
        self.assertIn("idx + 1, MARGIN_MIN, MARGIN_MAX", text_activity)
        self.assertIn('STR_PARAGRAPH_WIDTH: "Paragraph Width"', english)
        self.assertIn('STR_PARAGRAPH_WIDTH: "문단 너비"', korean)

        self.assertNotIn("readerLayout::paragraphWidthLevelFromScreenMargin", web_server)
        self.assertNotIn("readerLayout::screenMarginFromParagraphWidthLevel", web_server)
        self.assertIn("function paragraphWidthLevelForMargin(setting, margin)", web_settings)
        self.assertIn("function paragraphWidthMarginForLevel(setting, level)", web_settings)
        self.assertIn("function settingRangeForUi(setting)", web_settings)
        self.assertIn("{ min: 1, max: paragraphWidthLevelCount(setting), step: 1 }", web_settings)
        self.assertIn("setting.key === 'screenMargin' ? ' required' : ''", web_settings)
        self.assertIn("paragraphWidthControl.reportValidity()", web_settings)
        self.assertIn("function settingValueForUi(setting, value)", web_settings)
        self.assertIn("function settingValueForApi(setting, value)", web_settings)
        self.assertIn("settingValueForUi(s, s.value)", web_settings)
        self.assertIn("settingValueForApi(s, current)", web_settings)
        self.assertIn("originalValues[s.key] = settingValueForUi(s, s.value)", web_settings)

    def test_vertical_balance_and_widow_policy_use_the_shared_reader_path(self):
        reader = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text(encoding="utf-8")
        render_spec = (ROOT / "lib/Epub/Epub/ReaderRenderSpec.h").read_text(encoding="utf-8")

        self.assertIn("readerLayout::calculateViewport", reader)
        self.assertNotIn("top += SETTINGS.screenMargin", reader)
        self.assertNotIn("orientedMarginTop += SETTINGS.screenMargin", reader)
        self.assertNotIn("orientedMarginBottom += SETTINGS.screenMargin", reader)
        self.assertNotIn("hasEpubExtension(bookPath)", reader)
        self.assertNotIn("resolveWidowOrphanControlForFormat", reader)
        self.assertIn("return SETTINGS.readerRenderSpec(viewportWidth, viewportHeight);", reader)
        self.assertIn("bool widowOrphanControlEnabled = true;", render_spec)

    def test_preview_margin_remains_horizontal_only(self):
        preview = (ROOT / "src/activities/settings/TextSettingsPreview.cpp").read_text(encoding="utf-8")

        self.assertIn("const int textLeft = left + SETTINGS.screenMargin;", preview)
        self.assertIn("const int textWidth = width - 2 * SETTINGS.screenMargin;", preview)
        self.assertEqual(preview.count("SETTINGS.screenMargin"), 3)


if __name__ == "__main__":
    unittest.main()
