#pragma once

#include <cstdint>

#include "components/themes/BaseTheme.h"

namespace windows31_ui {

struct BodyInsets {
  int16_t top;
  int16_t right;
  int16_t bottom;
  int16_t left;
};

inline BodyInsets bodyInsets(const Rect body, const int screenWidth, const int screenHeight) {
  return {static_cast<int16_t>(body.y), static_cast<int16_t>(screenWidth - body.x - body.width),
          static_cast<int16_t>(screenHeight - body.y - body.height), static_cast<int16_t>(body.x)};
}

}  // namespace windows31_ui
