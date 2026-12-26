#include "HomeActivity.h"

#include <Bitmap.h>
#include <CoverToBmpConverter.h>
#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <HalStorage.h>
#include <I18n.h>
#include <LibraryBuilder.h>
#include <LibraryIndexFile.h>
#include <Memory.h>
#include <Txt.h>
#include <Utf8.h>
#include <Xtc.h>

#include <algorithm>
#include <cstring>
#include <vector>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "HapticFeedback.h"
#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "RecentBooksStore.h"
#include "components/UITheme.h"
#include "components/themes/dos/DosTheme.h"
#include "components/themes/minimal/MinimalBackgroundCache.h"
#include "components/themes/minimal/MinimalTheme.h"
#include "components/themes/windows31/Windows31Theme.h"
#include "fontIds.h"
#include "util/BookProgress.h"

int HomeActivity::getMenuItemCount() const {
  int count = 4;  // File Browser, Library, File transfer, Settings
  if (!recentBooks.empty()) {
    count += recentBooks.size();
  }
  if (slotItem() != HomeMenuItem::NONE) {
    count++;
  }
  return count;
}

void HomeActivity::loadRecentBooks(int maxBooks) {
  recentBooks.clear();
  const auto& books = RECENT_BOOKS.getBooks();
  recentBooks.reserve(coverGridUi ? maxBooks : std::min(static_cast<int>(books.size()), maxBooks));

  for (const RecentBook& book : books) {
    // Limit to maximum number of recent books
    if (recentBooks.size() >= maxBooks) {
      break;
    }

    // Skip if file no longer exists
    if (RecentBooksStore::isMissing(book)) {
      continue;
    }

    // Keep the current file on its card; other recents follow Library eligibility.
    if (!recentBooks.empty() && !library::isLibraryBookFile(book.path)) continue;

    recentBooks.push_back(book);
  }
}

void HomeActivity::fillCoverGridFromLibrary() {
  if (recentBooks.size() >= CoverGridHomeUi::MAX_BOOKS) return;
  // Keep the index and record together off the task stack; reuse for every row.
  struct LibraryReader {
    library::LibraryIndexFile index;
    library::ClixRecord record;
  };
  auto reader = makeUniqueNoThrow<LibraryReader>();
  if (!reader) {
    LOG_ERR("HOME", "OOM: library index");
    return;
  }
  auto& index = reader->index;
  auto& record = reader->record;
  if (!index.open(library::libraryIndexPath())) {
    index.close();
    GUI.drawPopup(renderer, tr(STR_LIBRARY_REBUILDING));
    library::BuildStats stats;
    if (!library::buildLibraryIndex("/", stats, SETTINGS.libraryUseMetadata != 0) ||
        !index.open(library::libraryIndexPath())) {
      LOG_ERR("HOME", "Cannot populate cover grid from library");
      return;
    }
  }
  for (uint16_t row = 0; row < index.bookCount() && recentBooks.size() < CoverGridHomeUi::MAX_BOOKS; ++row) {
    RecentBook book;
    if (!index.readRecord(index.ordinalForRow(library::SortOrder::RecentDesc, row), record) ||
        !index.readPath(record, book.path))
      continue;
    if (std::any_of(recentBooks.begin(), recentBooks.end(),
                    [&](const RecentBook& existing) { return existing.path == book.path; }) ||
        RecentBooksStore::isMissing(book))
      continue;
    if (!index.readTitle(record, book.title) && !index.readName(record, book.title)) continue;
    index.readAuthor(record, book.author);
    if (index.ioFailed()) break;
    recentBooks.push_back(std::move(book));
  }
}

// Books whose cover could not be made this boot; not tried again on every
// return to Home.
static std::vector<std::string> gridCoverFailures;

static bool gridCoverFailed(const std::string& path) {
  return std::find(gridCoverFailures.begin(), gridCoverFailures.end(), path) != gridCoverFailures.end();
}

void HomeActivity::resolveGridCoverPaths() {
  for (auto& book : recentBooks) {
    if (gridCoverFailed(book.path)) {
      book.coverBmpPath.clear();
      continue;
    }
    if (!book.coverBmpPath.empty()) continue;
    // Constructors only derive cache paths; no metadata parsing or image generation.
    // Keep these large objects off the task stack and release each before the next book.
    if (FsHelpers::hasReflowableBookExtension(book.path)) {
      auto epub = makeUniqueNoThrow<Epub>(book.path, "/.crosspoint");
      if (!epub) {
        LOG_ERR("HOME", "OOM: EPUB thumbnail path");
        continue;
      }
      book.coverBmpPath = epub->getThumbBmpPath();
    } else if (FsHelpers::hasXtcExtension(book.path)) {
      auto xtc = makeUniqueNoThrow<Xtc>(book.path, "/.crosspoint");
      if (!xtc) {
        LOG_ERR("HOME", "OOM: XTC thumbnail path");
        continue;
      }
      book.coverBmpPath = xtc->getThumbBmpPath();
    }
  }
}

bool HomeActivity::loadGridCover(RecentBook& book, int height, bool& showingLoading, Rect& popupRect) {
  if (gridCoverFailed(book.path)) {
    const bool hadPath = !book.coverBmpPath.empty();
    book.coverBmpPath.clear();
    return hadPath;
  }
  if (!book.coverBmpPath.empty() && Storage.exists(UITheme::getCoverThumbPath(book.coverBmpPath, height).c_str()))
    return false;

  const auto showLoadingOnce = [&] {
    if (showingLoading) return;
    showingLoading = true;
    popupRect = GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
    GUI.fillPopupProgress(renderer, popupRect, 0);
  };

  // Only one parser lives at a time; EPUB/XTC objects exceed the stack budget.
  if (FsHelpers::hasReflowableBookExtension(book.path)) {
    auto epub = makeUniqueNoThrow<Epub>(book.path, "/.crosspoint");
    if (!epub) {
      LOG_ERR("HOME", "OOM: cover EPUB");
      return false;
    }
    book.coverBmpPath = epub->getThumbBmpPath();
    const auto thumbPath = epub->getThumbBmpPath(height);
    if (Storage.exists(thumbPath.c_str())) return true;

    const bool isTextBook = Txt::isTxtOrMd(book.path);
    const auto companionCover = isTextBook ? Txt::findCompanionCoverImage(book.path) : std::string();
    if (isTextBook && companionCover.empty()) {
      gridCoverFailures.push_back(book.path);
      book.coverBmpPath.clear();
      return true;
    }

    showLoadingOnce();
    if (isTextBook) {
      epub->setupCacheDir();
      if (CoverToBmpConverter::coverFileToBmpFile(companionCover, thumbPath, height)) return true;
    } else if (epub->generateThumbBmpFromSource(height)) {
      return true;
    }
  } else if (FsHelpers::hasXtcExtension(book.path)) {
    auto xtc = makeUniqueNoThrow<Xtc>(book.path, "/.crosspoint");
    if (!xtc) {
      LOG_ERR("HOME", "OOM: cover XTC");
      return false;
    }
    book.coverBmpPath = xtc->getThumbBmpPath();
    if (Storage.exists(xtc->getThumbBmpPath(height).c_str())) return true;
    if (xtc->load()) {
      showLoadingOnce();
      if (xtc->generateThumbBmp(height)) return true;
    }
  }
  gridCoverFailures.push_back(book.path);
  book.coverBmpPath.clear();
  return true;
}

bool HomeActivity::loadRecentCovers(int coverHeight) {
  recentsLoading = true;
  bool gridChanged = false;
  bool showingLoading = false;
  Rect popupRect;

  int progress = 0;
  for (RecentBook& book : recentBooks) {
    // The cover grid shares one slot size; generating at any other height
    // would rescale the dithered thumb at draw time and alias badly.
    const int thumbHeight = coverGridUi ? coverGridUi->thumbHeightFor() : coverHeight;
    if (coverGridUi) {
      const bool coverChanged = loadGridCover(book, thumbHeight, showingLoading, popupRect);
      gridChanged = gridChanged || showingLoading || coverChanged;
      ++progress;
      if (showingLoading) GUI.fillPopupProgress(renderer, popupRect, progress * 100 / recentBooks.size());
      continue;
    }
    if (!book.coverBmpPath.empty()) {
      std::string coverPath = UITheme::getCoverThumbPath(book.coverBmpPath, thumbHeight);
      if (!Storage.exists(coverPath.c_str())) {
        // If epub/txt/md, try to load the metadata for title/author and cover
        if (FsHelpers::hasReflowableBookExtension(book.path)) {
          Epub epub(book.path, "/.crosspoint");
          // Skip loading css since we only need metadata here
          const bool cacheLoaded = epub.load(false, true);

          // Try to generate thumbnail image for Continue Reading card
          if (!showingLoading) {
            showingLoading = true;
            popupRect = GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
          }
          GUI.fillPopupProgress(renderer, popupRect, 10 + progress * (90 / recentBooks.size()));
          // Without a book cache (e.g. after "Delete Book Cache") there is no cached metadata,
          // so read the cover location straight from the EPUB.
          bool success =
              cacheLoaded ? epub.generateThumbBmp(thumbHeight) : epub.generateThumbBmpFromSource(thumbHeight);
          // A cache moved from older firmware leaves the stored path stale.
          book.coverBmpPath = success ? epub.getThumbBmpPath() : "";
          RECENT_BOOKS.updateBook(book.path, book.title, book.author, book.coverBmpPath);
          coverRendered = false;
          requestUpdate();
        } else if (FsHelpers::hasXtcExtension(book.path)) {
          // Handle XTC file
          Xtc xtc(book.path, "/.crosspoint");
          if (xtc.load()) {
            // Try to generate thumbnail image for Continue Reading card
            if (!showingLoading) {
              showingLoading = true;
              popupRect = GUI.drawPopup(renderer, tr(STR_LOADING_POPUP));
            }
            GUI.fillPopupProgress(renderer, popupRect, 10 + progress * (90 / recentBooks.size()));
            bool success = xtc.generateThumbBmp(thumbHeight);
            if (!success) {
              RECENT_BOOKS.updateBook(book.path, book.title, book.author, "");
              book.coverBmpPath = "";
            }
            coverRendered = false;
            requestUpdate();
          }
        }
      }
    }
    progress++;
  }

  recentsLoaded = true;
  recentsLoading = false;
  return gridChanged;
}

void HomeActivity::configureForTheme(const bool preserveSelection) {
  const int previousRecentCount = static_cast<int>(recentBooks.size());
  const bool hadRecentSelection = preserveSelection && selectorIndex >= 0 && selectorIndex < previousRecentCount;
  const int previousRecentSelection = hadRecentSelection ? selectorIndex : -1;
  const HomeMenuItem previousMenuItem = preserveSelection && !hadRecentSelection
                                            ? indexToMenuItem(selectorIndex - previousRecentCount, slotItem())
                                            : HomeMenuItem::NONE;

  hasOpdsServers = OPDS_STORE.hasServers();
  homeUsesSingleLyra = UITheme::usesSingleLyraHome();
  bookProgressSnapshot = {};
  // Plugin System is the global opt-in. Once enabled, expose the Plugins entry
  // even when no SD plugins are installed yet so Plugin Hub can be installed
  // from inside the Plugins screen (or users can sideload plugins manually).
  hasPlugins = SETTINGS.pluginsEnabled != 0;

  coverGridUi.reset();
  freeCoverBuffer();
  coverRendered = false;
  recentsLoaded = false;
  recentsLoading = false;
  coverRectX = coverRectY = coverRectW = coverRectH = 0;

  const auto& metrics = UITheme::getInstance().getMetrics();
  const bool dosTheme = UITheme::getInstance().isThemeActive(CrossPointSettings::DOS);
  const bool windows31Theme = UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31);
  if (UITheme::getInstance().hasCoverGridHome()) {
    // Screen-lifetime interaction tables and component properties exceed the stack budget.
    coverGridUi = makeUniqueNoThrow<CoverGridHomeUi>(renderer);
    if (!coverGridUi) LOG_ERR("HOME", "OOM: cover grid UI; using standard home");
  }
  const int recentBookLimit = dosTheme         ? DosTheme::recentBooksLimit(renderer)
                              : windows31Theme ? Windows31Theme::RECENT_BOOKS_LIMIT
                                               : metrics.homeRecentBooksCount;
  loadRecentBooks(coverGridUi ? CoverGridHomeUi::MAX_BOOKS : recentBookLimit);
  hasContinueReading = !recentBooks.empty();
  recentBookProgress.fill(-1);
  if (dosTheme || windows31Theme) {
    for (size_t i = 0; i < recentBooks.size() && i < recentBookProgress.size(); ++i) {
      recentBookProgress[i] = loadBookProgress(recentBooks[i].path);
    }
  }
  if (homeUsesSingleLyra && hasContinueReading && !coverGridUi) {
    bookProgressSnapshot = loadBookProgressSnapshot(recentBooks.front().path, true);
  }
  if (coverGridUi) {
    fillCoverGridFromLibrary();
    resolveGridCoverPaths();
    const HomeMenuItem slot = slotItem();
    coverGridUi->begin(recentBooks,
                       slot == HomeMenuItem::PLUGINS        ? CoverGridHomeUi::SlotTab::PLUGINS
                       : slot == HomeMenuItem::OPDS_BROWSER ? CoverGridHomeUi::SlotTab::OPDS
                                                            : CoverGridHomeUi::SlotTab::NONE,
                       hasContinueReading);
  }

  const auto base = static_cast<int>(recentBooks.size());
  if (!preserveSelection) {
    selectorIndex = initialMenuItem == HomeMenuItem::NONE ? ((dosTheme || windows31Theme) ? base : 0)
                                                          : base + menuItemToIndex(initialMenuItem, slotItem());
  } else if (hadRecentSelection && !recentBooks.empty()) {
    selectorIndex = std::min(previousRecentSelection, base - 1);
  } else if (previousMenuItem != HomeMenuItem::NONE) {
    selectorIndex = base + menuItemToIndex(previousMenuItem, slotItem());
  } else {
    selectorIndex = base;
  }
  {
    // Publish the selection/layout state after any render of the previous theme
    // has left the framebuffer. Selection-only redraws need a complete frame.
    RenderLock lock;
    configuredTheme = SETTINGS.uiTheme;
    homeSelectionRedraw.requireFullFrame();
  }
}

void HomeActivity::setSelectorIndex(const int index) {
  if (UITheme::getInstance().isThemeActive(CrossPointSettings::MINIMAL) ||
      UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31)) {
    RenderLock lock;
    if (selectorIndex == index) return;
    selectorIndex = index;
    homeSelectionRedraw.selectionChanged();
  } else {
    if (selectorIndex == index) return;
    selectorIndex = index;
  }
  requestUpdate();
}

void HomeActivity::onEnter() {
  Activity::onEnter();
  // Reader navigation replaces Home, so returning from a book reaches this path.
  if (UITheme::getInstance().isThemeActive(CrossPointSettings::DOS)) DosTheme::refreshHomeSystemInfo(renderer);
  configureForTheme(false);

  // Trigger first update
  requestUpdate();
}

void HomeActivity::onExit() {
  Activity::onExit();

  coverGridUi.reset();

  // Free the stored cover buffer if any
  freeCoverBuffer();
}

void HomeActivity::onResume() {
  Activity::onResume();
  if (UITheme::getInstance().isThemeActive(CrossPointSettings::MINIMAL) ||
      UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31)) {
    RenderLock lock;
    homeSelectionRedraw.requireFullFrame();
    lock.unlock();
    requestUpdate();
  }
}

bool HomeActivity::storeCoverBuffer() {
  // render() must have already set the cover rect; without it we'd be back to
  // cloning the whole framebuffer.
  if (coverRectW <= 0 || coverRectH <= 0) return false;
  freeCoverBuffer();
  const size_t needed = renderer.getRegionByteSize(coverRectX, coverRectY, coverRectW, coverRectH);
  if (needed == 0) return false;
  coverBuffer = static_cast<uint8_t*>(malloc(needed));
  if (!coverBuffer) {
    LOG_ERR("HOME", "OOM: cover buffer (%u bytes)", (unsigned)needed);
    return false;
  }
  coverBufferSize = needed;
  coverBufferInverted = display.isInverted();
  if (!renderer.copyRegionToBuffer(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer, coverBufferSize)) {
    free(coverBuffer);
    coverBuffer = nullptr;
    coverBufferSize = 0;
    return false;
  }
  return true;
}

bool HomeActivity::restoreCoverBuffer() {
  if (!coverBuffer || coverRectW <= 0 || coverRectH <= 0) return false;
  return renderer.copyBufferToRegion(coverRectX, coverRectY, coverRectW, coverRectH, coverBuffer, coverBufferSize);
}

void HomeActivity::freeCoverBuffer() {
  if (coverBuffer) {
    free(coverBuffer);
    coverBuffer = nullptr;
  }
  coverBufferSize = 0;
  coverBufferStored = false;
}

void HomeActivity::loop() {
  if (configuredTheme != SETTINGS.uiTheme) {
    if (UITheme::getInstance().isThemeActive(CrossPointSettings::DOS)) DosTheme::refreshHomeSystemInfo(renderer);
    configureForTheme(true);
    requestUpdate();
    return;
  }

  const int menuCount = getMenuItemCount();
  const auto& metrics = UITheme::getInstance().getMetrics();

  auto activateSelection = [this] {
    if (selectorIndex < recentBooks.size()) {
      onRecentBookSelected(recentBooks[selectorIndex].path);
      return;
    }
    const int menuIndex = selectorIndex - static_cast<int>(recentBooks.size());
    switch (indexToMenuItem(menuIndex, slotItem())) {
      case HomeMenuItem::FILE_BROWSER:
        onFileBrowserOpen();
        break;
      case HomeMenuItem::LIBRARY:
        onLibraryOpen();
        break;
      case HomeMenuItem::PLUGINS:
        onPluginsOpen();
        break;
      case HomeMenuItem::OPDS_BROWSER:
        onOpdsBrowserOpen();
        break;
      case HomeMenuItem::FILE_TRANSFER:
        onFileTransferOpen();
        break;
      case HomeMenuItem::SETTINGS_MENU:
        onSettingsOpen();
        break;
      default:
        break;
    }
  };

  // Cover grid home splits navigation by button group (see below); the flat
  // next/previous cycle is for the classic list home only.
  if (!coverGridUi) {
    buttonNavigator.onNext(
        [this, menuCount] { setSelectorIndex(ButtonNavigator::nextIndex(selectorIndex, menuCount)); });

    buttonNavigator.onPrevious(
        [this, menuCount] { setSelectorIndex(ButtonNavigator::previousIndex(selectorIndex, menuCount)); });
  }

  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up) {
    setSelectorIndex(ButtonNavigator::nextIndex(selectorIndex, menuCount));
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Down) {
    setSelectorIndex(ButtonNavigator::previousIndex(selectorIndex, menuCount));
    return;
  }

  // Back is otherwise unused on the home menu: open the most recently read
  // book directly (recentBooks is most-recent-first and already pruned of
  // files missing from the SD card).
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) && hasContinueReading && !recentBooks.empty()) {
    onRecentBookSelected(recentBooks[0].path);
    return;
  }

  if (coverGridUi) {
    const int touched = coverGridUi->selectedAction(mappedInput);
    if (touched >= 0 && touched < menuCount) {
      selectorIndex = touched;
      activateSelection();
      return;
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      activateSelection();
      return;
    }
    // Side page buttons walk the covers, front Left/Right walk the tabs
    // (selectorIndex is flat: books first, then the tab items). A press while
    // selection sits in the other band jumps into this band first.
    const int bookCount = static_cast<int>(recentBooks.size());
    const auto cycleBand = [this](const int base, const int count, const int dir) {
      if (count <= 0) return;
      int idx = selectorIndex - base;
      if (idx < 0 || idx >= count) {
        idx = dir > 0 ? 0 : count - 1;
      } else {
        idx = (idx + count + dir) % count;
      }
      setSelectorIndex(base + idx);
    };
    buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Up},
                                         [&cycleBand, bookCount] { cycleBand(0, bookCount, -1); });
    buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Down},
                                         [&cycleBand, bookCount] { cycleBand(0, bookCount, +1); });
    buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left}, [this, &cycleBand] {
      const int bookCount = static_cast<int>(recentBooks.size());
      cycleBand(bookCount, getMenuItemCount() - bookCount, -1);
    });
    buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right}, [this, &cycleBand] {
      const int bookCount = static_cast<int>(recentBooks.size());
      cycleBand(bookCount, getMenuItemCount() - bookCount, +1);
    });
    return;
  }

  // Match recent-book touch bands to the rendered theme. Cover columns account
  // for viewable insets here; DOS rows use their screen-relative text geometry.
  const Rect content = UITheme::getInstance().getContentArea(renderer);
  const bool dosTheme = UITheme::getInstance().isThemeActive(CrossPointSettings::DOS);
  const bool windows31Theme = UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31);
  const bool minimalTheme = UITheme::getInstance().isThemeActive(CrossPointSettings::MINIMAL);
  const DosHomeLayout dosLayout =
      dosTheme ? DosTheme::homeLayout(renderer, static_cast<int>(recentBooks.size())) : DosHomeLayout{};
  const int renderedMenuCount =
      menuCount - (metrics.homeContinueReadingInMenu ? 0 : static_cast<int>(recentBooks.size()));
  const MinimalHomeLayout minimalLayout = minimalTheme
                                              ? MinimalTheme::homeLayout(renderer, renderedMenuCount)
                                              : MinimalHomeLayout{Rect(0, 0, 0, 0), Rect(0, 0, 0, 0), Rect(0, 0, 0, 0)};
  const windows31_home::Layout windows31Layout =
      windows31Theme ? Windows31Theme::homeLayout(renderer, renderedMenuCount) : windows31_home::Layout{};
  const int coverColumnCount = std::max(1, metrics.homeRecentBooksCount);
  const int recentLimit = dosTheme         ? dosLayout.recentBookCount
                          : windows31Theme ? Windows31Theme::RECENT_BOOKS_LIMIT
                                           : coverColumnCount;
  const int recentCount = std::min(static_cast<int>(recentBooks.size()), recentLimit);
  const int coverColumnWidth = (content.width - 2 * metrics.contentSidePadding) / coverColumnCount;
  int touchedBook = -1;
  const auto coverTouch =
      dosTheme ? mappedInput.rowTouch(touchedBook, dosLayout.recentRowsTop, dosLayout.recentRowStep, recentCount,
                                      dosLayout.contentX, renderer.getScreenWidth() - dosLayout.contentX,
                                      dosLayout.recentRowStep)
      : windows31Theme ? mappedInput.rowTouch(touchedBook, windows31Layout.recentBody.y, windows31Layout.recentRowStep,
                                              recentCount, windows31Layout.recentBody.x,
                                              windows31Layout.recentBody.x + windows31Layout.recentBody.width,
                                              windows31Layout.recentRowStep)
      : minimalTheme   ? mappedInput.rowTouch(
                             touchedBook, minimalLayout.recent.y, std::max(1, minimalLayout.recent.height), recentCount,
                             minimalLayout.recent.x, minimalLayout.recent.width, std::max(1, minimalLayout.recent.height))
                       : mappedInput.colTouch(touchedBook, content.x + metrics.contentSidePadding, coverColumnWidth,
                                              recentCount, metrics.homeTopPadding,
                                              metrics.homeTopPadding + metrics.homeCoverTileHeight, coverColumnWidth);
  if (coverTouch != MappedInputManager::RowTouch::None) {
    // No touch-down highlight: repainting it cost a full panel refresh before
    // the tap's own. The tap selects and activates in one refresh.
    if (coverTouch != MappedInputManager::RowTouch::Down) {
      setSelectorIndex(touchedBook);
      haptic_feedback::touchAction();
      activateSelection();
    }
    return;
  }

  const int menuTop = dosTheme         ? dosLayout.menuRowsTop
                      : windows31Theme ? windows31Layout.programBody.y
                      : minimalTheme ? minimalLayout.menu.y
                                     : metrics.homeTopPadding + metrics.homeCoverTileHeight + metrics.homeMenuTopOffset;
  int menuRow = -1;
  // Row height from the theme, not the metrics table: RoundedRaff draws
  // font-derived rows and the touch grid must match the visuals exactly.
  const int menuRowHeight =
      dosTheme         ? DosTheme::homeMenuRowHeight(renderer, renderedMenuCount, static_cast<int>(recentBooks.size()))
      : windows31Theme ? windows31Layout.menuRowHeight
                       : GUI.getMenuRowHeight(renderer);
  const int menuRowStep =
      dosTheme         ? DosTheme::homeMenuRowStep(renderer, renderedMenuCount, static_cast<int>(recentBooks.size()))
      : windows31Theme ? windows31Layout.menuRowHeight
                       : menuRowHeight + metrics.menuSpacing;
  int menuRowBase = 0;
  int touchMenuRowCount = renderedMenuCount;
  if (windows31Theme) {
    const int selectedMenuIndex = selectorIndex - static_cast<int>(recentBooks.size());
    menuRowBase = windows31Layout.menuPageStart(selectedMenuIndex);
    touchMenuRowCount = std::max(0, std::min(windows31Layout.menuPageItems, renderedMenuCount - menuRowBase));
  }
  if (minimalTheme) {
    const int pageItems = std::max(1, minimalLayout.menu.height / std::max(1, menuRowStep));
    const int selectedMenuIndex =
        metrics.homeContinueReadingInMenu ? selectorIndex : selectorIndex - static_cast<int>(recentBooks.size());
    menuRowBase = (std::max(0, selectedMenuIndex) / pageItems) * pageItems;
    touchMenuRowCount = std::max(0, std::min(pageItems, renderedMenuCount - menuRowBase));
  }
  const int menuTouchLeft = windows31Theme ? windows31Layout.programBody.x : 0;
  const int menuTouchRight =
      windows31Theme ? windows31Layout.programBody.x + windows31Layout.programBody.width : INT32_MAX;
  const auto menuTouch = mappedInput.rowTouch(menuRow, menuTop, menuRowStep, touchMenuRowCount, menuTouchLeft,
                                              menuTouchRight, menuRowHeight);
  if (menuTouch != MappedInputManager::RowTouch::None) {
    menuRow += menuRowBase;
    const int touchedIndex =
        metrics.homeContinueReadingInMenu ? menuRow : menuRow + static_cast<int>(recentBooks.size());
    if (menuTouch != MappedInputManager::RowTouch::Down) {  // no touch-down highlight, as above
      setSelectorIndex(touchedIndex);
      haptic_feedback::touchAction();
      activateSelection();
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateSelection();
  }
}

void HomeActivity::render(RenderLock&&) {
  // The home instance remains on the activity stack while Settings is open.
  // Skip a stale first frame after a theme change; loop() rebuilds its cached
  // theme-specific home state and requests the matching render.
  if (configuredTheme != SETTINGS.uiTheme) return;

  const bool dosTheme = UITheme::getInstance().isThemeActive(CrossPointSettings::DOS);
  const bool windows31Theme = UITheme::getInstance().isThemeActive(CrossPointSettings::WINDOWS_31);
  const bool minimalTheme = UITheme::getInstance().isThemeActive(CrossPointSettings::MINIMAL);
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  const DosHomeLayout dosLayout =
      dosTheme ? DosTheme::homeLayout(renderer, static_cast<int>(recentBooks.size())) : DosHomeLayout{};
  const int renderedMenuCount =
      getMenuItemCount() - (metrics.homeContinueReadingInMenu ? 0 : static_cast<int>(recentBooks.size()));
  const MinimalHomeLayout minimalLayout = minimalTheme
                                              ? MinimalTheme::homeLayout(renderer, renderedMenuCount)
                                              : MinimalHomeLayout{Rect(0, 0, 0, 0), Rect(0, 0, 0, 0), Rect(0, 0, 0, 0)};
  const windows31_home::Layout windows31Layout =
      windows31Theme ? Windows31Theme::homeLayout(renderer, renderedMenuCount) : windows31_home::Layout{};
  // Content columns clear the bezel insets on rounded panels. The header
  // self-insets in drawHeader, so only the cover/menu need it here.
  const Rect content = UITheme::getInstance().getContentArea(renderer);

  if (coverGridUi) {
    const auto drawGrid = [&] {
      renderer.clearScreen();
      coverGridUi->setSelection(selectorIndex);
      UITheme::getInstance().drawCoverGridHome(*coverGridUi);
      // Front Left/Right walk the tabs, so their hints read Left/Right; the
      // side page buttons (unhinted) walk the covers.
      const auto labels = mappedInput.mapLabels(hasContinueReading ? tr(STR_RESUME) : "", tr(STR_SELECT),
                                                tr(STR_DIR_LEFT), tr(STR_DIR_RIGHT));
      GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    };
    drawGrid();
    // Slot heights are recorded during the draw above; a change (first layout
    // pass, orientation switch) means the paths must point at those sizes and
    // any missing thumbs must be generated. Resolve the covers before the
    // panel is touched and redraw into the framebuffer, so Home paints once
    // instead of three e-ink refreshes (placeholder, placeholder, covers).
    const bool heightChanged = coverGridUi->takeThumbHeightChanged();
    if (heightChanged) {
      coverGridUi->refreshCoverPaths();
      recentsLoaded = false;
    }
    // Redraw only when the covers changed: the draw above already used them.
    if (!recentsLoaded && !recentsLoading && (loadRecentCovers(CoverGridHomeUi::THUMB_HEIGHT) || heightChanged)) {
      coverGridUi->refreshCoverPaths();
      drawGrid();
      if (coverGridUi->takeThumbHeightChanged()) {
        coverGridUi->refreshCoverPaths();
        recentsLoaded = false;
        requestUpdate();
      }
    }
    renderer.displayBuffer(cleanInitialRefresh && !firstRenderDone ? HalDisplay::HALF_REFRESH
                                                                   : HalDisplay::FAST_REFRESH);
    firstRenderDone = true;
    return;
  }
  std::vector<const char*> menuItems = {tr(STR_BROWSE_FILES), tr(STR_LIBRARY), tr(STR_FILE_TRANSFER),
                                        tr(STR_SETTINGS_TITLE)};
  std::vector<UIIcon> menuIcons = {Folder, Library, Transfer, Settings};
  if (slotItem() != HomeMenuItem::NONE) {
    menuItems.insert(menuItems.begin() + 2, hasPlugins ? tr(STR_PLUGINS) : tr(STR_OPDS_BROWSER));
    menuIcons.insert(menuIcons.begin() + 2, hasPlugins ? Plugins : Book);
  }
  if (metrics.homeContinueReadingInMenu && !recentBooks.empty()) {
    menuItems.insert(menuItems.begin(), tr(STR_CONTINUE_READING));
    menuIcons.insert(menuIcons.begin(), Book);
  }

  if ((minimalTheme || windows31Theme) && homeSelectionRedraw.canRedrawSelection()) {
    const int previousSelectorIndex = homeSelectionRedraw.previousSelection();
    const auto label = [&menuItems](int index) { return std::string(menuItems[index]); };
    const auto icon = [&menuIcons](int index) { return menuIcons[index]; };
    const bool redrawn =
        minimalTheme
            ? static_cast<const MinimalTheme&>(GUI).redrawMenuSelection(
                  renderer, minimalLayout.menu, static_cast<int>(menuItems.size()),
                  metrics.homeContinueReadingInMenu ? previousSelectorIndex
                                                    : previousSelectorIndex - static_cast<int>(recentBooks.size()),
                  metrics.homeContinueReadingInMenu ? selectorIndex
                                                    : selectorIndex - static_cast<int>(recentBooks.size()),
                  label)
            : static_cast<const Windows31Theme&>(GUI).redrawHomeSelection(
                  renderer, windows31Layout, recentBooks, recentBookProgress.data(), recentBooks.size(),
                  previousSelectorIndex, selectorIndex, static_cast<int>(menuItems.size()), label, icon);
    if (redrawn) {
      homeSelectionRedraw.selectionRendered(selectorIndex);
      renderer.displayBuffer(HalDisplay::FAST_REFRESH);
      return;
    }
  }

  renderer.clearScreen();

  // A cover snapshot from the other output polarity holds the other byte form (night mode keeps images pre-inverted so
  // they stay positive): pasting it back after a theme switch showed the cover as a negative. Redraw it instead.
  if (coverBufferStored && coverBufferInverted != display.isInverted()) {
    freeCoverBuffer();
    coverRendered = false;
  }
  // A retained Lyra cover snapshot must not be pasted over DOS or Minimal home content.
  bool bufferRestored =
      !dosTheme && !minimalTheme && !windows31Theme && coverRendered && coverBufferStored && restoreCoverBuffer();

  // Band spans topPadding..homeTopPadding: the cover tile starts at the fixed
  // homeTopPadding, so the height must shrink by topPadding or the band (and a
  // centered title, e.g. RoundedRaff's book title) sinks into the tile.
  // Home is the stack root: no back button in its header.
  const Rect headerRect = dosTheme ? dosLayout.header
                          : windows31Theme
                              ? Rect{0, metrics.topPadding, pageWidth, windows31Layout.desktop.y - metrics.topPadding}
                              : Rect{0, metrics.topPadding, pageWidth, metrics.homeTopPadding - metrics.topPadding};
  const char* headerTitle = minimalTheme                                                ? nullptr
                            : metrics.homeContinueReadingInMenu && !recentBooks.empty() ? recentBooks[0].title.c_str()
                                                                                        : nullptr;
  if (minimalTheme) {
    static_cast<const MinimalTheme&>(GUI).drawHomeHeader(renderer, headerRect);
  } else {
    GUI.drawHeader(renderer, headerRect, headerTitle, nullptr, false);
  }

  // Record the tile rect so storeCoverBuffer (called from the theme) knows
  // which sub-region of the framebuffer to snapshot. ~16 KB in Portrait
  // instead of the 48 KB full framebuffer the previous bind captured.
  const Rect recentBooksRect =
      dosTheme         ? dosLayout.recent
      : windows31Theme ? Rect{windows31Layout.recentWindow.x, windows31Layout.recentWindow.y,
                              windows31Layout.recentWindow.width, windows31Layout.recentWindow.height}
      : minimalTheme   ? minimalLayout.recent
                       : Rect{content.x, metrics.homeTopPadding, content.width, metrics.homeCoverTileHeight};
  if (minimalTheme) {
    minimal_background::draw(renderer, minimalLayout.background, SETTINGS.minimalHomeBackgroundPath);
    GUI.drawHomeRecentBooks(renderer, recentBooksRect, recentBooks, selectorIndex, recentBookProgress.data(),
                            recentBooks.size());
  } else if (dosTheme) {
    GUI.drawHomeRecentBooks(renderer, recentBooksRect, recentBooks, selectorIndex, recentBookProgress.data(),
                            recentBooks.size());
  } else if (windows31Theme) {
    Windows31Theme::drawDesktop(renderer, windows31Layout);
    GUI.drawHomeRecentBooks(renderer, recentBooksRect, recentBooks, selectorIndex, recentBookProgress.data(),
                            recentBooks.size());
  } else {
    coverRectX = content.x;
    coverRectY = metrics.homeTopPadding;
    coverRectW = content.width;
    coverRectH = metrics.homeCoverTileHeight;
    GUI.drawRecentBookCover(renderer, recentBooksRect, recentBooks, selectorIndex, coverRendered, coverBufferStored,
                            bufferRestored, std::bind(&HomeActivity::storeCoverBuffer, this),
                            homeUsesSingleLyra ? &bookProgressSnapshot : nullptr);
  }

  const Rect menuRect =
      dosTheme         ? dosLayout.menu
      : windows31Theme ? Rect{windows31Layout.programWindow.x, windows31Layout.programWindow.y,
                              windows31Layout.programWindow.width, windows31Layout.programWindow.height}
      : minimalTheme ? minimalLayout.menu
                     : Rect{content.x, metrics.homeTopPadding + metrics.homeCoverTileHeight + metrics.homeMenuTopOffset,
                            content.width,
                            pageHeight - (metrics.headerHeight + metrics.homeTopPadding + metrics.verticalSpacing +
                                          metrics.homeMenuTopOffset + metrics.buttonHintsHeight)};
  const int selectedMenuIndex =
      metrics.homeContinueReadingInMenu ? selectorIndex : selectorIndex - static_cast<int>(recentBooks.size());
  const auto menuLabel = [&menuItems](int index) { return std::string(menuItems[index]); };
  if (minimalTheme) {
    static_cast<const MinimalTheme&>(GUI).drawHomeButtonMenu(renderer, menuRect, static_cast<int>(menuItems.size()),
                                                             selectedMenuIndex, menuLabel);
  } else {
    GUI.drawButtonMenu(renderer, menuRect, static_cast<int>(menuItems.size()), selectedMenuIndex, menuLabel,
                       [&menuIcons](int index) { return menuIcons[index]; });
  }

  const auto labels = mappedInput.mapLabels(recentBooks.empty() ? "" : tr(STR_RESUME), tr(STR_SELECT), tr(STR_DIR_UP),
                                            tr(STR_DIR_DOWN));
  if (windows31Theme) {
    Windows31Theme::drawWindows31ButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else {
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }

  renderer.displayBuffer(cleanInitialRefresh && !firstRenderDone ? HalDisplay::HALF_REFRESH : HalDisplay::FAST_REFRESH);

  if (minimalTheme || windows31Theme) {
    homeSelectionRedraw.fullFrameRendered(selectorIndex);
  }

  firstRenderDone = true;
  if (!recentsLoaded && !recentsLoading && GUI.usesHomeCoverImages()) {
    recentsLoading = true;
    const int themeThumbHeight = GUI.homeCoverThumbHeight(renderer);
    loadRecentCovers(themeThumbHeight > 0 ? themeThumbHeight : metrics.homeCoverHeight);
  } else if (!GUI.usesHomeCoverImages()) {
    recentsLoaded = true;
  }
}

void HomeActivity::onRecentBookSelected(const std::string& path) { activityManager.goToReader(path); }

void HomeActivity::onFileBrowserOpen() { activityManager.goToFileBrowser(); }

void HomeActivity::onLibraryOpen() { activityManager.goToLibrary(); }

void HomeActivity::onSettingsOpen() { activityManager.goToSettings(); }

void HomeActivity::onFileTransferOpen() { activityManager.goToFileTransfer(); }

void HomeActivity::onOpdsBrowserOpen() { activityManager.goToBrowser(); }

void HomeActivity::onPluginsOpen() { activityManager.goToPlugins(); }
