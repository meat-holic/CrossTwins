"""Static contract checks for the persisted cross-format widow/orphan setting."""

from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[1]


class WidowOrphanSettingTest(unittest.TestCase):
    def test_default_is_enabled_and_generic_json_preserves_it(self):
        settings_header = (ROOT / "src/CrossPointSettings.h").read_text(encoding="utf-8")
        settings_list = (ROOT / "src/SettingsList.cpp").read_text(encoding="utf-8")
        settings_json = (ROOT / "src/CrossPointSettings.cpp").read_text(encoding="utf-8")

        self.assertIn("uint8_t widowOrphanControlEnabled = 1;", settings_header)
        normalized_settings_list = " ".join(settings_list.split())
        self.assertIn(
            'SettingInfo::Toggle(StrId::STR_WIDOW_ORPHAN_CONTROL, &CrossPointSettings::widowOrphanControlEnabled, '
            '"widowOrphanControlEnabled"',
            normalized_settings_list,
        )
        self.assertIn("doc[info.key] = s.*(info.valuePtr);", settings_json)
        self.assertIn("uint8_t v = doc[info.key] | fieldDefault;", settings_json)

    def test_ui_exposes_inverse_toggle_with_the_required_locale_labels(self):
        activity = (ROOT / "src/activities/settings/TextSettingsActivity.cpp").read_text(encoding="utf-8")
        english = (ROOT / "lib/I18n/translations/english.yaml").read_text(encoding="utf-8")
        korean = (ROOT / "lib/I18n/translations/korean.yaml").read_text(encoding="utf-8")
        web_server = (ROOT / "src/network/CrossPointWebServer.cpp").read_text(encoding="utf-8")

        self.assertIn("visibleAssistanceRows_.push_back(AssistanceRow::WidowOrphanControl);", activity)
        self.assertIn("case AssistanceRow::WidowOrphanControl:\n      return 1;", activity)
        self.assertIn("SETTINGS.widowOrphanControlEnabled = !SETTINGS.widowOrphanControlEnabled;", activity)
        self.assertIn("case AssistanceRow::WidowOrphanControl:\n      return !SETTINGS.widowOrphanControlEnabled;", activity)
        self.assertIn('STR_WIDOW_ORPHAN_CONTROL: "Maximize Text Lines"', english)
        self.assertIn('STR_WIDOW_ORPHAN_CONTROL: "\uBCF8\uBB38 \uD589 \uCC44\uC6B0\uAE30"', korean)
        self.assertIn('STR_READING_ASSISTANCE_TAB: "Access"', english)
        self.assertIn('STR_READING_ASSISTANCE_TAB: "\uC811\uADFC\uC131"', korean)
        self.assertIn('STR_FOCUS_READING: "\uD3EC\uCEE4\uC2A4 \uB9AC\uB529"', korean)
        self.assertIn('STR_LAYOUT_ASSISTANCE: "Layout Assistance"', english)
        self.assertIn('STR_LAYOUT_ASSISTANCE: "\uC870\uD310 \uBCF4\uC870"', korean)
        self.assertIn("if (i == 0) item.sectionHeading = I18N.get(StrId::STR_READING_ASSISTANCE);", activity)
        self.assertIn(
            "if (row == AssistanceRow::WidowOrphanControl) item.sectionHeading = I18N.get(StrId::STR_LAYOUT_ASSISTANCE);",
            activity,
        )
        self.assertIn("case AssistanceRow::WidowOrphanControl:\n      return 1;", activity)
        self.assertIn("case AssistanceRow::LineTrackingButtons:\n      return 2;", activity)
        self.assertIn("setting.nameId == StrId::STR_WIDOW_ORPHAN_CONTROL ? !value : value", web_server)
        self.assertIn('doc["value"] = webToggleValue(s, static_cast<int>(SETTINGS.*(s.valuePtr)))', web_server)
        self.assertIn("webToggleValue(s, doc[s.key].as<int>() ? 1 : 0)", web_server)

    def test_reader_uses_the_saved_policy_for_all_section_formats(self):
        reader = (ROOT / "src/activities/reader/EpubReaderActivity.cpp").read_text(encoding="utf-8")
        settings = (ROOT / "src/CrossPointSettings.cpp").read_text(encoding="utf-8")

        self.assertIn("spec.widowOrphanControlEnabled = widowOrphanControlEnabled != 0;", settings)
        self.assertIn(
            "return SETTINGS.readerRenderSpec(viewportWidth, viewportHeight);",
            reader,
        )
        self.assertNotIn("resolveWidowOrphanControlForFormat", reader)
        self.assertNotIn("hasEpubExtension(bookPath)", reader)
        self.assertEqual(reader.count("SETTINGS.readerRenderSpec("), 1)
        self.assertGreaterEqual(reader.count("renderSpecForCurrentBook("), 6)


if __name__ == "__main__":
    unittest.main()
