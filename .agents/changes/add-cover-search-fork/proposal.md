# add-cover-search-fork

Tracker: none
Targets: cover-override
Durable decisions: the ones in Prior decisions below and in spec-fork-sync.md
Governs: lib/CoverOverride/** lib/OpenLibrary/** src/activities/cover/** test/cover_override/** test/open_library/**
Kind: new work (not a bug)

## Ask (verbatim)

> vale me gustaria hacer una cosita que es, que desde el propio crossink busqueda yc argue diferente portadas para los libros, lo ves posible?

> busca el so y hagamos algo internet de plugin dentro del xteink sin apliacion movil, importante que se pueda seguir actualizando oficialmente

> no hay manera sin pr a crossink y poder hacerlo desde el xteink?

> hagamos el fork automatico

## Reading

A fork of uxjulia/CrossInk, published as pausf/CrossInk, for the Xteink X4 Pro:

1. On the reader, without a phone: search Open Library for a book's covers, pick one,
   download it, and use it as that book's cover.
2. OTA updates come from the fork's releases instead of upstream's.
3. A GitHub Action follows every official release: puts the fork's patch on top,
   builds, and publishes, so the reader keeps receiving each official version plus
   this feature.

Why a fork: the plugin system cannot assign a cover to an EPUB (fixed `dest_dir`,
no `/` in filenames, per-book cache is `epub_<fnv64(path)>`), and the user does not
want to depend on an upstream PR.

## Decision log

### Session 2026-11-26
- Q: ¿Qué versiones oficiales debe seguir el fork automáticamente? → A: Solo estables (Recommended)
- Q: ¿Desde dónde lanzar «Cambiar portada»? → A: Menú del libro (Recommended)
- Q: ¿Cómo elegir entre portadas? → A: Una a una (Recommended)
- Q: ¿Qué hacer si el merge con una versión oficial falla? → A: Abrir un issue (Recommended)

## Outcomes

- From the book menu (long-press or Confirm-hold) in **Library** and **Browse Files**, an EPUB offers
  **Change cover**. It opens a search prefilled with the book's title and author, editable with the
  on-screen keyboard.
- The search asks Open Library over HTTPS. If Wi-Fi is off, it opens the existing Wi-Fi picker
  first.
- Results are shown **one at a time, full screen**. Left/right (or swipe) moves between them, and
  Confirm sets the one on screen.
- After Confirm, home, Library grid, carousel and sleep screen all show the new cover. No reboot,
  no manual cache clear.
- The same menu offers **Restore original cover** while an override exists. It brings back the
  EPUB's own cover everywhere.
- The override survives **Delete cache**, a reboot and an OTA update. It is lost only if the book
  is renamed or moved, the same as every other per-book state.
- The fork's OTA checks `pausf/CrossInk` releases. See `spec-fork-sync.md` for how those
  releases are produced.

## Scope boundaries

In:
- The menu entries, search, one-by-one preview, set and restore, for EPUB only.
- A per-book override file read by the single cover choke point.
- The OTA release URL of the fork.

Out (named so they are not added quietly):
- TXT and XTC books. TXT already has a sidecar cover (`lib/Txt/Txt.cpp:52-82`).
- A grid of thumbnails. The user chose one by one.
- An entry in the reader menu or in Home recents. The user chose the book menu only.
- Other cover sources (Google Books, Goodreads, Amazon). Open Library only: free, no API key.
- Writing the cover into the EPUB file itself.
- C3 targets (X3/X4), Sticky and the other envs. The code must stay C3-safe, but only `x4-pro`
  is built and released.
- Upstreaming the change. The user explicitly does not want to depend on a PR.

Never out:
- Validation of everything Open Library returns: JSON shape, size caps, image type, HTTP status.
- No loss of reading state. Setting or restoring a cover must never delete progress, bookmarks
  or stats in the book's cache dir.
- The TLS policy stays the existing SecureNet one. This change adds no new certificate trust.

## Constraints

- The X4 Pro is an ESP32-S3 with 8 MB of PSRAM, but shared code must stay within C3 limits
  (`CLAUDE.md`, Core Rules). Stream downloads to the SD card, use a bounded JSON response with an
  ArduinoJson filter, and reuse one TLS session per search.
- Use `makeUniqueNoThrow`, `FsFile`, `tr(STR_*)` for UI text and `LOG_ERR` + `return false`.
  Never edit generated files: add new strings to `lib/I18n/translations/english.yaml` and run
  `scripts/gen_i18n.py`.
- Merge surface is a cost paid on every upstream release. New code goes into new files, and
  edits to upstream files stay as small hooks.
- OTA rules (`src/network/OtaUpdater.cpp`):
  - The release must be published, because `/releases/latest` skips drafts and prereleases.
  - The asset must be named `firmware-x4-pro*.bin`.
  - It needs a sha256, which GitHub's `digest` field provides.
  - The tag must be `vX.Y.Z[.N]` and numerically greater than the installed version.
- The first switch from official to fork is a manual flash (web installer or SD updater). OTA
  cannot cross repos.

## Prior decisions

- Fork + automatic sync, not plugin, not PR (user, 2026-11-26). A plugin cannot assign an EPUB
  cover: `dest_dir` is fixed, a filename cannot contain `/`, and the cache is `epub_<fnv64(path)>`.
- Launch from the book menu only (user, 2026-11-26: "Menú del libro").
- Choose one by one, full screen (user, 2026-11-26: "Una a una").
- Hook at `Epub::ensureCachedCoverImage` (`lib/Epub/Epub.cpp:1491`), the source-image choke point
  that `generateCoverBmp`, `generateThumbBmpInternal` and `tryGenerateJpegThumbPair` all go
  through. The decoder is picked by the href extension, so the override path must also drive
  the decoder choice. `hasCoverImage()` must be true when an override exists.
- The override lives in the book's cache dir and is added to the preserved-files lists in
  `src/util/BookCacheUtils.cpp:21-62`, so **Delete cache** keeps it.
  - Ceiling: renaming or moving the book loses it, like every per-book state.
  - Upgrade path: a sidecar next to the EPUB.
- Open Library endpoints:
  - Search: `https://openlibrary.org/search.json?q=<query>&fields=cover_i,title,author_name&limit=20`
  - Image: `https://covers.openlibrary.org/b/id/<cover_i>-L.jpg`
  - Results without `cover_i` are skipped.
  - Ceiling: 20 results and no paging. Add `page=` if 20 proves too few.

## Task breakdown

- Override store: path for a book, exists, set (download to `.part`, then rename), restore,
  preserved by the cache clear.
- Cover choke point: prefer the override in `ensureCachedCoverImage`, pick the decoder from it,
  make `hasCoverImage()` true; invalidate `thumb_*_v2.bmp`, `cover*_v2.bmp`, the recent-book
  cover state and `HomeCoverCache` after set or restore.
- Open Library client: build the search URL, parse the response into a list of cover ids.
- Cover search activity: keyboard prefilled, Wi-Fi check, one-by-one preview, Confirm, errors.
- Book menu: `SetCover` and `RestoreCover` actions in `BookActions::buildBookActionItems` and the
  three switches (Library, Browse Files, Saved items).
- Strings: new `STR_*` keys in English.
- OTA URL: `CROSSINK_OTA_RELEASE_URL` → `pausf/CrossInk`.

## Verification criteria

- The cover override store shall return the override path for a book when its override file
  exists, and an empty path otherwise.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.ReturnsOverrideOnlyWhenPresent
- When a cover override is set or restored, the book cache shall keep `progress.bin`, bookmarks
  and stats, and delete every `thumb_*_v2.bmp` and `cover*_v2.bmp`.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.InvalidationKeepsUserState
- When **Delete cache** clears a book's cache, the cover override file shall be preserved.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.ClearCachePreservesOverride
- The Open Library client shall build a search URL with the query URL-encoded and
  `fields=cover_i,title,author_name&limit=20`.
  Proof: test/open_library/OpenLibraryTest.cpp OpenLibraryTest.BuildsEncodedSearchUrl
- When the search response holds `docs`, the client shall return the `cover_i` of every doc that
  has one, in order, and skip the rest.
  Proof: test/open_library/OpenLibraryTest.cpp OpenLibraryTest.ParsesCoverIdsSkippingMissing
- If the response is not JSON, has no `docs`, or exceeds its size cap, then the client shall
  return failure without crashing.
  Proof: test/open_library/OpenLibraryTest.cpp OpenLibraryTest.RejectsMalformedResponses
- If a downloaded cover is not a JPEG (wrong magic bytes) or the download fails, then the store
  shall leave the previous cover untouched and delete the partial file.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.FailedDownloadKeepsPreviousCover
- When the user confirms a cover on the X4 Pro, home, Library and the sleep screen shall show it
  without a reboot. Restore shall bring the original back.
  Proof: manual — hardware check on X4 Pro, recorded in the change before landing
- The x4-pro firmware shall query `https://api.github.com/repos/pausf/CrossInk/releases/latest`
  for updates.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.OtaPointsAtFork
- Q: ¿Cómo lleva el robot el cambio encima de cada versión oficial? → A: Merge en rama fija (Recommended). Rechazadas: parches con git am -3 (cada conflicto obliga a regenerar parches), rebase + force-push (reescribe historia, prohibido por el contrato)

## Approach

### Summary

The fork lives on a long-lived branch, `covers`, cut from upstream tag `v2.0.0` (not `main`, which
runs ahead of releases), and set as the fork's default branch so scheduled workflows run there.

- **The firmware side** adds two small libraries and one activity:
  - `lib/CoverOverride`: a per-book `cover_override.jpg` in the cache dir, plus invalidation.
  - `lib/OpenLibrary`: the search URL and a parser for its response.
  - `src/activities/cover/CoverSearchActivity`: keyboard → Wi-Fi → search → one-by-one preview →
    install.
  
  Upstream files get only hooks: the cover choke point, the book menu, the preserve list, one
  string block and the OTA URL.
- **The CI side** is one workflow, `fork-sync.yml`. A pure Python decision script picks the
  upstream tag, then the workflow runs `git merge` of that tag into `covers`, builds `x4-pro`,
  and publishes the release. If something fails, it opens an issue instead.

### Technical context

- C++20 with Arduino-ESP32 and ESP-IDF through PlatformIO (`platformio.ini`, `[env:x4-pro]`
  :477-512), built for an ESP32-S3 with PSRAM. Shared code stays C3-safe.
- Libraries already in play:
  - ArduinoJson 7.4.2, used with `DeserializationOption::Filter`.
  - `pluginhttp::request` for a bounded JSON GET with a reusable TLS session
    (`src/util/PluginHttp.h`).
  - `HttpDownloader::downloadToFile` with `stageAsPart` for the image.
  - `JpegToBmpConverter` for the preview.
  - `KeyboardEntryActivity`, `WifiSelectionActivity` and `UiListActivity`/FreeInkUI.
- Tests are native GoogleTest under `test/<target>/`, each with its own `CMakeLists.txt` and
  `stubs/` (see `test/bookmark_store`), registered from `test/CMakeLists.txt`. The CI script's
  tests use Python `unittest`.
- Generated files: run `scripts/gen_i18n.py` after editing `english.yaml`. Never hand-edit
  `lib/I18n/I18n*.h|cpp`.
- **Blast radius.**
  - New files:
    - `lib/CoverOverride/{CoverOverride.h,.cpp}`
    - `lib/OpenLibrary/{OpenLibrary.h,.cpp}`
    - `src/activities/cover/CoverSearchActivity.{h,cpp}`
    - `test/cover_override/*`
    - `test/open_library/*`
    - `scripts/fork_sync.py`
    - `scripts/test_fork_sync.py`
    - `.github/workflows/fork-sync.yml`
  - Upstream files touched, hooks only:
    - `lib/Epub/Epub.cpp` (`ensureCachedCoverImage`, the decoder choice in `generateCoverBmp` /
      `generateThumbBmpInternal` / `tryGenerateJpegThumbPair`, `hasCoverImage`)
    - `src/activities/home/FileBrowserActionActivity.h` (enum)
    - `src/activities/home/BookActions.cpp` (menu items)
    - `src/activities/library/LibraryActivity.cpp`
    - `src/activities/home/FileBrowserActivity.cpp`
    - `src/activities/home/SavedItemsHomeActivity.cpp` (switch cases)
    - `src/util/BookCacheUtils.cpp` (clear-preserve list)
    - `lib/I18n/translations/english.yaml`
    - `src/network/OtaUpdater.cpp` (default URL)
    - `test/CMakeLists.txt`
  - About 10 upstream files and 12 new ones.

### The approach

**The override file.** The override is `<cache>/cover_override.jpg`, where `<cache>` is
`Epub::getCachePath()`.

- Install:
  1. Download to `cover_override.jpg.part`.
  2. Check the first three bytes are `FF D8 FF` and the size is between 1 KB and 2 MB.
  3. Delete derived files.
  4. Rename the `.part` over the target.
  
  If any step fails, the `.part` is deleted and the old state stays.
- Restore: delete the override, then the derived files.
- Derived files are `thumb_*_v2.bmp`, `thumb_*_fit_v2.bmp` and `cover*_v2.bmp`, listed with the
  existing Storage directory API. Nothing else is touched: progress, sync, stats and settings
  stay.
- Add the override to the **clear** preserve list (`BookCacheUtils.cpp:47-55`), not the
  **upload** list. Replacing the book file is new content, so its override goes.

**The choke point.** `ensureCachedCoverImage` returns the override path when the override exists.

- Its three callers decide the decoder from an effective href: `CoverOverride::effectiveHref()`
  returns `"cover_override.jpg"` when the override exists, else the EPUB href. The existing
  `hasJpgExtension` branch then picks the JPEG decoder with no further edits.
- `hasCoverImage()` ORs in the override's existence.
- After install or restore, the activity calls `RECENT_BOOKS.updateBook(..., CoverState::Unknown)`
  and `HomeCoverCache::invalidate()`.

**The search activity.** `CoverSearchActivity` is a plain `Activity`, not a `CatalogActivity`: the
catalog base is a text list, and the user chose a full-screen preview.

- On enter, it opens `KeyboardEntryActivity`, prefilled with `title author` from the book's
  metadata.
- Then it checks Wi-Fi with the same check as `CatalogActivity::checkAndConnectWifi`, launching
  `WifiSelectionActivity` if needed.
- Then it calls `pluginhttp::request` on `OpenLibrary::searchUrl(q)`, capped at 32 KiB, with one
  owned TLS session for the whole activity.
- `OpenLibrary::parseCoverIds` turns the response into up to 20 `cover_i` values.
- Preview: download `-M.jpg` for the current index to a temp file in the cache dir, convert it with
  `JpegToBmpConverter` to fit the screen, and draw it with a "n / N" footer.
  - Left/right or swipe changes the index and repeats the preview.
  - Confirm downloads `-L.jpg` and installs it. Back cancels.
- The temp files are deleted in `onExit()`, and Wi-Fi follows the existing teardown pattern.

**The menu.** `FileBrowserAction::SetCover` and `RestoreCover` are added at the end of the enum, so
upstream values are unchanged.

- Both appear in `buildBookActionItems` inside the EPUB block. `RestoreCover` appears only while
  the override exists.
- Each of the three switches gets two cases that launch the activity or call restore.

**The OTA URL.** Change the default of `CROSSINK_OTA_RELEASE_URL` in `OtaUpdater.cpp:30-34`. It is a
one-line hunk and does not touch `platformio.ini`, which upstream edits every release.

**The CI.**

- `fork-sync.yml` runs on `schedule` (daily) and on `workflow_dispatch` with an optional `tag`
  input. Permissions are `contents: write` and `issues: write`.
- Steps:
  1. `python3 scripts/fork_sync.py` reads `gh api repos/uxjulia/CrossInk/releases` and
     `gh release list -R pausf/CrossInk`, then prints the tag or nothing.
  2. Checkout `covers` with full history.
  3. Fetch the tag into `refs/upstream/<tag>`, so no upstream tag is created in the fork.
  4. `git merge --no-edit refs/upstream/<tag>` as the pausf noreply identity, then
     `git submodule update --init --recursive`.
  5. Setup with `.github/actions/setup-platformio`.
  6. `CROSSINK_RELEASE_VERSION=<tag> pio run -e x4-pro`.
  7. Push `covers`.
  8. `gh release create <tag> --target <merge sha> .pio/build/x4-pro/firmware-x4-pro-<tag>.bin`,
     not a draft and not a prerelease.
- Any failure before step 8 runs `gh issue create`, naming the tag and the failed step.
- **Upstream's own workflows are disabled in the fork with `gh workflow disable`**, not deleted.
  Editing them would be merge conflicts every release, and `issue-triage.yml` would fire on the
  failure issue with `owner: 'uxjulia'`.

### The alternatives it beat

| Considered | Why it lost |
|---|---|
| Plugin (`device.json`) | Cannot write into a book's cache dir: fixed `dest_dir`, no `/` in filenames, hash not exposed. |
| Upstream PR | The user does not want to depend on acceptance (2026-11-26). It stays the cleanest path if that changes. |
| Patches + `git am -3` | Every conflict means regenerating the patches by hand (user, 2026-11-26). |
| Rebase + force-push | Rewrites the fork's history, which the contract forbids. |
| Sidecar `<book>.jpg` next to the EPUB | Shows up in Browse Files as a stray image, and Rename/Move would leave it behind. It would survive cache wipes, though. It is the upgrade path named in Prior decisions. |
| `CatalogActivity` subclass | Text rows only. A full-screen preview would fight the base class. |
| OTA URL as a build flag in `platformio.ini` | `platformio.ini` changes every upstream release, so it means more conflicts than a one-line default in `OtaUpdater.cpp`. |
| Thumbnail grid | The user chose one by one. |

### Risks

| Risk | Mitigation |
|---|---|
| An upstream refactor of `Epub.cpp` or the menu breaks the merge | The workflow opens an issue and publishes nothing (`spec-fork-sync.md`). The hooks are a few lines each, so resolving the conflict is small. |
| Open Library returns a progressive JPEG the converter rejects | The preview shows "can't display", the user moves on, and the cover is never installed. The magic-byte check does not catch this; it is detected at convert time and that result is skipped. |
| A cover too tall or wide for the slot | The existing crop and fit logic of the thumb generator handles it. Nothing new. |
| Heap fragmentation from repeated TLS handshakes | One session per activity, as `pluginhttp` recommends. PSRAM on the X4 Pro gives more headroom. |
| A fork release tag collides with a tag copied at fork time | Only versions newer than the fork date are released. The decision script compares against fork **releases**, and `gh release create` fails loudly if the tag exists. |
| The first switch to the fork bricks the reader | Not mitigated by code. The user flashes with the official web installer, which can always re-flash the official firmware. **Accepted.** |
| A `pio run` failure caused by CI caching, not by the code | A rerun via `workflow_dispatch` with the tag. The issue says how. |

### Validation and rollback

- Native tests (`test/cover_override`, `test/open_library`) and `python3 -m unittest
  scripts/test_fork_sync.py` carry the criteria. Then `pio run -e x4-pro` must compile, and the
  hardware check on the X4 Pro proves the visible behaviour.
- **Tests that could pass for the wrong reason:**
  - `InvalidationKeepsUserState` would pass if invalidation deleted nothing. It must also assert
    that the thumbs are gone, and it must be watched failing with the delete loop commented out.
  - `ParsesCoverIdsSkippingMissing` must include a doc without `cover_i` in the middle, or the
    skip is never exercised.
  - `test_ignores_prereleases_and_suffixes` must include a `-rc` that is numerically the newest.
- Rollback on the device: flash the official firmware with the web installer, and OTA goes back to
  upstream. In the repo: revert the branch, and nothing migrates. A leftover
  `cover_override.jpg` is ignored by official firmware.

### Complexity deliberately kept

- **The `.part` + magic check + rename sequence**, instead of downloading straight over the
  override: a failed or wrong download must never leave a book with a broken cover.
- **`refs/upstream/<tag>` instead of fetching tags**, so the fork never holds upstream's tag at
  upstream's commit under the name its own release needs.
- **The decision script in Python instead of inline shell in the YAML**: it is the only part with
  logic (version ordering, prerelease filtering), and it needs tests.

## Checklist

- [ ] branch rebased onto upstream tag v2.0.0; `lib/CoverOverride` (path, exists, install from `.part` with JPEG magic and size check, restore, derived-file invalidation) hooked into `Epub::ensureCachedCoverImage`, the three decoder choices and `hasCoverImage`, plus the clear-preserve entry in `BookCacheUtils.cpp`, with `test/cover_override` · Closes: the cover override store shall return the override path…; When a cover override is set or restored…; When **Delete cache** clears…; If a downloaded cover is not a JPEG…
- [ ] `lib/OpenLibrary` (search URL, filtered parse of `cover_i`, size cap) with `test/open_library` · independent · Closes: the Open Library client shall build a search URL…; When the search response holds `docs`…; If the response is not JSON…
- [ ] OTA default URL pointed at pausf/CrossInk with its test · independent · Closes: The x4-pro firmware shall query `https://api.github.com/repos/pausf/CrossInk/releases/latest`…
- [ ] `scripts/fork_sync.py` decision function with `scripts/test_fork_sync.py` · independent · Closes: (fork-sync) When upstream has a stable `vX.Y.Z`…; ignore prereleases…; While the fork already has a release…; compare versions numerically…
- [ ] `CoverSearchActivity` (keyboard prefilled, Wi-Fi check, Open Library search, one-by-one full-screen preview, install, restore) wired into `SetCover`/`RestoreCover` in `BookActions` and the Library, Browse Files and Saved items switches, new English strings regenerated, `pio run -e x4-pro` compiles · waits on boxes 1 and 2 · Closes: nothing alone (prepares the hardware criterion)
- [ ] `.github/workflows/fork-sync.yml` (schedule + dispatch, merge into `covers`, build x4-pro, publish, issue on failure); GitHub fork `pausf/CrossInk` created, `covers` pushed as default branch, upstream workflows disabled — needs the user's go-ahead to push · waits on boxes 3 and 4 · Closes: (fork-sync) If the merge conflicts or the build fails…; When a sync succeeds…
- [ ] hardware check on the X4 Pro: flash the fork firmware once, set a cover from Library and from Browse Files, see it on home, Library and sleep screen, restore it, survive Delete cache · waits on boxes 5 and 6 · Closes: When the user confirms a cover on the X4 Pro…
