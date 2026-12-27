"""Run the status-bar slot, lifecycle, and layout helpers with Host adapters."""

import os
from pathlib import Path
import re
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
system = (ROOT / "src/SdCardFontSystem.cpp").read_text(encoding="utf-8")
theme = (ROOT / "src/components/themes/BaseTheme.cpp").read_text(encoding="utf-8")
renderer = (ROOT / "lib/GfxRenderer/GfxRenderer.cpp").read_text(encoding="utf-8")


def function(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start) + 3]


draw = function(theme, "void BaseTheme::drawStatusBar(")
assert re.search(r"statusBarFontId\([^)]+\)", draw)
for call in re.findall(r"(?:getTextWidth|drawText|truncatedText)\(([^,]+),", draw):
    assert call == "fontId", call
assert "batteryPercent, batteryText, fontId" in draw
assert "getReaderStatusBarHeight()" in draw
assert "SECTION_FILE_VERSION = 82" in (ROOT / "lib/Epub/Epub/SectionCacheFormat.h").read_text()

harness = r"""
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <span>
#include <string>

#include "fontIds.h"
#define CROSSPOINT_VECTOR_FONTS 0
#define LOG_ERR(...) ((void)0)
#define LOG_DBG(...) ((void)0)

struct EpdFontFamily {
  enum Style { REGULAR };
  struct Glyph { int top; int height; };
  int size;
  bool ready = true;
  std::optional<Glyph> getGlyph(char, Style) const {
    return size == 8 ? Glyph{12, 13} : Glyph{15, 16};
  }
};
struct GfxRenderer {
  std::map<int, EpdFontFamily> fonts;
  bool isFontCacheScanning() const { return scanning; }
  bool scanning = false;
  bool prepareSdUiText(int id, std::span<const char* const>, bool requireCoverage) const {
    const auto it = fonts.find(id);
    return it == fonts.end() ? !requireCoverage : it->second.ready;
  }
  const auto& getFontMap() const { return fonts; }
  void insertFont(int id, EpdFontFamily font) { assert(fonts.emplace(id, font).second); }
  void removeFont(int id) { fonts.erase(id); }
  void clearFallbackFonts() {}
  int getFontAscenderSize(int id) const { return fonts.at(id).size == 8 ? 16 : 20; }
  int getTextWidth(int id, const char* text, EpdFontFamily::Style) const {
    int width = 0;
    for (unsigned char ch : std::string(text)) {
      if ((ch & 0xc0) != 0x80) width += fonts.at(id).size;
    }
    return width;
  }
  std::string truncatedText(int, const char*, int, EpdFontFamily::Style) const;
};
namespace HalMemory {
constexpr int kInitial = 60 * 1024;
struct Heap { int freeBytes; };
Heap heap = {kInitial};
Heap getInternalHeap() { return heap; }
}
struct SdCardFontFamilyInfo {
  bool vector = false;
  bool hasEight = true;
  bool failEight = false;
  int eightCost = 2048;
  bool hasSize(int size) const { return size == 10 || (size == 8 && hasEight); }
};
struct UiFonts {
  std::map<int, int> costs;
  bool loadFamilyVariant(const SdCardFontFamilyInfo& family, GfxRenderer& renderer, int size, int id,
                         const EpdFontFamily* = nullptr) {
    if (!family.hasSize(size) || (size == 8 && family.failEight)) return false;
    renderer.insertFont(id, {size});
    const int cost = size == 8 ? family.eightCost : 1024;
    assert(costs.emplace(id, cost).second);
    HalMemory::heap.freeBytes -= cost;
    return true;
  }
  void unloadFont(GfxRenderer& renderer, int id) {
    HalMemory::heap.freeBytes += costs.at(id);
    costs.erase(id);
    renderer.removeFont(id);
  }
  void unloadAll(GfxRenderer& renderer) {
    while (!costs.empty()) unloadFont(renderer, costs.begin()->first);
  }
};
struct Registry {
  SdCardFontFamilyInfo family;
  const SdCardFontFamilyInfo* findFamily(const char* name) const { return *name ? &family : nullptr; }
};
struct SdCardFontSystem {
  Registry registry_;
  UiFonts uiCpfonts_;
  EpdFontFamily builtin{10};
  const EpdFontFamily* builtinUiFonts_[1] = {&builtin};
  char activeUiFontName_[32] = {};
  bool loadUiCpfonts(const SdCardFontFamilyInfo&, GfxRenderer&);
  static bool supportsUiFont(const SdCardFontFamilyInfo&);
  int statusBarFontId(GfxRenderer&, std::span<const char* const>) const;
  bool applyUiFont(GfxRenderer&, const char*);
  void restoreBuiltinUiFonts(GfxRenderer&);
  void clearCpfontUiFallbacks(GfxRenderer&) {}
  void setupUiFallbacks(GfxRenderer&) {}
};
"""
harness += system[system.index("struct UiFontSize {"):system.index("}  // namespace", system.index("struct UiFontSize {"))]
harness += "".join(
    function(system, signature)
    for signature in (
        "int SdCardFontSystem::statusBarFontId(",
        "bool SdCardFontSystem::supportsUiFont(",
        "bool SdCardFontSystem::loadUiCpfonts(",
        "bool SdCardFontSystem::applyUiFont(",
        "void SdCardFontSystem::restoreBuiltinUiFonts(",
    )
)
harness += function(theme, "int statusBarIconOffset(")
harness += function(renderer, "std::string GfxRenderer::truncatedText(")
harness += r"""
int main() {
  GfxRenderer renderer;
  SdCardFontSystem fonts;
  const char* title = "A\xea\xb0\x80" "A\xea\xb0\x80";
  const char* labels[] = {title, "0", "\xe2\x80\xa6"};
  const auto selected = [&] { return fonts.statusBarFontId(renderer, labels); };

  assert(fonts.applyUiFont(renderer, "") && selected() == UI_FONT_ID);
  assert(fonts.applyUiFont(renderer, "AnyFamily") && selected() == kStatusBarFontId);
  assert(renderer.fonts.at(UI_FONT_ID).size == 10);
  assert(renderer.truncatedText(selected(), title, 25, EpdFontFamily::REGULAR) ==
         "A\xea\xb0\x80\xe2\x80\xa6");
  assert(statusBarIconOffset(renderer, selected(), 11, 6) == 5);
  renderer.scanning = true;
  assert(selected() == UI_FONT_ID);
  renderer.scanning = false;

  renderer.fonts.at(kStatusBarFontId).ready = false;
  assert(selected() == UI_FONT_ID);
  assert(statusBarIconOffset(renderer, selected(), 11, 6) == 7);
  renderer.fonts.at(UI_FONT_ID).ready = false;
  assert(selected() == kStatusBarBuiltinFontId && selected() == kStatusBarBuiltinFontId);

  fonts.registry_.family.hasEight = false;
  assert(fonts.applyUiFont(renderer, "OtherFamily") && selected() == UI_FONT_ID);
  assert(renderer.fonts.size() == 1);
  fonts.registry_.family.hasEight = true;
  fonts.registry_.family.failEight = true;
  assert(fonts.applyUiFont(renderer, "OtherFamily") && selected() == UI_FONT_ID);
  fonts.registry_.family.failEight = false;
  fonts.registry_.family.eightCost = 12 * 1024;
  assert(fonts.applyUiFont(renderer, "OtherFamily") && selected() == UI_FONT_ID);
  assert(HalMemory::heap.freeBytes == HalMemory::kInitial - 1024);

  fonts.registry_.family.eightCost = 2048;
  for (int i = 0; i < 50; ++i) {
    assert(fonts.applyUiFont(renderer, "AnyFamily") && selected() == kStatusBarFontId);
    assert(renderer.fonts.size() == 2);
    assert(fonts.applyUiFont(renderer, "") && selected() == UI_FONT_ID);
    assert(renderer.fonts.size() == 1);
    assert(HalMemory::heap.freeBytes == HalMemory::kInitial);
  }
  SdCardFontSystem restarted;
  GfxRenderer afterBoot;
  assert(restarted.applyUiFont(afterBoot, "AnyFamily"));
  assert(restarted.statusBarFontId(afterBoot, labels) == kStatusBarFontId);
}
"""

with tempfile.TemporaryDirectory(prefix="status-bar-font-") as directory:
    cpp = Path(directory) / "status_bar.cpp"
    executable = Path(directory) / ("status_bar.exe" if os.name == "nt" else "status_bar")
    cpp.write_text(harness, encoding="utf-8")
    subprocess.run(
        [os.environ.get("CXX", "c++"), "-std=c++20", "-UNDEBUG", "-I", str(ROOT / "src"),
         str(cpp), "-o", str(executable)],
        check=True,
    )
    subprocess.run([str(executable)], check=True)
