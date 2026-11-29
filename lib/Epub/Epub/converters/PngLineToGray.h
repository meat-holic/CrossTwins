#pragma once

#include <cstdint>

namespace png_render {

enum class PixelType : int { Grayscale = 0, Truecolor = 2, Indexed = 3, GrayAlpha = 4, TruecolorAlpha = 6 };

void convertLineToGray(const uint8_t* pixels, uint8_t* grayLine, int width, PixelType pixelType, int bitsPerSample,
                       uint8_t* palette, bool hasAlpha, uint32_t transparentColor, uint8_t* alphaLine);

}  // namespace png_render
