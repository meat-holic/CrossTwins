import re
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

    def test_windows31_saved_identity_is_valid_and_round_trips(self):
        header = self.read("src/CrossPointSettings.h")
        source = self.read("src/CrossPointSettings.cpp")
        self.assertRegex(header, r"WINDOWS_31 = 7,\s*UI_THEME_COUNT = 8")
        self.assertIn('doc["uiTheme"] = uiTheme', source)
        self.assertIn("uiTheme = clamp(storedTheme, static_cast<uint8_t>(UI_THEME_COUNT), LYRA)", source)
        self.assertIn("case CrossPointSettings::UI_THEME::WINDOWS_31",
                      self.read("src/components/UITheme.cpp"))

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
        header = self.function_body(source, "void LibraryListActivity::buildHeader(")
        self.assertIn("Windows31Theme::isActive()", header)
        self.assertIn("header.title = nullptr", header)
        self.assertIn("catalogScreenHeader(screen, renderer, headerTitle()", header)

    def test_window_geometry_clamps_to_safe_content_and_preserves_body_insets(self):
        source = self.read("src/components/themes/windows31/Windows31Theme.cpp")
        self.assertIn("getScreenSafeArea(renderer, true, false)", source)
        self.assertIn("safe.y + safe.height - WINDOW_SHADOW_EXTENT", source)
        self.assertIn("std::clamp(topEdge, safe.y, safeBottom)", source)
        self.assertIn("std::clamp(bottomEdge, top, safeBottom)", source)
        self.assertIn("windows31_home::windowBodyRect(", source)
        layout = self.read("src/components/themes/windows31/Windows31HomeLayout.h")
        self.assertIn("WINDOW_BODY_TOP_INSET", layout)
        self.assertIn("WINDOW_BODY_BOTTOM_INSET", layout)

    def test_screen_body_margins_share_the_same_pure_conversion(self):
        paths = (
            "src/activities/settings/SettingsActivity.cpp",
            "src/activities/settings/SettingsListActivity.cpp",
            "src/activities/settings/AboutActivity.cpp",
            "src/activities/settings/TextSettingsActivity.cpp",
            "src/activities/network/NetworkModeSelectionActivity.cpp",
        )
        for path in paths:
            self.assertIn("windows31_ui::bodyInsets(", self.read(path), path)
        helper = self.read("src/components/themes/windows31/Windows31ScreenLayout.h")
        self.assertIn("screenWidth - body.x - body.width", helper)
        self.assertIn("screenHeight - body.y - body.height", helper)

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

        self.assertIn("windows31_ui::ChromeStyle chromeStyle = windows31_ui::ChromeStyle::ThemeDefault", slider)
        self.assertIn("spec.chromeStyle == windows31_ui::ChromeStyle::Windows31", body)
        self.assertIn("Windows31Theme::drawWindowFrame", body)
        self.assertIn("screenRect =", body)
        self.assertIn("fui::Rect{fui::clampI16(safe.x)", body)
        self.assertIn("spec.chromeStyle = !readerActivity && Windows31Theme::isActive()", interval)
        self.assertIn("Windows31Theme::drawWindows31ButtonHints", interval)
        self.assertNotIn("spec.chromeStyle =", reader)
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
        popup = self.read("src/components/OptionPopup.h")
        dialog = self.function_body(popup, "void render(GfxRenderer& renderer")
        self.assertIn("Windows31Theme::drawWindowFrame", render)
        self.assertIn("Windows31Theme::windowBodyRect", render)
        self.assertIn("screen.setContentMarginFromScreen(windows31BodyInsets", build)
        self.assertIn("OptionPopup::ChromeStyle::Windows31", render)
        self.assertIn("prompt.processRender", render)
        self.assertIn("Windows31Theme::windowBodyRect(outer, titleBarHeight)", dialog)
        self.assertIn("OptionPopup::MessageIcon::Information", wifi)
        self.assertIn("OptionPopup::MessageIcon::Warning", wifi)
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

    def test_windows31_home_cursor_is_redrawn_after_full_and_partial_menu_rows(self):
        theme = self.read("src/components/themes/windows31/Windows31Theme.cpp")
        desktop = self.function_body(theme, "void Windows31Theme::drawDesktop(")
        full_menu = self.function_body(theme, "void Windows31Theme::drawButtonMenu(")
        partial = self.function_body(theme, "bool Windows31Theme::redrawHomeSelection(")
        cursor = self.function_body(theme, "void drawProgramCursor(")

        self.assertNotIn("drawCursor", desktop)
        full_row = full_menu.index("drawProgramMenuRow(")
        full_cursor = full_menu.index("drawProgramCursor(")
        full_clip_restore = full_menu.rindex("renderer.setClipRect(previousClip")
        self.assertLess(full_row, full_cursor)
        self.assertLess(full_cursor, full_clip_restore)

        partial_rows = partial.rindex("drawProgramMenuRow(")
        partial_cursor = partial.index("drawProgramCursor(")
        partial_restore = partial.rindex("renderer.setClipRect(previousClip")
        self.assertLess(partial_rows, partial_cursor)
        self.assertLess(partial_cursor, partial_restore)
        self.assertIn("if (previousMenu || selectedMenu)", partial)
        self.assertIn("drawCursor(renderer, cursor)", cursor)
        self.assertIn("renderer.setClipRect(body.x, body.y, body.width, body.height)", cursor)

    def test_windows31_home_cursor_area_is_reserved_from_menu_text(self):
        theme = self.read("src/components/themes/windows31/Windows31Theme.cpp")
        row = self.function_body(theme, "void drawProgramMenuRow(")
        home = self.read("src/activities/home/HomeActivity.cpp")
        redraw = self.function_body(home, "void HomeActivity::render(")
        selection_branch_start = redraw.index("if ((minimalTheme || windows31Theme) && homeSelectionRedraw.canRedrawSelection())")
        selection_branch_end = redraw.index("renderer.clearScreen();", selection_branch_start)
        selection_branch = redraw[selection_branch_start:selection_branch_end]

        self.assertIn("cursor.x >= textX", row)
        self.assertIn("cursor.x - 6", row)
        self.assertIn("cursor.x + cursor.width + 6", row)
        self.assertIn("renderer.truncatedText(fontId, displayLabel, maxTextWidth)", row)
        self.assertEqual(selection_branch.count("renderer.displayBuffer(HalDisplay::FAST_REFRESH)"), 1)
        self.assertNotIn("displayBuffer(HalDisplay::FULL_REFRESH)", selection_branch)

    def test_windows31_home_window_titles_restore_parent_clip_before_redraw(self):
        theme = self.read("src/components/themes/windows31/Windows31Theme.cpp")
        layout = self.read("src/components/themes/windows31/Windows31HomeLayout.h")
        partial = self.function_body(theme, "bool Windows31Theme::redrawHomeSelection(")
        title = self.function_body(theme, "void drawWindowTitleBarInternal(")
        clip_restore = "windows31_home::restoreParentClipBeforeTitleBars(renderer, previousClip, focusChanged);"
        title_redraw = partial.index("drawWindowTitleBarInternal(renderer, rect, layout.titleBarHeight")

        self.assertLess(partial.index(clip_restore), title_redraw)
        self.assertIn("if (previousRecent != selectedRecent)", partial)
        self.assertIn("if (previousMenu != selectedMenu)", partial)
        self.assertIn("tr(STR_WIN31_RECENT_DOCUMENTS), selectedRecent", partial)
        self.assertIn("tr(STR_WIN31_PROGRAM_MANAGER), selectedMenu", partial)
        self.assertIn("renderer.fillRect(titleX, titleY, titleWidth, titleHeight, ink.backgroundBlack)", title)
        self.assertIn("title, ink.textBlack", title)
        self.assertIn("titleBarInk(const bool active)", layout)
        self.assertIn("return {active, !active}", layout)
        self.assertIn("renderer.fillRect(systemX, controlY, controlSize, controlSize, false)", title)
        self.assertIn("const bool controlText = true", title)

    def test_windows31_home_cursor_uses_the_rasterized_one_pixel_halo(self):
        theme = self.read("src/components/themes/windows31/Windows31Theme.cpp")
        cursor = self.function_body(theme, "void drawCursor(")
        raster = self.read("src/components/themes/windows31/Windows31CursorRaster.h")
        render = self.function_body(raster, "void drawCursorPixels(")

        self.assertIn("drawCursorPixels(windows31_home::Rect{rect.x, rect.y, rect.width, rect.height}", cursor)
        self.assertIn("sourceY = y - 1; sourceY <= y + 1", render)
        self.assertIn("sourceSpans[sourceIndex].left - 1", render)
        self.assertIn("sourceSpans[sourceIndex].right + 1", render)
        self.assertIn("if (!inOutline) drawPixel(x, y, CursorPixelLayer::Halo)", render)
        self.assertLess(render.index("CursorPixelLayer::Halo"), render.index("CursorPixelLayer::Outline"))
        self.assertLess(render.index("CursorPixelLayer::Outline"), render.index("CursorPixelLayer::Interior"))

    def test_windows31_trash_icon_is_bitpacked_and_painted_under_the_windows(self):
        theme = self.read("src/components/themes/windows31/Windows31Theme.cpp")
        icon = re.search(r"kDesktopTrashIcon = \{(.*?)\};", theme, re.S)
        self.assertIsNotNone(icon)
        self.assertEqual(len(re.findall(r"0x[0-9A-Fa-f]{2}", icon.group(1))), 128)

        desktop = self.function_body(theme, "void Windows31Theme::drawDesktop(")
        trash = self.function_body(theme, "void drawDesktopTrashIcon(")
        self.assertLess(desktop.index("drawDotStrip("), desktop.index("drawDesktopTrashIcon("))
        self.assertIn("row * bytesPerRow + (col >> 3)", trash)
        self.assertIn("0x80U >> (col & 7)", trash)

        home = self.function_body(self.read("src/activities/home/HomeActivity.cpp"), "void HomeActivity::render(")
        desktop_paint = home.index("Windows31Theme::drawDesktop(")
        recent_paint = home.index("GUI.drawHomeRecentBooks(", desktop_paint)
        menu_paint = home.index("GUI.drawButtonMenu(", recent_paint)
        self.assertLess(desktop_paint, recent_paint)
        self.assertLess(recent_paint, menu_paint)

    def test_windows31_recent_count_is_removed_from_program_menu_layout_count(self):
        theme = self.read("src/components/themes/windows31/Windows31Theme.h")
        home = self.function_body(self.read("src/activities/home/HomeActivity.cpp"), "void HomeActivity::render(")
        self.assertIn("metrics.homeContinueReadingInMenu = false", theme)
        self.assertIn("getMenuItemCount() - (metrics.homeContinueReadingInMenu ? 0 : static_cast<int>(recentBooks.size()))",
                      home)
        self.assertIn("Windows31Theme::homeLayout(renderer, renderedMenuCount)", home)

    def test_windows31_home_icons_keep_1bpp_decode_contract_and_only_scale_at_home(self):
        theme = self.read("src/components/themes/windows31/Windows31Theme.cpp")
        arrays = re.findall(r"constexpr uint8_t k\w+Icon\[32\] = \{(.*?)\};", theme, re.S)
        self.assertEqual(len(arrays), 6)
        for contents in arrays:
            values = re.findall(r"0x[0-9A-Fa-f]{2}", contents)
            self.assertEqual(len(values), 32)

        draw_icon = self.function_body(theme, "void drawIcon(")
        self.assertIn("const int sourceRow = row * 16 / size", draw_icon)
        self.assertIn("const int sourceCol = col * 16 / size", draw_icon)
        self.assertIn("bitmap[sourceRow * 2 + (sourceCol >> 3)]", draw_icon)
        self.assertIn("7 - (sourceCol & 7)", draw_icon)
        self.assertIn("return std::clamp((renderer.getScreenWidth() * 50 + 500) / 1000, 16, 24)", theme)
        self.assertIn("return freeink::ui::BitmapRef{data, 16, 16, freeink::ui::BitmapFormat::Mask1}", theme)


if __name__ == "__main__":
    unittest.main()
