from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
settings = (root / "src/CrossPointSettings.h").read_text(encoding="utf-8")
options = (root / "src/SettingsList.h").read_text(encoding="utf-8")
theme = (root / "src/components/UITheme.cpp").read_text(encoding="utf-8")
enum = settings.split("enum UI_THEME {", 1)[1].split("};", 1)[0]
mapping = options.split("struct HomeThemeOption", 1)[1].split("inline SettingInfo buildHomeThemeSetting", 1)[0]
fixture = '''
#include <cstdint>
#include <vector>
#include <cassert>
struct CrossPointSettings {
  enum UI_THEME {''' + enum + '''};
  uint8_t uiTheme = LYRA;
} SETTINGS;
enum class StrId { STR_THEME_CLASSIC, STR_THEME_LYRA, STR_THEME_LYRA_EXTENDED,
 STR_THEME_COVER_GRID, STR_THEME_DOS, STR_THEME_MINIMAL, STR_THEME_WINDOWS31 };
struct UITheme { static UITheme& getInstance() { static UITheme x; return x; } void reload() {} };
struct HomeThemeOption''' + mapping + '''
int main() {
  static_assert(CrossPointSettings::ROUNDEDRAFF == 3 && CrossPointSettings::MINIMAL == 6);
  for (bool grid : {false, true}) {
    auto labels = homeThemeValues(grid);
    assert(labels.size() == (grid ? 7u : 6u));
    uint8_t expected[] = {0, 1, 2, 4, 5, 6, 7};
    for (uint8_t i=0; i<labels.size(); ++i) {
      setHomeThemeFromDisplayValue(grid, i);
      assert(SETTINGS.uiTheme == expected[!grid && i >= 3 ? i+1 : i]);
      assert(homeThemeDisplayValue(grid) == i);
    }
    SETTINGS.uiTheme=3;
    assert(homeThemeDisplayValue(grid)==1 && SETTINGS.uiTheme==3);
    setHomeThemeFromDisplayValue(grid, 255);
    assert(SETTINGS.uiTheme==1);
  }
}
'''
assert "type == CrossPointSettings::ROUNDEDRAFF ||" in theme
with tempfile.TemporaryDirectory() as d:
    source = Path(d) / "test.cpp"
    exe = Path(d) / ("test.exe" if os.name == "nt" else "test")
    source.write_text(fixture)
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", str(source), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
