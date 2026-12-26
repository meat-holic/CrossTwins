#include "MinimalBackgroundCache.h"

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <Memory.h>
#include <esp_rom_crc.h>

#include <algorithm>
#include <array>

#include "MinimalTheme.h"

namespace minimal_background {
namespace {
constexpr char kCache[] = "/.crosspoint/minimal-bg.bin";
constexpr char kTemp[] = "/.crosspoint/minimal-bg.bin.tmp";
constexpr uint32_t kFormat = 0x3147424D;  // MBG1
constexpr size_t kChunkBytes = 2048;
constexpr auto kNative = GfxRenderer::LandscapeCounterClockwise;
using Header = std::array<uint32_t, 12>;

struct Source {
  uint64_t size;
  uint32_t modified;
  uint32_t pathHash;
};

bool readSource(const char* path, Source& source) {
  auto file = Storage.open(path);
  if (!file || file.isDirectory()) return false;
  uint32_t hash = 2166136261u;
  for (auto* p = path; *p; ++p) hash = (hash ^ static_cast<uint8_t>(*p)) * 16777619u;
  source = {file.fileSize64(), file.modificationTime(), hash};
  return source.modified != 0;
}

// The renderer's native orientation exposes the physical, unmirrored panel.
class NativeOrientation {
 public:
  explicit NativeOrientation(GfxRenderer& renderer) : renderer(renderer), original(renderer.getOrientation()) {
    renderer.setOrientation(kNative);
  }
  ~NativeOrientation() { renderer.setOrientation(original); }

 private:
  GfxRenderer& renderer;
  const GfxRenderer::Orientation original;
};

struct Region {
  Rect pixels;
  int panelWidth;
  int panelHeight;
  int firstByte() const { return pixels.x / 8; }
  int stride() const { return (pixels.x + pixels.width + 7) / 8 - firstByte(); }
  int payloadBytes() const { return stride() * pixels.height; }
};

Region physicalRegion(const GfxRenderer& renderer, const Rect& area) {
  const int w = renderer.getScreenWidth();
  const int h = renderer.getScreenHeight();
  switch (renderer.getOrientation()) {
    case GfxRenderer::Portrait:
      return {Rect{area.y, w - area.x - area.width, area.height, area.width}, h, w};
    case GfxRenderer::PortraitInverted:
      return {Rect{h - area.y - area.height, area.x, area.height, area.width}, h, w};
    case GfxRenderer::LandscapeClockwise:
      return {Rect{w - area.x - area.width, h - area.y - area.height, area.width, area.height}, w, h};
    case GfxRenderer::LandscapeCounterClockwise:
      return {area, w, h};
  }
  return {Rect{0, 0, 0, 0}, 0, 0};
}

bool valid(const GfxRenderer& renderer, const Region& region) {
  const auto& r = region.pixels;
  return renderer.getRenderMode() == GfxRenderer::BW && renderer.getFrameBuffer() &&
         renderer.getWriteTarget() == renderer.getFrameBuffer() && r.width > 0 && r.height > 0 && r.x >= 0 &&
         r.y >= 0 && r.x + r.width <= region.panelWidth && r.y + r.height <= region.panelHeight &&
         region.stride() <= kChunkBytes;
}

Header makeHeader(const GfxRenderer& renderer, const Region& region, const Source& source) {
  const auto& r = region.pixels;
  return {kFormat,
          source.pathHash,
          static_cast<uint32_t>(source.size),
          static_cast<uint32_t>(source.size >> 32),
          source.modified,
          static_cast<uint32_t>(region.panelWidth),
          static_cast<uint32_t>(region.panelHeight),
          static_cast<uint32_t>(r.x),
          static_cast<uint32_t>(r.y),
          static_cast<uint32_t>(r.width),
          static_cast<uint32_t>(r.height),
          static_cast<uint32_t>(renderer.getOrientation()) | (display.isInverted() ? 0x100u : 0u)};
}

uint32_t checksum(uint32_t crc, const void* data, size_t length) {
  return esp_rom_crc32_le(crc, static_cast<const uint8_t*>(data), length);
}

bool writeCache(GfxRenderer& renderer, const Region& region, const Header& header) {
  auto buffer = makeUniqueNoThrow<uint8_t[]>(kChunkBytes);
  if (!buffer) return false;
  HalFile file;
  if (!Storage.openFileForWrite("MBG", kTemp, file)) return false;
  if (file.write(header.data(), sizeof(header)) != sizeof(header)) return false;

  auto crc = checksum(0, header.data(), sizeof(header));
  const NativeOrientation native(renderer);
  const int stride = region.stride();
  const int rowsPerChunk = kChunkBytes / stride;
  const auto& r = region.pixels;
  for (int y = r.y; y < r.y + r.height; y += rowsPerChunk) {
    const int rows = std::min(rowsPerChunk, r.y + r.height - y);
    const size_t bytes = rows * stride;
    if (!renderer.copyRegionToBuffer(r.x, y, r.width, rows, buffer.get(), bytes)) return false;
    crc = checksum(crc, buffer.get(), bytes);
    if (file.write(buffer.get(), bytes) != bytes) return false;
  }
  return file.write(&crc, sizeof(crc)) == sizeof(crc) && file.close() && Storage.replaceFile(kTemp, kCache);
}

// API copies may touch the whole boundary byte. Retain bits outside the logical
// background so a new header or footer cannot inherit bits from a prior frame.
void preserveEdges(const GfxRenderer& renderer, const Region& region, int y, int rows, uint8_t* data) {
  const int leftSkip = region.pixels.x & 7;
  const int rightEnd = (region.pixels.x + region.pixels.width) & 7;
  if (leftSkip == 0 && rightEnd == 0) return;
  const uint8_t leftMask = 0xFFu << (8 - leftSkip);
  const uint8_t rightMask = rightEnd == 0 ? 0 : 0xFFu >> rightEnd;
  const int panelStride = renderer.getDisplayWidthBytes();
  const int stride = region.stride();
  const auto* first = renderer.getFrameBuffer() + y * panelStride + region.firstByte();
  for (int i = 0; i < rows; ++i) {
    const auto* old = first + i * panelStride;
    data[0] = (data[0] & ~leftMask) | (old[0] & leftMask);
    data[stride - 1] = (data[stride - 1] & ~rightMask) | (old[stride - 1] & rightMask);
    data += stride;
  }
}

bool readCache(GfxRenderer& renderer, const Region& region, const Header& expected, bool& wrotePixels,
               bool& invalidPayload) {
  auto file = Storage.open(kCache);
  Header header{};
  if (!file || file.read(header.data(), sizeof(header)) != sizeof(header) || header != expected) return false;
  if (file.fileSize64() != sizeof(header) + region.payloadBytes() + sizeof(uint32_t)) {
    invalidPayload = true;
    return false;
  }
  auto buffer = makeUniqueNoThrow<uint8_t[]>(kChunkBytes);
  if (!buffer) return false;

  auto crc = checksum(0, header.data(), sizeof(header));
  const NativeOrientation native(renderer);
  const int stride = region.stride();
  const int rowsPerChunk = kChunkBytes / stride;
  const auto& r = region.pixels;
  for (int y = r.y; y < r.y + r.height; y += rowsPerChunk) {
    const int rows = std::min(rowsPerChunk, r.y + r.height - y);
    const size_t bytes = rows * stride;
    if (file.read(buffer.get(), bytes) != static_cast<int>(bytes)) {
      invalidPayload = true;
      return false;
    }
    crc = checksum(crc, buffer.get(), bytes);
    preserveEdges(renderer, region, y, rows, buffer.get());
    wrotePixels = true;
    if (!renderer.copyBufferToRegion(r.x, y, r.width, rows, buffer.get(), bytes)) return false;
  }
  uint32_t recordedCrc = 0;
  invalidPayload = file.read(&recordedCrc, sizeof(recordedCrc)) != sizeof(recordedCrc) || recordedCrc != crc;
  return !invalidPayload;
}

void clearRegion(const GfxRenderer& renderer, const Rect& area) {
  const auto clip = renderer.getClipRect();
  renderer.setClipRect(area.x, area.y, area.width, area.height);
  renderer.fillRect(area.x, area.y, area.width, area.height, false);
  renderer.setClipRect(clip[0], clip[1], clip[2], clip[3]);
}

}  // namespace

void invalidate() {
  Storage.remove(kCache);
  Storage.remove(kTemp);
}

void prepare(GfxRenderer& renderer, const char* imagePath) {
  HalPowerManager::Lock powerLock;
  invalidate();
  // The Minimal background rectangle does not depend on the menu item count.
  const auto area = MinimalTheme::homeLayout(renderer, 0).background;
  const auto region = physicalRegion(renderer, area);
  Source source{};
  if (!valid(renderer, region) || !readSource(imagePath, source)) return;

  clearRegion(renderer, area);
  Source after{};
  if (!MinimalTheme::drawBackground(renderer, area, imagePath, true) || !readSource(imagePath, after) ||
      source.size != after.size || source.modified != after.modified ||
      !writeCache(renderer, region, makeHeader(renderer, region, source))) {
    Storage.remove(kTemp);
  }
}

void draw(GfxRenderer& renderer, const Rect& area, const char* imagePath) {
  if (!imagePath || !*imagePath) return;
  const auto region = physicalRegion(renderer, area);
  Source source{};
  bool wrotePixels = false;
  bool invalidPayload = false;
  if (valid(renderer, region) && readSource(imagePath, source) &&
      readCache(renderer, region, makeHeader(renderer, region, source), wrotePixels, invalidPayload))
    return;

  // Roll back any partial replay before the caller presents the frame.
  if (wrotePixels) clearRegion(renderer, area);
  if (invalidPayload) Storage.remove(kCache);
  MinimalTheme::drawBackground(renderer, area, imagePath);
}
}  // namespace minimal_background
