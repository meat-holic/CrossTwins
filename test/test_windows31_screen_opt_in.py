import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


class Windows31ScreenOptInTest(unittest.TestCase):
    def read(self, relative_path):
        return (ROOT / relative_path).read_text(encoding="utf-8")

    @staticmethod
    def function_body(source, signature):
        start = source.index(signature)
        opening = source.index("{", start)
        depth = 0
        for index in range(opening, len(source)):
            if source[index] == "{":
                depth += 1
            elif source[index] == "}":
                depth -= 1
                if depth == 0:
                    return source[opening + 1 : index]
        raise AssertionError(f"Unclosed function body: {signature}")

    def test_file_browser_keeps_existing_theme_path_and_opts_in(self):
        source = self.read("src/activities/home/FileBrowserActivity.cpp")
        self.assertIn("isThemeActive(CrossPointSettings::WINDOWS_31)", source)
        self.assertIn("Windows31Theme::iconBitmap(icon)", source)
        self.assertIn("listIconFor(icon)", source)
        self.assertIn("Windows31Theme::drawWindows31ButtonHints", source)
        self.assertIn("GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4)", source)
        self.assertIn("screen.setContentMarginFromScreen(fui::Insets{", source)

    def test_library_keeps_existing_theme_path_and_opts_in(self):
        source = self.read("src/activities/library/LibraryListActivity.cpp")
        self.assertIn("Windows31Theme::iconBitmap(icon)", source)
        self.assertIn("listIconFor(icon, 32)", source)
        self.assertIn("Windows31Theme::drawWindows31ButtonHints", source)
        self.assertIn("GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4)", source)
        self.assertIn("header.title = windows31Theme ? nullptr : headerTitle()", source)

    def test_window_geometry_clamps_to_safe_content_and_preserves_body_insets(self):
        source = self.read("src/components/themes/windows31/Windows31Theme.cpp")
        self.assertIn("getScreenSafeArea(renderer, true, false)", source)
        self.assertIn("safe.y + safe.height - WINDOW_SHADOW_EXTENT", source)
        self.assertIn("std::clamp(topEdge, safe.y, safeBottom)", source)
        self.assertIn("std::clamp(bottomEdge, top, safeBottom)", source)
        self.assertIn("windowRect.y + titleBarHeight + 4", source)
        self.assertIn("windowRect.height - titleBarHeight - 7", source)

    def test_window_fill_precedes_list_content_rendering(self):
        file_browser = self.read("src/activities/home/FileBrowserActivity.cpp")
        library = self.read("src/activities/library/LibraryListActivity.cpp")
        common_render = self.read("src/activities/UiListActivity.cpp")
        for source, draw_chrome, draw_footer in (
            (file_browser, "void FileBrowserActivity::drawChrome()", "void FileBrowserActivity::drawFooter()"),
            (library, "void LibraryListActivity::drawChrome()", "void LibraryListActivity::drawFooter()"),
        ):
            self.assertIn("Windows31Theme::drawWindowFrame", self.function_body(source, draw_chrome))
            self.assertNotIn("Windows31Theme::drawWindowFrame", self.function_body(source, draw_footer))
        render = self.function_body(common_render, "void UiListActivity::render(")
        self.assertLess(render.index("drawChrome();"), render.index("renderUi();"))
        self.assertLess(render.index("renderUi();"), render.index("drawFooter();"))

    def test_tab_decoration_is_bounded_without_fail_open_clipping(self):
        library = self.read("src/activities/library/LibraryListActivity.cpp")
        text_settings = self.read("src/activities/settings/TextSettingsActivity.cpp")
        tabs = self.read("src/activities/UiTabListActivity.cpp")
        library_screen = self.function_body(library, "void LibraryListActivity::buildScreen(")
        text_screen = self.function_body(text_settings, "void TextSettingsActivity::buildScreen(")
        bounded_tab_builder = self.function_body(tabs, "void UiTabListActivity::buildTabBarWithBounds(")

        self.assertIn("buildTabBar(screen, fui::Rect", library_screen)
        self.assertIn("buildTabBar(screen, fui::Rect", text_screen)
        self.assertIn("std::max<int>(slotsRect.x, backgroundBounds->x)", bounded_tab_builder)
        self.assertIn("std::min<int>(slotsRect.right(), backgroundBounds->right())", bounded_tab_builder)
        self.assertIn("std::max<int>(tabRect.x, backgroundBounds->x)", bounded_tab_builder)
        self.assertIn("constexpr int SCREEN_EDGE_GUARD = 13", bounded_tab_builder)
        self.assertIn("tabProps.minTouchSize = 0", bounded_tab_builder)
        self.assertIn("if (tabRect.width > 0 && tabRect.height >= divider)", bounded_tab_builder)
        self.assertNotIn("setClipRect", library_screen)
        self.assertNotIn("setClipRect", text_screen)

    def test_windows31_frames_use_rotation_aware_safe_bounds(self):
        sources = (
            ("src/activities/home/FileBrowserActivity.cpp", "Rect windows31FileBrowserFrame("),
            ("src/activities/library/LibraryListActivity.cpp", "Rect windows31LibraryFrame("),
            ("src/activities/settings/SettingsListActivity.cpp", "Rect windows31SettingsFrame("),
            ("src/activities/settings/SettingsActivity.cpp", "Rect windows31SettingsFrame("),
            ("src/activities/settings/AboutActivity.cpp", "Rect windows31AboutFrame("),
        )
        for path, signature in sources:
            body = self.function_body(self.read(path), signature)
            self.assertIn("getScreenSafeArea(renderer, true, false)", body, path)
            self.assertIn("safe.y + safe.height", body, path)
            self.assertIn("getHeaderRect(renderer, true, false)", body, path)

        text_settings = self.function_body(
            self.read("src/activities/settings/TextSettingsActivity.cpp"), "Rect windows31TextSettingsFrame("
        )
        self.assertIn("getScreenSafeArea(renderer, true, false)", text_settings)
        self.assertIn("safe.y + safe.height", text_settings)

    def test_settings_screens_opt_in_to_windows31_windows_and_controls(self):
        settings_list = self.read("src/activities/settings/SettingsListActivity.cpp")
        settings = self.read("src/activities/settings/SettingsActivity.cpp")
        text_settings = self.read("src/activities/settings/TextSettingsActivity.cpp")
        about = self.read("src/activities/settings/AboutActivity.cpp")
        win31 = self.read("src/components/themes/windows31/Windows31Theme.cpp")

        self.assertIn("Windows31Theme::iconBitmap(SECTION_WINDOWS31_ICONS[i])", settings_list)
        self.assertIn("tr(STR_WIN31_CONTROL_PANEL)", self.function_body(settings_list, "void SettingsListActivity::drawChrome()"))
        self.assertIn("Windows31Theme::drawWindowFrame", self.function_body(settings, "void SettingsActivity::drawChrome()"))
        self.assertIn("Windows31Theme::setCheckboxRow", self.function_body(settings, "void SettingsActivity::buildScreen("))
        self.assertIn("Windows31Theme::setCheckboxRow", self.function_body(text_settings, "void TextSettingsActivity::buildScreen("))
        self.assertIn("Windows31Theme::drawWindowFrame", self.function_body(text_settings, "void TextSettingsActivity::drawChrome()"))
        self.assertIn("HalMemory::getDefaultHeap()", self.function_body(about, "void AboutActivity::onEnter()"))
        self.assertIn("heap.freeBytes / 1024U", self.function_body(about, "void AboutActivity::onEnter()"))
        self.assertIn("heap.largestBlockBytes / 1024U", self.function_body(about, "void AboutActivity::onEnter()"))
        self.assertIn("return UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31) ? TOTAL_ITEM_COUNT : ITEM_COUNT;",
                      self.function_body(about, "int AboutActivity::listCount() const"))
        self.assertIn("UiListActivity::drawChrome();", self.function_body(settings, "void SettingsActivity::drawChrome()"))
        self.assertIn("UiListActivity::drawFooter();", self.function_body(about, "void AboutActivity::drawFooter()"))

        checkbox = self.function_body(win31, "constexpr std::array<uint8_t, 32> checkboxBitmap(")
        self.assertIn("ink(4 + offset, 4 + offset)", checkbox)
        self.assertIn("ink(4 + offset, 11 - offset)", checkbox)

    def test_option_popup_w31_chrome_is_opt_in_and_keeps_reader_default(self):
        popup = self.read("src/components/OptionPopup.h")
        settings = self.read("src/activities/settings/SettingsActivity.cpp")
        text_settings = self.read("src/activities/settings/TextSettingsActivity.cpp")
        reader = self.read("src/activities/reader/EpubReaderMenuActivity.cpp")
        process = self.function_body(popup, "bool processRender(GfxRenderer& renderer")
        render = self.function_body(popup, "void render(GfxRenderer& renderer")

        self.assertIn("ChromeStyle chrome = ChromeStyle::ThemeDefault", popup)
        self.assertIn("chrome == ChromeStyle::Windows31", process)
        self.assertIn("GUI.drawButtonHints(renderer", process)
        self.assertIn("Windows31Theme::drawWindows31ButtonHints", process)
        self.assertIn("Windows31Theme::drawWindowFrame", render)
        self.assertIn("windowBodyRect(outer, titleBarHeight)", render)
        self.assertIn("frame.hit(popupRect, ACTION_CHROME", render)
        self.assertIn("ChromeStyle::Windows31", settings)
        self.assertIn("ChromeStyle::Windows31", text_settings)
        self.assertIn("optionPopup.processRender(renderer, mappedInput)", reader)

    def test_w31_message_boxes_have_static_icons_and_preserve_standard_message_path(self):
        popup = self.read("src/components/OptionPopup.h")
        win31 = self.read("src/components/themes/windows31/Windows31Theme.cpp")
        clear_cache = self.read("src/activities/settings/ClearCacheActivity.cpp")
        confirmation = self.read("src/activities/util/ConfirmationActivity.cpp")
        render = self.function_body(popup, "void render(GfxRenderer& renderer")

        self.assertIn("const char* messageStr", popup)
        self.assertIn("MessageIcon icon = MessageIcon::None", popup)
        self.assertIn("if (!message.empty() && !windows31)", render)
        self.assertIn("measureWrappedText(target, w31MessageText", render)
        self.assertIn("Windows31Theme::drawMessageIcon", render)
        self.assertIn("std::array<uint16_t, 16> kInformationIcon", win31)
        self.assertIn("std::array<uint16_t, 16> kWarningIcon", win31)
        self.assertIn("std::array<uint16_t, 16> kErrorIcon", win31)
        self.assertIn("OptionPopup::MessageIcon::Warning", clear_cache)
        self.assertIn("OptionPopup::MessageIcon::Warning", confirmation)

    def test_slider_dialog_uses_w31_frame_only_for_explicit_settings_opt_in(self):
        slider = self.read("src/components/UiSliderDialog.h")
        interval = self.read("src/activities/util/IntervalSelectionActivity.cpp")
        reader = self.read("src/activities/reader/EpubReaderPercentSelectionActivity.cpp")
        body = self.function_body(slider, "inline void buildSliderDialogScreen(")

        self.assertIn("bool windows31Chrome = false", slider)
        self.assertIn("spec.windows31Chrome", body)
        self.assertIn("Windows31Theme::drawWindowFrame", body)
        self.assertIn("screenRect =", body)
        self.assertIn("fui::Rect{fui::clampI16(safe.x)", body)
        self.assertIn("spec.windows31Chrome = !readerActivity && Windows31Theme::isActive()", interval)
        self.assertIn("Windows31Theme::drawWindows31ButtonHints", interval)
        self.assertNotIn("spec.windows31Chrome =", reader)
        self.assertIn("buildSliderDialogScreen(screen, uiTarget, mappedInput, spec)", reader)

    def test_network_mode_and_usb_windows_are_opt_in(self):
        network_mode = self.read("src/activities/network/NetworkModeSelectionActivity.cpp")
        usb = self.read("src/activities/network/UsbDriveActivity.cpp")
        self.assertIn("Windows31Theme::drawWindowFrame", self.function_body(network_mode, "void NetworkModeSelectionActivity::drawChrome()"))
        self.assertIn("UiListActivity::drawChrome();", self.function_body(network_mode, "void NetworkModeSelectionActivity::drawChrome()"))
        self.assertIn("Windows31Theme::drawWindows31ButtonHints", self.function_body(network_mode, "void NetworkModeSelectionActivity::drawFooter()"))
        self.assertIn("Windows31Theme::drawWindowFrame", self.function_body(usb, "void UsbDriveActivity::render("))
        self.assertIn("Windows31Theme::windowBodyRect", self.function_body(usb, "void UsbDriveActivity::buildDriveScreen("))
        self.assertIn("GUI.drawButtonHints", self.function_body(usb, "void UsbDriveActivity::render("))

    def test_wifi_windows_preserve_flow_and_bound_hosted_dialog(self):
        wifi = self.read("src/activities/network/WifiSelectionActivity.cpp")
        render = self.function_body(wifi, "void WifiSelectionActivity::render(")
        build = self.function_body(wifi, "void WifiSelectionActivity::buildListScreen(")
        dialog = self.function_body(wifi, "void WifiSelectionActivity::buildPromptDialog(")
        self.assertIn("Windows31Theme::drawWindowFrame", render)
        self.assertIn("Windows31Theme::windowBodyRect", render)
        self.assertIn("screen.setContentMarginFromScreen(windows31BodyInsets", build)
        self.assertIn("props.styles.normal.radius = 0", dialog)
        self.assertIn("Windows31Theme::drawWindows31ButtonHints", self.function_body(wifi, "void WifiSelectionActivity::drawNetworkButtonHints("))
        self.assertIn("startWifiScan()", wifi)
        self.assertIn("attemptConnection()", wifi)
        self.assertIn("onComplete(true)", wifi)

    def test_transfer_windows_keep_partial_redraw_inside_window_body(self):
        calibre = self.read("src/activities/network/CalibreConnectActivity.cpp")
        web = self.read("src/activities/network/CrossPointWebServerActivity.cpp")
        calibre_render = self.function_body(calibre, "void CalibreConnectActivity::render(")
        web_render = self.function_body(web, "void CrossPointWebServerActivity::render(")
        web_content = self.function_body(web, "void CrossPointWebServerActivity::renderServerRunning(")
        self.assertIn("Windows31Theme::drawWindowFrame", calibre_render)
        self.assertIn("renderer.displayWindow(body.x, statusTop, body.width, statusBottom - statusTop)", calibre_render)
        self.assertIn("if (!statusOnly)", calibre_render)
        self.assertIn("Windows31Theme::drawWindows31ButtonHints", calibre_render)
        self.assertIn("Windows31Theme::drawWindowFrame", web_render)
        self.assertIn("renderServerRunning(windows31 ? &body : nullptr)", web_render)
        self.assertIn("renderer.setClipRect(windowBody->x, windowBody->y, windowBody->width, windowBody->height)", web_content)
        self.assertIn("Windows31Theme::drawWindows31ButtonHints", web_content)
        self.assertIn("QrUtils::drawQrCode", web_content)


if __name__ == "__main__":
    unittest.main()
