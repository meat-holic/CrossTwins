# CrossTwins upstream compatibility contracts

## Before integrating upstream

Read this document before an upstream merge, rebase, cherry-pick, or related
conflict resolution. Apply it when changing settings persistence, the settings
Web API, or clipping layout signatures.

Integrate upstream changes normally. Keep compatible changes from #4940 and
review conflicts by behavior and data contract. Avoid a blanket revert of
#4940 or a blanket choice of either side for a whole file. Upstream code can
replace local code once the compatibility checks below pass. When changing a
contract, review the design rationale and impact on existing user data, then
update this document with the change.

## Paragraph indentation

| Changes | CrossTwins commit | Purpose |
| --- | --- | --- |
| D1–D5 | `513ac6149281378d6f869046dadb452c6056b58f` | Preserve legacy numeric widths, restore the Web API contract, reserve 255 for Book's Style, use the Book's Style label, and repair missing or inconsistent legacy fields |
| D6 | `a3208afbf80b75b310faf04261d94042e91c92e5` | Distinguish numeric widths in clipping signatures while preserving the historical Book's Style signature |

Upstream [#4721](https://github.com/crosspoint-reader/crosspoint-reader/pull/4721)
was closed without merging and informed the legacy Web API handling. Upstream
[#4940](https://github.com/crosspoint-reader/crosspoint-reader/pull/4940)
merged Book's Style, retained explicit numeric widths, and included the actual
indent width in the clipping signature. The table below describes the CrossTwins
contract. In #4940, a single persisted field holds the width or 255, and the
Web API at the audited revision uses that field name for the menu index.

### Settings on disk

| Selection | `paragraphIndentation` (menu index) | `paragraphIndentSpaces` (legacy width) | Render value |
| --- | ---: | ---: | ---: |
| Book's Style | 0 | 0 | 255 |
| Numeric 0 | 1 | 0 | 0 |
| Numeric 1 | 2 | 1 | 1 |
| Numeric 2 | 3 | 2 | 2 |
| Numeric 3 | 4 | 3 | 3 |
| Numeric 4 | 5 | 4 | 4 |
| Numeric 5 | 6 | 5 | 5 |

A valid integer menu index 0–6 is authoritative. Repair a missing, invalid, or
mismatched legacy width through the existing settings resave path. A valid pair
requires no resave for indentation. If the menu index is absent or invalid,
migrate from the legacy integer width and write both fields. Legacy 0 means
explicit numeric zero. Legacy integers outside 0–5 clamp to that range.
If neither field supplies a usable value, default to numeric 0 with extra
paragraph spacing enabled and numeric 2 otherwise.

A pre-feature CrossTwins firmware that reads only the legacy field sees numeric
0 for Book's Style and the exact width for numeric selections. If it leaves the
settings file intact, re-upgrading restores the menu index. If it rewrites the
file and drops that index, re-upgrading restores the numeric width it saved.
This applies to writes caused by unrelated settings too. Book's Style cannot
be recovered from a legacy width of zero alone.

Implementation lives in [ParagraphIndentJson.h](../src/util/ParagraphIndentJson.h),
[ParagraphIndentMigration.h](../src/util/ParagraphIndentMigration.h), and
[CrossPointSettings.cpp](../src/CrossPointSettings.cpp).

### Web settings API

`GET /api/settings` exposes `paragraphIndentation` as the menu enum (0–6)
and `paragraphIndentSpaces` as a numeric value (0–5, step 1). Book's Style
projects to legacy width 0. Both keys support the `keys` filter. The legacy
entry has no category, so the browser renders a single indentation control.

`POST /api/settings` gives a valid integer menu index priority. If it is
absent or invalid, a valid integer legacy width selects the corresponding
numeric indentation, including explicit numeric 0. With neither valid value,
indentation stays as it is. Strings, booleans, null, fractional numbers, and
out-of-range values are invalid. Count the setting at most once. A request
that updates unrelated settings leaves indentation intact.

See [Web API endpoints](webserver-endpoints.md) and
[CrossPointWebServer.cpp](../src/network/CrossPointWebServer.cpp).

### Rendering, page cache, and clippings

- Book's Style uses runtime sentinel 255 and follows EPUB `text-indent` with
  embedded styles enabled. Numeric widths 0–5 override non-negative indents.
  A negative EPUB hanging indent still takes precedence with embedded styles
  enabled.
- The Section cache stores the render value. D3 changed the Book's Style
  value from 6 to 255, so older Book's Style Sections regenerate on access.
  Numeric render values and Section format/version stay compatible, subject
  to the usual cache checks.
- The clipping hash uses historical marker 6 for Book's Style at the same
  mix position. This marker is independent of the runtime sentinel. D6
  mixes `2 × width + 1` for numeric widths, giving 1, 3, 5, 7, 9, and 11
  for widths 0–5. D6 preserves the clipping file format and Section cache.
- Clipping entries and text remain readable. Chapter source offsets take
  precedence when restoring highlights. Without offsets, both layout
  signature and page count must match before using page-local word
  coordinates. Historical Book's Style highlights can still use this
  fallback when the layout matches.
- Pre-D6 numeric signatures omitted the width. Their page-local coordinates
  cannot establish that the width matches, even at the same page count.
  Keep the list entry and text and withhold the highlight when a source
  range is unavailable. D6 numeric coordinate-only highlights may also be
  withheld on older firmware. Avoid adding a legacy numeric signature match
  based on page count alone.

See [ReaderRenderSpec.h](../lib/Epub/Epub/ReaderRenderSpec.h),
[ClippingStore.h](../src/ClippingStore.h), and
[the clipping file format](file-formats.md).

## Required regression checks for relevant upstream integrations

- Run [paragraph indentation JSON tests](../test/paragraph_indent/),
  [settings wiring tests](../test/test_paragraph_indent_setting.py), and
  request-handler checks for both API keys, precedence, invalid inputs,
  filtered GET, and updates to unrelated settings. Verify a single Web
  control and cover numeric widths 0–5, Book's Style, and a settings reload
  after an old firmware rewrite.
- Run [EPUB parser tests](../test/chapter_html_slim_parser/) and
  [clipping store tests](../test/clipping_store/) for C3 and S3. Cover
  negative CSS indents, Book's Style and all numeric signatures, same-page-
  count relayout, old records with and without source offsets, and preservation
  of saved text across reloads. Check old Book's Style Section regeneration
  and numeric cache reuse.
- Run the applicable firmware handoff checks, including `default` and
  `x4pro` builds when the integration affects this firmware behavior.
  D1–D6 had host and build verification. Remaining device checks include
  X3/X4 and X4 Pro reboot and firmware rollback/re-upgrade, on-device Section
  cache reuse and regeneration, and highlight placement. Real browser
  sessions held open across an upgrade also remain unverified.

## Upstream follow-up assessment

The Astra audit used upstream develop
[`82285c19`](https://github.com/crosspoint-reader/crosspoint-reader/commit/82285c19d431d8cf442f2235e212ed419306e76d).
At that revision, the recommendation was one D2-only PR to restore the legacy
Web API width contract. A #4940-era browser session and a pre-#4940 client can
send the same key and integer with different meanings. Document that transition
when proposing a fix. D5 is on hold pending agreement on rollback behavior.
Keep D6's CrossTwins markers local. Upstream already hashes numeric widths,
and adopting these markers would invalidate #4940 signatures. Reassess these
recommendations against the upstream revision being integrated.
