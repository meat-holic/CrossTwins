# Reading assistance

CrossTwins groups Reading Guidelines and Line Tracking with the existing Focus
Reading controls in a separate Access tab under Reader > Text Settings. All
three are off by default. The experimental reading-assistance heading and
underline remain above the group. Child options appear only while the
corresponding feature is enabled. Hiding an option does not reset its stored
value. All three feature toggles use indent depth 1; their child options use
depth 2. Style-only settings remain in the Style tab.

The Display > UI Theme menu shows the minimal-theme alignment and background
image actions as indented children only while Minimal is selected. Changing to
another theme hides those actions and keeps the selected background image.

## Reading Guidelines

Guidelines draw overlaid horizontal marks in the safe gap below eligible body
text. They do not affect line breaking, pagination, text coordinates, paragraph
spacing, or indentation. The existing body rectangle supplies the horizontal
extent; the renderer clips the one-pixel side extension to the screen.

| ID | Pattern | Raster geometry |
| --- | --- | --- |
| 0 | Thin solid | 1 px solid |
| 1 | Thick solid | 2 px solid |
| 2 | Sparse dots | 1 px mark, 6 px gap |
| 3 | Dense dots | 1 px mark, 2 px gap |
| 4 | Short dashes | 3 px mark, 3 px gap |
| 5 | Long dashes | 8 px mark, 4 px gap |

The pattern picker draws these same segments inside six single-column options.
The current option keeps the popup's selection highlight and remains navigable
with the existing physical buttons.

Position is stored as 1..5 and displayed as a number. The renderer starts from
the center of the free gap below the glyphs and applies offsets of -2, -1, 0,
+1, and +2 px, respectively. It clamps the result to the available gap. A guide
is skipped if the gap cannot hold the line, if it is too far below the glyphs,
or if another line, image, or horizontal rule occupies the candidate area.
Drop-cap glyph bounds clip the guide horizontally when the line crosses their
vertical span. Existing underline pixels are included in the measured glyph
bounds.

Only semantic EPUB `h1` through `h6` blocks are identified as headings and
excluded. The parser does not infer headings from font size or regular
expressions. TXT content and ordinary EPUB paragraphs have no heading metadata
and remain eligible body text. Empty/whitespace-only rows, rows outside the
body rectangle, and rows intersecting an image are not eligible.

The first-row defect was in the shared `isEligibleBodyLine()` check. It required
the full measured ink bounds to fit inside the body rectangle. `TextBlock::inkBounds()`
adds a conservative one-pixel margin around measured glyphs. When the first
PageLine starts at the body top and a glyph reaches the font ascender, its
measured top becomes `bodyTop - 1`, so the common check rejected it. Both
guidelines and `bodyLineCount()`/`bodyLineAt()` for Line Tracking use this
check, which made both features skip the same row. The page-line index was
zero-based and consistent, and the first ordinary block remained unmarked as
a heading after page-cache serialization and deserialization.

Eligibility now intersects ink bounds with the clipped body rectangle. A line
is rejected only when it has no visible vertical intersection, while image
overlap checks use the visible portion. Line Tracking continues to clip its
highlight band to the body rectangle. This keeps the body-row decision shared
between both features and does not change page geometry, line breaking, or
heading exclusion.

## Line Tracking

Line Tracking reverses the selected row's body band and draws that row's text in
white. The band extends one pixel around measured glyph ink where safe; it is
clamped to the body, page, and neighboring rows. A row is skipped when the band
would intersect another row, an image, a drop cap, or a horizontal rule. The
same eligible-row filter used for guideline support excludes semantic headings,
empty rows, and text that overlaps non-text content. Rows without a safe
highlight band are omitted from movement as well as from the visible selection.

At ordinary page or spine entry, the reader selects the first eligible row.
Short input moves one eligible row up or down. At the last row, next-line input
uses the existing page-turn path and selects the next page's first eligible
row. At the first row, previous-line input selects the previous page's last
eligible row. Empty pages are shown without a highlight while the same line
move continues across them. Book-start and book-end moves do not leave the
available range. Pages with no eligible rows have no selected band. Ordinary
page turns reset the selection to the first row; row position and pending
entry direction are runtime-only, and `progress.bin` is not changed.

The PoC previously consumed a line-move input at the page edge because it only
accepted target indices within the current page. It also depended on old page
state being reset later during render. A shared move decision now distinguishes
within-page movement from a page crossing, delegates crossings to `pageTurn()`,
and passes the desired first/last-row entry direction to the next page render.
The ordinary `pageTurn()` path clears that direction so button, BLE, and other
page-turn actions start at the new page's first eligible row.

With the Front mapping, the front page-turn buttons move the row and the side
buttons turn pages. With the Side mapping, front buttons turn pages and side
buttons move the row. When remote page-turn input is active, BLE retains its
existing page-turn action. The existing configured long-press action for
chapter skip or orientation change takes precedence on a long press. A short
press moves the row; when long-press behavior is off, row movement is detected
on button press.

The display has no general region-refresh contract used by this feature. Row
movement rerenders the page through the existing reader path and uses its
normal refresh policy. It adds no framebuffer; grayscale text uses the same
existing BW/grayscale passes. This can make frequent row moves refresh more
often than ordinary page turns. Actual ghosting, refresh latency, and battery
impact require X3/X4 hardware checks.

## Render order and resource use

The assistance renderer delegates directly to the original page renderer when
both new features are off. Otherwise it draws existing box backgrounds and
borders, renders the selected line band and text with the page content, then
draws safe guideline marks over the result. The existing Focus Reading form,
font choice, and emphasis are retained when text is drawn white for Line
Tracking. The reader calls this path in the same BW and grayscale passes used
for the page.

The feature stores no extra page framebuffer. While either feature is enabled,
the reader lazily allocates and reuses a `PageLineInkBounds` scratch array with
12 bytes per laid-out line. It batch-prewarms page and status-bar glyphs before
measuring any line, avoiding per-glyph SD font misses during the metrics pass.
The existing font scan retains its 512-unique-codepoint cap; pages beyond that
cap can still encounter on-demand glyph misses during metric collection. This
case needs device measurement with high-coverage CJK text.
It measures each line once before BW rendering and reuses those bounds for row
eligibility, Line Tracking, guidelines, and the grayscale pass. When the scratch
array holds all rows, guideline Y positions are also prepared once and reused
across display strips. Incomplete scratch falls back to direct placement. Drop-cap bounds
are checked per visible horizontal interval, outside the dash-segment loop.
The scratch array is released when both features are off. If allocation fails,
rendering falls back to direct glyph measurement; this keeps the page correct
but may cost more CPU time. Line movement uses the normal page render/refresh
path rather than claiming a partial refresh that the display API does not
provide.

## Section cache

CrossTwins Section cache v79 stores semantic heading state in TextBlock flags
bit `0x04`. Bits `0x01` (Focus Reading) and `0x02` (display form) keep their
existing meanings. TextBlock record size, Section header, index placement, and
`progress.bin` remain unchanged. The partial-cache version is derived from the
completed version and is `0xCB` for v79. Existing v78 Sections at the current
path are rejected and rebuilt; the existing progress file remains available
for reading-position restoration.

Section files remain at `sections/<spine>.bin`. No CrossTwins-specific path
namespace has been implemented.

### Separate Section-path proposal

The proposed path `sections/crosstwins/<spine>.bin` is **not approved and is
analysis only**. The current Section filename is constructed in
`lib/Epub/Epub/Section.cpp`; the same resolved location is used for reading,
temporary `.part` output, and per-Section clearing. `Section::clearCache()`
removes only the active Section's `.bin` and `.part`. An old v78 file for an
unvisited spine is therefore left in place after the v79 upgrade; the first
open of that Section rejects and replaces only its stale files.

Broader cleanup has wider roots. CSS and metadata rebuild paths in
`lib/Epub/Epub.cpp`, and TXT/Markdown invalidation in `lib/Txt/Txt.cpp`,
recursively remove `<book-cache>/sections`; they would also delete
`sections/crosstwins` if it were nested there. The SDK's `Storage.removeDir()`
recurses through child directories. `Epub::clearCache()` also recursively
removes the whole per-book cache subtree. A namespace under `sections/`
prevents direct filename collisions but does not isolate the CT files from
these recursive cleanup paths. If path separation is intended to isolate the
two firmware lines from each other's broad invalidation, those roots or the
namespace location need a separate design decision.

With the existing shared path, a CT v78 file is reusable only until CT v79 or
another firmware version visits and replaces that Section. A v79 file opened by
an older CT v78 release fails its version check, is deleted for that Section,
and is rebuilt. With a nested CT path, the new firmware would not see the old
base-path v78 files, leaving them until an existing recursive cleanup runs.
After downgrade, v78 can still reuse a surviving base-path cache, while the CT
v79 namespaced set remains on the card unless that same cleanup removes it.
Thus the split can produce two Section-cache sets per book and increase SD-card
use; how many bytes depends on which spines each firmware has visited.

Upstream currently uses the base path with its own Section version. At the
shared path, a firmware opening the other version's Section can reject, remove,
and rebuild that file, causing cache thrash. A CT subdirectory avoids this
per-file collision, but upstream's recursive `<book-cache>/sections` cleanup
can still remove it. The saved reader progress remains in the separate
`progress.bin`; per-Section rebuilds do not remove it, and the reader remaps its
saved visible-text offset against rebuilt pages. Full book-cache clearing does
remove the subtree, after which existing reader cleanup saves progress again.

Path separation can be a separate commit from the approved v78-to-v79 format
change because it need not alter Section bytes, header layout, indexes, or
`progress.bin`. It is not only a path-string edit: load, temporary-file,
per-Section clear, parent creation, recursive invalidation, and legacy-file
cleanup policy must agree. Maintaining the CT-specific path rules adds merge
review whenever upstream changes cache construction or cleanup. Keep the
current path until that separate proposal is approved.

## EPUB vertical whitespace balancing (PoC)

This PoC shifts the rendered page origin after pagination. It does not change the
physical body viewport, `ReaderRenderSpec`, cached page coordinates, page count,
line breaks, paragraph spacing, or progress data. The body clip remains
`[baseTop, baseTop + H)` while page elements and page-relative hit regions use
`baseTop + D`.

The common offset uses the selected reader font and line spacing:

```text
S = getLineHeight(fontId, spacing)
C = max(S, getLineHeight(fontId))
N = 1 + floor((H - C) / S)
R = H - ((N - 1) * S + C)
O = floor(R / 2)
D = min(O, max(0, H - B))
```

`O` depends on the physical body height and the standard font metrics, never on
the number of lines on the current page. `B` is measured from the page's local
origin. Ordinary PageLines use the parser's line-box formula, including inline
font ascent and ruby reserve; underlines include their lower decoration extent.
Images, horizontal rules, and border boxes contribute their existing element
bounds. A page with a drop cap or an unknown/unusable bound gets `D = 0` so the
renderer does not guess at a clipping margin. This keeps short final pages at
the same origin while allowing a safety clamp for content that reaches the
viewport bottom. Bound scans use only font variants already registered in the
renderer. A page containing a font id other than the selected reader font uses
`D = 0` regardless of whether that variant happens to be in the LRU cache. This
keeps the page origin independent of prior page visits and avoids loading or
evicting an SD font variant during the bound scan.

The adjusted origin is passed to the black-and-white and grayscale page draws,
images, clipping highlights, Reading Guidelines, Line Tracking, footnote/link
selection, and the three-page clipping selection view. The assistance clip and
status-bar lane remain at their physical positions. No framebuffer, per-page
cache, or progress allocation is added; clipping selection stores three fixed
integer offsets in its existing activity object. Link hit tests read the current
link list and content origin under the render lock as one page snapshot.

TXT and Markdown are routed through `EpubReaderActivity`, `Txt::streamTxtToHtml`,
`ChapterHtmlSlimParser`, and the same `Page` model. The common page-bound helper
does not alter those parsers. EPUB, TXT, and Markdown use the same standard
vertical-balance origin shift and content-bottom safety bound through the shared
page pipeline; no format-specific balancing algorithm is added.

## Reading-assistance baseline verification

The regression test builds a multi-page ordinary paragraph, selects the first
continued PageLine on page two, serializes and reloads the Page, and checks its
heading and paragraph-start flags. With valid glyph metrics that reach the font
ascender, its measured top is one pixel above the body rectangle. Before the
fix, the test observed two raw PageLines but one eligible row, selected the
second row for Line Tracking, and drew one guideline. After the common bounds
intersection fix, the same cached first row is selected and receives a guide.
This test exercises metric collection after a Page cache round-trip; no UART
logging was added to the render path.

The host `ChapterHtmlSlimParserTest` executable passed all 157 tests across 22
suites. The full host CTest suite passed all 1,254 tests using the existing LLVM
MinGW toolchain (`.pio/reading-assistance-final-host-ctest.log`). The Python
compile tests received process-local `CXX`/`PATH` values pointing at that
toolchain. Their first run exposed the missing path and a clipping-test fixture
that lacked the Reader's `renderPageBody` helper; both were corrected before
the final full-suite run. No tools were installed and no system environment
variables were changed. `pio check -e default` passed with cppcheck
(`.pio/reading-assistance-first-body-row-check.log`). The final X3/X4 shared
ESP32-C3 `default` build passed (`.pio/reading-assistance-final-build.log`).
The repository formatting wrapper completed with the existing clang-format
23.1.1. No SDK source changed, so no SDK tests were run.

The user has retested this fix on X3 and X4: the first continued ordinary row
receives both overlays, and the shared ink/body intersection behavior is
accepted. This closes the first-row omission only; it is not a release
acceptance for the reading-assistance features. Continue checking consecutive
row movement, refresh delay and ghosting, page and chapter edges, and long-session
internal free heap and largest block on hardware.
Firmware heap, free-block size, render timings, refresh behavior, and battery
use were not measured on hardware. X3/X4 device checks are still needed for
button direction under all four rotations, pattern clarity at tight line
spacing, the eight combinations of reading features, grayscale output, and
repeated row refreshes.

| Build metric | `release/2.1.0-rc1` baseline | Experiment build | Change |
| --- | ---: | ---: | ---: |
| Flash code | 3,067,186 B | 3,079,514 B | +12,328 B |
| Flash data | 2,124,356 B | 2,125,244 B | +888 B |
| Total image | 5,282,451 B | 5,295,667 B | +13,216 B |
| `firmware.bin` | 5,282,608 B | 5,295,824 B | +13,216 B |
| Static DRAM | 137,833 B | 137,849 B | +16 B |
| BSS | 46,944 B | 46,960 B | +16 B |
| Data RAM | 21,645 B | 21,645 B | 0 B |

The build's reported RAM use is 68,608 B of 327,680 B (baseline 68,592 B),
and Flash use is 5,281,295 B of 6,553,600 B (baseline 5,268,079 B). These are
link-time totals; they do not measure runtime heap headroom or fragmentation.

The X3/X4 PoC is saved as
`.artifacts/poc/crosstwins-experiment-reading-assistance-2578fbf1-dirty-x3-x4-poc.bin`.
SHA-256: `35b571d3002496109d23e32ee3f944d8b3ebcae5c44b838ef0747876cd08f65a`
(also recorded alongside the binary in the `.sha256` file).

## EPUB vertical balance verification (2026-11-29)

The Astra matrix at `C:/Codex/reports/EPUB-2578fbf1-vertical-balance-matrix.txt`
contains 3,840 X3/X4, rotation, margin, status-bar, font-size, and spacing
cases. All rows satisfy the approved `N`, `R`, and `O` equations; `splitDelta`
and `overflow` are zero for every standard-body case.

| Device and setting | H | S | C | N | R | O | D |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| X3 portrait, 13 pt, 100%, 5 px margin, no status bar | 770 | 27 | 34 | 28 | 7 | 3 | 3 |
| X4 portrait, 13 pt, 100%, 5 px margin, no status bar | 778 | 27 | 34 | 28 | 15 | 7 | 7 |
| X3 clockwise, 16 pt, 120%, 5 px margin, no status bar | 512 | 40 | 42 | 12 | 30 | 15 | 15 |

The C++ regression cases verify that the measured page bottom matches the
parser's line-box layout, changing the render origin leaves every `PageLine`
coordinate unchanged, and guidelines and Line Tracking still include the first
ordinary body row inside the physical viewport. A mixed-font page returns an
unknown boundary without invoking the font loader, regardless of variant cache
state. Clipping-selection checks cover page-specific offsets, render-lock
scopes, the link-origin snapshot, and the shared EPUB/TXT/Markdown reader path.

The full Host CTest suite passed 1,277/1,277 with the Clang host toolchain.
`pio check -e default` passed with cppcheck, and `pio run -e default` built the
shared X3/X4 ESP32-C3 image. The pinned SecureNet host tests for resumable fetch,
bulk requests, and bounded HTTP headers also passed. `clang-format-fix` and
`git diff --check` passed. The FreeInk SDK gitlink remains at `de19f154`; no SDK
source was changed.

Compared with the RC2-rev.2 base build in the same `default` profile, static
DRAM use remains 137,849 B and the PlatformIO RAM figure remains 68,608 B.
PlatformIO application flash use is 5,286,261 B versus 5,286,149 B (+112 B);
the generated `firmware.bin` is 5,300,784 B versus 5,300,672 B (+112 B). These
are link/build totals, not runtime Free Heap or largest-block measurements.

X3/X4 device revalidation for these layout changes is still pending. Verify all
four orientations, Paragraph Width levels 1 through 8 (40 px through 5 px
left/right insets), 13 to 16 pt and
supported line spacings, status-bar variants, short and final pages, chapter
boundaries, images, ruby, mixed fonts, links, footnotes, clipping selection,
and the first-row reading-assistance overlays. Measure Free Heap/largest block,
refresh delay, and ghosting on-device. The shared reader applies vertical
balance and the saved Widow/Orphan policy to EPUB, TXT, and Markdown; TXT and
Markdown device validation remains pending.

## Maximize Text Lines

The Layout Assistance group includes **Maximize Text Lines**
(Korean: **본문 행 채우기**). The checkbox defaults to off. Its persisted
`widowOrphanControlEnabled` field remains enabled by default, so existing
settings JSON without the field keeps the previous pagination policy. The
on-device and web settings both display the inverse of the persisted field and
map edits back to that field.

When the checkbox is on, the shared EPUB/TXT/Markdown reader disables only the
general paragraph first-line and last-line carry rules. The existing physical
viewport-fit test still moves a line that does not fit to the next page. Heading
`keepWithNext`, image and table placement, forced breaks, CSS layout, and vertical
balance remain active. When the checkbox is off, Widow/Orphan control stays
enabled.
TXT/Markdown line-break conversion and blank-line handling remain unchanged.

The saved policy is used for cache validation, pagination, deferred partial
builds, and clipping-anchor signature checks for all three formats.

The approved v80 cache contract stores the existing `widowOrphanControlEnabled`
policy byte in the Section header and uses partial marker `0xCA`. A v79
completed cache or `0xCB` partial is discarded and rebuilt at the existing
path. Page/TextBlock records, index layout, and
`progress.bin` remain unchanged. Cache validation compares the policy byte, so
switching the option in either direction rebuilds each section as it is opened.
Reflow continues to restore position using the saved visible-text offset where
available; chapter page counts can change. KOReader synchronization continues
to use text offsets and chapter anchors. The clipping/word-anchor signature
stays unchanged with **Maximize Text Lines** off and changes when it is on.

Host fixtures reproduce the general paragraph carry behavior and verify both
settings, the heading keep-with-next rule, and cache/signature version checks.
On-device testing confirmed that disabling Widow/Orphan control reduced the
observed bottom whitespace. The specific carry event on the reported EPUB
pages 51/52 was not instrumented, so that page break's exact cause remains
unconfirmed. This UI polarity change maps **Maximize Text Lines** on to the
same persisted policy that produced the observed result; verify the new label,
setting persistence, page/chapter boundaries, and restored progress on X3/X4.
