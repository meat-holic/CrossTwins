#include <gtest/gtest.h>

#include <array>

#include "lib/Epub/Epub/converters/PngLineToGray.h"

TEST(PngLineToGray, PreservesGrayscaleEndpointsAndExpandsPackedSamples) {
  const uint8_t packedSamples[] = {0x1B};  // 2-bit values 0, 1, 2, 3
  std::array<uint8_t, 4> gray{};

  png_render::convertLineToGray(packedSamples, gray.data(), static_cast<int>(gray.size()),
                                png_render::PixelType::Grayscale, 2, nullptr, false, 0, nullptr);

  EXPECT_EQ(gray, (std::array<uint8_t, 4>{0, 85, 170, 255}));
}

TEST(PngLineToGray, ConvertsRgbLuminance) {
  const uint8_t rgb[] = {255, 0, 0, 0, 255, 0, 0, 0, 255};
  std::array<uint8_t, 3> gray{};

  png_render::convertLineToGray(rgb, gray.data(), static_cast<int>(gray.size()), png_render::PixelType::Truecolor, 8,
                                nullptr, false, 0, nullptr);

  EXPECT_EQ(gray, (std::array<uint8_t, 3>{76, 149, 28}));
}

TEST(PngLineToGray, CompositesGrayAlphaAndRgbaAgainstWhite) {
  const uint8_t grayAlpha[] = {0, 0, 0, 255};
  const uint8_t rgba[] = {0, 0, 0, 0, 255, 255, 255, 128};
  std::array<uint8_t, 2> gray{};

  png_render::convertLineToGray(grayAlpha, gray.data(), static_cast<int>(gray.size()), png_render::PixelType::GrayAlpha,
                                8, nullptr, true, 0, nullptr);
  EXPECT_EQ(gray, (std::array<uint8_t, 2>{255, 0}));

  png_render::convertLineToGray(rgba, gray.data(), static_cast<int>(gray.size()), png_render::PixelType::TruecolorAlpha,
                                8, nullptr, true, 0, nullptr);
  EXPECT_EQ(gray, (std::array<uint8_t, 2>{255, 255}));
}

TEST(PngLineToGray, ExpandsIndexedPaletteAndTransparency) {
  const uint8_t indices[] = {0x1B};  // indices 0, 1, 2, 3
  std::array<uint8_t, 1024> palette{};
  palette[3] = 255;      // index 1 red
  palette[6 + 1] = 255;  // index 2 green
  palette[9] = 255;
  palette[10] = 255;
  palette[11] = 255;  // index 3 white
  palette[768] = 0;   // index 0 transparent
  palette[769] = 255;
  palette[770] = 255;
  palette[771] = 255;
  std::array<uint8_t, 4> gray{};

  png_render::convertLineToGray(indices, gray.data(), static_cast<int>(gray.size()), png_render::PixelType::Indexed, 2,
                                palette.data(), true, 0, nullptr);

  EXPECT_EQ(gray, (std::array<uint8_t, 4>{255, 76, 149, 255}));
}

TEST(PngLineToGray, HonorsColorKeyAndCanRetainAlphaForExistingCallers) {
  const uint8_t redGreen[] = {255, 0, 0, 0, 255, 0};
  std::array<uint8_t, 2> gray{};
  png_render::convertLineToGray(redGreen, gray.data(), static_cast<int>(gray.size()), png_render::PixelType::Truecolor,
                                8, nullptr, true, 0xFF0000, nullptr);
  EXPECT_EQ(gray, (std::array<uint8_t, 2>{255, 149}));

  const uint8_t rgba[] = {0, 0, 0, 0, 255, 255, 255, 128};
  std::array<uint8_t, 2> alpha{};
  png_render::convertLineToGray(rgba, gray.data(), static_cast<int>(gray.size()), png_render::PixelType::TruecolorAlpha,
                                8, nullptr, true, 0, alpha.data());
  EXPECT_EQ(gray, (std::array<uint8_t, 2>{0, 255}));
  EXPECT_EQ(alpha, (std::array<uint8_t, 2>{0, 128}));
}
