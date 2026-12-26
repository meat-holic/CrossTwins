#pragma once

#include <cstdint>

#include "Epub/ReaderRenderSpec.h"

namespace section_cache_format {
constexpr uint8_t SECTION_FILE_VERSION = 82;
constexpr uint8_t SECTION_FILE_INCOMPLETE_VERSION = 0;
constexpr uint8_t SECTION_FILE_PARTIAL_VERSION = 0xFE - (SECTION_FILE_VERSION - 28);
constexpr uint32_t HEADER_SIZE = sizeof(uint8_t) + sizeof(int) + sizeof(float) + sizeof(bool) + sizeof(uint8_t) +
                                 sizeof(uint8_t) + sizeof(uint16_t) + sizeof(uint16_t) + sizeof(uint16_t) +
                                 sizeof(bool) + sizeof(bool) + sizeof(uint8_t) + sizeof(bool) + sizeof(uint8_t) +
                                 sizeof(int8_t) + sizeof(uint8_t) + sizeof(PublisherFonts) + sizeof(bool) +
                                 sizeof(uint32_t) * 5;

constexpr bool isSupportedVersion(const uint8_t version) {
  return version == SECTION_FILE_VERSION || version == SECTION_FILE_PARTIAL_VERSION;
}

constexpr bool isPartialVersion(const uint8_t version) { return version == SECTION_FILE_PARTIAL_VERSION; }

static_assert(SECTION_FILE_PARTIAL_VERSION == 0xC8);
static_assert(HEADER_SIZE == 47);
}  // namespace section_cache_format
