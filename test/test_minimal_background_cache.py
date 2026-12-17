from pathlib import Path
import os
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
CACHE = (ROOT / "src/components/themes/minimal/MinimalBackgroundCache.cpp").read_text(encoding="utf-8")
HOME = (ROOT / "src/activities/home/HomeActivity.cpp").read_text(encoding="utf-8")
SETTINGS = (ROOT / "src/activities/settings/SettingsActivity.cpp").read_text(encoding="utf-8")


class MinimalBackgroundCacheTest(unittest.TestCase):
    def test_rendering_call_sites_and_fallback(self):
        partial = HOME.index("theme.redrawMenuSelection(")
        draw = HOME.index("minimal_background::draw(")
        self.assertLess(partial, HOME.index("return;", partial))
        self.assertLess(HOME.index("return;", partial), draw)
        self.assertEqual(HOME.count("minimal_background::draw("), 1)
        self.assertEqual(SETTINGS.count("minimal_background::prepare("), 1)
        self.assertEqual(SETTINGS.count("minimal_background::invalidate("), 1)
        fallback = CACHE.split("void draw(", 1)[1]
        self.assertLess(fallback.index("clearRegion("), fallback.index("MinimalTheme::drawBackground("))
        self.assertIn("recordedCrc != crc", CACHE)
        self.assertIn("file.close() && Storage.replaceFile", CACHE)

    def test_physical_bounds_and_byte_edges(self):
        declarations = CACHE[CACHE.index("struct Region {"):CACHE.index("bool valid(")]
        mask_code = CACHE[CACHE.index("void preserveEdges("):CACHE.index("bool readCache(")]
        fixture = r'''
#include <array>
#include <cassert>
#include <cstdint>
struct Rect { int x, y, width, height; };
struct GfxRenderer {
  enum Orientation { Portrait, PortraitInverted, LandscapeClockwise, LandscapeCounterClockwise };
  Orientation orientation = Portrait;
  Orientation getOrientation() const { return orientation; }
  int getScreenWidth() const { return orientation <= PortraitInverted ? 24 : 32; }
  int getScreenHeight() const { return orientation <= PortraitInverted ? 32 : 24; }
  int getDisplayWidthBytes() const { return 4; }
  std::array<uint8_t, 96> pixels{};
  const uint8_t* getFrameBuffer() const { return pixels.data(); }
};
''' + declarations + mask_code + r'''
int main() {
  GfxRenderer renderer;
  const Rect area{1, 3, 7, 10};
  const auto check = [&](GfxRenderer::Orientation o, int x, int y, int w, int h) {
    renderer.orientation = o;
    const auto r = physicalRegion(renderer, area);
    assert(r.panelWidth == 32 && r.panelHeight == 24);
    assert(r.pixels.x == x && r.pixels.y == y && r.pixels.width == w && r.pixels.height == h);
  };
  check(GfxRenderer::Portrait, 3, 16, 10, 7);
  check(GfxRenderer::PortraitInverted, 19, 1, 10, 7);
  check(GfxRenderer::LandscapeClockwise, 24, 11, 7, 10);
  check(GfxRenderer::LandscapeCounterClockwise, 1, 3, 7, 10);
  renderer.pixels.fill(0xFF);
  uint8_t data[]{0, 0, 0, 0};
  const Region across{{3, 2, 10, 2}, 32, 24};
  assert(across.stride() == 2);
  preserveEdges(renderer, across, 2, 2, data);
  assert(data[0] == 0xE0 && data[1] == 0x07 && data[2] == 0xE0 && data[3] == 0x07);
  const Region within{{3, 2, 2, 1}, 32, 24};
  data[0] = 0;
  preserveEdges(renderer, within, 2, 1, data);
  assert(data[0] == 0xE7);
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            cpp = Path(tmp) / "cache.cpp"
            exe = Path(tmp) / ("cache.exe" if os.name == "nt" else "cache")
            cpp.write_text(fixture, encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", str(cpp), "-o", str(exe)], check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    unittest.main()
