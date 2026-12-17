#include "BookProgress.h"

#include <Epub.h>
#include <Epub/BookMetadataCache.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <Logging.h>
#include <Memory.h>
#include <Txt.h>
#include <Xtc.h>

#include <algorithm>
#include <cstdint>

namespace {
uint32_t readLe32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
}  // namespace

BookProgressSnapshot loadBookProgressSnapshot(const std::string& path, const bool includeChapter) {
  BookProgressSnapshot snapshot;
  uint8_t data[10]{};
  if (FsHelpers::hasReflowableBookExtension(path)) {
    if (!Storage.exists(path.c_str())) return snapshot;
    const auto cache = Epub::findCachePath(path, "/.crosspoint");
    HalFile file;
    if (!Storage.openFileForRead("HOME", cache + "/progress.bin", file)) return snapshot;
    const uint64_t size = file.fileSize64();
    if ((size != 4 && size != 6 && size != 10) || file.read(data, sizeof(data)) != static_cast<int>(size))
      return snapshot;
    file.close();

    const uint16_t spine = data[0] | (data[1] << 8);
    const uint16_t page = data[2] | (data[3] << 8);
    const uint16_t total = size >= 6 ? data[4] | (data[5] << 8) : 0;
    if (Txt::isTxtOrMd(path)) {
      uint32_t before, through, bookSize, first;
      if (!BookMetadataCache::readProgressSizes(cache, spine, before, through, bookSize, first) ||
          !Txt::validateCache(path, cache, first))
        return snapshot;
      const float fraction = total > 0 && page != UINT16_MAX ? std::clamp(float(page) / total, 0.0f, 1.0f) : 0;
      const float progress = (float(before) + fraction * float(through - before)) / float(bookSize);
      snapshot.percent = std::clamp(static_cast<int>(progress * 100 + 0.5f), 0, 100);
    } else {
      BookMetadataCache::loadProgressSnapshot(cache, spine, page, total, includeChapter, snapshot.percent,
                                              snapshot.chapterTitle, sizeof(snapshot.chapterTitle));
    }
    return snapshot;
  }
  if (FsHelpers::hasXtcExtension(path)) {
    auto xtc = makeUniqueNoThrow<Xtc>(path, "/.crosspoint");
    if (!xtc) {
      LOG_ERR("HOME", "OOM: XTC progress metadata");
      return snapshot;
    }
    HalFile file;
    if (!Storage.openFileForRead("HOME", xtc->getCachePath() + "/progress.bin", file) || file.read(data, 4) != 4)
      return snapshot;
    file.close();
    if (!xtc->load()) return snapshot;
    const uint32_t page = readLe32(data);
    if (xtc->getPageCount() == 0) return snapshot;
    if (page >= xtc->getPageCount()) {
      snapshot.percent = 100;
      return snapshot;
    }
    snapshot.percent = xtc->calculateProgress(page);
  }
  return snapshot;
}

int loadBookProgress(const std::string& path) { return loadBookProgressSnapshot(path).percent; }
