#include <gtest/gtest.h>

#include "lib/GfxRenderer/BitmapHelpers.h"

// BitmapHelpers calls this brightness adjustment; the host test uses identity.
int adjustPixel(const int gray) { return gray; }

TEST(MinimalBackgroundDither, AtkinsonKeepsEndpointsAndDistributesMidtones) {
  Atkinson1BitDitherer black(32);
  Atkinson1BitDitherer white(32);
  Atkinson1BitDitherer gray(32);
  ASSERT_TRUE(black.isValid());
  ASSERT_TRUE(white.isValid());
  ASSERT_TRUE(gray.isValid());

  int blackPixels = 0;
  for (int x = 0; x < 32; x++) {
    EXPECT_EQ(black.processPixel(0, x), 0);
    EXPECT_EQ(white.processPixel(255, x), 1);
    blackPixels += gray.processPixel(128, x) == 0 ? 1 : 0;
  }

  EXPECT_GT(blackPixels, 0);
  EXPECT_LT(blackPixels, 32);
}
