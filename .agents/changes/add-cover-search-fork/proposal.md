# add-cover-search-fork

Tracker: none
Targets: cover-override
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
