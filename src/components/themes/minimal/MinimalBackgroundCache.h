#pragma once

class GfxRenderer;
struct Rect;

namespace minimal_background {
// The caller owns the render lock and redraws before presenting the framebuffer.
void prepare(GfxRenderer& renderer, const char* imagePath);
void invalidate();
void draw(GfxRenderer& renderer, const Rect& area, const char* imagePath);
}  // namespace minimal_background
