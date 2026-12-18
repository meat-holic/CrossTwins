from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "src/components/themes/roundedraff/RoundedRaffTheme.cpp").read_text(encoding="utf-8")
method = "void RoundedRaffTheme::drawButtonMenuRowWithStyle" + source.split("void RoundedRaffTheme::drawButtonMenuRowWithStyle", 1)[1].split("void RoundedRaffTheme::drawTextField", 1)[0]
home = (root / "src/activities/home/HomeActivity.cpp").read_text(encoding="utf-8")
minimal = (root / "src/components/themes/minimal/MinimalTheme.cpp").read_text(encoding="utf-8")
assert "if (previousPage != selectedPage) return false;" in minimal
assert minimal.count("home_menu::Appearance::TEXT_CHIPS") == 3
assert home.index("theme.redrawMenuSelection(") < home.index("minimal_background::draw(")
fixture = r'''
#include <algorithm>
#include <array>
#include <cassert>
#include <string>
#include "src/components/themes/HomeMenuGeometry.h"
struct Rect {int x,y,width,height;};
enum class Color { White, Black };
struct EpdFontFamily {enum {BOLD};};
constexpr int kTitleFontId=0, kSelectableRowGap=6, kMenuRadius=30, kInteractiveInsetX=20;
struct RoundedRaffMetrics { struct Metrics {int contentSidePadding=4;}; static inline Metrics values{4}; };
struct GfxRenderer {
 mutable std::array<bool, 128*128> pixels{};
 int getLineHeight(int) const {return 20;}
 int getTextWidth(int,const char*,int) const {return 32;}
 std::string truncatedText(int,const char* s,int,int) const {return s;}
 void fillRect(int x,int y,int w,int h,bool black) const {
   for(int j=y;j<y+h;++j) for(int i=x;i<x+w;++i) pixels[j*128+i]=black;
 }
 void fillRoundedRect(int x,int y,int w,int h,int r,Color c) const {
   for(int j=0;j<h;++j) for(int i=0;i<w;++i) {
     int dx=std::max({r-i,i-(w-r-1),0}),dy=std::max({r-j,j-(h-r-1),0});
     if(dx*dx+dy*dy<=r*r) pixels[(y+j)*128+x+i]=c==Color::Black;
   }
 }
 void drawText(int,int,int,const char*,bool,int) const {}
};
struct RoundedRaffTheme {
 int getMenuRowHeight(const GfxRenderer&) const {return 30;}
 void drawButtonMenuRowWithStyle(const GfxRenderer&,Rect,int,int,bool,const char*,home_menu::Alignment,home_menu::Appearance) const;
};
''' + method + r'''
int main() {
 RoundedRaffTheme theme;
 constexpr Rect rect{0,0,120,120};
 for (bool background : {false,true}) {
  GfxRenderer r;
  r.pixels.fill(background);
  auto draw=[&](int n,bool selected) {
    theme.drawButtonMenuRowWithStyle(r,rect,n,0,selected,"test",home_menu::Alignment::LEFT,home_menu::Appearance::TEXT_CHIPS);
  };
  draw(0,true); draw(1,false);
  assert(!r.pixels[4] && r.pixels[15*128+30]);
  draw(0,false); draw(1,true);
  assert(!r.pixels[15*128+30] && !r.pixels[36*128+4] && r.pixels[51*128+30]);
  GfxRenderer fresh;
  fresh.pixels.fill(background);
  theme.drawButtonMenuRowWithStyle(fresh,rect,0,0,false,"test",home_menu::Alignment::LEFT,home_menu::Appearance::TEXT_CHIPS);
  theme.drawButtonMenuRowWithStyle(fresh,rect,1,0,true,"test",home_menu::Alignment::LEFT,home_menu::Appearance::TEXT_CHIPS);
  assert(r.pixels==fresh.pixels);
 }
}
'''
with tempfile.TemporaryDirectory() as d:
    cpp = Path(d) / "test.cpp"
    exe = Path(d) / ("test.exe" if os.name == "nt" else "test")
    cpp.write_text(fixture)
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-I", str(root), str(cpp), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
